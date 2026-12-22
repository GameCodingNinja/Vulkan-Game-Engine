//
//  FILE:  scriptai.cpp
//  DESC:  AI behavior-tree manager and node AngelScript registration
//

// Physical component dependency
#include <script/scriptai.h>

// Game lib dependencies
#include <ai/aimanager.h>
#include <ai/ainode.h>
#include <ai/ainodedata.h>
#include <ai/aitree.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

// Standard lib dependencies
#include <new>
#include <string>

namespace NScriptAI
{
    using NScriptObject::CObjectRef;

    // Script-visible state/behavior/type/condition/order constants
    static int gEAISFailure = NAI::EAIS_FAILURE;
    static int gEAISInit = NAI::EAIS_INIT;
    static int gEAISActive = NAI::EAIS_ACTIVE;
    static int gEAISSuccess = NAI::EAIS_SUCCESS;

    static int gEAIBHead = NAI::EAIB_HEAD;
    static int gEAIBComposite = NAI::EAIB_COMPOSITE;
    static int gEAIBDecorator = NAI::EAIB_DECORATOR;
    static int gEAIBLeafTask = NAI::EAIB_LEAF_TASK;
    static int gEAIBWait = NAI::EAIB_WAIT;

    static int gEAITRepeater = NAI::EAIT_REPEATER;
    static int gEAITInverter = NAI::EAIT_INVERTER;
    static int gEAITAlwaysSucceed = NAI::EAIT_ALWAYS_SUCCEED;
    static int gEAITAlwaysFail = NAI::EAIT_ALWAYS_FAIL;
    static int gEAITParallel = NAI::EAIT_PARALLEL;
    static int gEAITTimeout = NAI::EAIT_TIMEOUT;
    static int gEAITCooldown = NAI::EAIT_COOLDOWN;
    static int gEAITGuard = NAI::EAIT_GUARD;

    static int gEAICUntilSuccess = NAI::EAIC_UNTIL_SUCCESS;
    static int gEAICUntilFailure = NAI::EAIC_UNTIL_FAILURE;
    static int gEAICAllSuccess = NAI::EAIC_ALL_SUCCESS;
    static int gEAICAllFailure = NAI::EAIC_ALL_FAILURE;
    static int gEAICUntilCount = NAI::EAIC_UNTIL_COUNT;
    static int gEAICMain = NAI::EAIC_MAIN;
    static int gEAICAll = NAI::EAIC_ALL;
    static int gEAICAny = NAI::EAIC_ANY;

    static int gEAOSequential = NAI::EAO_SEQUENTIAL;
    static int gEAORandom = NAI::EAO_RANDOM;

    //
    //  DESC: Get the CAIMgr from an object method generic call
    //
    CAIMgr & GetMgr( asIScriptGeneric * pScriptGen )
    {
        return *static_cast<CAIMgr *>(pScriptGen->GetObject());
    }

    //
    //  DESC: Get a string argument
    //
    const std::string & GetStringArg( asIScriptGeneric * pScriptGen, int index )
    {
        return *static_cast<const std::string *>(pScriptGen->GetArgAddress( index ));
    }

    //
    //  DESC: Register one of the script behavior kinds
    //
    template<EAIScriptKind KIND>
    void RegisterBehavior( asIScriptGeneric * pScriptGen )
    {
        const std::string & name = GetStringArg( pScriptGen, 0 );
        std::string className;
        if( pScriptGen->GetArgCount() >= 2 )
            className = GetStringArg( pScriptGen, 1 );

        CAIMgr & rMgr = GetMgr( pScriptGen );
        switch( KIND )
        {
        case EAIScriptKind::HEAD:      rMgr.registerHead( name, className ); break;
        case EAIScriptKind::LEAF:      rMgr.registerLeaf( name, className ); break;
        case EAIScriptKind::CONDITION: rMgr.registerCondition( name, className ); break;
        case EAIScriptKind::GROUP:     rMgr.registerGroup( name, className ); break;
        }
    }

    //
    //  DESC: Load AI trees
    //
    void LoadFromXML( asIScriptGeneric * pScriptGen )
    {
        GetMgr( pScriptGen ).loadFromXML( GetStringArg( pScriptGen, 0 ) );
    }

    //
    //  DESC: Create an AI tree instance, with or without a sprite handle
    //
    void Create( asIScriptGeneric * pScriptGen )
    {
        const std::string & name = GetStringArg( pScriptGen, 0 );
        void * pObjectArg = nullptr;

        if( pScriptGen->GetArgCount() >= 2 )
        {
            // A CSprite & argument arrives as the counted proxy pointer
            pObjectArg = static_cast<void *>( static_cast<CObjectRef *>(pScriptGen->GetArgAddress(1)) );
        }

        CAIHead * pHead = GetMgr( pScriptGen ).create( name, pObjectArg );
        pScriptGen->SetReturnObject( static_cast<void *>(pHead) );
    }

