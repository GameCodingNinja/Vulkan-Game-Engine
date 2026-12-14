
//
//  FILE:  sound.h
//  DESC:  Class to hold the sound data and playback state
//

#ifndef __sound_h__
#define __sound_h__

// Game lib dependencies
#include <sound/sounddefs.h>
#include <sound/istreamdecoder.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

// Forward declaration(s)
struct XMLNode;
struct SWavData;

class CSound
{
public:

    enum ESoundType
    {
        EST_NULL = 0,
        EST_LOADED,
        EST_STREAM,
    };

    CSound();
    CSound( const CSound & sound );
    ~CSound();

    // Assigning would copy or drop voice handles of a playing sound
    CSound & operator = ( const CSound & ) = delete;

    // Load the sound from an XML <load> node. Context names the file and id
    // in load error messages. Plays the sound if playOnLoad is set.
    void loadFromXML( const XMLNode & xmlNode, const std::string & context );

    // Play the sound on a free voice, or replace the oldest play when all
    // voices are busy, looping until stopped if loop is true. A looping play
    // plays alone, and any play first stops a paused or looping play. Each
    // play picks its random pitch and volume. Nothing starts while the
    // sound's type, or all sound, is turned off. Playing cancels a running
    // fade and keeps the volume it reached, unless resetVolume starts the
    // play at the default volume (a fade-out leaves the volume at 0).
    void play( bool loop = false, bool resetVolume = false );

    // Resume if paused, else play
    void playOrResume( bool loop = false, bool resetVolume = false );

    // Fade from the current volume to the volume (0.0–1.0) over time (ms)
    // on the audio thread, then do endAction. Replaces a running fade;
    // play(), stop(), and setVolume() cancel it. A voice paused mid-fade
    // holds the fade until resumed; a voice already paused when fadeTo() is
    // called takes the result (and end action) at once.
    void fadeTo( float volume, uint32_t time, NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE );

    // Stop a running fade, keeping the volume it reached
    void cancelFade();

    // Is a fade running? Counts the fades started, to tell whose fade runs.
    // Get the end action of the last fade started.
    bool isFading() const;
    uint32_t getFadeId() const { return m_fadeId; }
    NDefs::ESoundFadeEnd getFadeEnd() const { return m_fadeEnd; }

    // Pause the sound if it's playing a loop, and remember it for
    // resumeLooping(). One-shot plays are left to finish.
    void pauseLooping();

    // Resume the sound if pauseLooping() paused it and it wasn't stopped,
    // replayed, or paused by the game since
    void resumeLooping();

    // Stop every voice. Cancels a running fade.
    void stop();

    // Pause every voice
    void pause();

    // Resume every paused voice. Does nothing while its type is turned off.
    void resume();

    // Are this sound's type and all sound switched on in CSoundMgr?
    bool isTypeEnabled() const;

    // Set/Get the volume (0.0–1.0). Setting it cancels a running fade;
    // getting it during a fade returns where the fade is now.
    void setVolume( float volume );
    float getVolume() const;

    // Get the volume set by defaultVolume in XML (0.0–1.0)
    float getDefaultVolume() const;

    // Is any voice playing?
    bool isPlaying() const;

    // Is any voice paused?
    bool isPaused() const;

    // Is any voice playing a loop?
    bool isLooping() const;

    // Free the sound data and stop playback
    void free();

    // Get the bus this sound plays on
    NDefs::EMixBus getBus() const { return m_bus; }

    // Equality/inequality operators (compare by shared data pointer)
    bool operator == ( const CSound & sound ) const;
    bool operator != ( const CSound & sound ) const;

private:

    // Sound type — loaded or stream
    ESoundType m_type;

    // Which mix bus this sound plays on, set by the XML "type" attribute
    NDefs::EMixBus m_bus;

    // Shared ownership of PCM data (copies share the same data)
    std::shared_ptr<SWavData> m_spWavData;

    // A stream's compressed file bytes, decoded as it plays (copies share
    // the same data), and the file name for error messages
    CStreamData m_spStreamData;
    std::string m_file;

    // One play of the sound. Plays overlap up to maxVoices.
    struct SVoice
    {
        SSoundHandle handle;        // Mixer channel the play is on
        float volume = 1.0f;        // Random volume picked for the play (0.0–1.0)
        bool loop = false;          // The play loops until stopped
        uint64_t playOrder = 0;     // Larger is newer; the oldest play is replaced first
    };

    // The voices that play the sound (maxVoices in XML, default 1)
    std::vector<SVoice> m_voices;

    // Counts plays, to order the voices
    uint64_t m_playCount;

    // Counts the fades started, and the end action of the last one
    uint32_t m_fadeId;
    NDefs::ESoundFadeEnd m_fadeEnd;

    // Paused by pauseLooping()
    bool m_loopPaused;

    // Each play's random pitch, up or down by up to this many cents
    // (100 cents = 1 semitone), and random volume, quieter by up to this fraction
    float m_pitchRange;
    float m_volumeRange;

    // Normal volume of the sound (0.0–1.0)
    float m_defaultVolume;

    // Current volume of the sound (0.0–1.0)
    float m_volume;
};

#endif
