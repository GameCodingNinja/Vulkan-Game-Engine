
//
//  FILE:  scriptmenu.cpp
//  DESC:  CMenu AngelScript registration, with the Vulkan engine's
//         names. Register uiControl first.
//

// Physical component dependency
#include <script/scriptmenu.h>

// Game lib dependencies
#include <gui/menu.h>
#include <gui/uicontrol.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptobject.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptMenu
{
    //
    //  DESC: Wrappers. Controls go to scripts as their counted proxy.
    //
    NScriptObject::CObjectRef & GetControl( const std::string & name, CMenu & menu ) { return *menu.getPtrToControl( name )->getScriptRef(); }
    NScriptObject::CObjectRef * GetActiveControl( CMenu & menu )                   { return NScriptObject::ToRef( menu.getPtrToActiveControl() ); }

    //
    //  DESC: Register the class with AngelScript
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CMenu", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CMenu", "void setAlpha(float alpha)",          WRAP_MFN(CMenu, setAlpha),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "float getAlpha()",                    WRAP_MFN(CMenu, getAlpha),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "uiControl & getControl(string &in)",  WRAP_OBJ_LAST(GetControl),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "uiControl @ getActiveControl()",      WRAP_OBJ_LAST(GetActiveControl),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "bool isActive()",                     WRAP_MFN(CMenu, isActive),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "void activateFirstInactiveControl()", WRAP_MFN(CMenu, activateFirstInactiveControl), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CMenu", "void deactivateAllControls()",        WRAP_MFN(CMenu, deactivateAllControls),        asCALL_GENERIC) );

        // Visible, position, rotation, and scale
        NScriptObject::Register( pEngine, "CMenu", false );
    }
}
