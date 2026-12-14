
//
//  FILE:  strategy.cpp
//  DESC:  A strategy owns, updates, transforms, and draws node trees
//

// Physical component dependency
#include <strategy/strategy.h>

// Game lib dependencies
#include <node/nodedata.h>
#include <node/nodefactory.h>
#include <sprite/sprite.h>
#include <objectdata/iobjectdata.h>
#include <common/camera.h>
#include <common/light.h>
#include <managers/cameramanager.h>
#include <managers/lightmanager.h>
#include <softwareRender/softwareRender.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <algorithm>

//
//  DESC: Constructor. The name appears in load and run errors.
//
CStrategy::CStrategy( const std::string & name ) :
    m_name(name),
    m_pCamera(&CCameraMgr::Instance().getDefault()),
    m_pLights(nullptr),
    m_removePending(false),
    m_sortPending(false),
    m_sortOrder(ESortOrder::Z_DESCENDING),
    m_sortType(ESortType::STD_SORT)
{
}

//
//  DESC: Destructor
//
CStrategy::~CStrategy()
{
}

//
//  DESC: Load node templates and defaults from a .strategy file
//
void CStrategy::loadFromFile( const std::string & file )
{
    const XMLNode xmlNode = NParseHelper::openFile( file.c_str(), "strategy" );
    const std::string context = NGenFunc::FormatString( "strategy %s, %s", m_name, file );

    NParseHelper::checkAttributes( xmlNode, {"defaultGroup", "defaultObjectName", "defaultId", "defaultCamera", "lights"}, context );

    std::string defObjName;
    if( xmlNode.isAttributeSet( "defaultGroup" ) )
        m_defaultGroup = xmlNode.getAttribute( "defaultGroup" );

    if( xmlNode.isAttributeSet( "defaultObjectName" ) )
        defObjName = xmlNode.getAttribute( "defaultObjectName" );

    const int defUserId = NParseHelper::loadInt( xmlNode, "defaultId", defs_DEFAULT_ID, INT16_MIN, INT16_MAX, context );

    try
    {
        if( xmlNode.isAttributeSet( "defaultCamera" ) )
            setCamera( xmlNode.getAttribute( "defaultCamera" ) );

        if( xmlNode.isAttributeSet( "lights" ) )
            setLights( xmlNode.getAttribute( "lights" ) );

        for( int i = 0; i < xmlNode.nChildNode(); ++i )
        {
            const XMLNode childXMLNode = xmlNode.getChildNode( i );

            if( std::strcmp( childXMLNode.getName(), "node" ) == 0 )
            {
                if( !childXMLNode.isAttributeSet( "name" ) )
                    throw NExcept::CCriticalException( "Strategy Load Error!",
                        NGenFunc::FormatString( "A strategy <node> needs a name.\n\n%s\nLine: %d", __FUNCTION__, __LINE__ ) );

                const std::string name = childXMLNode.getAttribute( "name" );

                const bool duplicate = !m_dataMap.emplace(
                    std::piecewise_construct,
                    std::forward_as_tuple( name ),
                    std::forward_as_tuple( childXMLNode, m_defaultGroup, defObjName, defUserId ) ).second;

                if( duplicate )
                    throw NExcept::CCriticalException( "Strategy Load Error!",
                        NGenFunc::FormatString( "Duplicate node name (%s).\n\n%s\nLine: %d", name, __FUNCTION__, __LINE__ ) );
            }
            else if( std::strcmp( childXMLNode.getName(), "object" ) == 0 )
            {
                // The strategy's own transform, the parent of every head node
                loadTransFromXML( childXMLNode );
            }
            else
            {
                throw NExcept::CCriticalException( "Strategy Load Error!",
                    NGenFunc::FormatString( "A strategy takes only <node> and <object> elements, not <%s>.\n\n%s\nLine: %d",
                        childXMLNode.getName(), __FUNCTION__, __LINE__ ) );
            }
        }
    }
    catch( NExcept::CCriticalException & ex )
    {
        throw NExcept::CCriticalException( ex.GetErrorTitle(), ex.GetErrorMsg() + "\n\n(" + context + ")" );
    }
}

