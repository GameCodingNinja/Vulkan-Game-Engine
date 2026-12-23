
//
//  FILE:  scriptstrategy.cpp
//  DESC:  CNode, CStrategy, and CStrategyMgr AngelScript registration,
//         with the Vulkan engine's names. Only object behavior: scripts
//         spawn, find, activate, and remove nodes and strategies; the
//         game's C++ loads, updates, and draws them. Calls that can find
//         nothing return a handle (CNode@) that may be null. A bad name
//         throws, which becomes a script exception naming it.
//  NOTE:  CNode, CStrategy, CSprite, CObject, and uiControl handles are counted
//         proxies (CScriptRef): a handle kept after its node or object is
//         freed throws when used.
//

// Physical component dependency
#include <script/scriptstrategy.h>

// Game lib dependencies
#include <strategy/strategymanager.h>
#include <strategy/strategyloader.h>
#include <strategy/strategy.h>
#include <node/compositenode.h>
#include <sprite/sprite.h>
#include <gui/uicontrol.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>
#include <script/scriptsprite.h>
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>
#include <scriptarray/scriptarray.h>

namespace NScriptStrategy
{
    // Scripts hold a node's or object's counted proxy, never the node or object
    using CNodeRef = CScriptRef<CNode>;
    using NScriptObject::CObjectRef;

    //
    //  DESC: Get a handle's node. Throws once the node is freed.
    //  PARAM: CNodeRef & ref - the handle's proxy
    //  RET: CNode & - the node
    //
    CNode & Get( CNodeRef & ref )
    {
        if( ref.get() == nullptr )
            throw NExcept::CCriticalException( "Script Node Error!",
                "CNode handle used after its node was destroyed." );

        return *ref.get();
    }

    //
    //  DESC: Make a handle to return to a script. The script owns the reference.
    //  PARAM: CNode * pNode - the node, or null
    //  RET: CNodeRef * - its proxy, or null
    //
    CNodeRef * ToRef( CNode * pNode )
    {
        CNodeRef * pRef = nullptr;

        if( pNode != nullptr )
        {
            pRef = pNode->getScriptRef();
            pRef->addRef();
        }

        return pRef;
    }

    //
    //  DESC: Wrappers
    //
    CObjectRef * GetSprite( CNodeRef & ref )                        { return NScriptObject::ToRef( Get( ref ).getSprite() ); }
    CObjectRef & GetObject( CNodeRef & ref )                        { return *Get( ref ).getObject()->getScriptRef(); }
    CObjectRef * GetControl( CNodeRef & ref )                       { return NScriptObject::ToRef( Get( ref ).getControl() ); }
    int GetType( CNodeRef & ref )                                   { return (int)Get( ref ).getType(); }
    int GetId( CNodeRef & ref )                                     { return Get( ref ).getId(); }
    uint GetUniqueId( CNodeRef & ref )                              { return Get( ref ).getUniqueId(); }
    float GetRadius( CNodeRef & ref )                               { return static_cast<CCompositeNode &>(Get( ref )).getRadius(); }
    CNodeRef * GetParent( CNodeRef & ref )                          { return ToRef( Get( ref ).getParent() ); }
    CNodeRef * FindChild( const std::string & name, CNodeRef & ref ) { return ToRef( Get( ref ).findChild( NGenFunc::CalcCRC16( name ) ) ); }
    CNodeRef * GetObjectNode( CObjectRef & object )                 { return ToRef( NScriptObject::Get<CObject>( object ).getNode() ); }

    // Every node in a strategy's tree is a CCompositeNode
    CNodeRef * Create( const std::string & dataName, const std::string & instanceName, bool active, const std::string & group, CObjectRef & strategy )
    { return ToRef( NScriptObject::Get<CStrategy>( strategy ).create( dataName, instanceName, active, group ) ); }

