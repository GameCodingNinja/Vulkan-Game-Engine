//
//  FILE:  ainode.cpp
//  DESC:  AI behavior-tree nodes and script lifecycle callbacks
//

// Physical component dependency
#include <ai/ainode.h>

// Game lib dependencies
#include <ai/aimanager.h>
#include <ai/ainodedata.h>
#include <ai/aitree.h>
#include <script/scriptmanager.h>
#include <script/scriptparam.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>

// Standard lib dependencies
#include <array>
#include <random>

namespace
{
    // Condition names, indexed by EAICondition
    const char * const CONDITION_NAME[] =
    {
        "", "until_success", "until_failure", "all_success", "all_failure",
        "", "main", "all", "any"
    };

    bool IsRunning( int state )
    {
        return (state != NAI::EAIS_SUCCESS) && (state != NAI::EAIS_FAILURE);
    }

    int PickTime( int time, int timeMax )
    {
        if( timeMax <= time )
            return time;

        static std::mt19937 generator( std::random_device{}() );
        std::uniform_int_distribution<int> dist( time, timeMax );
        return dist( generator );
    }

    void Shuffle( std::vector<int> & vec )
    {
        static std::mt19937 generator( std::random_device{}() );

        for( size_t i = vec.size(); i > 1; --i )
        {
            std::uniform_int_distribution<size_t> dist( 0, i - 1 );
            const size_t j = dist( generator );
            std::swap( vec[i - 1], vec[j] );
        }
    }

    void CallScriptVoid( asIScriptObject * pObject, asIScriptFunction * pFunc )
    {
        if( (pObject != nullptr) && (pFunc != nullptr) )
            CScriptMgr::Instance().callMethod( pObject, pFunc );
    }

    int CallScriptInt( asIScriptObject * pObject, asIScriptFunction * pFunc )
    {
        return CScriptMgr::Instance().callIntMethod( pObject, pFunc );
    }

    bool CallScriptBool( asIScriptObject * pObject, asIScriptFunction * pFunc )
    {
        return CScriptMgr::Instance().callBoolMethod( pObject, pFunc );
    }
}

//
//  DESC: Base node constructor
//
CAINode::CAINode( const CAINodeData & nodeData ) :
    m_pNodeData(&nodeData)
{
}

CAINode::~CAINode()
{
    if( m_pScriptObj != nullptr )
    {
        m_pScriptObj->Release();
        m_pScriptObj = nullptr;
    }
}

//
//  DESC: Default evaluation returns the current state
//
int CAINode::evaluate()
{
    return m_state;
}

//
//  DESC: Default reset, abort, and respawn do nothing
//
void CAINode::reset()
{
}

void CAINode::abort()
{
}

void CAINode::respawn()
{
}

//
//  DESC: Reset this node and all its descendants
//
void CAINode::resetTree()
{
    reset();

    for( auto & upChild : m_childVec )
        upChild->resetTree();
}

//
//  DESC: Call abort() on this node if it's running, and its running children
//
void CAINode::abortRunning()
{
    if( m_state == NAI::EAIS_ACTIVE )
        abort();

    for( auto & upChild : m_childVec )
        upChild->abortRunning();
}

//
//  DESC: Cut this subtree short: abort every running node, then reset it
//
void CAINode::abortTree()
{
    abortRunning();
    resetTree();
}

//
//  DESC: Call respawn() on every node of this subtree
//
void CAINode::respawnTree()
{
    respawn();

    for( auto & upChild : m_childVec )
        upChild->respawnTree();
}

//
//  DESC: The default debug path is the script name
//
std::string CAINode::debugPath() const
{
    return getScriptName();
}

//
//  DESC: Add a child node
//
CAINode * CAINode::addChild( std::unique_ptr<CAINode> upChild )
{
    CAINode * pChild = upChild.get();
    pChild->setHead( m_pHead );
    m_childVec.push_back( std::move( upChild ) );
    return pChild;
}

//
//  DESC: Get the script name
//
const std::string & CAINode::getScriptName() const
{
    return m_pNodeData->getScriptName();
}


// ---- CAIComposite --------------------------------------------------------

