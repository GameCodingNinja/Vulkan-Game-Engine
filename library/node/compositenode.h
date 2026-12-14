
//
//  FILE:  compositenode.h
//  DESC:  A node that groups CObjects, CSprites, and UI controls
//         into one game construct that moves and acts as a unit,
//         such as a ship with its fire tail and health bar. Most
//         hold a single sprite: a node with no children never
//         allocates its branch, so one class serves one object or
//         many. It runs its payloads (init, update, transform,
//         render) and keeps the head's radius. Every node in its
//         tree is a CCompositeNode, so children cast without a check.
//

#pragma once

// Physical component dependency
#include <node/node.h>

// Standard lib dependencies
#include <string>

// Forward declaration(s)
class CCamera;
class CNodeDataList;

class CCompositeNode : public CNode
{
public:

    // A head node's place in its strategy. Child nodes stay NONE.
    enum class EHeadState : uint8_t
    {
        NONE,
        PENDING,        // created or activated, joins the active list after this update
        ACTIVE,         // in the active list
        INACTIVE,       // a named instance held out of the active list
        DEACTIVATING,   // leaves the active list after this update
        DELETING,       // freed after this update
    };

    // Constructor
    CCompositeNode( uint8_t nodeId = defs_DEFAULT_NODE_ID, uint8_t parentId = defs_DEFAULT_NODE_ID );

    // Call once on a head node after the tree is built and any overrides are
    // applied: creates the sprites' physics bodies (disabled), prepares every
    // payload's prepareOnInit scripts, and inits the UI controls
    void init();

    // Run the payloads' scripts, each node before its children. A sprite with
    // a physics body then takes the body's pose.
    void update();

    // Enable or disable the tree's physics bodies. The strategy enables them
    // while the head is in its active list.
    void setPhysicsEnabled( bool enable );

    // Transform a head node and its children, or a node under a parent
    void transform();
    void transform( const CObject & parent );

    // Render the nodes. A hidden node skips its children.
    void render( const CCamera & camera );

    // Calculate a head node's radius: its payload plus every child whose node
    // data uses its size, a child at offset x with width w counting as
    // 2|x| + w, times the head's scale. The data list is the one the tree was
    // built from; a node's id is its index in it.
    void calcRadius( const CNodeDataList & dataList );

    // Get the radius from calcRadius()
    float getRadius() const;

    // Set/Get the head node's state in its strategy
    void setHeadState( EHeadState state ) { m_headState = state; }
    EHeadState getHeadState() const { return m_headState; }

    // Set/Get the head node's instance name: its strategy's map key, or null
    void setInstanceName( const std::string * pName ) { m_pInstanceName = pName; }
    const std::string * getInstanceName() const { return m_pInstanceName; }

private:

    // Add the children's sizes. x, y is this node's offset from the head node.
    void addChildSizes( const CNodeDataList & dataList, CSize<float> & size, float x, float y, float sx, float sy );

    // Grow the size to hold this node's payload, placed x, y from the head
    // node's center and scaled by sx, sy (the head's scale)
    void growSize( const CNodeDataList & dataList, CSize<float> & size, float x, float y, float sx, float sy );

private:

    // Bounding radius of a head node and the children that use their size
    float m_radius;

    // The head node's state in its strategy
    EHeadState m_headState;

    // The head node's instance name in its strategy, or null
    const std::string * m_pInstanceName;
};
