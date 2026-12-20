
//
//  FILE:  scriptsound.cpp
//  DESC:  CSoundMgr, CSound, and CPlayList AngelScript
//         registration. Volumes are 0.0-1.0 and times are
//         milliseconds, as in the JavaScript engine.
//  NOTE: CSound and CPlayList references point into the sound
//        manager's group maps and die when their group is
//        freed, as they do in C++. A failing call becomes a
//        script exception through the script manager.
//

// Physical component dependency
#include <script/scriptsound.h>

// Game lib dependencies
#include <sound/sounddefs.h>
#include <sound/sound.h>
#include <sound/playlist.h>
#include <sound/soundmanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptSound
{
    // The sound enums are uint8_t and script enums are 32 bits, so these
    // wrappers take an int and cast it rather than read one byte of it.

    //
    //  DESC: CPlayList wrappers
    //
    void PlayListFadeTo( float volume, uint time, int endAction, CPlayList & rPlayList )
    {
        rPlayList.fadeTo( volume, time, static_cast<NDefs::ESoundFadeEnd>(endAction) );
    }

    //
    //  DESC: CSound wrappers
    //
    void SoundFadeTo( float volume, uint time, int endAction, CSound & rSound )
    {
        rSound.fadeTo( volume, time, static_cast<NDefs::ESoundFadeEnd>(endAction) );
    }

    //
    //  DESC: CSoundMgr wrappers
    //
    void LoadListTableFromXML( const std::string & filePath, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.LoadListTableFromXML( filePath );
    }

    void LoadListTableFromJSON( const std::string & filePath, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.LoadListTableFromJSON( filePath );
    }

    // The autowrapper takes at most four arguments, so these read theirs
    // straight from the generic call: references and strings by address,
    // handles by object, enums and uint by dword.
    void FadeTo( asIScriptGeneric * pScriptGen )
    {
        const std::string * pGroup = static_cast<const std::string *>(pScriptGen->GetArgAddress(0));
        const std::string * pSoundID = static_cast<const std::string *>(pScriptGen->GetArgAddress(1));
        const float volume = pScriptGen->GetArgFloat(2);
        const uint time = pScriptGen->GetArgDWord(3);
        const int endAction = static_cast<int>(pScriptGen->GetArgDWord(4));

        static_cast<CSoundMgr *>(pScriptGen->GetObject())->fadeTo(
            *pGroup, *pSoundID, volume, time, static_cast<NDefs::ESoundFadeEnd>(endAction) );
    }

    void PlayOnChannel( asIScriptGeneric * pScriptGen )
    {
        const std::string * pChannel = static_cast<const std::string *>(pScriptGen->GetArgAddress(0));
        CSound * pSound = static_cast<CSound *>(pScriptGen->GetArgAddress(1));
        const uint time = pScriptGen->GetArgDWord(2);
        const int fromEndAction = static_cast<int>(pScriptGen->GetArgDWord(3));
        const bool loop = pScriptGen->GetArgByte(4) != 0;
        const bool reset = pScriptGen->GetArgByte(5) != 0;

        static_cast<CSoundMgr *>(pScriptGen->GetObject())->playOnChannel(
            *pChannel, *pSound, time, static_cast<NDefs::ESoundFadeEnd>(fromEndAction), loop, reset );
    }

    void Crossfade( asIScriptGeneric * pScriptGen )
    {
        CSound * pFromSnd = static_cast<CSound *>(pScriptGen->GetArgObject(0));
        CSound * pToSnd = static_cast<CSound *>(pScriptGen->GetArgObject(1));
        const uint time = pScriptGen->GetArgDWord(2);
        const int fromEndAction = static_cast<int>(pScriptGen->GetArgDWord(3));
        const bool loop = pScriptGen->GetArgByte(4) != 0;

        static_cast<CSoundMgr *>(pScriptGen->GetObject())->crossfade(
            pFromSnd, pToSnd, time, static_cast<NDefs::ESoundFadeEnd>(fromEndAction), loop );
    }

    void SetTypeEnabled( int type, bool enabled, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.setTypeEnabled( static_cast<NDefs::EMixBus>(type), enabled );
    }

    bool IsTypeEnabled( int type, CSoundMgr & rSoundMgr )
    {
        return rSoundMgr.isTypeEnabled( static_cast<NDefs::EMixBus>(type) );
    }

    void PauseType( int type, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.pauseType( static_cast<NDefs::EMixBus>(type) );
    }

    void ResumeType( int type, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.resumeType( static_cast<NDefs::EMixBus>(type) );
    }

    void StopType( int type, CSoundMgr & rSoundMgr )
    {
        rSoundMgr.stopType( static_cast<NDefs::EMixBus>(type) );
    }

    //
    //  DESC: Register the sound enums in the NDefs namespace
    //
    void RegisterEnums( asIScriptEngine * pEngine )
    {
        using namespace NScriptGlobals; // Used for Throw

        Throw( pEngine->SetDefaultNamespace("NDefs") );

        Throw( pEngine->RegisterEnum("EMixBus") );
        Throw( pEngine->RegisterEnumValue("EMixBus", "MUSIC",   NDefs::MUSIC) );
        Throw( pEngine->RegisterEnumValue("EMixBus", "AMBIENT", NDefs::AMBIENT) );
        Throw( pEngine->RegisterEnumValue("EMixBus", "DIALOG",  NDefs::DIALOG) );
        Throw( pEngine->RegisterEnumValue("EMixBus", "EFFECT",  NDefs::EFFECT) );

        Throw( pEngine->RegisterEnum("ESoundFadeEnd") );
        Throw( pEngine->RegisterEnumValue("ESoundFadeEnd", "ESND_FADE_NONE",  NDefs::ESND_FADE_NONE) );
        Throw( pEngine->RegisterEnumValue("ESoundFadeEnd", "ESND_FADE_PAUSE", NDefs::ESND_FADE_PAUSE) );
        Throw( pEngine->RegisterEnumValue("ESoundFadeEnd", "ESND_FADE_STOP",  NDefs::ESND_FADE_STOP) );

        Throw( pEngine->SetDefaultNamespace("") );
    }

    //
    //  DESC: Register the classes with AngelScript. CGame owns init,
    //        cleanup, pauseAll, and resumeAll (window focus), so they
    //        aren't registered.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        RegisterEnums( pEngine );

        // Register type
        Throw( pEngine->RegisterObjectType("CPlayList", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CPlayList", "void play( bool loop = false, bool resetVolume = false )",                                  WRAP_MFN(CPlayList, play),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "void fadeTo( float, uint, NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE )",       WRAP_OBJ_LAST(PlayListFadeTo),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "void stop()",                                                                              WRAP_MFN(CPlayList, stop),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "void pause()",                                                                             WRAP_MFN(CPlayList, pause),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "void resume()",                                                                            WRAP_MFN(CPlayList, resume),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "void setVolume(float)",                                                                    WRAP_MFN(CPlayList, setVolume), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "float getVolume() const",                                                                  WRAP_MFN(CPlayList, getVolume), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "bool isPlaying() const",                                                                   WRAP_MFN(CPlayList, isPlaying), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CPlayList", "bool isPaused() const",                                                                    WRAP_MFN(CPlayList, isPaused),  asCALL_GENERIC) );

        // Register type
        Throw( pEngine->RegisterObjectType("CSound", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CSound", "void play( bool loop = false, bool resetVolume = false )",                                    WRAP_MFN(CSound, play),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void playOrResume( bool loop = false, bool resetVolume = false )",                            WRAP_MFN(CSound, playOrResume),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void fadeTo( float, uint, NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE )",         WRAP_OBJ_LAST(SoundFadeTo),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void stop()",                                                                                WRAP_MFN(CSound, stop),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void pause()",                                                                               WRAP_MFN(CSound, pause),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void resume()",                                                                              WRAP_MFN(CSound, resume),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "void setVolume(float)",                                                                      WRAP_MFN(CSound, setVolume),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "float getVolume() const",                                                                    WRAP_MFN(CSound, getVolume),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "float getDefaultVolume() const",                                                             WRAP_MFN(CSound, getDefaultVolume), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "bool isPlaying() const",                                                                     WRAP_MFN(CSound, isPlaying),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "bool isPaused() const",                                                                      WRAP_MFN(CSound, isPaused),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSound", "bool isLooping() const",                                                                     WRAP_MFN(CSound, isLooping),        asCALL_GENERIC) );

        // Register type
        Throw( pEngine->RegisterObjectType( "CSoundMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        // Groups
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void loadListTableFromXML(string &in)",   WRAP_OBJ_LAST(LoadListTableFromXML),          asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void loadListTableFromJSON(string &in)",  WRAP_OBJ_LAST(LoadListTableFromJSON),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void loadGroup(string &in)",            WRAP_MFN(CSoundMgr, loadGroup),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void freeGroup(string &in)",            WRAP_MFN(CSoundMgr, freeGroup),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isGroupLoaded(string &in) const",  WRAP_MFN(CSoundMgr, isGroupLoaded),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void stopGroup(string &in)",            WRAP_MFN(CSoundMgr, stopGroup),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void pauseLoopingSounds(string &in)",   WRAP_MFN(CSoundMgr, pauseLoopingSounds),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void resumeLoopingSounds(string &in)",  WRAP_MFN(CSoundMgr, resumeLoopingSounds),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void stopAllSound()",                   WRAP_MFN(CSoundMgr, stopAllSound),            asCALL_GENERIC) );

        // By group and ID. On a playlist ID they act on the sound it played last; play() plays its next one.
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void play(string &in, string &in, bool loop = false, bool resetVolume = false)",                      WRAP_MFN(CSoundMgr, play),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void pause(string &in, string &in)",                                                                 WRAP_MFN(CSoundMgr, pause),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void resume(string &in, string &in)",                                                                WRAP_MFN(CSoundMgr, resume),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void stop(string &in, string &in)",                                                                  WRAP_MFN(CSoundMgr, stop),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void setVolume(string &in, string &in, float)",                                                      WRAP_MFN(CSoundMgr, setVolume), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "float getVolume(string &in, string &in) const",                                                      WRAP_MFN(CSoundMgr, getVolume), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void fadeTo(string &in, string &in, float, uint, NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE)", asFUNCTION(FadeTo),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isPlaying(string &in, string &in) const",                                                       WRAP_MFN(CSoundMgr, isPlaying), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isPaused(string &in, string &in) const",                                                        WRAP_MFN(CSoundMgr, isPaused),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "CSound & getSound(string &in, string &in)",                                                          WRAP_MFN(CSoundMgr, getSound),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "CPlayList & getPlayList(string &in, string &in)",                                                    WRAP_MFN(CSoundMgr, getPlayList), asCALL_GENERIC) );

        // Channels
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void playOnChannel(string &in, CSound &, uint time = 0, NDefs::ESoundFadeEnd fromEndAction = NDefs::ESND_FADE_STOP, bool loop = true, bool reset = false)", asFUNCTION(PlayOnChannel), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "CSound @ getChannelSound(string &in) const",                                                         WRAP_MFN(CSoundMgr, getChannelSound), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void setChannelSound(string &in, CSound @)",                                                         WRAP_MFN(CSoundMgr, setChannelSound), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void clearChannelMemory()",                                                                          WRAP_MFN_PR(CSoundMgr, clearChannelMemory, (), void),                      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void clearChannelMemory(string &in)",                                                                WRAP_MFN_PR(CSoundMgr, clearChannelMemory, (const std::string &), void),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void crossfade(CSound @, CSound @, uint, NDefs::ESoundFadeEnd fromEndAction = NDefs::ESND_FADE_STOP, bool loop = true)", asFUNCTION(Crossfade), asCALL_GENERIC) );

        // Switches and global control
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void setEnabled(bool)",                           WRAP_MFN(CSoundMgr, setEnabled),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isEnabled() const",                          WRAP_MFN(CSoundMgr, isEnabled),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void setTypeEnabled(NDefs::EMixBus, bool)",       WRAP_OBJ_LAST(SetTypeEnabled),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isTypeEnabled(NDefs::EMixBus) const",        WRAP_OBJ_LAST(IsTypeEnabled),         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void pauseType(NDefs::EMixBus)",                  WRAP_OBJ_LAST(PauseType),             asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void resumeType(NDefs::EMixBus)",                 WRAP_OBJ_LAST(ResumeType),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void stopType(NDefs::EMixBus)",                   WRAP_OBJ_LAST(StopType),              asCALL_GENERIC) );

        // Music stream
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isStreamPlaying() const",                    WRAP_MFN(CSoundMgr, isStreamPlaying), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "bool isStreamPaused() const",                     WRAP_MFN(CSoundMgr, isStreamPaused),  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void stopStream()",                               WRAP_MFN(CSoundMgr, stopStream),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void pauseStream()",                              WRAP_MFN(CSoundMgr, pauseStream),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CSoundMgr", "void resumeStream()",                             WRAP_MFN(CSoundMgr, resumeStream),    asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CSoundMgr SoundMgr", &CSoundMgr::Instance()) );
    }
}