//
//  DESC: Composite constructor
//
CAIComposite::CAIComposite( const CAINodeData & nodeData, CAIHead * pHead ) :
    CAINode(nodeData),
    m_type(nodeData.getType()),
    m_condition(nodeData.getCondition()),
    m_accessOrder(nodeData.getAccessOrder()),
    m_reactive(nodeData.isReactive())
{
    m_pHead = pHead;
    m_state = NAI::EAIS_ACTIVE;
}

//
//  DESC: Reset the composite
//
void CAIComposite::reset()
{
    m_state = NAI::EAIS_ACTIVE;
    m_childIndex = 0;
    m_childStarted = false;
    m_doneCount = 0;

    const size_t childCount = m_childVec.size();
    if( m_childIndexAry.size() != childCount )
    {
        m_childIndexAry.resize( childCount );
        for( size_t i = 0; i < childCount; ++i )
            m_childIndexAry[i] = static_cast<int>(i);
    }

    if( m_accessOrder == NAI::EAO_RANDOM )
        Shuffle( m_childIndexAry );

    if( m_type == NAI::EAIT_PARALLEL )
        m_childStateAry.assign( childCount, NAI::EAIS_ACTIVE );
}

//
//  DESC: Evaluate the composite
//
int CAIComposite::evaluate()
{
    if( m_state == NAI::EAIS_ACTIVE )
    {
        if( m_type == NAI::EAIT_PARALLEL )
            evaluateParallel();

        else if( !m_reactive || (m_childIndex == 0) || !recheck() )
            evaluateSequence();
    }

    return m_state;
}

//
//  DESC: Evaluate the sequence/selector children
//
void CAIComposite::evaluateSequence()
{
    for( ;; )
    {
        m_childStarted = true;

        const size_t childIndex = static_cast<size_t>(m_childIndexAry[m_childIndex]);
        const int childState = m_childVec[childIndex]->evaluate();

        if( IsRunning( childState ) )
            return;

        if( m_condition == NAI::EAIC_UNTIL_SUCCESS )
        {
            if( childState == NAI::EAIS_SUCCESS )
                m_state = NAI::EAIS_SUCCESS;

            else if( childState == NAI::EAIS_FAILURE )
                nextChild( NAI::EAIS_FAILURE );
        }
        else if( m_condition == NAI::EAIC_UNTIL_FAILURE )
        {
            if( childState == NAI::EAIS_FAILURE )
                m_state = NAI::EAIS_SUCCESS;

            else if( childState == NAI::EAIS_SUCCESS )
                nextChild( NAI::EAIS_FAILURE );
        }
        else if( m_condition == NAI::EAIC_ALL_SUCCESS )
        {
            if( childState == NAI::EAIS_FAILURE )
                m_state = NAI::EAIS_FAILURE;

            else if( childState == NAI::EAIS_SUCCESS )
                nextChild( NAI::EAIS_SUCCESS );
        }
        else if( m_condition == NAI::EAIC_ALL_FAILURE )
        {
            if( childState == NAI::EAIS_SUCCESS )
                m_state = NAI::EAIS_FAILURE;

            else if( childState == NAI::EAIS_FAILURE )
                nextChild( NAI::EAIS_SUCCESS );
        }

        if( m_state != NAI::EAIS_ACTIVE )
            return;
    }
}

//
//  DESC: Move on to the next child, or end with the result
//
void CAIComposite::nextChild( int endState )
{
    m_childStarted = false;

    if( ++m_childIndex >= static_cast<int>(m_childVec.size()) )
        m_state = endState;
}

//
//  DESC: Reactive recheck of earlier children
//
bool CAIComposite::recheck()
{
    for( int i = 0; i < m_childIndex; ++i )
    {
        CAINode * pChild = m_childVec[m_childIndexAry[i]].get();
        pChild->resetTree();
        const int childState = pChild->evaluate();

        if( m_condition == NAI::EAIC_ALL_SUCCESS )
        {
            if( childState == NAI::EAIS_FAILURE )
            {
                abortChild( m_childIndex, -1 );
                m_state = NAI::EAIS_FAILURE;
                return true;
            }
        }
        else if( childState != NAI::EAIS_FAILURE )
        {
            abortChild( m_childIndex, i );

            for( int j = i + 1; j < m_childIndex; ++j )
                m_childVec[m_childIndexAry[j]]->resetTree();

            m_childIndex = i;
            m_childStarted = true;

            if( childState == NAI::EAIS_SUCCESS )
                m_state = NAI::EAIS_SUCCESS;

            return true;
        }
    }

    return false;
}