    CNodeRef * ActivateNode( const std::string & name, CObjectRef & strategy ) { return ToRef( NScriptObject::Get<CStrategy>( strategy ).activateNode( name ) ); }
    CNodeRef * GetNode( const std::string & name, CObjectRef & strategy ) { return ToRef( NScriptObject::Get<CStrategy>( strategy ).getNode( name ) ); }
    uint GetActiveCount( CObjectRef & strategy ) { return (uint)NScriptObject::Get<CStrategy>( strategy ).getActiveCount(); }

    CNodeRef * GetActiveNode( uint index, CObjectRef & strategy )
    {
        CNodeRef * pResult = nullptr;
        const auto activeNodes = NScriptObject::Get<CStrategy>( strategy ).getActiveNodes();

        if( index < activeNodes.size() )
            pResult = ToRef( activeNodes[index].get() );

        return pResult;
    }

    void StrategyUpdate( CObjectRef & strategy ) { NScriptObject::Get<CStrategy>( strategy ).update(); }
    void StrategyRender( CObjectRef & strategy ) { NScriptObject::Get<CStrategy>( strategy ).render(); }

    // The strategy manager hands out counted strategy handles
    CObjectRef * GetStrategy( const std::string & name, CStrategyMgr & mgr )      { return NScriptObject::ToRef( &mgr.getStrategy( name ) ); }
    CObjectRef * ActivateStrategy( const std::string & name, CStrategyMgr & mgr ) { return NScriptObject::ToRef( &mgr.activateStrategy( name ) ); }

    //
    //  DESC: The list forms: call a strategy manager method for each name
    //  PARAM: const CScriptArray & nameAry - array<string> of strategy names
    //         CStrategyMgr & mgr - the strategy manager
    //
    //
    //  DESC: Load a list table
    //  PARAM: const std::string & filePath - list table file
    //         MGR & rMgr - the strategy manager or loader
    //
    template<typename MGR>
    void LoadListTableFromXML( const std::string & filePath, MGR & rMgr )
    {
        rMgr.LoadListTableFromXML( filePath );
    }

    template<typename MGR>
    void LoadListTableFromJSON( const std::string & filePath, MGR & rMgr )
    {
        rMgr.LoadListTableFromJSON( filePath );
    }

    //
    //  DESC: Call a strategy manager function that walks or frees the
    //        active strategies. Throws during a pass, which a script
    //        running from a strategy's update is in.
    //  PARAM: CStrategyMgr & rMgr - the strategy manager
    //
    template<void (CStrategyMgr::*FUNC)()>
    void OutsidePass( CStrategyMgr & rMgr )
    {
        if( rMgr.isInPass() )
            throw NExcept::CCriticalException( "Strategy Manager Error!",
                "StrategyMgr update(), transform(), clear(), and Device.render() can't be called during a strategy pass." );

        (rMgr.*FUNC)();
    }

    template<auto FUNC>
    void ForEachStrategy( const CScriptArray & nameAry, CStrategyMgr & mgr )
    {
        for( asUINT i = 0; i < nameAry.GetSize(); ++i )
            (mgr.*FUNC)( *static_cast<const std::string *>(nameAry.At( i )) );
    }

    //
    //  DESC: Destroy a head node. A null handle does nothing; a handle whose
    //        node is already freed posts a warning and does nothing.
    //  PARAM: CNodeRef * pRef - the handle, whose reference this releases
    //         CObjectRef & strategyRef - the strategy that owns the node
    //
    void Destroy( CNodeRef * pRef, CObjectRef & strategyRef )
    {
        if( pRef != nullptr )
        {
            CNode * pNode = pRef->get();

            // The node holds a reference while it lives, so this frees the
            // proxy only when the node is already gone
            pRef->release();

            if( pNode != nullptr )
                NScriptObject::Get<CStrategy>( strategyRef ).destroy( static_cast<CCompositeNode *>(pNode) );
            else
                NGenFunc::PostDebugMsg( "Warning: CStrategy::destroy() called with a CNode handle whose node was already destroyed." );
        }
    }

