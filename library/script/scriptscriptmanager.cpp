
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
    //  DESC: Load the list table
    //  PARAM: const std::string & filePath - list table file
    //         CScriptMgr & rMgr - the script manager
    //
    void LoadListTable( const std::string & filePath, CScriptMgr & rMgr )
    {
        rMgr.LoadListTable( filePath );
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

        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void loadListTable(const string &in)",   WRAP_OBJ_LAST(LoadListTable),                    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void loadGroup(const string &in)",       WRAP_MFN(CScriptMgr, loadGroup),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void freeGroup(const string &in)",       WRAP_MFN(CScriptMgr, freeGroup),                 asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CScriptMgr", "void setMaxPoolPercentage(float)",       WRAP_MFN(CScriptMgr, setMaxPoolPercentage),      asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CScriptMgr ScriptMgr", &CScriptMgr::Instance()) );
    }
}