//
//  DESC: Abort a running child
//
void CAIComposite::abortChild( int index, int branch )
{
    if( m_childStarted && (index >= 0) && (index < static_cast<int>(m_childIndexAry.size())) )
    {
        CAINode * pChild = m_childVec[m_childIndexAry[index]].get();

        const std::string reason = (branch < 0) ? "guard failed" :
            NGenFunc::FormatString( "interrupted by branch %d", branch );
        CAIMgr::Instance().traceAbort( m_pHead, pChild, reason.c_str() );

        pChild->abortTree();
    }
}

//
//  DESC: Evaluate a parallel composite
//
void CAIComposite::evaluateParallel()
{
    for( size_t i = 0; i < m_childVec.size(); ++i )
    {
        if( m_childStateAry[i] != NAI::EAIS_ACTIVE )
            continue;

        const int childState = m_childVec[i]->evaluate();
        if( IsRunning( childState ) )
            continue;

        if( (m_condition == NAI::EAIC_MAIN) && (i > 0) )
        {
            m_childVec[i]->resetTree();
        }
        else if( (m_condition == NAI::EAIC_ALL) && (childState == NAI::EAIS_SUCCESS) )
        {
            m_childStateAry[i] = NAI::EAIS_SUCCESS;

            if( ++m_doneCount == static_cast<int>(m_childVec.size()) )
                m_state = NAI::EAIS_SUCCESS;
        }
        else
        {
            m_childStateAry[i] = childState;
            m_state = childState;

            for( size_t j = 0; j < m_childVec.size(); ++j )
            {
                if( m_childStateAry[j] == NAI::EAIS_ACTIVE )
                {
                    CAIMgr::Instance().traceAbort( m_pHead, m_childVec[j].get(), "parallel ended" );
                    m_childVec[j]->abortTree();
                }
            }

            return;
        }
    }
}

//
//  DESC: Abort the running children
//
void CAIComposite::abortRunning()
{
    if( m_state != NAI::EAIS_ACTIVE )
        return;

    if( m_type == NAI::EAIT_PARALLEL )
    {
        for( size_t i = 0; i < m_childVec.size(); ++i )
        {
            if( (i < m_childStateAry.size()) && (m_childStateAry[i] == NAI::EAIS_ACTIVE) )
                m_childVec[i]->abortRunning();
        }
    }
    else if( m_childStarted )
    {
        const size_t childIndex = static_cast<size_t>(m_childIndexAry[m_childIndex]);
        m_childVec[childIndex]->abortRunning();
    }
}

//
//  DESC: The running path below this composite
//
std::string CAIComposite::debugPath() const
{
    const char * pConditionName = CONDITION_NAME[m_condition];

    if( m_type == NAI::EAIT_PARALLEL )
    {
        std::string paths;
        bool first = true;

        for( size_t i = 0; i < m_childVec.size(); ++i )
        {
            if( (i < m_childStateAry.size()) && (m_childStateAry[i] == NAI::EAIS_ACTIVE) )
            {
                if( !first )
                    paths += " | ";

                paths += m_childVec[i]->debugPath();
                first = false;
            }
        }

        return std::string( "parallel(" ) + pConditionName + ")[ " + paths + " ]";
    }

    std::string label = pConditionName;
    if( m_reactive )
        label += " reactive";

    if( (m_state != NAI::EAIS_ACTIVE) || !m_childStarted )
        return label;

    const size_t childIndex = static_cast<size_t>(m_childIndexAry[m_childIndex]);
    return label + " > " + m_childVec[childIndex]->debugPath();
}


// ---- CAIDecorator --------------------------------------------------------