//
//  DESC: Get a template, or make one from the object data of that name
//
const CNodeDataList & CStrategy::getData( const std::string & name, const std::string & group )
{
    auto iter = m_dataMap.find( name );

    if( iter == m_dataMap.end() )
    {
        const std::string & objGroup = group.empty() ? m_defaultGroup : group;

        if( objGroup.empty() )
            throw NExcept::CCriticalException( "Strategy Node Error!",
                NGenFunc::FormatString( "No template named %s, and no group to make it from object data (strategy %s).\n\n%s\nLine: %d",
                    name, m_name, __FUNCTION__, __LINE__ ) );

        iter = m_dataMap.emplace(
            std::piecewise_construct,
            std::forward_as_tuple( name ),
            std::forward_as_tuple( objGroup, name ) ).first;
    }

    return iter->second;
}

//
//  DESC: Create a head node. It joins the active list after this frame's update.
//
CCompositeNode * CStrategy::create(
    const std::string & dataName,
    const std::string & instanceName,
    bool makeActive,
    const std::string & group,
    const XMLNode * pOverrideXMLNode,
    std::optional<int16_t> userId )
{
    const bool named = !instanceName.empty();

    if( !named && !makeActive )
        throw NExcept::CCriticalException( "Strategy Node Error!",
            NGenFunc::FormatString( "A node created inactive needs an instance name (%s, strategy %s).\n\n%s\nLine: %d",
                dataName, m_name, __FUNCTION__, __LINE__ ) );

    if( named && m_instanceMap.contains( instanceName ) )
        throw NExcept::CCriticalException( "Strategy Node Error!",
            NGenFunc::FormatString( "Duplicate instance name (%s, strategy %s).\n\n%s\nLine: %d",
                instanceName, m_name, __FUNCTION__, __LINE__ ) );

    // Build and init the tree. Nothing is queued until it's whole, so a throw leaks nothing.
    const CNodeDataList & rData = getData( dataName, group );
    std::unique_ptr<CCompositeNode> upHead = NNodeFactory::Create( rData );

    if( m_pLights != nullptr )
        setTreeLights( *upHead );

    if( userId.has_value() )
        setTreeUserId( *upHead, *userId );

    if( pOverrideXMLNode != nullptr )
        applyOverrides( *upHead, *pOverrideXMLNode, NGenFunc::FormatString( "node %s, strategy %s", dataName, m_name ) );

    upHead->init();
    upHead->calcRadius( rData );

    CCompositeNode * pHead = upHead.get();
    SInstance * pInstance = nullptr;

    if( named )
    {
        // The node keeps a pointer to its map key, so destroy never scans the map
        auto iter = m_instanceMap.try_emplace( instanceName ).first;
        pInstance = &iter->second;
        pInstance->pNode = pHead;
        pHead->setInstanceName( &iter->first );
    }

    if( makeActive )
    {
        pHead->setHeadState( CCompositeNode::EHeadState::PENDING );
        m_activateVec.push_back( std::move(upHead) );
    }
    else
    {
        pHead->setHeadState( CCompositeNode::EHeadState::INACTIVE );
        pInstance->upInactive = std::move(upHead);
    }

    return pHead;
}

//
//  DESC: Activate a named instance after this frame's update
//
CCompositeNode * CStrategy::activateNode( const std::string & instanceName )
{
    auto iter = m_instanceMap.find( instanceName );
    if( iter == m_instanceMap.end() )
        throw NExcept::CCriticalException( "Strategy Node Error!",
            NGenFunc::FormatString( "No instance to activate (%s, strategy %s).\n\n%s\nLine: %d",
                instanceName, m_name, __FUNCTION__, __LINE__ ) );

    CCompositeNode * pNode = iter->second.pNode;

    if( pNode->getHeadState() == CCompositeNode::EHeadState::INACTIVE )
    {
        pNode->setHeadState( CCompositeNode::EHeadState::PENDING );
        m_activateVec.push_back( std::move(iter->second.upInactive) );
    }
    else if( pNode->getHeadState() == CCompositeNode::EHeadState::DEACTIVATING )
    {
        // Still in the active list: stay there
        pNode->setHeadState( CCompositeNode::EHeadState::ACTIVE );
    }

    return pNode;
}

