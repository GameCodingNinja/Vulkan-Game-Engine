//
//  FILE:  ainodedatalist.cpp
//  DESC:  One AI behavior tree's validated node data list
//

// Physical component dependency
#include <ai/ainodedatalist.h>

// Game lib dependencies
#include <ai/ainodef.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>

// Standard lib dependencies
#include <cstring>
#include <string>

//
//  DESC: Load a tree from its top <node name="tree"> XML element
//
CAINodeDataList::CAINodeDataList( const XMLNode & xmlNode, const std::string & aiName ) :
    m_aiName(aiName)
{
    int idCounter = 0;

    m_dataVec.emplace_back( xmlNode, aiName, idCounter++, -1 );
    if( m_dataVec.back().getBehavior() != NAI::EAIB_HEAD )
    {
        throw NExcept::CCriticalException( "AI Load Error!",
            "AI \"" + aiName + "\": the top node must be a <head>!" );
    }

    m_groupScript = m_dataVec.front().getGroupScript();

    loadChildren( xmlNode, m_dataVec.front().getId(), aiName );
}

//
//  DESC: Load the child nodes recursively
//
void CAINodeDataList::loadChildren( const XMLNode & xmlNode, int parentId, const std::string & aiName )
{
    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode child = xmlNode.getChildNode( i );
        if( std::strcmp( child.getName(), "node" ) != 0 )
            continue;

        m_dataVec.emplace_back( child, aiName, static_cast<int>(m_dataVec.size()), parentId );

        const int nodeId = m_dataVec.back().getId();
        if( m_dataVec.back().getBehavior() == NAI::EAIB_HEAD )
        {
            throw NExcept::CCriticalException( "AI Load Error!",
                "AI \"" + aiName + "\": only the top node can be a <head>!" );
        }

        loadChildren( child, nodeId, aiName );
    }
}