//
//  DESC: Decorator constructor
//
CAIDecorator::CAIDecorator( const CAINodeData & nodeData, CAIHead * pHead,
                            std::unique_ptr<CAIScriptCondition> upCheckNode ) :
    CAINode(nodeData),
    m_upCheckNode(std::move(upCheckNode)),
    m_type(nodeData.getType()),
    m_condition(nodeData.getCondition()),
    m_repeatCount(nodeData.getRepeatCount()),
    m_time(nodeData.getTime()),
    m_timeMax(nodeData.getTimeMax()),
    m_result(nodeData.getResult())
{
    m_pHead = pHead;
    m_state = NAI::EAIS_ACTIVE;
}

CAIDecorator::~CAIDecorator() = default;

//
//  DESC: Reset the decorator
//
void CAIDecorator::reset()
{
    m_state = NAI::EAIS_ACTIVE;
    m_repeatCounter = 1;
    m_startTime = -1.0;

    if( m_upCheckNode != nullptr )
        m_upCheckNode->reset();
}

//
//  DESC: The sprite respawned: the cooldown starts over
//
void CAIDecorator::respawn()
{
    m_readyTime = 0.0;
}

//
//  DESC: Evaluate the decorator
//
int CAIDecorator::evaluate()
{
    if( m_state != NAI::EAIS_ACTIVE )
        return m_state;

    CAIMgr & rMgr = CAIMgr::Instance();

    // Guard: fail and abort the running child when the check fails
    if( (m_type == NAI::EAIT_GUARD) && (m_upCheckNode != nullptr) &&
        (m_upCheckNode->evaluate() == NAI::EAIS_FAILURE) )
    {
        if( m_startTime >= 0.0 )
        {
            CAIMgr::Instance().traceAbort( m_pHead, m_childVec[0].get(), "guard failed" );
            m_childVec[0]->abortTree();
        }

        m_state = NAI::EAIS_FAILURE;
        return m_state;
    }

    // First frame of this run
    if( m_startTime < 0.0 )
    {
        if( (m_type == NAI::EAIT_COOLDOWN) && (rMgr.getTime() < m_readyTime) )
        {
            m_state = NAI::EAIS_FAILURE;
            return m_state;
        }

        m_startTime = rMgr.getTime();

        if( m_type == NAI::EAIT_TIMEOUT )
            m_duration = PickTime( m_time, m_timeMax );
    }

    // A repeater restarts its child in the same frame at most once
    int childState = NAI::EAIS_ACTIVE;
    for( ;; )
    {
        childState = m_childVec[0]->evaluate();

        if( !IsRunning( childState ) && (m_type == NAI::EAIT_REPEATER) &&
            repeat( childState ) && (m_restartFrame != rMgr.getFrameNumber()) )
        {
            m_restartFrame = rMgr.getFrameNumber();
            continue;
        }

        break;
    }

    if( IsRunning( childState ) )
    {
        if( (m_type == NAI::EAIT_TIMEOUT) && ((rMgr.getTime() - m_startTime) >= m_duration) )
        {
            CAIMgr::Instance().traceAbort( m_pHead, m_childVec[0].get(),
                NGenFunc::FormatString( "timed out after %d ms", m_duration ).c_str() );
            m_childVec[0]->abortTree();
            m_state = m_result;
        }

        return m_state;
    }

    if( m_type == NAI::EAIT_REPEATER )
    {
        return m_state;
    }
    else if( m_type == NAI::EAIT_INVERTER )
    {
        if( childState == NAI::EAIS_FAILURE )
            m_state = NAI::EAIS_SUCCESS;
        else if( childState == NAI::EAIS_SUCCESS )
            m_state = NAI::EAIS_FAILURE;
    }
    else if( m_type == NAI::EAIT_ALWAYS_SUCCEED )
    {
        m_state = NAI::EAIS_SUCCESS;
    }
    else if( m_type == NAI::EAIT_ALWAYS_FAIL )
    {
        m_state = NAI::EAIS_FAILURE;
    }
    else if( m_type == NAI::EAIT_COOLDOWN )
    {
        m_readyTime = rMgr.getTime() + PickTime( m_time, m_timeMax );
        m_state = childState;
    }
    else
    {
        m_state = childState;
    }

    return m_state;
}

