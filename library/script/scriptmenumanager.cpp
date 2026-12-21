
//
//  FILE:  scriptmenumanager.cpp
//  DESC:  CMenuMgr AngelScript registration as the MenuMgr global, with
//         the Vulkan engine's names. Register CMenu first.
//

// Physical component dependency
#include <script/scriptmenumanager.h>

// Game lib dependencies
#include <gui/menumanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptMenuManager
{
    //
    //  DESC: Load the XML list table
    //  PARAM: const std::string & filePath - list table file
    //         CMenuMgr & rMgr - the menu manager
    //
    void LoadListTableFromXML( const std::string & filePath, CMenuMgr & rMgr )
    {
        rMgr.LoadListTableFromXML( filePath );
    }

    //
    //  DESC: Load the JSON list table
    //  PARAM: const std::string & filePath - list table file
    //         CMenuMgr & rMgr - the menu manager
    //
    void LoadListTableFromJSON( const std::string & filePath, CMenuMgr & rMgr )
    {
        rMgr.LoadListTableFromJSON( filePath );
    }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CMenuMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void loadListTableFromXML(const string &in)",   WRAP_OBJ_LAST(LoadListTableFromXML),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void loadListTableFromJSON(const string &in)",  WRAP_OBJ_LAST(LoadListTableFromJSON),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void loadMenuActionFromXML(const string &in)",  WRAP_MFN(CMenuMgr, loadMenuActionFromXML),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void loadMenuActionFromJSON(const string &in)", WRAP_MFN(CMenuMgr, loadMenuActionFromJSON), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void loadGroup(const string &in, bool doInit = true)", WRAP_MFN(CMenuMgr, loadGroup), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void initGroup(const string &in)",           WRAP_MFN(CMenuMgr, initGroup),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void freeGroup(const string &in)",           WRAP_MFN(CMenuMgr, freeGroup),        asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void update()",                              WRAP_MFN(CMenuMgr, update),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void transform()",                           WRAP_MFN(CMenuMgr, transform),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void render()",                              WRAP_MFN(CMenuMgr, render),           asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void activateMenu(string &in, string &in)", WRAP_MFN(CMenuMgr, activateMenu),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void activateTree(string &in)",             WRAP_MFN(CMenuMgr, activateTree),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void deactivateTree(string &in)",           WRAP_MFN(CMenuMgr, deactivateTree),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void transitionMenu(string &in)",           WRAP_MFN(CMenuMgr, transitionMenu),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void clearActiveTrees()",                   WRAP_MFN(CMenuMgr, clearActiveTrees), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "CMenu & getMenu(string &in)",               WRAP_MFN(CMenuMgr, getMenu),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "CMenu & getActiveMenu()",                   WRAP_MFN(CMenuMgr, getActiveMenu),    asCALL_GENERIC) );

        // There are no interface trees, so a showing menu is always a menu tree's
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "bool isActive()",                           WRAP_MFN(CMenuMgr, isActive),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "bool isMenuActive()",                       WRAP_MFN(CMenuMgr, isActive),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "bool isMenuItemActive()",                   WRAP_MFN(CMenuMgr, isMenuItemActive), asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void resetTransform()",                     WRAP_MFN(CMenuMgr, resetTransform),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void resetDynamicOffset()",                 WRAP_MFN(CMenuMgr, resetDynamicOffset), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenuMgr", "void allow(bool allow = true)",             WRAP_MFN(CMenuMgr, allow),            asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CMenuMgr MenuMgr", &CMenuMgr::Instance()) );
    }
}