    //
    //  DESC: Register the classes with AngelScript. Register CSprite,
    //        CObject, and uiControl first.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Node types, for getType()
        Throw( pEngine->RegisterEnum( "ENodeType" ) );
        Throw( pEngine->RegisterEnumValue( "ENodeType", "OBJECT",     (int)ENodeType::OBJECT ) );
        Throw( pEngine->RegisterEnumValue( "ENodeType", "SPRITE",     (int)ENodeType::SPRITE ) );
        Throw( pEngine->RegisterEnumValue( "ENodeType", "UI_CONTROL", (int)ENodeType::UI_CONTROL ) );

        // CStrategy::sortActive() arguments
        Throw( pEngine->RegisterEnum( "ESortOrder" ) );
        Throw( pEngine->RegisterEnumValue( "ESortOrder", "Z_DESCENDING", (int)CStrategy::ESortOrder::Z_DESCENDING ) );
        Throw( pEngine->RegisterEnumValue( "ESortOrder", "Z_ASCENDING",  (int)CStrategy::ESortOrder::Z_ASCENDING ) );
        Throw( pEngine->RegisterEnumValue( "ESortOrder", "NEAR_FIRST",   (int)CStrategy::ESortOrder::NEAR_FIRST ) );
        Throw( pEngine->RegisterEnumValue( "ESortOrder", "FAR_FIRST",    (int)CStrategy::ESortOrder::FAR_FIRST ) );

        Throw( pEngine->RegisterEnum( "ESortType" ) );
        Throw( pEngine->RegisterEnumValue( "ESortType", "STD_SORT",    (int)CStrategy::ESortType::STD_SORT ) );
        Throw( pEngine->RegisterEnumValue( "ESortType", "STABLE_SORT", (int)CStrategy::ESortType::STABLE_SORT ) );

