
//
//  FILE:  soundmanager.h
//  DESC:  Sound Manager class singleton — XML-driven group
//         loading, sound IDs, playlist IDs, bus routing
//

#ifndef __sound_manager_h__
#define __sound_manager_h__

// Game lib dependencies
#include <managers/managerbase.h>
#include <sound/sound.h>
#include <sound/playlist.h>
#include <sound/soundchannel.h>

// Standard lib dependencies
#include <map>
#include <string>

class CSoundMgr : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CSoundMgr & Instance()
    {
        static CSoundMgr soundMgr;
        return soundMgr;
    }

    // Initialize the mix engine
    void init();

    // Stop, free all sounds, and shut down the mix engine
    void cleanup();

    // Load all sounds of a specific group
    void loadGroup( const std::string & group );

    // Free a sound group. Throws while a playlist in another group uses it.
    void freeGroup( const std::string & group );

    // Stop a group: its running script playlists (and the sounds they hold,
    // in any group), its sounds, and its random and sequential playlists'
    // copies
    void stopGroup( const std::string & group );

    // Pause the playing looping sounds of a group, including its random and
    // sequential playlists' copies, such as when the pause menu opens;
    // one-shot sounds finish. The group's running script playlists freeze.
    // resumeLoopingSounds() resumes only those, unless they were stopped or
    // replayed since.
    void pauseLoopingSounds( const std::string & group );
    void resumeLoopingSounds( const std::string & group );

    // Is the group loaded?
    bool isGroupLoaded( const std::string & group ) const;

    // Find a loaded sound (not a playlist), or nullptr when there's none
    CSound * findSound( const std::string & group, const std::string & soundID );

    // Advance the running script playlists. Call once per frame.
    void update();

    // The calls below that take a group and sound ID check playlists first,
    // then individual sounds. On a playlist they act on the sound it played
    // last, except play(), which plays its next sound.

    // Play a sound, looping until stopped if loop is true.
    // See CSound::play() for resetVolume.
    void play( const std::string & group, const std::string & soundID, bool loop = false, bool resetVolume = false );

    // Pause a sound
    void pause( const std::string & group, const std::string & soundID );

    // Resume a sound
    void resume( const std::string & group, const std::string & soundID );

    // Stop a sound
    void stop( const std::string & group, const std::string & soundID );

    // Set/Get volume for a sound (0.0–1.0)
    void setVolume( const std::string & group, const std::string & soundID, float volume );
    float getVolume( const std::string & group, const std::string & soundID );

    // Fade a sound to the volume over time (ms). See CSound::fadeTo().
    void fadeTo( const std::string & group, const std::string & soundID, float volume, uint32_t time,
                 NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE );

    // Is a sound playing?
    bool isPlaying( const std::string & group, const std::string & soundID );

    // Is a sound paused?
    bool isPaused( const std::string & group, const std::string & soundID );

    // Crossfade from one sound to another over time (ms). The from sound
    // fades to 0 then does fromEndAction (ESND_FADE_PAUSE to resume it
    // later). The to sound starts, or resumes if paused, and fades to its
    // default volume; if it is still playing (such as fading out) it keeps
    // playing from where it is. Either can be nullptr (such as an empty
    // channel): the other just fades out or in.
    void crossfade( CSound * pFromSnd, CSound * pToSnd, uint32_t time,
                    NDefs::ESoundFadeEnd fromEndAction = NDefs::ESND_FADE_STOP, bool loop = true );

    // Get the named channel, adding it the first time
    CSoundChannel & getChannel( const std::string & channel );

    // Make the sound the channel's sound, crossfading from the one it has
    // over time (ms). That one fades to 0 then does fromEndAction. reset
    // starts the sound from the beginning. When the sound's type is turned
    // off, it only becomes the channel's sound (nothing plays or fades) and
    // the old sound gets volume 0, so it fades in when it comes back.
    void playOnChannel( const std::string & channel, CSound & sound, uint32_t time = 0,
                        NDefs::ESoundFadeEnd fromEndAction = NDefs::ESND_FADE_STOP, bool loop = true, bool reset = false );

    // Get/Set the channel's sound (nullptr when none). Set it when the game
    // plays the sound itself.
    CSound * getChannelSound( const std::string & channel ) const;
    void setChannelSound( const std::string & channel, CSound * pSound );

    // Forget the sounds saved in every channel (such as on a game restart),
    // or in one channel
    void clearChannelMemory();
    void clearChannelMemory( const std::string & channel );

    // Get a sound directly (checks playlists first)
    CSound & getSound( const std::string & group, const std::string & soundID );

    // Get a playlist directly
    CPlayList & getPlayList( const std::string & group, const std::string & playLstID );

    // Stop all playing sounds
    void stopAllSound();

    // Pause all playing sounds (for pause menus and window focus loss).
    // Script playlists stop advancing until resumeAll().
    void pauseAll();

    // Undo pauseAll(). Sounds the game paused meanwhile stay paused.
    void resumeAll();

    // Turn all sound on or off. Everything starts on. Sounds already playing
    // keep playing; new plays and resumes are blocked while off. Not saved
    // here; a game save file restores these switches.
    void setEnabled( bool enabled );
    bool isEnabled() const;

    // Turn one sound type on or off. Same rules as setEnabled().
    void setTypeEnabled( NDefs::EMixBus type, bool enabled );
    bool isTypeEnabled( NDefs::EMixBus type ) const;

    // Pause, resume, or stop every sound of one type
    void pauseType( NDefs::EMixBus type );
    void resumeType( NDefs::EMixBus type );
    void stopType( NDefs::EMixBus type );

    // Stream controls. These act on the music type.
    bool isStreamPlaying() const;
    bool isStreamPaused() const;
    void stopStream();
    void pauseStream();
    void resumeStream();

private:

    // Constructor
    CSoundMgr();

    // Destructor
    virtual ~CSoundMgr();

    // Load sounds from an XML file for a group
    void load( const std::string & group, const std::string & filePath );

    // Find a playlist, or nullptr when the ID isn't a playlist
    CPlayList * findPlayList( const std::string & group, const std::string & playLstID );

    // Forget a sound being freed in every channel and every script playlist
    void forgetSound( const CSound * pSound );

    // Get the sound a group and ID name: a playlist's sound played last, or
    // the individual sound
    CSound & getCurrentSound( const std::string & group, const std::string & soundID );

private:

    // Map containing a group of sound ID's
    std::map< const std::string, std::map< const std::string, CSound > > m_soundMapMap;

    // Map containing a group of play list ID's
    std::map< const std::string, std::map< const std::string, CPlayList > > m_playListMapMap;

    // Channels by name (such as "music"), each holding one sound at a time
    std::map< const std::string, CSoundChannel > m_channelMap;

    // Null members for safe returns
    CPlayList m_null_playLst;
    CSound m_null_sound;

    // Flag to indicate the audio was initialized
    bool m_initialized;

    // pauseAll() is in effect, so script playlists don't advance
    bool m_allPaused;

    // Sound on/off switches, for all sound and per type
    bool m_enabled;
    bool m_typeEnabled[NDefs::MIX_BUS_MAX];
};

#endif
