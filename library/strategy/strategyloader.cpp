
//
//  FILE:  strategyloader.cpp
//  DESC:  Loads .loader files
//

// Physical component dependency
#include <strategy/strategyloader.h>

// Game lib dependencies
#include <strategy/strategymanager.h>
#include <strategy/strategy.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <cstdint>

//
//  DESC: Constructor
//
CStrategyLoader::CStrategyLoader()
{
}

//
//  DESC: Destructor
//
CStrategyLoader::~CStrategyLoader()
{
}

//
//  DESC: Load the .loader files of a group. Throws on an unknown group.
//
void CStrategyLoader::loadGroup( const std::string & group )
{
    auto listTableIter = m_listTableMap.find( group );
    if( listTableIter == m_listTableMap.end() )
        throw NExcept::CCriticalException( "Strategy Loader Group Error!",
            NGenFunc::FormatString( "Loader group can't be found (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__ ) );

    for( const auto & file : listTableIter->second )
        load( file );
}

void CStrategyLoader::loadGroupLst( const std::vector<std::string> & groupVec )
{
    for( const auto & group : groupVec )
        loadGroup( group );
}

//
//  DESC: Load a .loader file
//
void CStrategyLoader::load( const std::string & file )
{
    const XMLNode xmlNode = NParseHelper::openFile( file.c_str(), "loader" );

    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode childXMLNode = xmlNode.getChildNode( i );

        if( std::strcmp( childXMLNode.getName(), "strategy" ) != 0 )
            throw NExcept::CCriticalException( "Strategy Loader Error!",
                NGenFunc::FormatString( "A loader takes only <strategy> elements, not <%s> (%s).\n\n%s\nLine: %d",
                    childXMLNode.getName(), file, __FUNCTION__, __LINE__ ) );

        loadStrategyFromXML( childXMLNode, file );
    }
}

//
//  DESC: Load a <strategy> element: add the strategy, set it up, create
//        its instances, and activate it if asked
//
void CStrategyLoader::loadStrategyFromXML( const XMLNode & xmlNode, const std::string & file )
{
    if( !xmlNode.isAttributeSet( "name" ) )
        throw NExcept::CCriticalException( "Strategy Loader Error!",
            NGenFunc::FormatString( "A loader <strategy> needs a name (%s).\n\n%s\nLine: %d", file, __FUNCTION__, __LINE__ ) );

    const std::string name = xmlNode.getAttribute( "name" );
    const std::string context = NGenFunc::FormatString( "strategy %s, %s", name, file );

    try
    {
        NParseHelper::checkAttributes(
            xmlNode, {"name", "defaultName", "defaultGroup", "defaultId", "camera", "activate", "lights"}, context );

        const bool activate = NParseHelper::loadBool( xmlNode, "activate", false, context );
        const bool defaultIdSet = xmlNode.isAttributeSet( "defaultId" );
        const int defaultId = NParseHelper::loadInt( xmlNode, "defaultId", 0, INT16_MIN, INT16_MAX, context );

        std::string defaultName, defaultGroup;
        if( xmlNode.isAttributeSet( "defaultName" ) )
            defaultName = xmlNode.getAttribute( "defaultName" );

        if( xmlNode.isAttributeSet( "defaultGroup" ) )
            defaultGroup = xmlNode.getAttribute( "defaultGroup" );

        CStrategy & rStrategy = CStrategyMgr::Instance().addStrategy( name );

        if( xmlNode.isAttributeSet( "camera" ) )
            rStrategy.setCamera( xmlNode.getAttribute( "camera" ) );

        if( xmlNode.isAttributeSet( "lights" ) )
            rStrategy.setLights( xmlNode.getAttribute( "lights" ) );

        for( int i = 0; i < xmlNode.nChildNode(); ++i )
        {
            const XMLNode childXMLNode = xmlNode.getChildNode( i );

            if( std::strcmp( childXMLNode.getName(), "node" ) == 0 )
            {
                loadNodeFromXML( rStrategy, childXMLNode, defaultName, defaultGroup, defaultIdSet, defaultId,
                    NGenFunc::FormatString( "loader node %d", i + 1 ) );
            }
            else if( std::strcmp( childXMLNode.getName(), "object" ) == 0 )
            {
                // The strategy's own transform
                rStrategy.loadTransFromXML( childXMLNode );
            }
            else
            {
                throw NExcept::CCriticalException( "Strategy Loader Error!",
                    NGenFunc::FormatString( "A loader <strategy> takes only <node> and <object> elements, not <%s>.\n\n%s\nLine: %d",
                        childXMLNode.getName(), __FUNCTION__, __LINE__ ) );
            }
        }

        if( activate )
            CStrategyMgr::Instance().activateStrategy( name );
    }
    catch( NExcept::CCriticalException & ex )
    {
        throw NExcept::CCriticalException( ex.GetErrorTitle(), ex.GetErrorMsg() + "\n\n(" + context + ")" );
    }
}

//
//  DESC: Create the instance a <node> element describes. Its payload
//        overrides and id are applied before the tree's scripts are prepared.
//
void CStrategyLoader::loadNodeFromXML(
    CStrategy & strategy,
    const XMLNode & xmlNode,
    const std::string & defaultName,
    const std::string & defaultGroup,
    bool defaultIdSet,
    int defaultId,
    const std::string & context )
{
    NParseHelper::checkAttributes( xmlNode, {"name", "group", "instance", "active", "id"}, context );

    std::string name = defaultName;
    if( xmlNode.isAttributeSet( "name" ) )
        name = xmlNode.getAttribute( "name" );

    if( name.empty() )
        throw NExcept::CCriticalException( "Strategy Loader Error!",
            NGenFunc::FormatString( "A loader <node> needs a name or the strategy's defaultName (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );

    const std::string nodeContext = NGenFunc::FormatString( "%s, %s", context, name );

    std::string group = defaultGroup;
    if( xmlNode.isAttributeSet( "group" ) )
        group = xmlNode.getAttribute( "group" );

    std::string instance;
    if( xmlNode.isAttributeSet( "instance" ) )
        instance = xmlNode.getAttribute( "instance" );

    const bool active = NParseHelper::loadBool( xmlNode, "active", true, nodeContext );

    // An id on the node or the strategy replaces the template's ids
    std::optional<int16_t> userId;
    if( xmlNode.isAttributeSet( "id" ) )
        userId = (int16_t)NParseHelper::loadInt( xmlNode, "id", 0, INT16_MIN, INT16_MAX, nodeContext );
    else if( defaultIdSet )
        userId = (int16_t)defaultId;

    try
    {
        strategy.create( name, instance, active, group, &xmlNode, userId );
    }
    catch( NExcept::CCriticalException & ex )
    {
        throw NExcept::CCriticalException( ex.GetErrorTitle(), ex.GetErrorMsg() + "\n\n(" + nodeContext + ")" );
    }
}
