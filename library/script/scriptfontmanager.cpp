
//
//  FILE:  scriptfontmanager.cpp
//  DESC:  CFontMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptfontmanager.h>

// Game lib dependencies
#include <managers/fontmanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptFontManager
{
    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CFontMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CFontMgr", "void loadFromXML(const string &in)",  WRAP_MFN(CFontMgr, loadFromXML),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CFontMgr", "void loadFromJSON(const string &in)", WRAP_MFN(CFontMgr, loadFromJSON), asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CFontMgr FontMgr", &CFontMgr::Instance()) );
    }
}
