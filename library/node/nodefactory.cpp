
//
//  FILE:  nodefactory.cpp
//  DESC:  Class factory for node creation
//

// Physical component dependency
#include <node/nodefactory.h>

// Game lib dependencies
#include <node/compositenode.h>
#include <node/nodedata.h>
#include <node/nodedatalist.h>
#include <sprite/sprite.h>
#include <gui/uicontrol.h>
#include <gui/uicontrolfactory.h>
#include <objectdata/objectdatamanager.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

namespace NNodeFactory
{
    //
    //  DESC: Create a single node from node data. Scripts are loaded, not
    //        prepared; CCompositeNode::init() prepares them.
    //
    std::unique_ptr<CCompositeNode> Create( const CNodeData & rNodeData )
    {
        auto upNode = std::make_unique<CCompositeNode>( rNodeData.getNodeId(), rNodeData.getParentNodeId() );

        // Set the user id
        upNode->setUserId( rNodeData.getUserId() );

        // Set the node name
        if( !rNodeData.getNodeName().empty() )
            upNode->setName( rNodeData.getNodeName() );

        if( rNodeData.getNodeType() == ENodeType::SPRITE )
        {
            upNode->setType( ENodeType::SPRITE );

            // Create the sprite from object data
            auto * pSprite = new CSprite(
                CObjectDataMgr::Instance().getData(
                    rNodeData.getGroup(), rNodeData.getObjectName() ) );

            // Set the sprite as the payload first so it's freed if loading throws
            upNode->setPayload( pSprite );

            // Load visibility, transforms, the frame, scripts, and a font sprite's font
            pSprite->loadTransFromXML( rNodeData.getXMLNode() );
            pSprite->loadFrameFromXML( rNodeData.getXMLNode() );
            pSprite->loadScriptFromXML( rNodeData.getXMLNode() );

            if( pSprite->isFontSprite() )
                pSprite->loadFontPropFromXML( rNodeData.getXMLNode() );
        }
        else if( rNodeData.getNodeType() == ENodeType::OBJECT )
        {
            upNode->setType( ENodeType::OBJECT );

            // Create the object and set it as the payload
            auto * pObject = new CObject;
            upNode->setPayload( pObject );

            // Load visibility, transforms, and scripts
            pObject->loadTransFromXML( rNodeData.getXMLNode() );
            pObject->loadScriptFromXML(
                rNodeData.getXMLNode(),
                rNodeData.getGroup(),
                NGenFunc::FormatString( "object node %s, %s", rNodeData.getNodeName(), rNodeData.getGroup() ) );
        }
        else if( rNodeData.getNodeType() == ENodeType::UI_CONTROL )
        {
            upNode->setType( ENodeType::UI_CONTROL );

            // Create the UI control of the node's type. It loads its transforms.
            // CCompositeNode::init() inits it.
            const char * pType = (rNodeData.getControlType() == ENodeControlType::PROGRESS_BAR) ? "progress_bar" : "meter";
            upNode->setPayload( NUIControlFactory::create( pType, rNodeData.getXMLNode(), rNodeData.getGroup() ).release() );
        }
        else
        {
            throw NExcept::CCriticalException("Node Create Error!",
                NGenFunc::FormatString(
                    "Node type not defined (%s).\n\n%s\nLine: %d",
                    rNodeData.getNodeName(), __FUNCTION__, __LINE__ ));
        }

        return upNode;
    }

    //
    //  DESC: Create a full node tree from a node data list.
    //        The first entry is the root node. Remaining entries are
    //        added as children by matching parent IDs. Call init() on the
    //        head once any overrides are applied.
    //
    std::unique_ptr<CCompositeNode> Create( const CNodeDataList & rNodeDataList )
    {
        const auto & dataVec = rNodeDataList.getData();

        if( dataVec.empty() )
            return nullptr;

        // Create the head node from the first entry
        auto upHeadNode = Create( dataVec[0] );

        // Create remaining nodes and add them to the tree
        for( size_t i = 1; i < dataVec.size(); ++i )
        {
            auto upNode = Create( dataVec[i] );

            if( !upHeadNode->addNode( std::move(upNode) ) )
            {
                throw NExcept::CCriticalException("Node Tree Error!",
                    NGenFunc::FormatString(
                        "Parent node not found for node (%s).\n\n%s\nLine: %d",
                        dataVec[i].getNodeName(), __FUNCTION__, __LINE__ ));
            }
        }

        return upHeadNode;
    }
}
