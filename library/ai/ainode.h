//
//  FILE:  ainode.h
//  DESC:  AI behavior-tree nodes: the generic composite, decorator and wait
//         nodes, the script-backed head/leaf/condition nodes, and the base
//         node state machine
//

#ifndef __ai_node_h__
#define __ai_node_h__

// Game lib dependencies
#include <ai/ainodef.h>

// Standard lib dependencies
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

// Forward declaration(s)
class CAINodeData;
class CAINodeDataList;
class CAIHead;
class CAIScriptCondition;
class asIScriptObject;
struct CAITreeData;

class CAINode
{
public:

    explicit CAINode( const CAINodeData & nodeData );
    virtual ~CAINode();

    CAINode( const CAINode & ) = delete;
    CAINode & operator=( const CAINode & ) = delete;

    // Evaluate this node for one frame
    virtual int evaluate();

    // Reset this node, or this node and all its descendants
    virtual void reset();
    void resetTree();

    // Called when a running node is cut short, and when a sprite respawns
    virtual void abort();
    virtual void respawn();
    virtual void abortRunning();
    void abortTree();
    void respawnTree();

    // The node's running path, for the debug trace
    virtual std::string debugPath() const;

    // Add a child node
    CAINode * addChild( std::unique_ptr<CAINode> upChild );

    // Set/Get the head node of the tree
    void setHead( CAIHead * pHead ) { m_pHead = pHead; }
    CAIHead * getHead() const { return m_pHead; }

    // Get the node data and script name
    const CAINodeData & getData() const { return *m_pNodeData; }
    const std::string & getScriptName() const;

    // Get/Set the node state
    int getState() const { return m_state; }
    void setState( int state ) { m_state = state; }

    // Get the child count
    size_t getChildCount() const { return m_childVec.size(); }

    // Get the script object, if this is a script-backed node (or the head)
    asIScriptObject * getScriptObject() const { return m_pScriptObj; }

protected:

    // The node data. Owned by the tree data, which outlives the nodes.
    const CAINodeData * m_pNodeData;

    // The tree head and this node's children
    CAIHead * m_pHead = nullptr;
    std::vector< std::unique_ptr<CAINode> > m_childVec;

    // Node state (last evaluate result or reset state)
    int m_state = NAI::EAIS_ACTIVE;

    // Script class instance for script-backed nodes; owned by this node
    asIScriptObject * m_pScriptObj = nullptr;

    // The registered script pointers for script-backed nodes
    const SAIScript * m_pScript = nullptr;
};

// Generic composite node: sequence, selector, reactive, and parallel
class CAIComposite : public CAINode
{
public:

    CAIComposite( const CAINodeData & nodeData, CAIHead * pHead );

    int evaluate() override;
    void reset() override;
    void abortRunning() override;
    std::string debugPath() const override;

private:

    // Evaluate a sequence/selector
    void evaluateSequence();
    void nextChild( int endState );
    bool recheck();
    void abortChild( int index, int branch );

    // Evaluate a parallel
    void evaluateParallel();

    // Node configuration
    int m_type;
    int m_condition;
    int m_accessOrder;
    bool m_reactive;

    // Evaluation state
    std::vector<int> m_childIndexAry;
    int m_childIndex = 0;
    bool m_childStarted = false;
    std::vector<int> m_childStateAry;
    int m_doneCount = 0;
};

// Generic decorator node: repeater, inverter, always_succeed, always_fail,
// timeout, cooldown, guard
class CAIDecorator : public CAINode
{
public:

    CAIDecorator( const CAINodeData & nodeData, CAIHead * pHead, std::unique_ptr<CAIScriptCondition> upCheckNode );
    ~CAIDecorator() override;

    int evaluate() override;
    void reset() override;
    void abortRunning() override;
    void respawn() override;
    std::string debugPath() const override;

private:

    // Repeater result handling; returns true when the child was reset
    bool repeat( int childState );

    // Guard condition node, or null
    std::unique_ptr<CAIScriptCondition> m_upCheckNode;

    // Node configuration
    int m_type;
    int m_condition;
    int m_repeatCount;
    int m_time;
    int m_timeMax;
    int m_result;

    // Evaluation state
    int m_repeatCounter = 1;
    double m_startTime = -1.0;
    int m_duration = 0;
    double m_readyTime = 0.0;
    uint64_t m_restartFrame = std::numeric_limits<uint64_t>::max();
};

// Generic wait node
class CAIWait : public CAINode
{
public:

    CAIWait( const CAINodeData & nodeData, CAIHead * pHead );

    int evaluate() override;
    void reset() override;
    std::string debugPath() const override;

private:

    int m_time;
    int m_timeMax;
    double m_startTime = -1.0;
    int m_duration = 0;
};

// Script-backed leaf node
class CAIScriptLeaf : public CAINode
{
public:

    CAIScriptLeaf( const CAINodeData & nodeData, CAIHead * pHead, const SAIScript & script, asIScriptObject * pScriptObj );

    int evaluate() override;
    void reset() override;
    void abort() override;
    void respawn() override;
};

// Script-backed condition node
class CAIScriptCondition : public CAINode
{
public:

    CAIScriptCondition( const CAINodeData & nodeData, CAIHead * pHead, const SAIScript & script, asIScriptObject * pScriptObj );

    int evaluate() override;
    void reset() override;
    void abort() override;
    void respawn() override;
};

// The AI tree's root head node
class CAIHead : public CAINode
{
public:

    CAIHead( const std::shared_ptr<CAITreeData> & pTreeData, const std::string & name,
             const SAIScript & headScript, asIScriptObject * pScriptObj, void * pObjectArg );
    ~CAIHead() override;

    // Run one AI frame. Returns true when the tree has finished.
    bool execute();

    // Recycle for a reused sprite: respawn every node, then reset the tree
    void recycle();

    void reset() override;
    void abort() override;
    void respawn() override;
    std::string debugPath() const override;

    // Get the tree name, instance id and bound object handle
    const std::string & getName() const { return m_name; }
    uint32_t getInstanceId() const { return m_instanceId; }
    void setInstanceId( uint32_t instanceId ) { m_instanceId = instanceId; }
    void * getObjectArg() const { return m_pObjectArg; }
    const CAINodeData & getNodeData() const;

    // Tree data shared with the manager
    const std::shared_ptr<CAITreeData> & getTreeData() const { return m_pTreeData; }

    // The last debug path logged, to avoid logging repeats
    const std::string & getDebugPathStr() const { return m_debugPathStr; }
    void setDebugPathStr( const std::string & path ) { m_debugPathStr = path; }

private:

    // The tree name and data
    std::string m_name;
    std::shared_ptr<CAITreeData> m_pTreeData;

    // The object passed to leaf/condition scripts and used for debug targeting
    void * m_pObjectArg = nullptr;

    // Instance number for the debug trace
    uint32_t m_instanceId = 0;

    // Has the head script's init run?
    bool m_started = false;

    // Last debug path logged
    std::string m_debugPathStr;
};

#endif