//
//  DESC: Deactivate a named instance after this frame's update
//
void CStrategy::deactivateNode( const std::string & instanceName )
{
    auto iter = m_instanceMap.find( instanceName );
    if( iter == m_instanceMap.end() )
    {
        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "No instance to deactivate (%s, strategy %s).", instanceName, m_name ) );
    }
    else
    {
        CCompositeNode * pNode = iter->second.pNode;

        if( pNode->getHeadState() == CCompositeNode::EHeadState::ACTIVE )
        {
            pNode->setHeadState( CCompositeNode::EHeadState::DEACTIVATING );
            m_removePending = true;
        }
        else if( pNode->getHeadState() == CCompositeNode::EHeadState::PENDING )
        {
            // Not in the active list yet: take it back out of the queue
            pNode->setHeadState( CCompositeNode::EHeadState::INACTIVE );
            iter->second.upInactive = takePending( pNode );
        }
    }
}

//
//  DESC: Free a head node after this frame's update. An inactive one is freed now.
//
void CStrategy::destroy( CCompositeNode * pNode )
{
    if( pNode != nullptr )
    {
        const CCompositeNode::EHeadState state = pNode->getHeadState();

        if( state == CCompositeNode::EHeadState::NONE )
            throw NExcept::CCriticalException( "Strategy Node Error!",
                NGenFunc::FormatString( "Only a head node can be destroyed (strategy %s).\n\n%s\nLine: %d",
                    m_name, __FUNCTION__, __LINE__ ) );

        if( state != CCompositeNode::EHeadState::DELETING )
        {
            // The name goes now, so getNode() and create() see it gone this frame.
            // Erasing an inactive instance's entry frees the node.
            if( pNode->getInstanceName() != nullptr )
            {
                auto iter = m_instanceMap.find( *pNode->getInstanceName() );
                if( (iter == m_instanceMap.end()) || (iter->second.pNode != pNode) )
                    throw NExcept::CCriticalException( "Strategy Node Error!",
                        NGenFunc::FormatString( "The node isn't an instance of this strategy (%s).\n\n%s\nLine: %d",
                            m_name, __FUNCTION__, __LINE__ ) );

                pNode->setInstanceName( nullptr );
                m_instanceMap.erase( iter );
            }

            if( state != CCompositeNode::EHeadState::INACTIVE )
            {
                pNode->setHeadState( CCompositeNode::EHeadState::DELETING );

                if( state != CCompositeNode::EHeadState::PENDING )
                    m_removePending = true;
            }
        }
    }
}

//
//  DESC: Free every head node after this frame's update
//
void CStrategy::clear()
{
    for( auto & upNode : m_activeVec )
    {
        upNode->setHeadState( CCompositeNode::EHeadState::DELETING );
        upNode->setInstanceName( nullptr );
    }

    for( auto & upNode : m_activateVec )
    {
        if( upNode != nullptr )
        {
            upNode->setHeadState( CCompositeNode::EHeadState::DELETING );
            upNode->setInstanceName( nullptr );
        }
    }

    m_removePending = !m_activeVec.empty();

    // Frees the inactive instances
    m_instanceMap.clear();
}

//
//  DESC: Get a named instance. Throws if there's none.
//
CCompositeNode * CStrategy::getNode( const std::string & instanceName )
{
    auto iter = m_instanceMap.find( instanceName );
    if( iter == m_instanceMap.end() )
        throw NExcept::CCriticalException( "Strategy Node Error!",
            NGenFunc::FormatString( "No instance named %s (strategy %s).\n\n%s\nLine: %d",
                instanceName, m_name, __FUNCTION__, __LINE__ ) );

    return iter->second.pNode;
}

//
//  DESC: Set/Get the camera
//
void CStrategy::setCamera( const std::string & cameraId )
{
    m_pCamera = &CCameraMgr::Instance().get( cameraId );
}

CCamera & CStrategy::getCamera()
{
    return *m_pCamera;
}

//
//  DESC: Set the light group given to the 3D sprites of nodes created afterwards
//
void CStrategy::setLights( const std::string & group )
{
    m_pLights = &CLightMgr::Instance().get( group );
}

//
//  DESC: Give the 3D sprites in a tree the strategy's lights
//
void CStrategy::setTreeLights( CNode & node )
{
    CSprite * pSprite = node.getSprite();
    if( (pSprite != nullptr) && pSprite->GetObjectData().Is3D() )
        pSprite->setLights( *m_pLights );

    for( auto & child : node.getChildren() )
        setTreeLights( *child );
}