        // A node in a strategy's tree. Its handles are counted proxies.
        Throw( pEngine->RegisterObjectType( "CNode", 0, asOBJ_REF) );
        Throw( pEngine->RegisterObjectBehaviour("CNode", asBEHAVE_ADDREF,  "void f()", WRAP_MFN(CNodeRef, addRef),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectBehaviour("CNode", asBEHAVE_RELEASE, "void f()", WRAP_MFN(CNodeRef, release), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CNode", "CSprite @ getSprite()",              WRAP_OBJ_LAST(GetSprite),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "CObject & getObject()",              WRAP_OBJ_LAST(GetObject),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "uiControl @ getControl()",           WRAP_OBJ_LAST(GetControl),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "ENodeType getType()",                WRAP_OBJ_LAST(GetType),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "int getId() const",                  WRAP_OBJ_LAST(GetId),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "uint getUniqueId() const",           WRAP_OBJ_LAST(GetUniqueId),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "float getRadius() const",            WRAP_OBJ_LAST(GetRadius),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "CNode @ getParent()",                WRAP_OBJ_LAST(GetParent),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CNode", "CNode @ findChild(const string &in)", WRAP_OBJ_LAST(FindChild),   asCALL_GENERIC) );

        // The payload's node, null when the object isn't in a node
        Throw( pEngine->RegisterObjectMethod("CSprite", "CNode @ getNode()", WRAP_OBJ_LAST(GetObjectNode), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CObject", "CNode @ getNode()", WRAP_OBJ_LAST(GetObjectNode), asCALL_GENERIC) );

        // A strategy, with the CObject transform calls that move all its nodes
        NScriptObject::RegisterCountedType( pEngine, "CStrategy" );
        NScriptObject::Register( pEngine, "CStrategy", true );

        Throw( pEngine->RegisterObjectMethod("CStrategy", "CNode @ create(const string &in, const string &in instance = '', bool active = true, const string &in group = '')", WRAP_OBJ_LAST(Create), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void destroy(CNode @)",                    WRAP_OBJ_LAST(Destroy),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "CNode @ activateNode(const string &in)",   WRAP_OBJ_LAST(ActivateNode),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void deactivateNode(const string &in)",    WRAP_REF(CStrategy, &CStrategy::deactivateNode), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "CNode @ getNode(const string &in)",        WRAP_OBJ_LAST(GetNode),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void setCamera(const string &in)",         WRAP_REF(CStrategy, &CStrategy::setCamera),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void clear()",                             WRAP_REF(CStrategy, &CStrategy::clear),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void sortActive(ESortOrder order = Z_DESCENDING, ESortType type = STD_SORT)", WRAP_REF(CStrategy, &CStrategy::sortActive), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "uint getActiveCount() const",              WRAP_OBJ_LAST(GetActiveCount),                   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "CNode @ getActiveNode(uint)",              WRAP_OBJ_LAST(GetActiveNode),                    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void update()",                            WRAP_OBJ_LAST(StrategyUpdate),                   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategy", "void render()",                            WRAP_OBJ_LAST(StrategyRender),                   asCALL_GENERIC) );

        // The strategy manager as the StrategyMgr global
        Throw( pEngine->RegisterObjectType( "CStrategyMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "CStrategy @ getStrategy(const string &in)",      WRAP_OBJ_LAST(GetStrategy),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "CStrategy @ activateStrategy(const string &in)", WRAP_OBJ_LAST(ActivateStrategy),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void deactivateStrategy(const string &in)",      WRAP_MFN(CStrategyMgr, deactivateStrategy), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void deleteStrategy(const string &in)",          WRAP_MFN(CStrategyMgr, deleteStrategy),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void activateStrategyLst(const array<string> &in)",   WRAP_OBJ_LAST(ForEachStrategy<&CStrategyMgr::activateStrategy>),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void deactivateStrategyLst(const array<string> &in)", WRAP_OBJ_LAST(ForEachStrategy<&CStrategyMgr::deactivateStrategy>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void deleteStrategyLst(const array<string> &in)",     WRAP_OBJ_LAST(ForEachStrategy<&CStrategyMgr::deleteStrategy>),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void sort()",                                    WRAP_MFN(CStrategyMgr, sort),               asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void loadListTableFromXML(const string &in)",    WRAP_OBJ_LAST(LoadListTableFromXML<CStrategyMgr>),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void loadListTableFromJSON(const string &in)",   WRAP_OBJ_LAST(LoadListTableFromJSON<CStrategyMgr>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void update()",                                  WRAP_OBJ_LAST(OutsidePass<&CStrategyMgr::update>),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void transform()",                               WRAP_OBJ_LAST(OutsidePass<&CStrategyMgr::transform>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void render()",                                  WRAP_OBJ_LAST(OutsidePass<&CStrategyMgr::render>),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyMgr", "void clear()",                                   WRAP_OBJ_LAST(OutsidePass<&CStrategyMgr::clear>),     asCALL_GENERIC) );

        Throw( pEngine->RegisterGlobalProperty("CStrategyMgr StrategyMgr", &CStrategyMgr::Instance()) );

        // The strategy loader as the StrategyLoader global
        Throw( pEngine->RegisterObjectType( "CStrategyLoader", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CStrategyLoader", "void loadListTableFromXML(const string &in)",  WRAP_OBJ_LAST(LoadListTableFromXML<CStrategyLoader>),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyLoader", "void loadListTableFromJSON(const string &in)", WRAP_OBJ_LAST(LoadListTableFromJSON<CStrategyLoader>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyLoader", "void loadGroup(const string &in)",     WRAP_MFN(CStrategyLoader, loadGroup),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CStrategyLoader", "void load(const string &in)",          WRAP_MFN(CStrategyLoader, load),                asCALL_GENERIC) );

        Throw( pEngine->RegisterGlobalProperty("CStrategyLoader StrategyLoader", &CStrategyLoader::Instance()) );

        // The prepare overload that takes a strategy and a bool, now that
        // CStrategy exists
        NScriptSprite::RegisterStrategyPrepare( "CObject" );
        NScriptSprite::RegisterStrategyPrepare( "CSprite" );
    }
}
