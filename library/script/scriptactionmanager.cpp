
//
//  FILE:  scriptactionmanager.cpp
//  DESC:  CActionMgr AngelScript registration
//

// Physical component dependency
#include <script/scriptactionmanager.h>

// Game lib dependencies
#include <managers/actionmanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptActionManager
{
    //
    //  DESC: Wrappers that take the device as an int (NDeviceId in defs.as)
    //
    std::string GetDeviceActionStr( int deviceId, const std::string & actionName, bool & configurable, CActionMgr & actionMgr )
    {
        return actionMgr.getDeviceActionStr( NDefs::EDeviceId(deviceId), actionName, configurable );
    }

    // A generic call: the autowrapper takes at most four arguments
    void ResetAction( asIScriptGeneric * pScriptGen )
    {
        const int deviceId = static_cast<int>(pScriptGen->GetArgDWord(0));
        const std::string * pActionName = static_cast<const std::string *>(pScriptGen->GetArgAddress(1));
        const int keyCode = static_cast<int>(pScriptGen->GetArgDWord(2));
        std::string * pUnboundAction = static_cast<std::string *>(pScriptGen->GetArgAddress(3));
        bool * pConfigurable = static_cast<bool *>(pScriptGen->GetArgAddress(4));

        const std::string componentId = static_cast<CActionMgr *>(pScriptGen->GetObject())->resetAction(
            NDefs::EDeviceId(deviceId), *pActionName, keyCode, *pUnboundAction, *pConfigurable );

        new(pScriptGen->GetAddressOfReturnLocation()) std::string( componentId );
    }

    //
    //  DESC: Register the class with AngelScript: the calls the key binding
    //        menu uses, plus the last device and stick positions. Events
    //        reach scripts through the control event script, not the Vulkan
    //        engine's event queue calls.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CActionMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void loadFromFile(const string &in)",                  WRAP_MFN(CActionMgr, loadFromFile),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void enableAction(bool value = true)",                 WRAP_MFN(CActionMgr, enableAction),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool isAction()",                                      WRAP_MFN(CActionMgr, isAction),                  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "string getDeviceActionStr(int, string &in, bool &out)", WRAP_OBJ_LAST(GetDeviceActionStr),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "string resetAction(int, string &in, int, string &out, bool &out)",  asFUNCTION(ResetAction),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void saveToFile()",                                    WRAP_MFN(CActionMgr, saveToFile),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void resetKeyBindingsToDefault()",                     WRAP_MFN(CActionMgr, resetKeyBindingsToDefault), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceKeyboard()",                         WRAP_MFN(CActionMgr, wasLastDeviceKeyboard),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceMouse()",                            WRAP_MFN(CActionMgr, wasLastDeviceMouse),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceGamepad()",                          WRAP_MFN(CActionMgr, wasLastDeviceGamepad),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getControllerPosLeft()",                WRAP_MFN(CActionMgr, getControllerPosLeft),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getControllerPosRight()",               WRAP_MFN(CActionMgr, getControllerPosRight),     asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CActionMgr ActionMgr", &CActionMgr::Instance()) );
    }
}
