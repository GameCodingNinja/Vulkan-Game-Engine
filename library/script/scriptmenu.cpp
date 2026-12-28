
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
#include <utilities/genfunc.h>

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
    //  DESC: Get the menu's name as a string (for state event handling)
    //
    void GetName( asIScriptGeneric * pScriptGen )
    {
        CMenu * pMenu = static_cast<CMenu *>(pScriptGen->GetObject());
        new (pScriptGen->GetAddressOfReturnLocation()) std::string( pMenu->getName() );
    }

    //
    //  DESC: Dispatch a menu event that carries the menu itself, so only
    //        that menu and its tree handle it when several trees are active.
    //
    void DispatchEventForMenu( asIScriptGeneric * pScriptGen )
    {
        const int type = static_cast<int>(pScriptGen->GetArgDWord(0));
        const int code = static_cast<int>(pScriptGen->GetArgDWord(1));
        CMenu * pMenu = static_cast<CMenu *>(pScriptGen->GetArgObject(2));

        pScriptGen->SetReturnDWord( NGenFunc::DispatchEvent( type, code, pMenu ) );
    }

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
        Throw( pEngine->RegisterObjectMethod("CMenu", "string getName() const",              asFUNCTION(GetName),                           asCALL_GENERIC) );

        // Visible, position, rotation, and scale
        NScriptObject::Register( pEngine, "CMenu", false );

        // Transition end events with the menu that sent them
        Throw( pEngine->RegisterGlobalFunction("int DispatchEvent(int type, int code, CMenu @)", asFUNCTION(DispatchEventForMenu), asCALL_GENERIC) );
    }
}
