
//
//  FILE:  node.cpp
//  DESC:  Composition-based scene graph node.
//         See node.h for design overview.
//

// Physical component dependency
#include <node/node.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <gui/uicontrol.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <atomic>

namespace
{
    // Starts at 1; 0 is no id
    std::atomic<uint32_t> g_nextNodeUniqueId(1);
}

//
//  DESC: Constructor — default group/object node
//
CNode::CNode( uint8_t nodeId, uint8_t parentId ) :
    m_userId(defs_DEFAULT_ID),
    m_uniqueId(g_nextNodeUniqueId.fetch_add( 1, std::memory_order_relaxed )),
    m_crcName(0),
    m_nodeId(nodeId),
    m_parentId(parentId),
    m_type(ENodeType::OBJECT),
    m_parent(nullptr),
    m_pPayload(nullptr),
    m_pBranch(nullptr),
    m_pScriptRef(nullptr)
{
}

//
//  DESC: Destructor
//
CNode::~CNode()
{
    // Script handles kept past this point read null
    if(m_pScriptRef != nullptr)
    {
        m_pScriptRef->detach();
        m_pScriptRef = nullptr;
    }

    if(m_pPayload != nullptr)
    {
        delete m_pPayload;
        m_pPayload = nullptr;
    }

    if(m_pBranch != nullptr)
    {
        delete m_pBranch;
        m_pBranch = nullptr;
    }
}

//
//  DESC: Add a node — finds parent by m_nodeId match, attaches child
//
bool CNode::addNode( std::unique_ptr<CNode> pNode )
{
    // Find the parent node by the child's parent ID
    CNode * pParentNode = findParent( pNode->getParentId() );

    if( pParentNode != nullptr )
    {
        pNode->m_parent = pParentNode;
        pParentNode->pushBackNode( std::move(pNode) );
        return true;
    }

    return false;
}

//
//  DESC: Push back node directly into children vector
//
void CNode::pushBackNode( std::unique_ptr<CNode> pNode )
{
    // Allocate the branch data on the first child
    if( m_pBranch == nullptr )
        m_pBranch = new SBranch;

    m_pBranch->children.push_back( std::move(pNode) );
}

//
//  DESC: Find the parent by build-time ID.
//  NOTE: This is a recursive function
//
CNode * CNode::findParent( uint8_t parentId )
{
    CNode * pResult = nullptr;

    if( m_nodeId == parentId )
    {
        pResult = this;
    }
    else if( m_pBranch != nullptr )
    {
        auto iter = m_pBranch->children.begin();

        while( pResult == nullptr && iter != m_pBranch->children.end() )
        {
            pResult = (*iter)->findParent( parentId );
            ++iter;
        }
    }

    return pResult;
}

//
//  DESC: Find a child by name CRC.
//  NOTE: This is a recursive function
//
CNode * CNode::findChild( uint16_t crcName )
{
    CNode * pResult = nullptr;

    if( crcName == m_crcName )
    {
        pResult = this;
    }
    else if( m_pBranch != nullptr )
    {
        auto iter = m_pBranch->children.begin();

        while( pResult == nullptr && iter != m_pBranch->children.end() )
        {
            pResult = (*iter)->findChild( crcName );
            ++iter;
        }
    }

    return pResult;
}

//
//  DESC: Get the user id
//
int CNode::getId() const
{
    return m_userId;
}

//
//  DESC: Get the unique runtime id
//
uint32_t CNode::getUniqueId() const
{
    return m_uniqueId;
}

//
//  DESC: Get the node id
//
uint8_t CNode::getNodeId() const
{
    return m_nodeId;
}

//
//  DESC: Get the parent id
//
uint8_t CNode::getParentId() const
{
    return m_parentId;
}

//
//  DESC: Get the node type
//
ENodeType CNode::getType() const
{
    return m_type;
}

//
//  DESC: Get the object — works for all payload types
//
CObject * CNode::getObject()
{
    return m_pPayload;
}

//
//  DESC: Get the sprite — returns nullptr if not a sprite node
//
CSprite * CNode::getSprite()
{
    if( m_type == ENodeType::SPRITE )
        return static_cast<CSprite *>(m_pPayload);

    return nullptr;
}

//
//  DESC: Get the control — returns nullptr if not a UI control node
//
CUIControl * CNode::getControl()
{
    if( m_type == ENodeType::UI_CONTROL )
        return static_cast<CUIControl *>(m_pPayload);

    return nullptr;
}

//
//  DESC: Get the parent node
//
CNode * CNode::getParent()
{
    return m_parent;
}

//
//  DESC: Set the payload — takes ownership via CObject base pointer and
//        sets the payload's node pointer
//
void CNode::setPayload( CObject * pPayload )
{
    if( m_pPayload != nullptr )
        delete m_pPayload;

    m_pPayload = pPayload;

    if( m_pPayload != nullptr )
        m_pPayload->setNode( this );
}

//
//  DESC: Set the node name
//
void CNode::setName( const std::string & name )
{
    m_crcName = NGenFunc::CalcCRC16( name );
}

//
//  DESC: Set the user id
//
void CNode::setUserId( int16_t userId )
{
    m_userId = userId;
}

//
//  DESC: Set the node type
//
void CNode::setType( ENodeType type )
{
    m_type = type;
}

//
//  DESC: Get the counted script handle proxy, made on the first request
//  RET: CScriptRef<CNode> * - the node's proxy
//
CScriptRef<CNode> * CNode::getScriptRef()
{
    if( m_pScriptRef == nullptr )
        m_pScriptRef = new CScriptRef<CNode>( this );

    return m_pScriptRef;
}