//
//  DESC: Repeater result handling
//
bool CAIDecorator::repeat( int childState )
{
    if( m_condition == NAI::EAIC_UNTIL_COUNT )
    {
        if( (m_repeatCount > 0) && (++m_repeatCounter > m_repeatCount) )
        {
            m_state = childState;
            return false;
        }
    }
    else if( m_condition == NAI::EAIC_UNTIL_SUCCESS )
    {
        if( childState == NAI::EAIS_SUCCESS )
        {
            m_state = childState;
            return false;
        }
    }
    else if( m_condition == NAI::EAIC_UNTIL_FAILURE )
    {
        if( childState == NAI::EAIS_FAILURE )
        {
            m_state = NAI::EAIS_SUCCESS;
            return false;
        }
    }

    m_childVec[0]->resetTree();
    return true;
}

//
//  DESC: Abort the child if the decorator is running
//
void CAIDecorator::abortRunning()
{
    if( (m_state == NAI::EAIS_ACTIVE) && (m_startTime >= 0.0) )
        m_childVec[0]->abortRunning();
}

//
//  DESC: Debug path
//
std::string CAIDecorator::debugPath() const
{
    std::string label;

    if( m_type == NAI::EAIT_REPEATER )
    {
        if( m_condition == NAI::EAIC_UNTIL_COUNT )
            label = std::string( "repeater(" ) + ((m_repeatCount > 0) ? std::to_string(m_repeatCount) : "endless") + ")";
        else
            label = std::string( "repeater(" ) + CONDITION_NAME[m_condition] + ")";
    }
    else if( m_type == NAI::EAIT_INVERTER )
        label = "inverter";
    else if( m_type == NAI::EAIT_ALWAYS_SUCCEED )
        label = "always_succeed";
    else if( m_type == NAI::EAIT_ALWAYS_FAIL )
        label = "always_fail";
    else if( m_type == NAI::EAIT_TIMEOUT )
        label = std::string( "timeout(" ) + std::to_string(m_duration) + ")";
    else if( m_type == NAI::EAIT_GUARD )
        label = std::string( "guard(" ) + m_pNodeData->getCheckScript() + ")";
    else
        label = "cooldown";

    if( (m_state != NAI::EAIS_ACTIVE) || (m_startTime < 0.0) )
        return label;

    return label + " > " + m_childVec[0]->debugPath();
}


// ---- CAIWait -------------------------------------------------------------

//
//  DESC: Wait constructor
//
CAIWait::CAIWait( const CAINodeData & nodeData, CAIHead * pHead ) :
    CAINode(nodeData),
    m_time(nodeData.getTime()),
    m_timeMax(nodeData.getTimeMax())
{
    m_pHead = pHead;
    m_state = NAI::EAIS_ACTIVE;
}

//
//  DESC: Reset the wait
//
void CAIWait::reset()
{
    m_state = NAI::EAIS_ACTIVE;
    m_startTime = -1.0;
}

//
//  DESC: Evaluate the wait
//
int CAIWait::evaluate()
{
    if( m_state == NAI::EAIS_ACTIVE )
    {
        CAIMgr & rMgr = CAIMgr::Instance();

        if( m_startTime < 0.0 )
        {
            m_startTime = rMgr.getTime();
            m_duration = PickTime( m_time, m_timeMax );
        }

        if( (rMgr.getTime() - m_startTime) >= m_duration )
            m_state = NAI::EAIS_SUCCESS;
    }

    return m_state;
}

//
//  DESC: Wait debug path
//
std::string CAIWait::debugPath() const
{
    return std::string( "wait(" ) + std::to_string(m_duration) + ")";
}


// ---- CAIScriptLeaf -------------------------------------------------------

//
//  DESC: Script leaf constructor
//
CAIScriptLeaf::CAIScriptLeaf( const CAINodeData & nodeData, CAIHead * pHead,
                              const SAIScript & script, asIScriptObject * pScriptObj ) :
    CAINode(nodeData)
{
    m_pHead = pHead;
    m_pScript = &script;
    m_pScriptObj = pScriptObj;
    m_state = NAI::EAIS_INIT;
}