//
//  DESC: Set the user id of a node and its children
//
void CStrategy::setTreeUserId( CNode & node, int16_t userId )
{
    node.setUserId( userId );

    for( auto & child : node.getChildren() )
        setTreeUserId( *child, userId );
}

//
//  DESC: Apply a loader <node>'s overrides
//
void CStrategy::applyOverrides( CCompositeNode & head, const XMLNode & xmlNode, const std::string & context )
{
    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode childXMLNode = xmlNode.getChildNode( i );

        if( std::strcmp( childXMLNode.getName(), "node" ) == 0 )
        {
            // A descendant override: <node name> holding one payload element
            if( !childXMLNode.isAttributeSet( "name" ) )
                throw NExcept::CCriticalException( "Strategy Override Error!",
                    NGenFunc::FormatString( "A child override <node> needs a name (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );

            const std::string childName = childXMLNode.getAttribute( "name" );
            const std::string childContext = NGenFunc::FormatString( "child %s, %s", childName, context );
            NParseHelper::checkAttributes( childXMLNode, {"name"}, childContext );

            CNode * pChild = head.findChild( NGenFunc::CalcCRC16( childName ) );
            if( pChild == nullptr )
                throw NExcept::CCriticalException( "Strategy Override Error!",
                    NGenFunc::FormatString( "The tree has no node named %s (%s).\n\n%s\nLine: %d",
                        childName, context, __FUNCTION__, __LINE__ ) );

            if( childXMLNode.nChildNode() != 1 )
                throw NExcept::CCriticalException( "Strategy Override Error!",
                    NGenFunc::FormatString( "A child override needs exactly one payload element (%s).\n\n%s\nLine: %d",
                        childContext, __FUNCTION__, __LINE__ ) );

            overridePayload( *pChild, childXMLNode.getChildNode( 0 ), childContext );
        }
        else
        {
            // The head's override
            overridePayload( head, childXMLNode, context );
        }
    }
}

//
//  DESC: Apply one payload override element to a node: visibility,
//        transforms, a sprite's frame, and <script prepare="key"> entries
//
void CStrategy::overridePayload( CNode & node, const XMLNode & payloadXMLNode, const std::string & context )
{
    const char * pName = payloadXMLNode.getName();
    const ENodeType type = node.getType();

    // The element must name the node's payload type
    const bool match =
        ((std::strcmp( pName, "sprite" ) == 0) && (type == ENodeType::SPRITE)) ||
        ((std::strcmp( pName, "object" ) == 0) && (type == ENodeType::OBJECT)) ||
        (((std::strcmp( pName, "uiMeter" ) == 0) || (std::strcmp( pName, "uiProgressBar" ) == 0)) && (type == ENodeType::UI_CONTROL));

    if( !match )
        throw NExcept::CCriticalException( "Strategy Override Error!",
            NGenFunc::FormatString( "<%s> doesn't match the node's payload (%s).\n\n%s\nLine: %d",
                pName, context, __FUNCTION__, __LINE__ ) );

    if( type == ENodeType::SPRITE )
        NParseHelper::checkAttributes( payloadXMLNode, {"visible", "frameIndex"}, context );
    else
        NParseHelper::checkAttributes( payloadXMLNode, {"visible"}, context );

    CObject * pObject = node.getObject();
    pObject->loadTransFromXML( payloadXMLNode );

    if( type == ENodeType::SPRITE )
        node.getSprite()->loadFrameFromXML( payloadXMLNode );

    for( int i = 0; i < payloadXMLNode.nChildNode(); ++i )
    {
        const XMLNode childXMLNode = payloadXMLNode.getChildNode( i );
        const char * pChildName = childXMLNode.getName();

        if( std::strcmp( pChildName, "script" ) == 0 )
        {
            NParseHelper::checkAttributes( childXMLNode, {"prepare"}, context );

            const char * pKey = childXMLNode.getAttribute( "prepare" );
            const int index = (pKey != nullptr) ? pObject->getScriptTable().find( pKey ) : -1;

            if( index < 0 )
                throw NExcept::CCriticalException( "Strategy Override Error!",
                    NGenFunc::FormatString( "<script prepare> names no script in the payload's scriptList (%s, %s).\n\n%s\nLine: %d",
                        (pKey != nullptr) ? pKey : "", context, __FUNCTION__, __LINE__ ) );

            // init() prepares the prepareOnInit scripts; preparing one here too would run it twice
            if( pObject->getScriptTable().get( (size_t)index ).prepareOnInit )
                throw NExcept::CCriticalException( "Strategy Override Error!",
                    NGenFunc::FormatString( "Script %s is already prepareOnInit (%s).\n\n%s\nLine: %d",
                        pKey, context, __FUNCTION__, __LINE__ ) );

            pObject->prepare( (size_t)index );
        }
        else if( (std::strcmp( pChildName, "position" ) != 0) &&
                 (std::strcmp( pChildName, "rotation" ) != 0) &&
                 (std::strcmp( pChildName, "scale" ) != 0) )
        {
            throw NExcept::CCriticalException( "Strategy Override Error!",
                NGenFunc::FormatString( "An override takes only <position>, <rotation>, <scale>, and <script>, not <%s> (%s).\n\n%s\nLine: %d",
                    pChildName, context, __FUNCTION__, __LINE__ ) );
        }
    }
}

//
//  DESC: Get the number of active head nodes
//
size_t CStrategy::getActiveCount() const
{
    return m_activeVec.size();
}

//
//  DESC: Get the active head nodes, including any being deactivated or
//        deleted after this frame's update
//
std::span<const std::unique_ptr<CCompositeNode>> CStrategy::getActiveNodes() const
{
    return m_activeVec;
}

//
//  DESC: Update the active nodes, then apply this frame's queued changes
//
void CStrategy::update()
{
    // Nodes queued during this loop go to the activate queue, so the list doesn't grow
    for( auto & upNode : m_activeVec )
    {
        if( upNode->getHeadState() == CCompositeNode::EHeadState::ACTIVE )
            upNode->update();
    }

    activateQueued();

    if( m_removePending )
        removeMarked();

    // After the changes, so heads activated this frame are sorted too
    if( m_sortPending )
    {
        if( m_sortOrder == ESortOrder::Z_DESCENDING )
        {
            sortActiveVec( []( const std::unique_ptr<CCompositeNode> & upA, const std::unique_ptr<CCompositeNode> & upB )
                { return upA->getObject()->getPos().z > upB->getObject()->getPos().z; } );
        }
        else if( m_sortOrder == ESortOrder::Z_ASCENDING )
        {
            sortActiveVec( []( const std::unique_ptr<CCompositeNode> & upA, const std::unique_ptr<CCompositeNode> & upB )
                { return upA->getObject()->getPos().z < upB->getObject()->getPos().z; } );
        }
        else
        {
            // Depth is the z of the head's last transformed position in view
            // space; the camera's matrix is its view matrix. Nearer is higher.
            const CMatrix & viewMatrix = m_pCamera->getMatrix();
            auto viewZ = [&viewMatrix]( CCompositeNode & node )
            {
                CPoint<float> viewPos;
                viewMatrix.transform( viewPos, node.getObject()->getTransPos() );
                return viewPos.z;
            };

            if( m_sortOrder == ESortOrder::NEAR_FIRST )
                sortActiveVec( [&viewZ]( const std::unique_ptr<CCompositeNode> & upA, const std::unique_ptr<CCompositeNode> & upB )
                    { return viewZ( *upA ) > viewZ( *upB ); } );
            else
                sortActiveVec( [&viewZ]( const std::unique_ptr<CCompositeNode> & upA, const std::unique_ptr<CCompositeNode> & upB )
                    { return viewZ( *upA ) < viewZ( *upB ); } );
        }

        m_sortPending = false;
    }
}

//
//  DESC: Sort the active list with std::sort or std::stable_sort, as asked
//  PARAM: const Compare & compare - returns true when the first head draws first
//
template<typename Compare>
void CStrategy::sortActiveVec( const Compare & compare )
{
    if( m_sortType == ESortType::STABLE_SORT )
        std::stable_sort( m_activeVec.begin(), m_activeVec.end(), compare );
    else
        std::sort( m_activeVec.begin(), m_activeVec.end(), compare );
}

//
//  DESC: Sort the active head nodes at the end of the next update
//  PARAM: ESortOrder order - what to sort by
//         ESortType type - std::sort or std::stable_sort
//
void CStrategy::sortActive( ESortOrder order, ESortType type )
{
    m_sortPending = true;
    m_sortOrder = order;
    m_sortType = type;
}

//
//  DESC: Move the queued nodes into the active list. Each gets a transform
//        and an update so its first script runs with a real position. A
//        node created by one of those updates activates in this same pass.
//
void CStrategy::activateQueued()
{
    if( !m_activateVec.empty() )
    {
        CObject::transform();

        // By index: an update may queue more nodes and grow the vector
        for( size_t i = 0; i < m_activateVec.size(); ++i )
        {
            std::unique_ptr<CCompositeNode> upNode = std::move(m_activateVec[i]);

            // A taken-back slot is null; a destroyed node is freed here
            if( (upNode != nullptr) && (upNode->getHeadState() != CCompositeNode::EHeadState::DELETING) )
            {
                CCompositeNode * pNode = upNode.get();
                pNode->setHeadState( CCompositeNode::EHeadState::ACTIVE );
                pNode->setPhysicsEnabled( true );
                m_activeVec.push_back( std::move(upNode) );

                pNode->transform( *this );
                pNode->update();
            }
        }

        m_activateVec.clear();
    }
}

//
//  DESC: Remove the deactivated and deleted nodes in one pass, keeping the
//        order of the rest
//
void CStrategy::removeMarked()
{
    size_t keep = 0;

    for( size_t i = 0; i < m_activeVec.size(); ++i )
    {
        CCompositeNode * pNode = m_activeVec[i].get();
        const CCompositeNode::EHeadState state = pNode->getHeadState();

        if( state == CCompositeNode::EHeadState::DELETING )
        {
            m_activeVec[i].reset();
        }
        else if( state == CCompositeNode::EHeadState::DEACTIVATING )
        {
            pNode->setHeadState( CCompositeNode::EHeadState::INACTIVE );
            pNode->setPhysicsEnabled( false );
            m_instanceMap.find( *pNode->getInstanceName() )->second.upInactive = std::move(m_activeVec[i]);
        }
        else
        {
            if( keep != i )
                m_activeVec[keep] = std::move(m_activeVec[i]);

            ++keep;
        }
    }

    m_activeVec.resize( keep );
    m_removePending = false;
}

//
//  DESC: Move a pending node back out of the activate queue. Its slot is
//        left null so a pass that's walking the queue isn't disturbed.
//
std::unique_ptr<CCompositeNode> CStrategy::takePending( CCompositeNode * pNode )
{
    std::unique_ptr<CCompositeNode> upNode;

    for( auto & upPending : m_activateVec )
    {
        if( upPending.get() == pNode )
            upNode = std::move(upPending);
    }

    return upNode;
}

//
//  DESC: Transform the strategy and its active nodes
//
void CStrategy::transform()
{
    CObject::transform();

    for( auto & upNode : m_activeVec )
        upNode->transform( *this );
}

//
//  DESC: Render the active nodes with the strategy's camera
//
void CStrategy::render()
{
    render( *m_pCamera );
}

//
//  DESC: Render the active nodes with a camera. An orthographic camera draws
//        them as one 2D batch. Head nodes are culled as the camera asks.
//
void CStrategy::render( const CCamera & camera )
{
    const bool batch = (camera.getProjectionType() == NDefs::EPT_ORTHOGRAPHIC);
    CSoftwareRender & rRender = CSoftwareRender::Instance();

    if( batch )
        rRender.begin2DBatch();

    const CCamera::ECullType cullType = camera.getCullType();

    if( cullType == CCamera::CULL_NULL )
    {
        for( auto & upNode : m_activeVec )
            upNode->render( camera );
    }
    else if( cullType == CCamera::CULL_FULL )
    {
        for( auto & upNode : m_activeVec )
            if( camera.inView( upNode->getObject()->getTransPos(), upNode->getRadius() ) )
                upNode->render( camera );
    }
    else if( cullType == CCamera::CULL_X_ONLY )
    {
        for( auto & upNode : m_activeVec )
            if( camera.inViewX( upNode->getObject()->getTransPos(), upNode->getRadius() ) )
                upNode->render( camera );
    }
    else
    {
        for( auto & upNode : m_activeVec )
            if( camera.inViewY( upNode->getObject()->getTransPos(), upNode->getRadius() ) )
                upNode->render( camera );
    }

    if( batch )
        rRender.end2DBatch();
}