    //
    //  DESC: Destroy an AI tree instance
    //
    void Destroy( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetArgObject( 0 ));
        GetMgr( pScriptGen ).destroy( pHead );
    }

    //
    //  DESC: Get a tree's shared group object
    //
    void GetGroup( asIScriptGeneric * pScriptGen )
    {
        asIScriptObject * pGroup = GetMgr( pScriptGen ).getGroup( GetStringArg( pScriptGen, 0 ) );
        pScriptGen->SetReturnObject( pGroup );
    }

    //
    //  DESC: Set debug target variants
    //
    void SetDebugOff( asIScriptGeneric * pScriptGen )
    {
        GetMgr( pScriptGen ).setDebugOff();
    }

    void SetDebugString( asIScriptGeneric * pScriptGen )
    {
        GetMgr( pScriptGen ).setDebugTree( GetStringArg( pScriptGen, 0 ) );
    }

    void SetDebugSprite( asIScriptGeneric * pScriptGen )
    {
        void * pObjectArg = static_cast<void *>( static_cast<CObjectRef *>(pScriptGen->GetArgAddress(0)) );
        GetMgr( pScriptGen ).setDebugObject( pObjectArg );
    }

    //
    //  DESC: Get the active AI path for a sprite
    //
    void GetActivePath( asIScriptGeneric * pScriptGen )
    {
        void * pObjectArg = static_cast<void *>( static_cast<CObjectRef *>(pScriptGen->GetArgAddress(0)) );
        const std::string path = GetMgr( pScriptGen ).getActivePath( pObjectArg );
        new (pScriptGen->GetAddressOfReturnLocation()) std::string( path );
    }

    //
    //  DESC: AIHead wrappers
    //
    void HeadGetName( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetObject());
        new (pScriptGen->GetAddressOfReturnLocation()) std::string( pHead->getName() );
    }

    void HeadGetDebugPath( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetObject());
        new (pScriptGen->GetAddressOfReturnLocation()) std::string( pHead->debugPath() );
    }

    void HeadGetNodeData( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetObject());
        pScriptGen->SetReturnObject( const_cast<CAINodeData *>(&pHead->getNodeData()) );
    }

    void HeadGetSprite( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetObject());
        CObjectRef * pProxy = static_cast<CObjectRef *>(pHead->getObjectArg());

        CObjectRef * pResult = nullptr;
        if( (pProxy != nullptr) && (pProxy->get() != nullptr) )
            pResult = NScriptObject::ToRef( pProxy->get() );

        pScriptGen->SetReturnAddress( pResult );
    }

    void HeadGetGroup( asIScriptGeneric * pScriptGen )
    {
        CAIHead * pHead = static_cast<CAIHead *>(pScriptGen->GetObject());
        const std::shared_ptr<CAITreeData> & pTreeData = pHead->getTreeData();
        asIScriptObject * pGroup = (pTreeData != nullptr) ? pTreeData->pGroup : nullptr;
        pScriptGen->SetReturnObject( pGroup );
    }

    //
    //  DESC: Register the constant values
    //
    void RegisterConstants( asIScriptEngine * pEngine )
    {
        using namespace NScriptGlobals; // Used for Throw

        Throw( pEngine->RegisterGlobalProperty( "const int EAIS_FAILURE", &gEAISFailure ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIS_INIT", &gEAISInit ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIS_ACTIVE", &gEAISActive ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIS_SUCCESS", &gEAISSuccess ) );

        Throw( pEngine->RegisterGlobalProperty( "const int EAIB_HEAD", &gEAIBHead ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIB_COMPOSITE", &gEAIBComposite ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIB_DECORATOR", &gEAIBDecorator ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIB_LEAF_TASK", &gEAIBLeafTask ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIB_WAIT", &gEAIBWait ) );

        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_REPEATER", &gEAITRepeater ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_INVERTER", &gEAITInverter ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_ALWAYS_SUCCEED", &gEAITAlwaysSucceed ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_ALWAYS_FAIL", &gEAITAlwaysFail ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_PARALLEL", &gEAITParallel ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_TIMEOUT", &gEAITTimeout ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_COOLDOWN", &gEAITCooldown ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIT_GUARD", &gEAITGuard ) );

        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_UNTIL_SUCCESS", &gEAICUntilSuccess ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_UNTIL_FAILURE", &gEAICUntilFailure ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_ALL_SUCCESS", &gEAICAllSuccess ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_ALL_FAILURE", &gEAICAllFailure ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_UNTIL_COUNT", &gEAICUntilCount ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_MAIN", &gEAICMain ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_ALL", &gEAICAll ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAIC_ANY", &gEAICAny ) );

        Throw( pEngine->RegisterGlobalProperty( "const int EAO_SEQUENTIAL", &gEAOSequential ) );
        Throw( pEngine->RegisterGlobalProperty( "const int EAO_RANDOM", &gEAORandom ) );
    }

    //
    //  DESC: Register the classes and globals with AngelScript. Register
    //        CSprite first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        RegisterConstants( pEngine );

        // Group script interface
        Throw( pEngine->RegisterInterface( "IAIGroup" ) );
        Throw( pEngine->RegisterInterfaceMethod( "IAIGroup", "void update()" ) );
        Throw( pEngine->RegisterInterfaceMethod( "IAIGroup", "void clear()" ) );

        // Node data
        Throw( pEngine->RegisterObjectType( "AINodeData", 0, asOBJ_REF|asOBJ_NOCOUNT ) );

        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getId() const",                    WRAP_MFN(CAINodeData, getId),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getParentId() const",              WRAP_MFN(CAINodeData, getParentId),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getBehavior() const",              WRAP_MFN(CAINodeData, getBehavior),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getType() const",                  WRAP_MFN(CAINodeData, getType),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getRepeatCount() const",           WRAP_MFN(CAINodeData, getRepeatCount),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getAccessOrder() const",           WRAP_MFN(CAINodeData, getAccessOrder),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getCondition() const",             WRAP_MFN(CAINodeData, getCondition),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "bool isReactive() const",              WRAP_MFN(CAINodeData, isReactive),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getTime() const",                  WRAP_MFN(CAINodeData, getTime),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getTimeMax() const",               WRAP_MFN(CAINodeData, getTimeMax),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "int getResult() const",                WRAP_MFN(CAINodeData, getResult),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "const string & getScriptName() const", WRAP_MFN(CAINodeData, getScriptName),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "const string & getCheckScript() const", WRAP_MFN(CAINodeData, getCheckScript), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AINodeData", "const string & getGroupScript() const", WRAP_MFN(CAINodeData, getGroupScript), asCALL_GENERIC) );

        // Head instance
        Throw( pEngine->RegisterObjectType( "AIHead", 0, asOBJ_REF|asOBJ_NOCOUNT ) );

        Throw( pEngine->RegisterObjectMethod("AIHead", "bool execute()",            WRAP_MFN(CAIHead, execute),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "void recycle()",            WRAP_MFN(CAIHead, recycle),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "void resetTree()",          WRAP_MFN(CAIHead, resetTree),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "uint getInstanceId() const", WRAP_MFN(CAIHead, getInstanceId), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "string getName() const",    asFUNCTION(HeadGetName),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "string debugPath() const",  asFUNCTION(HeadGetDebugPath),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "AINodeData @ getNodeData() const", asFUNCTION(HeadGetNodeData), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "CSprite @ getSprite() const", asFUNCTION(HeadGetSprite),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("AIHead", "IAIGroup @ getGroup() const", asFUNCTION(HeadGetGroup),      asCALL_GENERIC) );

        // AI manager as the AIMgr global
        Throw( pEngine->RegisterObjectType( "CAIMgr", 0, asOBJ_REF|asOBJ_NOCOUNT ) );

        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void registerHead(const string &in name, const string &in className = '')", asFUNCTION(RegisterBehavior<EAIScriptKind::HEAD>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void registerLeaf(const string &in name, const string &in className = '')", asFUNCTION(RegisterBehavior<EAIScriptKind::LEAF>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void registerCondition(const string &in name, const string &in className = '')", asFUNCTION(RegisterBehavior<EAIScriptKind::CONDITION>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void registerGroup(const string &in name, const string &in className = '')", asFUNCTION(RegisterBehavior<EAIScriptKind::GROUP>), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void loadFromXML(const string &in filePath)", asFUNCTION(LoadFromXML), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "bool hasAI(const string &in name) const",     WRAP_MFN(CAIMgr, hasAI),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void deleteAI(const string &in name)",        WRAP_MFN(CAIMgr, deleteAI), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void clear()",                                WRAP_MFN(CAIMgr, clear),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void clearGroups()",                          WRAP_MFN(CAIMgr, clearGroups), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "double getTime() const",                      WRAP_MFN(CAIMgr, getTime), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CAIMgr", "AIHead @ create(const string &in name)", asFUNCTION(Create), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "AIHead @ create(const string &in name, CSprite & sprite)", asFUNCTION(Create), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void destroy(AIHead @ head)", asFUNCTION(Destroy), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "IAIGroup @ getGroup(const string &in name)", asFUNCTION(GetGroup), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void setDebug()",                             asFUNCTION(SetDebugOff),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void setDebug(const string &in treeName)",    asFUNCTION(SetDebugString), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "void setDebug(CSprite & sprite)",             asFUNCTION(SetDebugSprite), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CAIMgr", "string getActivePath(CSprite & sprite) const", asFUNCTION(GetActivePath), asCALL_GENERIC) );

        Throw( pEngine->RegisterGlobalProperty("CAIMgr AIMgr", &CAIMgr::Instance()) );
    }
}
