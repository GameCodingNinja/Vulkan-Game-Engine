//
//  FILE:  ainodedata.cpp
//  DESC:  One AI behavior-tree node's data, loaded and validated from XML
//

// Physical component dependency
#include <ai/ainodedata.h>

// Game lib dependencies
#include <ai/ainodef.h>
#include <ai/aimanager.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>

// Standard lib dependencies
#include <cstdlib>
#include <cstring>
#include <climits>
#include <string>
#include <vector>

namespace
{
    [[noreturn]] void ThrowAI( const std::string & aiName, const std::string & msg )
    {
        throw NExcept::CCriticalException( "AI Load Error!",
            "AI \"" + aiName + "\": " + msg );
    }

    bool IsAllowedAttribute( const char * pName, std::initializer_list<const char *> allowed )
    {
        for( const char * pAllowed : allowed )
        {
            if( std::strcmp( pName, pAllowed ) == 0 )
                return true;
        }

        return false;
    }

    void CheckAttributes( const XMLNode & node, std::initializer_list<const char *> allowed,
                          const std::string & aiName )
    {
        for( int i = 0; i < node.nAttribute(); ++i )
        {
            const char * pName = node.getAttributeName( i );
            if( !IsAllowedAttribute( pName, allowed ) )
            {
                ThrowAI( aiName, std::string( "unknown attribute \"" ) + pName + "\" on <" + node.getName() + ">!" );
            }
        }
    }

    const char * GetAttribute( const XMLNode & node, const char * pName )
    {
        if( !node.isAttributeSet( pName ) )
            return nullptr;

        return node.getAttribute( pName );
    }

    bool ParseWholeNumber( const char * pStr, int & value )
    {
        if( (pStr == nullptr) || (*pStr == '\0') )
            return false;

        char * pEnd = nullptr;
        const long number = std::strtol( pStr, &pEnd, 10 );
        if( (pEnd == pStr) || (*pEnd != '\0') || (number < INT_MIN) || (number > INT_MAX) )
            return false;

        value = static_cast<int>(number);
        return true;
    }
}

