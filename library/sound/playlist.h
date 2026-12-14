
//
//  FILE:  playlist.h
//  DESC:  Play list class — sequential or random playback
//         of a collection of sounds with anti-repeat shuffle,
//         or a timed script of steps (together/inOrder)
//

#ifndef __playlist_h__
#define __playlist_h__

// Game lib dependencies
#include <sound/sound.h>

// Standard lib dependencies
#include <vector>
#include <set>
#include <string>
#include <cstdint>

// Forward declaration(s)
struct XMLNode;
class CSoundChannel;

class CPlayList
{
public:

    enum EPlayListType
    {
        EST_NULL = 0,
        EST_RANDOM,         // Each play picks one sound at random
        EST_SEQUENTIAL,     // Each play picks the next sound
        EST_TOGETHER,       // Each play runs the steps as a script, timed from the play
        EST_IN_ORDER        // Each play runs the steps as a script, one after another
    };

    CPlayList( const CPlayList & playLst ) = default;
    CPlayList();
    ~CPlayList();

    // Load the playlist from an XML <playList> node in a group. Its sounds
    // come from that group or the group a step names, which must already be
    // loaded. Context names the file and id in load error messages.
    void loadFromXML( const XMLNode & xmlNode, const std::string & context, const std::string & group );

    // Does the playlist run a script (together/inOrder)?
    bool isScript() const;

    // Run the script for the time passed (ms). Returns true when it's done.
    // CSoundMgr::update() calls it every frame while the script runs.
    bool update( float elapsedTime );

    // Is the script running (frozen counts)?
    bool isRunning() const { return m_running; }

    // Does the playlist use sounds from this group, other than its own?
    bool usesGroup( const std::string & group ) const;

    // Forget a sound being freed. A script step can act on a sound from any
    // group that it took off or restored to a channel.
    void forget( const CSound * pSound );

    // Get the next sound in the playlist. A script has none and throws.
    CSound & getSound();

    // Get the sound played last. A script has none and throws.
    CSound & getCurrentSound();

    // Get the playlist's sounds (copies of the group's sounds)
    std::vector<CSound> & getSounds() { return m_soundVec; }

    // Play the next sound in the playlist, looping until stopped if loop is
    // true. See CSound::play() for resetVolume. A script starts over, even
    // while running (sounds it started keep playing); loop and resetVolume
    // don't apply to it.
    void play( bool loop = false, bool resetVolume = false );

    // Fade the sound played last. See CSound::fadeTo(). A script throws.
    void fadeTo( float volume, uint32_t time, NDefs::ESoundFadeEnd endAction = NDefs::ESND_FADE_NONE );

    // Stop the current sound. A script stops running and stops the sounds
    // it holds (see isHeld()).
    void stop();

    // Pause the current sound. A script freezes: its clock stops, and the
    // sounds it holds that are playing pause and hold their fades, except
    // those fading out to a pause or stop.
    void pause();

    // Resume the current sound. A frozen script continues and resumes the
    // sounds it paused, unless they were stopped or replayed since.
    void resume();

    // Set/Get volume on the current sound (0.0–1.0). A script throws.
    void setVolume( float volume );
    float getVolume();

    // Is the current sound playing? A script plays until it's done.
    bool isPlaying();

    // Is the current sound paused? A script is paused while frozen.
    bool isPaused();

private:

    // Script step types
    enum EStepType : uint8_t
    {
        ESTEP_SOUND,
        ESTEP_FADE,
        ESTEP_STOP
    };

    // The forms of a <sound> step: a plain sound, or on a channel: a sound
    // coming in (id), the saved sound coming back in (restoreTo), or the
    // channel's sound going out (neither)
    enum ESoundForm : uint8_t
    {
        ESOUND_PLAIN,
        ESOUND_IN,
        ESOUND_RESTORE,
        ESOUND_OUT
    };

    // A volume of "default" means the sound's defaultVolume. KEEP_VOLUME
    // leaves the volume as it is (a restoreTo step without volume).
    static constexpr float DEFAULT_VOLUME = -1.0f;
    static constexpr float KEEP_VOLUME = -2.0f;

    // A <fade> point in a <sound> step, timed from when the step started
    struct SFadePoint
    {
        float delay = 0.0f;
        float to = 0.0f;
        uint32_t duration = 0;
        NDefs::ESoundFadeEnd end = NDefs::ESND_FADE_NONE;
    };

    // A script step. Times are in ms.
    struct SStep
    {
        EStepType type = ESTEP_SOUND;
        ESoundForm form = ESOUND_PLAIN;
        CSound * pSound = nullptr;          // The sound the XML names
        CSound * pTarget = nullptr;         // The sound the running step acts on
        CSoundChannel * pChannel = nullptr;
        std::string rememberAs;
        std::string restoreTo;
        float delay = 0.0f;
        float hold = -1.0f;                 // inOrder: start the next step this long after this one
        bool loop = false;
        bool reset = false;
        float volume = DEFAULT_VOLUME;
        float to = 0.0f;                    // <fade> step
        uint32_t duration = 0;              // <fade> step
        NDefs::ESoundFadeEnd end = NDefs::ESND_FADE_NONE;   // <fade> step
        std::vector<SFadePoint> fadeVec;
        size_t fadeIndex = 0;               // The next fade point to start
        uint32_t fadeId = 0;                // The target's fade id when this step last faded it
        float startTime = 0.0f;
        bool started = false;
        bool frozenPaused = false;          // Paused by pause(), for resume()
    };

    // Load a script step
    SStep loadStep( const XMLNode & xmlNode, const std::string & context );

    // Find the sound a playlist element names, in its group or the
    // playlist's group
    CSound * findSound( const XMLNode & xmlNode, const std::string & context );

    // Start the steps and fade points that are due. Returns true when the
    // script is done: every step started and no sound held.
    bool advance();

    // Is the playlist holding the step's sound? Its fade points run, and it
    // freezes, resumes, and stops with the playlist, while a plain sound
    // plays or is paused; a sound that came in on a channel is still the
    // channel's sound; a sound taken off a channel has fade points left or
    // its last fade is still running (not replaced by another fade).
    bool isHeld( const SStep & step ) const;

    // Start a script step
    void startStep( SStep & step );

    // Shuffle the playlist with anti-repeat logic
    void shuffle();

private:

    // The playlist's id and group, and the other groups its sounds come from
    std::string m_id;
    std::string m_group;
    std::set<std::string> m_groupRefSet;

    // Script steps (together/inOrder)
    std::vector<SStep> m_stepVec;

    // Script run state
    bool m_running;
    bool m_frozen;
    float m_time;               // ms since the play started
    size_t m_startedCount;      // together: steps started
    size_t m_stepIndex;         // inOrder: the next step to start
    float m_nextTime;           // inOrder: when the next step can start (before its delay); -1 = when the last sound ends

    // Counter for tracking position in the list
    int16_t m_counter;

    // Index in m_soundVec of the sound played last
    int16_t m_current;

    // Playlist type — random or sequential
    EPlayListType m_type;

    // Vector of sounds (copies from the sound map). They never move after
    // loading, so pointers to them (such as a channel's sound) stay valid.
    std::vector<CSound> m_soundVec;

    // The order to play m_soundVec in; a random playlist shuffles this
    std::vector<uint16_t> m_orderVec;

    // Null sound for empty playlists
    static CSound m_null_Sound;
};

#endif
