
//
//  FILE:  scriptcleanup.cpp
//  DESC:  A script cleanup callback: a function from one script group
//         that another group can call through C++, registered as a global
//
//  NOTE:  Call clear() before the modules are discarded (CScriptMgr::
//         cleanup()), so no function reference outlives them.
//

// Physical component dependency
#include <script/scriptcleanup.h>

// Game lib dependencies
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

//
//  DESC: The one instance
//
CScriptCleanup & CScriptCleanup::Instance()
{
    static CScriptCleanup instance;

    return instance;
}


//
//  DESC: Destructor
//
CScriptCleanup::~CScriptCleanup()
{
    clear();
}


//
//  DESC: Set the function, holding a reference to it
//
void CScriptCleanup::set( asIScriptFunction * pFunc )
{
    if( pFunc != m_pFunc )
    {
        clear();

        if( pFunc != nullptr )
        {
            pFunc->AddRef();
            m_pFunc = pFunc;
        }
    }
}


//
//  DESC: Release the function
//
void CScriptCleanup::clear()
{
    if( m_pFunc != nullptr )
    {
        m_pFunc->Release();
        m_pFunc = nullptr;
    }
}


//
//  DESC: Run the function to its end
//
void CScriptCleanup::call()
{
    if( m_pFunc != nullptr )
        CScriptMgr::Instance().call( m_pFunc );
}

namespace NScriptCleanup
{
    //
    //  DESC: set(ScriptCleanupFunc @): the slot holds its own reference
    //
    void SetCallback( asIScriptGeneric * pScriptGen )
    {
        asIScriptFunction * pFunc = static_cast<asIScriptFunction *>( pScriptGen->GetArgObject(0) );

        static_cast<CScriptCleanup *>( pScriptGen->GetObject() )->set( pFunc );

        // The argument isn't an auto handle: release the caller's reference
        if( pFunc != nullptr )
            pFunc->Release();
    }

    //
    //  DESC: Register the cleanup callback with AngelScript
    //
    void Register()
    {
        using NScriptGlobals::Throw;

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        Throw( pEngine->RegisterFuncdef( "void ScriptCleanupFunc()" ) );
        Throw( pEngine->RegisterObjectType( "CScriptCleanup", 0, asOBJ_REF | asOBJ_NOCOUNT ) );
        Throw( pEngine->RegisterObjectMethod( "CScriptCleanup", "void set(ScriptCleanupFunc @)", asFUNCTION(SetCallback), asCALL_GENERIC ) );
        Throw( pEngine->RegisterObjectMethod( "CScriptCleanup", "void clear()", WRAP_MFN(CScriptCleanup, clear), asCALL_GENERIC ) );
        Throw( pEngine->RegisterObjectMethod( "CScriptCleanup", "void call()", WRAP_MFN(CScriptCleanup, call), asCALL_GENERIC ) );
    }
}
