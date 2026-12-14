
//
//  FILE:  strategy.h
//  DESC:  A strategy owns node trees made from .strategy templates
//         (or from object data alone), creates and removes them
//         while the game runs, and updates, transforms, and draws
//         them with its camera. Its own transform is the parent of
//         every head node, so moving the strategy moves them all.
//         Create, activate, deactivate, destroy, and clear only
//         queue a head's change; update() applies them once a frame.
//

#pragma once

// Physical component dependency
#include <common/object.h>

// Game lib dependencies
#include <node/compositenode.h>
#include <node/nodedatalist.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <cstdint>

// Forward declaration(s)
class CCamera;
class CLight;
struct XMLNode;

class CStrategy : public CObject
{
public:

    // What sortActive() sorts the head nodes by
    enum class ESortOrder
    {
        Z_DESCENDING,   // Position z, highest first, so the lowest z draws on top (2D)
        Z_ASCENDING,    // Position z, lowest first, so the highest z draws on top (2D)
        NEAR_FIRST,     // Nearest the camera first, for opaque 3D: the z-buffer skips hidden pixels
        FAR_FIRST       // Farthest from the camera first, for 3D sprites that blend
    };

    // How sortActive() sorts: STD_SORT is faster, STABLE_SORT keeps the
    // current order of heads that sort equal
    enum class ESortType
    {
        STD_SORT,
        STABLE_SORT
    };

    // Constructor. The name appears in load and run errors.
    CStrategy( const std::string & name );

    // Destructor
    virtual ~CStrategy();

    // Load node templates and defaults from a .strategy file
    void loadFromFile( const std::string & file );

    // Create a head node from a template, or from the object data of that name
    // when there's no template (the group comes from the call or defaultGroup).
    // A node created inactive needs an instance name. The node joins the active
    // list after this frame's update. A loader <node> element applies its
    // payload overrides, and a user id is set on the head and its children,
    // before the tree's scripts are prepared.
    CCompositeNode * create(
        const std::string & dataName,
        const std::string & instanceName = std::string(),
        bool makeActive = true,
        const std::string & group = std::string(),
        const XMLNode * pOverrideXMLNode = nullptr,
        std::optional<int16_t> userId = std::nullopt );

    // Activate or deactivate a named instance after this frame's update
    CCompositeNode * activateNode( const std::string & instanceName );
    void deactivateNode( const std::string & instanceName );

    // Free a head node after this frame's update. An inactive one is freed now.
    void destroy( CCompositeNode * pNode );

    // Free every head node after this frame's update. Nodes created after the
    // call are kept.
    void clear();

    // Get a named instance. Throws if there's none.
    CCompositeNode * getNode( const std::string & instanceName );

    // Set/Get the camera. Throws on an unknown id.
    void setCamera( const std::string & cameraId );
    CCamera & getCamera();

    // Set the light group given to the 3D sprites of nodes created afterwards
    void setLights( const std::string & group );

    // Get the number of active head nodes
    size_t getActiveCount() const;

    // Get the active head nodes, including any being deactivated or deleted
    // after this frame's update (check getHeadState())
    std::span<const std::unique_ptr<CCompositeNode>> getActiveNodes() const;

    // Update the active nodes, then apply this frame's queued changes
    void update();

    // Sort the active head nodes. The sort runs once, at the end of the next
    // update(), after that frame's activations; the last request wins.
    // STD_SORT may reorder heads that sort equal, so overlapping 2D heads
    // with the same z need STABLE_SORT to keep their order.
    void sortActive( ESortOrder order = ESortOrder::Z_DESCENDING, ESortType type = ESortType::STD_SORT );

    // Transform the strategy and its active nodes
    void transform();

    // Render the active nodes with the strategy's camera, or with another
    // camera for an extra pass such as a radar or wrap-around view
    void render();
    void render( const CCamera & camera );

private:

    // A named instance. An inactive one is owned here.
    struct SInstance
    {
        CCompositeNode * pNode = nullptr;
        std::unique_ptr<CCompositeNode> upInactive;
    };

    // Get a template, or make one from object data
    const CNodeDataList & getData( const std::string & name, const std::string & group );

    // Give the 3D sprites in a tree the strategy's lights
    void setTreeLights( CNode & node );

    // Set the user id of a node and its children
    void setTreeUserId( CNode & node, int16_t userId );

    // Apply a loader <node>'s overrides: a payload element for the head and
    // child <node name> elements for its descendants
    void applyOverrides( CCompositeNode & head, const XMLNode & xmlNode, const std::string & context );

    // Apply one payload override element to a node
    void overridePayload( CNode & node, const XMLNode & payloadXMLNode, const std::string & context );

    // Move a pending node back out of the activate queue
    std::unique_ptr<CCompositeNode> takePending( CCompositeNode * pNode );

    // Sort the active list with the requested sort type
    template<typename Compare>
    void sortActiveVec( const Compare & compare );

    // Activate the queued nodes, then remove the deactivated and deleted ones
    void activateQueued();
    void removeMarked();

private:

    // The strategy's name, for errors
    std::string m_name;

    // The default group for nodes made from object data
    std::string m_defaultGroup;

    // The camera
    CCamera * m_pCamera;

    // The lights for 3D sprites, or null
    const std::vector<CLight> * m_pLights;

    // Node templates by name
    std::map<const std::string, CNodeDataList> m_dataMap;

    // Active head nodes in render order
    std::vector<std::unique_ptr<CCompositeNode>> m_activeVec;

    // Head nodes that join the active list after this frame's update
    std::vector<std::unique_ptr<CCompositeNode>> m_activateVec;

    // Named instances
    std::map<const std::string, SInstance> m_instanceMap;

    // Does the active list hold nodes to deactivate or delete?
    bool m_removePending;

    // Was a sort of the active list asked for, and how?
    bool m_sortPending;
    ESortOrder m_sortOrder;
    ESortType m_sortType;
};
