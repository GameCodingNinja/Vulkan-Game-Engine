//
//  FILE:  ainodef.h
//  DESC:  Shared AI behavior-tree types and definitions
//

#ifndef __ai_nodef_h__
#define __ai_nodef_h__

// Standard lib dependencies
#include <string>

// AngelScript forward declarations
class asITypeInfo;
class asIScriptFunction;

namespace NAI
{
    // Node states
    enum EAIState
    {
        EAIS_FAILURE = -1,
        EAIS_INIT = 0,
        EAIS_ACTIVE = 1,
        EAIS_SUCCESS = 2
    };

    // Node behaviors
    enum EAIBehavior
    {
        EAIB_NULL = 0,
        EAIB_HEAD = 1,
        EAIB_COMPOSITE = 2,
        EAIB_DECORATOR = 3,
        EAIB_LEAF_TASK = 4,
        EAIB_CONDITION = 5,
        EAIB_WAIT = 6
    };

    // Composite and decorator node types
    enum EAIType
    {
        EAIT_NULL = 0,
        EAIT_REPEATER = 3,
        EAIT_INVERTER = 4,
        EAIT_ALWAYS_SUCCEED = 5,
        EAIT_ALWAYS_FAIL = 6,
        EAIT_PARALLEL = 7,
        EAIT_TIMEOUT = 8,
        EAIT_COOLDOWN = 9,
        EAIT_GUARD = 10
    };

    // Composite, repeater, and parallel conditions
    enum EAICondition
    {
        EAIC_NULL = 0,
        EAIC_UNTIL_SUCCESS = 1,
        EAIC_UNTIL_FAILURE = 2,
        EAIC_ALL_SUCCESS = 3,
        EAIC_ALL_FAILURE = 4,
        EAIC_UNTIL_COUNT = 5,
        EAIC_MAIN = 6,
        EAIC_ALL = 7,
        EAIC_ANY = 8
    };

    // Child access order
    enum EAccessOrder
    {
        EAO_SEQUENTIAL = 0,
        EAO_RANDOM = 1
    };
}

// The registered behavior script kinds
enum class EAIScriptKind
{
    HEAD,
    LEAF,
    CONDITION,
    GROUP
};

// A registered behavior script class and its resolved factory/methods
struct SAIScript
{
    ~SAIScript();

    EAIScriptKind kind = EAIScriptKind::HEAD;
    std::string name;
    std::string className;

    asITypeInfo * pType = nullptr;
    asIScriptFunction * pFactory = nullptr;

    int factoryParamCount = 0;

    asIScriptFunction * pEvaluate = nullptr;
    asIScriptFunction * pCheck = nullptr;
    asIScriptFunction * pInit = nullptr;
    asIScriptFunction * pReset = nullptr;
    asIScriptFunction * pAbort = nullptr;
    asIScriptFunction * pRespawn = nullptr;
    asIScriptFunction * pUpdate = nullptr;
    asIScriptFunction * pClear = nullptr;
};

#endif
