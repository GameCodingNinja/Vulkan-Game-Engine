
//
//  FILE:  scriptlightmanager.cpp
//  DESC:  CLightMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptlightmanager.h>

// Game lib dependencies
#include <managers/lightmanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptLightManager
{
    //
    //  DESC: Load the list table
    //  PARAM: const std::string & filePath - list table file
    //         CLightMgr & rMgr - the light manager
    //
    void LoadListTable( const std::string & filePath, CLightMgr & rMgr )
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
        Throw( pEngine->RegisterObjectType( "CLightMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CLightMgr", "void loadListTable(const string &in)", WRAP_OBJ_LAST(LoadListTable),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CLightMgr", "void loadGroup(const string &in)",     WRAP_MFN(CLightMgr, LoadGroup),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CLightMgr", "void freeGroup(const string &in)",     WRAP_MFN(CLightMgr, FreeGroup),   asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CLightMgr LightMgr", &CLightMgr::Instance()) );
    }
}
