
//
//  FILE:  managerbase.cpp
//  DESC:  Base class for common manager behaviors
//

// Physical component dependency
#include <managers/managerbase.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/jsonparsehelper.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructer
//
CManagerBase::CManagerBase()
{
}


//
//  DESC: destructer
//
CManagerBase::~CManagerBase()
{
}


//
//  DESC: Load the data list tables from XML
//  PARAM: string & filePath - file path of the object data list XML
//
void CManagerBase::LoadListTableFromXML( const std::string & filePath )
{
    // this open and parse the XML file:
    const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "listTable" );

    for( int i = 0; i < mainNode.nChildNode(); ++i )
    {
        const XMLNode dataListNode = mainNode.getChildNode( "groupList", i );

        const std::string group = dataListNode.getAttribute( "groupName" );

        auto iter = m_listTableMap.insert( std::make_pair( group, std::vector<std::string>() ) );

        // Check for duplicate group names
        if( !iter.second )
        {
            throw NExcept::CCriticalException("List Table Load Error!",
                NGenFunc::FormatString("Duplicate group name (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__));
        }

        for( int j = 0; j < dataListNode.nChildNode(); ++j )
        {
            const XMLNode dataNode = dataListNode.getChildNode( "file", j );
            iter.first->second.push_back( dataNode.getAttribute( "path" ) );
        }
    }

}


//
//  DESC: Load the data list tables from JSON, as the JavaScript engine's
//        { "group": [ "file", ... ] } list tables
//  PARAM: string & filePath - file path of the list table JSON
//
void CManagerBase::LoadListTableFromJSON( const std::string & filePath )
{
    const NJsonParseHelper::Json json = NJsonParseHelper::openFile( filePath );

    if( !json.is_object() )
    {
        throw NExcept::CCriticalException("List Table Load Error!",
            NGenFunc::FormatString("JSON list table is not an object (%s).\n\n%s\nLine: %d", filePath, __FUNCTION__, __LINE__));
    }

    for( auto iter = json.begin(); iter != json.end(); ++iter )
    {
        const std::string & group = iter.key();
        const NJsonParseHelper::Json & fileAry = iter.value();

        if( !fileAry.is_array() )
        {
            throw NExcept::CCriticalException("List Table Load Error!",
                NGenFunc::FormatString("Group is not an array of file paths (%s, %s).\n\n%s\nLine: %d", filePath, group, __FUNCTION__, __LINE__));
        }

        auto mapIter = m_listTableMap.insert( std::make_pair( group, std::vector<std::string>() ) );

        // Check for duplicate group names
        if( !mapIter.second )
        {
            throw NExcept::CCriticalException("List Table Load Error!",
                NGenFunc::FormatString("Duplicate group name (%s).\n\n%s\nLine: %d", group, __FUNCTION__, __LINE__));
        }

        for( const auto & file : fileAry )
        {
            if( !file.is_string() )
            {
                throw NExcept::CCriticalException("List Table Load Error!",
                    NGenFunc::FormatString("Group file entry is not a string (%s, %s).\n\n%s\nLine: %d", filePath, group, __FUNCTION__, __LINE__));
            }

            mapIter.first->second.push_back( file.get<std::string>() );
        }
    }
}
