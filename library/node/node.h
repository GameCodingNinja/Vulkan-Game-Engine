
//
//  FILE:  node.h
//  DESC:  Composition-based scene graph node: a generic tree.
//         It holds its parent, children, CRC name, ids, and one
//         owned payload (CObject, CSprite, or CUIControl) cast
//         by m_type. Walks that run the payloads, such as
//         update and render, belong to a derived node type
//         (see compositenode.h), not to CNode.
//         Children are held in a lazily-allocated SBranch, kept
//         null for leaf nodes so a lone sprite carries no branch
//         overhead.
//

#pragma once

// Game lib dependencies
#include <node/nodedefs.h>
#include <common/object.h>
#include <script/scriptref.h>

// Standard lib dependencies
#include <vector>
#include <string>
#include <memory>
#include <span>

// Forward declaration(s)
class CSprite;
class CUIControl;

class CNode
{
public:

    // Constructor — default group/object node
    CNode( uint8_t nodeId = defs_DEFAULT_NODE_ID, uint8_t parentId = defs_DEFAULT_NODE_ID );

    // Destructor. Virtual because children are owned as CNode and may be a
    // derived node type, such as CCompositeNode.
    virtual ~CNode();

    // Non-copyable
    CNode(const CNode&) = delete;
    CNode& operator=(const CNode&) = delete;

    // Add a node — finds parent by m_nodeId match, attaches child
    bool addNode( std::unique_ptr<CNode> pNode );

    // Push back node directly into children vector
    void pushBackNode( std::unique_ptr<CNode> pNode );

    // Find the parent by build-time ID
    // NOTE: This is a recursive function
    CNode * findParent( uint8_t parentId );

    // Find a child by name CRC
    // NOTE: This is a recursive function
    CNode * findChild( uint16_t crcName );

    // Get the children. Empty for a leaf node.
    std::span<const std::unique_ptr<CNode>> getChildren() const
    {
        std::span<const std::unique_ptr<CNode>> children;

        if( m_pBranch != nullptr )
            children = m_pBranch->children;

        return children;
    }

    // Get the user id
    int getId() const;

    // Get the unique runtime id (not reused while the process runs)
    uint32_t getUniqueId() const;

    // Get the node id
    uint8_t getNodeId() const;

    // Get the parent id
    uint8_t getParentId() const;

    // Get the node type
    ENodeType getType() const;

    // Get the object — works for all payload types since they all inherit CObject
    CObject * getObject();

    // Get the sprite — returns nullptr if not a sprite node
    CSprite * getSprite();

    // Get the control — returns nullptr if not a UI control node
    CUIControl * getControl();

    // Get the parent node
    CNode * getParent();

    // Set the payload — takes ownership via CObject base pointer and sets
    // the payload's node pointer
    void setPayload( CObject * pPayload );

    // Set the node name
    void setName( const std::string & name );

    // Set the user id
    void setUserId( int16_t userId );

    // Set the node type
    void setType( ENodeType type );

    // Get the counted script handle proxy, made on the first request
    CScriptRef<CNode> * getScriptRef();

private:

    // User id
    int16_t m_userId;

    // Unique runtime id
    uint32_t m_uniqueId;

    // Node name CRC (CRC-16 of the node name)
    uint16_t m_crcName;

    // Build-time node id
    uint8_t m_nodeId;

    // Build-time parent node id
    uint8_t m_parentId;

    // Node type
    ENodeType m_type;

    // Parent node pointer — O(1) parent access
    CNode * m_parent;

    // Payload — CObject, CSprite, or CUIControl owned via base pointer.
    // Cast to derived type based on m_type. Freed in destructor.
    CObject * m_pPayload;

    // Branch-only data — allocated on first child, null for leaf nodes.
    struct SBranch
    {
        // Child nodes — RAII ownership
        std::vector<std::unique_ptr<CNode>> children;
    };

    // Null for leaf nodes. Freed in destructor.
    SBranch * m_pBranch;

    // Script handle proxy, null until a script asks for the node.
    // Detached in destructor.
    CScriptRef<CNode> * m_pScriptRef;
};