//
//  DESC: Evaluate the leaf script
//
int CAIScriptLeaf::evaluate()
{
    m_state = CallScriptInt( m_pScriptObj, m_pScript->pEvaluate );
    return m_state;
}

//
//  DESC: Reset the leaf script
//
void CAIScriptLeaf::reset()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pReset );
    m_state = NAI::EAIS_INIT;
}

//
//  DESC: Abort the leaf script
//
void CAIScriptLeaf::abort()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pAbort );
}

//
//  DESC: Respawn the leaf script
//
void CAIScriptLeaf::respawn()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pRespawn );
}


// ---- CAIScriptCondition --------------------------------------------------

//
//  DESC: Script condition constructor
//
CAIScriptCondition::CAIScriptCondition( const CAINodeData & nodeData, CAIHead * pHead,
                                        const SAIScript & script, asIScriptObject * pScriptObj ) :
    CAINode(nodeData)
{
    m_pHead = pHead;
    m_pScript = &script;
    m_pScriptObj = pScriptObj;
    m_state = NAI::EAIS_INIT;
}

//
//  DESC: Evaluate the condition script
//
int CAIScriptCondition::evaluate()
{
    const bool result = CallScriptBool( m_pScriptObj, m_pScript->pCheck );
    m_state = result ? NAI::EAIS_SUCCESS : NAI::EAIS_FAILURE;
    return m_state;
}

//
//  DESC: Reset the condition script
//
void CAIScriptCondition::reset()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pReset );
    m_state = NAI::EAIS_INIT;
}

//
//  DESC: Abort the condition script
//
void CAIScriptCondition::abort()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pAbort );
}

//
//  DESC: Respawn the condition script
//
void CAIScriptCondition::respawn()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pRespawn );
}


// ---- CAIHead -------------------------------------------------------------

//
//  DESC: Head constructor
//
CAIHead::CAIHead( const std::shared_ptr<CAITreeData> & pTreeData, const std::string & name,
                  const SAIScript & headScript, asIScriptObject * pScriptObj, void * pObjectArg ) :
    CAINode(pTreeData->data.getRoot()),
    m_name(name),
    m_pTreeData(pTreeData),
    m_pObjectArg(pObjectArg)
{
    m_pHead = this;
    m_pScript = &headScript;
    m_pScriptObj = pScriptObj;
    m_state = NAI::EAIS_ACTIVE;
}

//
//  DESC: Head destructor: free children and the head script before the tree data
//
CAIHead::~CAIHead()
{
    m_childVec.clear();

    if( m_pScriptObj != nullptr )
    {
        m_pScriptObj->Release();
        m_pScriptObj = nullptr;
    }
}

//
//  DESC: Run one AI frame
//
bool CAIHead::execute()
{
    if( !m_started )
    {
        m_started = true;
        CallScriptVoid( m_pScriptObj, m_pScript->pInit );
    }

    CAIMgr::Instance().tick( this );

    int childState = NAI::EAIS_SUCCESS;
    if( !m_childVec.empty() )
        childState = m_childVec[0]->evaluate();

    CAIMgr::Instance().trace( this );

    return (childState == NAI::EAIS_SUCCESS) || (childState == NAI::EAIS_FAILURE);
}

//
//  DESC: Recycle for a reused sprite
//
void CAIHead::recycle()
{
    respawnTree();
    resetTree();
}

//
//  DESC: Reset the head script
//
void CAIHead::reset()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pReset );
    m_state = NAI::EAIS_ACTIVE;
}

//
//  DESC: Abort the head script
//
void CAIHead::abort()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pAbort );
}

//
//  DESC: Respawn the head script
//
void CAIHead::respawn()
{
    CallScriptVoid( m_pScriptObj, m_pScript->pRespawn );
}

//
//  DESC: The running path below the head
//
std::string CAIHead::debugPath() const
{
    if( m_childVec.empty() )
        return "";

    return m_childVec[0]->debugPath();
}

//
//  DESC: Get the head node's data
//
const CAINodeData & CAIHead::getNodeData() const
{
    return *m_pNodeData;
}
