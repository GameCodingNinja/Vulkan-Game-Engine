
//
//  FILE:  scriptsettings.cpp
//  DESC:  CSettings AngelScript registration
//

// Physical component dependency
#include <script/scriptsettings.h>

// Game lib dependencies
#include <utilities/settings.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptSettings
{
    //
    //  DESC: Register the class with AngelScript. Register CSize first.
    //        Scripts can change only the player's choices (full screen,
    //        resolution, dead zone, and sound switches), which saveSettings()
    //        writes to the save file, never to settings.cfg.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // Register type
        Throw( pEngine->RegisterObjectType( "CSettings", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getSize()",              WRAP_MFN(CSettings, getSize),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getDeviceSize()",       WRAP_MFN(CSettings, getDeviceSize),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getSizeHalf()",          WRAP_MFN(CSettings, getSizeHalf),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getDeviceSizeHalf()",   WRAP_MFN(CSettings, getDeviceSizeHalf),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getScreenAspectRatio()", WRAP_MFN(CSettings, getScreenAspectRatio), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getOrthoAspectRatio()",  WRAP_MFN(CSettings, getOrthoAspectRatio),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getVSync()",                      WRAP_MFN(CSettings, getVSync),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getFullScreen()",                 WRAP_MFN(CSettings, getFullScreen),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setFullScreen(bool)",             WRAP_MFN(CSettings, setFullScreen),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "const CSize & getResolution()",        WRAP_MFN(CSettings, getResolution),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "int getGamePadStickDeadZone()",        WRAP_MFN(CSettings, getGamePadStickDeadZone), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setGamePadStickDeadZone(int)",    WRAP_MFN(CSettings, setGamePadStickDeadZone), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getSoundEnabled()",               WRAP_MFN(CSettings, getSoundEnabled),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setSoundEnabled(bool)",           WRAP_MFN(CSettings, setSoundEnabled),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getSoundMusicEnabled()",          WRAP_MFN(CSettings, getSoundMusicEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setSoundMusicEnabled(bool)",      WRAP_MFN(CSettings, setSoundMusicEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getSoundAmbientEnabled()",        WRAP_MFN(CSettings, getSoundAmbientEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setSoundAmbientEnabled(bool)",    WRAP_MFN(CSettings, setSoundAmbientEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getSoundDialogEnabled()",         WRAP_MFN(CSettings, getSoundDialogEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setSoundDialogEnabled(bool)",     WRAP_MFN(CSettings, setSoundDialogEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "bool getSoundEffectEnabled()",         WRAP_MFN(CSettings, getSoundEffectEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void setSoundEffectEnabled(bool)",     WRAP_MFN(CSettings, setSoundEffectEnabled), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSettings", "void saveSettings()",                  WRAP_MFN(CSettings, saveSettings),         asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CSettings Settings", &CSettings::Instance()) );
    }
}
