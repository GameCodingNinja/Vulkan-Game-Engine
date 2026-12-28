
//
//  FILE:  scriptscriptmanager.cpp
//  DESC:  CScriptMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptscriptmanager.h>

// Game lib dependencies
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptScriptManager
{
    //
    //  DESC: Load the XML list table
    //  PARAM: const std::string & filePath - list table file
    //         CScriptMgr & rMgr - the script manager
    //
    void LoadListTableFromXML( const std::string & filePath, CScriptMgr & rMgr )
    {
        rMgr.LoadListTableFromXML( filePath );
    }

    //
    //  DESC: Load the JSON list table
    //  PARAM: const std::string & filePath - list table file
    //         CScriptMgr & rMgr - the script manager
    //
    void LoadListTableFromJSON( const std::string & filePath, CScriptMgr & rMgr )
    {
        rMgr.LoadListTableFromJSON( filePath );
    }

    //
    //  DESC: Run a function in another script group to its end
    //
    void Call( const std::string & group, const std::string & funcName, CScriptMgr & rMgr )
    {
        rMgr.call( group, funcName );
    }

    bool CallBool( const std::string & group, const std::string & funcName, int arg, CScriptMgr & rMgr )
    {
        return rMgr.callBool( group, funcName, arg );
    }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CScriptMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void loadListTableFromXML(const string &in)",   WRAP_OBJ_LAST(LoadListTableFromXML),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void loadListTableFromJSON(const string &in)",  WRAP_OBJ_LAST(LoadListTableFromJSON),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void loadGroup(const string &in)",       WRAP_MFN(CScriptMgr, loadGroup),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void freeGroup(const string &in)",       WRAP_MFN(CScriptMgr, freeGroup),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void setMaxPoolPercentage(float)",       WRAP_MFN(CScriptMgr, setMaxPoolPercentage),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void call(const string &in group, const string &in funcName)", WRAP_OBJ_LAST(Call), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "bool callBool(const string &in group, const string &in funcName, int arg = 0)", WRAP_OBJ_LAST(CallBool), asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CScriptMgr ScriptMgr", &CScriptMgr::Instance()) );
    }
}