//
//  DESC: Load and validate one XML node
//
CAINodeData::CAINodeData( const XMLNode & xmlNode, const std::string & aiName, int nodeId, int parentId ) :
    m_nodeId(nodeId),
    m_parentId(parentId)
{
    const char * const elementAry[] = { "head", "composite", "decorator", "leaf", "condition", "wait" };

    XMLNode behaviorNode;
    std::vector<XMLNode> childAry;

    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode child = xmlNode.getChildNode( i );
        const char * pName = child.getName();

        if( std::strcmp( pName, "node" ) == 0 )
        {
            childAry.push_back( child );
            continue;
        }

        bool knownElement = false;
        for( const char * pElement : elementAry )
        {
            if( std::strcmp( pName, pElement ) == 0 )
            {
                knownElement = true;
                break;
            }
        }

        if( !knownElement )
        {
            ThrowAI( aiName, std::string( "unknown element <" ) + pName +
                "> (expected node, head, composite, decorator, leaf, condition or wait)!" );
        }

        if( !behaviorNode.isEmpty() )
        {
            ThrowAI( aiName, std::string( "a node has both <" ) + behaviorNode.getName() + "> and <" +
                pName + "> (only one allowed)!" );
        }

        behaviorNode = child;
    }

    if( behaviorNode.isEmpty() )
        ThrowAI( aiName, "a node has no head, composite, decorator, leaf, condition or wait!" );

    const std::string element = behaviorNode.getName();
    const int childCount = static_cast<int>(childAry.size());

    if( element == "head" )
    {
        CheckAttributes( behaviorNode, { "script", "group" }, aiName );
        m_behavior = NAI::EAIB_HEAD;
    }
    else if( element == "composite" )
    {
        CheckAttributes( behaviorNode, { "script", "condition", "order", "reactive", "policy" }, aiName );
        m_behavior = NAI::EAIB_COMPOSITE;
    }
    else if( element == "decorator" )
    {
        CheckAttributes( behaviorNode, { "script", "type", "condition", "repeatCount", "time", "timeMax", "result", "check" }, aiName );
        m_behavior = NAI::EAIB_DECORATOR;
    }
    else if( element == "wait" )
    {
        CheckAttributes( behaviorNode, { "script", "time", "timeMax" }, aiName );
        m_behavior = NAI::EAIB_WAIT;
    }
    else if( element == "leaf" )
    {
        CheckAttributes( behaviorNode, { "script" }, aiName );
        m_behavior = NAI::EAIB_LEAF_TASK;
    }
    else
    {
        CheckAttributes( behaviorNode, { "script" }, aiName );
        m_behavior = NAI::EAIB_CONDITION;
    }

    // The library generic nodes have a default script. Composite/decorator/wait
    // behavior lives in C++ in this engine.
    const char * pScript = GetAttribute( behaviorNode, "script" );
    if( (pScript == nullptr) || (*pScript == '\0') )
    {
        if( element == "composite" )
            pScript = "AI_Composite";
        else if( element == "decorator" )
            pScript = "AI_Decorator";
        else if( element == "wait" )
            pScript = "AI_Wait";
    }

    if( (pScript == nullptr) || (*pScript == '\0') )
    {
        ThrowAI( aiName, "<" + element + "> is missing its script attribute!" );
    }

    m_scriptName = pScript;
    const std::string desc = "<" + element + " script=\"" + m_scriptName + "\">";

    // Generic nodes only use the C++ behavior
    const char * pDefaultGeneric = nullptr;
    if( element == "composite" )
        pDefaultGeneric = "AI_Composite";
    else if( element == "decorator" )
        pDefaultGeneric = "AI_Decorator";
    else if( element == "wait" )
        pDefaultGeneric = "AI_Wait";

    if( pDefaultGeneric != nullptr && (m_scriptName != pDefaultGeneric) )
    {
        ThrowAI( aiName, desc + ": custom scripts on <" + element + "> aren't supported; use " +
            pDefaultGeneric + "!" );
    }

    // Validate the behavior and attributes
    if( element == "head" )
    {
        if( childCount != 1 )
        {
            ThrowAI( aiName, "<" + element + " script=\"" + m_scriptName + "\"> needs exactly one child node (has " +
                std::to_string( childCount ) + ")!" );
        }

        if( !CAIMgr::Instance().hasScript( EAIScriptKind::HEAD, m_scriptName ) )
        {
            ThrowAI( aiName, "script \"" + m_scriptName + "\" on <" + element +
                "> is not registered (register the game's AI scripts before loading the AI)!" );
        }

        const char * pGroup = GetAttribute( behaviorNode, "group" );
        if( pGroup != nullptr )
        {
            m_groupScript = pGroup;
            if( !CAIMgr::Instance().hasScript( EAIScriptKind::GROUP, m_groupScript ) )
            {
                ThrowAI( aiName, desc + ": group script \"" + m_groupScript + "\" is not registered!" );
            }
        }
    }
    else if( element == "composite" )
    {
        const char * pCondition = GetAttribute( behaviorNode, "condition" );
        const char * pPolicy = GetAttribute( behaviorNode, "policy" );
        const char * pOrder = GetAttribute( behaviorNode, "order" );
        const char * pReactive = GetAttribute( behaviorNode, "reactive" );

        if( pCondition == nullptr )
            ThrowAI( aiName, desc + " is missing its condition (expected until_success, until_failure, all_success, all_failure or parallel)!" );

        const std::string conditionStr = pCondition;
        if( conditionStr == "until_success" )
            m_condition = NAI::EAIC_UNTIL_SUCCESS;
        else if( conditionStr == "until_failure" )
            m_condition = NAI::EAIC_UNTIL_FAILURE;
        else if( conditionStr == "all_success" )
            m_condition = NAI::EAIC_ALL_SUCCESS;
        else if( conditionStr == "all_failure" )
            m_condition = NAI::EAIC_ALL_FAILURE;
        else if( conditionStr == "parallel" )
            m_type = NAI::EAIT_PARALLEL;
        else
            ThrowAI( aiName, desc + " has condition \"" + conditionStr +
                "\" (expected until_success, until_failure, all_success, all_failure or parallel)!" );

        if( m_type == NAI::EAIT_PARALLEL )
        {
            if( pPolicy == nullptr )
                ThrowAI( aiName, desc + " is missing its policy (a parallel needs main, all or any)!" );

            const std::string policyStr = pPolicy;
            if( policyStr == "main" )
                m_condition = NAI::EAIC_MAIN;
            else if( policyStr == "all" )
                m_condition = NAI::EAIC_ALL;
            else if( policyStr == "any" )
                m_condition = NAI::EAIC_ANY;
            else
                ThrowAI( aiName, desc + " has policy \"" + policyStr + "\" (a parallel needs main, all or any)!" );

            if( childCount < 2 )
            {
                ThrowAI( aiName, desc + " needs at least two child nodes (a parallel, has " +
                    std::to_string( childCount ) + ")!" );
            }

            if( (pOrder != nullptr) || (pReactive != nullptr) )
                ThrowAI( aiName, desc + ": a parallel can't have order or reactive!" );
        }
        else
        {
            if( pPolicy != nullptr )
                ThrowAI( aiName, desc + ": policy is only for a parallel!" );

            if( childCount == 0 )
                ThrowAI( aiName, desc + " needs at least one child node!" );

            if( pOrder != nullptr )
            {
                const std::string orderStr = pOrder;
                if( orderStr == "random" )
                    m_accessOrder = NAI::EAO_RANDOM;
                else if( orderStr != "sequential" )
                    ThrowAI( aiName, desc + " has order \"" + orderStr + "\" (expected sequential or random)!" );
            }

            if( pReactive != nullptr )
            {
                const std::string reactiveStr = pReactive;
                if( reactiveStr == "true" )
                    m_reactive = true;
                else if( reactiveStr != "false" )
                    ThrowAI( aiName, desc + " has reactive \"" + reactiveStr + "\" (expected true or false)!" );
            }

            if( m_reactive )
            {
                if( (m_condition != NAI::EAIC_ALL_SUCCESS) && (m_condition != NAI::EAIC_UNTIL_SUCCESS) )
                {
                    ThrowAI( aiName, desc + ": reactive is only for all_success and until_success!" );
                }

                if( m_accessOrder == NAI::EAO_RANDOM )
                    ThrowAI( aiName, desc + ": a reactive composite can't have order=\"random\"!" );

                // A reactive sequence rechecks earlier children every frame; they
                // must be direct conditions (checking an action again would restart it).
                if( m_condition == NAI::EAIC_ALL_SUCCESS )
                {
                    for( int i = 0; i < childCount - 1; ++i )
                    {
                        bool isCondition = false;
                        for( int j = 0; j < childAry[i].nChildNode(); ++j )
                        {
                            if( std::strcmp( childAry[i].getChildNode( j ).getName(), "condition" ) == 0 )
                                isCondition = true;
                        }

                        if( !isCondition )
                        {
                            ThrowAI( aiName, desc + ": in a reactive all_success every child but the last must be a <condition> (child " +
                                std::to_string( i + 1 ) + " isn't)!" );
                        }
                    }
                }
            }
        }
    }
    else if( element == "decorator" )
    {
        const char * pType = GetAttribute( behaviorNode, "type" );
        const bool hasTime = (GetAttribute( behaviorNode, "time" ) != nullptr) ||
                             (GetAttribute( behaviorNode, "timeMax" ) != nullptr);
        const bool hasCheck = GetAttribute( behaviorNode, "check" ) != nullptr;

        if( pType == nullptr )
        {
            ThrowAI( aiName, desc + " is missing its type (expected repeater, inverter, always_succeed, always_fail, timeout, cooldown or guard)!" );
        }

        const std::string typeStr = pType;
        if( (typeStr != "guard") && hasCheck )
            ThrowAI( aiName, desc + ": check is only for a guard!" );

        if( typeStr == "repeater" )
        {
            m_type = NAI::EAIT_REPEATER;

            const char * pCondition = GetAttribute( behaviorNode, "condition" );
            const char * pRepeatCount = GetAttribute( behaviorNode, "repeatCount" );

            if( (pCondition != nullptr) && (pRepeatCount != nullptr) )
                ThrowAI( aiName, desc + " has both condition and repeatCount!" );

            if( pCondition != nullptr )
            {
                const std::string conditionStr = pCondition;
                if( conditionStr == "until_success" )
                    m_condition = NAI::EAIC_UNTIL_SUCCESS;
                else if( conditionStr == "until_failure" )
                    m_condition = NAI::EAIC_UNTIL_FAILURE;
                else
                    ThrowAI( aiName, desc + " has condition \"" + conditionStr + "\" (expected until_success or until_failure)!" );
            }
            else
            {
                m_condition = NAI::EAIC_UNTIL_COUNT;
                if( pRepeatCount != nullptr )
                {
                    if( !ParseWholeNumber( pRepeatCount, m_repeatCount ) || (m_repeatCount < 0) )
                        ThrowAI( aiName, desc + " has repeatCount \"" + pRepeatCount +
                            "\" (expected a whole number, 0 = endless)!" );
                }
            }

            if( hasTime || (GetAttribute( behaviorNode, "result" ) != nullptr) )
                ThrowAI( aiName, desc + ": time, timeMax and result are only for a timeout or cooldown!" );
        }
        else
        {
            if( typeStr == "inverter" )
                m_type = NAI::EAIT_INVERTER;
            else if( typeStr == "always_succeed" )
                m_type = NAI::EAIT_ALWAYS_SUCCEED;
            else if( typeStr == "always_fail" )
                m_type = NAI::EAIT_ALWAYS_FAIL;
            else if( typeStr == "timeout" )
                m_type = NAI::EAIT_TIMEOUT;
            else if( typeStr == "cooldown" )
                m_type = NAI::EAIT_COOLDOWN;
            else if( typeStr == "guard" )
            {
                m_type = NAI::EAIT_GUARD;
                const char * pCheck = GetAttribute( behaviorNode, "check" );
                if( (pCheck == nullptr) || (*pCheck == '\0') )
                    ThrowAI( aiName, desc + " is missing its check (a condition script)!" );

                m_checkScript = pCheck;
                if( !CAIMgr::Instance().hasScript( EAIScriptKind::CONDITION, m_checkScript ) )
                    ThrowAI( aiName, desc + ": check script \"" + m_checkScript + "\" is not registered!" );
            }
            else
                ThrowAI( aiName, desc + " has type \"" + typeStr +
                    "\" (expected repeater, inverter, always_succeed, always_fail, timeout, cooldown or guard)!" );

            if( (GetAttribute( behaviorNode, "condition" ) != nullptr) ||
                (GetAttribute( behaviorNode, "repeatCount" ) != nullptr) )
            {
                ThrowAI( aiName, desc + ": condition and repeatCount are only for a repeater!" );
            }

            if( (m_type == NAI::EAIT_TIMEOUT) || (m_type == NAI::EAIT_COOLDOWN) )
            {
                const char * pTime = GetAttribute( behaviorNode, "time" );
                if( pTime == nullptr )
                    ThrowAI( aiName, desc + " is missing its time (ms)!" );

                if( !ParseWholeNumber( pTime, m_time ) || (m_time <= 0) )
                    ThrowAI( aiName, desc + " has time \"" + pTime + "\" (expected whole ms above 0)!" );

                const char * pTimeMax = GetAttribute( behaviorNode, "timeMax" );
                if( pTimeMax != nullptr )
                {
                    if( !ParseWholeNumber( pTimeMax, m_timeMax ) || (m_timeMax < m_time) )
                        ThrowAI( aiName, desc + " has timeMax \"" + pTimeMax + "\" (expected whole ms, at least time)!" );
                }

                const char * pResult = GetAttribute( behaviorNode, "result" );
                if( (pResult != nullptr) && (m_type != NAI::EAIT_TIMEOUT) )
                    ThrowAI( aiName, desc + ": result is only for a timeout!" );

                m_result = NAI::EAIS_FAILURE;
                if( pResult != nullptr )
                {
                    const std::string resultStr = pResult;
                    if( resultStr == "success" )
                        m_result = NAI::EAIS_SUCCESS;
                    else if( resultStr != "failure" )
                        ThrowAI( aiName, desc + " has result \"" + resultStr + "\" (expected success or failure)!" );
                }
            }
            else if( hasTime || (GetAttribute( behaviorNode, "result" ) != nullptr) )
            {
                ThrowAI( aiName, desc + ": time, timeMax and result are only for a timeout or cooldown!" );
            }
        }
    }
    else if( element == "wait" )
    {
        if( childCount != 0 )
            ThrowAI( aiName, desc + " can't have child nodes!" );

        const char * pTime = GetAttribute( behaviorNode, "time" );
        if( pTime == nullptr )
            ThrowAI( aiName, desc + " is missing its time (ms)!" );

        if( !ParseWholeNumber( pTime, m_time ) || (m_time <= 0) )
            ThrowAI( aiName, desc + " has time \"" + pTime + "\" (expected whole ms above 0)!" );

        const char * pTimeMax = GetAttribute( behaviorNode, "timeMax" );
        if( pTimeMax != nullptr )
        {
            if( !ParseWholeNumber( pTimeMax, m_timeMax ) || (m_timeMax < m_time) )
                ThrowAI( aiName, desc + " has timeMax \"" + pTimeMax + "\" (expected whole ms, at least time)!" );
        }
    }
    else
    {
        // Leaf and condition
        if( childCount != 0 )
            ThrowAI( aiName, desc + " can't have child nodes!" );

        const EAIScriptKind kind = (m_behavior == NAI::EAIB_LEAF_TASK) ? EAIScriptKind::LEAF : EAIScriptKind::CONDITION;
        if( !CAIMgr::Instance().hasScript( kind, m_scriptName ) )
        {
            ThrowAI( aiName, "script \"" + m_scriptName + "\" on <" + element +
                "> is not registered (register the game's AI scripts before loading the AI)!" );
        }
    }
}
