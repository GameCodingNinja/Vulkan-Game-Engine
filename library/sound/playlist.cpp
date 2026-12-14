
//
//  FILE:  playlist.cpp
//  DESC:  Play list class — sequential or random playback
//         of a collection of sounds with anti-repeat shuffle,
//         or a timed script of steps (together/inOrder)
//

// Physical component dependency
#include <sound/playlist.h>

// Game lib dependencies
#include <sound/soundmanager.h>
#include <sound/soundchannel.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <random>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <limits>

CSound CPlayList::m_null_Sound;

namespace
{
    constexpr float NO_MAX = std::numeric_limits<float>::max();

    // Throw a playlist load error
    [[noreturn]] void throwLoadError( const std::string & msg, const std::string & context )
    {
        throw NExcept::CCriticalException( "Playlist Load Error!",
            NGenFunc::FormatString( "%s (%s).", msg, context ) );
    }

    // Throw if this form of an element has an attribute it doesn't take
    void checkNotAttributes( const XMLNode & xmlNode, std::initializer_list<const char *> notAllowed,
                             const char * what, const std::string & context )
    {
        for( const char * name : notAllowed )
        {
            if( xmlNode.isAttributeSet( name ) )
                throwLoadError( NGenFunc::FormatString( "Playlist %s doesn't take %s", what, name ), context );
        }
    }

    // Get a number attribute within [minValue, maxValue], or the default
    // when it's not set. A required attribute throws when it's not set.
    float loadNumber( const XMLNode & xmlNode, const char * name, float defaultValue, float minValue, float maxValue,
                      bool required, const std::string & context )
    {
        if( required && !xmlNode.isAttributeSet( name ) )
            throwLoadError( NGenFunc::FormatString( "Playlist <%s> needs a %s attribute", xmlNode.getName(), name ), context );

        return NParseHelper::loadFloat( xmlNode, name, defaultValue, minValue, maxValue, context );
    }

    // Get a volume attribute: 0 to 1, or "default" for the sound's defaultVolume
    float loadVolume( const XMLNode & xmlNode, const char * name, float defaultValue, float defaultMarker,
                      bool required, const std::string & context )
    {
        float volume = defaultMarker;

        if( !xmlNode.isAttributeSet( name ) || (std::strcmp( xmlNode.getAttribute( name ), "default" ) != 0) )
            volume = loadNumber( xmlNode, name, defaultValue, 0.0f, 1.0f, required, context );

        return volume;
    }

    // Get a fade end action: none, pause, or stop
    NDefs::ESoundFadeEnd loadEndAction( const XMLNode & xmlNode, const char * name, const std::string & context )
    {
        NDefs::ESoundFadeEnd end = NDefs::ESND_FADE_NONE;

        if( xmlNode.isAttributeSet( name ) )
        {
            const char * value = xmlNode.getAttribute( name );

            if( std::strcmp( value, "none" ) == 0 )
                end = NDefs::ESND_FADE_NONE;
            else if( std::strcmp( value, "pause" ) == 0 )
                end = NDefs::ESND_FADE_PAUSE;
            else if( std::strcmp( value, "stop" ) == 0 )
                end = NDefs::ESND_FADE_STOP;
            else
                throwLoadError( NGenFunc::FormatString( "Playlist <%s> %s must be none, pause, or stop, not \"%s\"",
                    xmlNode.getName(), name, value ), context );
        }

        return end;
    }
}


//
//  DESC: Constructor
//
CPlayList::CPlayList() :
    m_running( false ),
    m_frozen( false ),
    m_time( 0.0f ),
    m_startedCount( 0 ),
    m_stepIndex( 0 ),
    m_nextTime( 0.0f ),
    m_counter( 0 ),
    m_current( 0 ),
    m_type( EST_NULL )
{
}


//
//  DESC: Destructor
//
CPlayList::~CPlayList()
{
}


//
//  DESC: Load the playlist from an XML node
//
void CPlayList::loadFromXML( const XMLNode & xmlNode, const std::string & context, const std::string & group )
{
    m_group = group;
    m_id = xmlNode.isAttributeSet( "id" ) ? xmlNode.getAttribute( "id" ) : "";

    NParseHelper::checkAttributes( xmlNode, { "id", "playtype" }, context );

    const char * playType = xmlNode.isAttributeSet( "playtype" ) ? xmlNode.getAttribute( "playtype" ) : "";

    if( std::strcmp( playType, "random" ) == 0 )
        m_type = EST_RANDOM;
    else if( std::strcmp( playType, "sequential" ) == 0 )
        m_type = EST_SEQUENTIAL;
    else if( std::strcmp( playType, "together" ) == 0 )
        m_type = EST_TOGETHER;
    else if( std::strcmp( playType, "inOrder" ) == 0 )
        m_type = EST_IN_ORDER;
    else
        throwLoadError( NGenFunc::FormatString(
            "Playlist playtype must be random, sequential, together, or inOrder, not \"%s\"", playType ), context );

    if( xmlNode.nChildNode() == 0 )
        throwLoadError( "Playlist has no sounds", context );

    for( int i = 0; i < xmlNode.nChildNode(); ++i )
    {
        const XMLNode childNode = xmlNode.getChildNode( i );

        if( isScript() )
        {
            m_stepVec.push_back( loadStep( childNode, context ) );
        }
        else
        {
            if( std::strcmp( childNode.getName(), "sound" ) != 0 )
                throwLoadError( NGenFunc::FormatString( "A %s playlist only lists <sound> elements, not <%s>",
                    playType, childNode.getName() ), context );

            NParseHelper::checkAttributes( childNode, { "id", "group" }, context );

            // Copy the sound to the playlist
            m_soundVec.push_back( *findSound( childNode, context ) );
            m_orderVec.push_back( static_cast<uint16_t>( m_orderVec.size() ) );
        }
    }
}


//
//  DESC: Load a script step. Times are in ms. Each <sound> acts on one
//        sound:
//        <sound id group loop reset volume delay hold> plays a sound,
//            starting at the volume ("default" by default). reset stops
//            it first, so it starts from the beginning.
//        On a channel (holds one sound at a time, such as "music"):
//        <sound channel id group loop reset volume delay hold> plays the
//            sound like above and makes it the channel's sound.
//        <sound channel restoreTo loop reset volume delay hold> does the
//            same with the sound saved under the restoreTo name (a paused
//            one resumes where it was), at the volume it was left at
//            unless volume is given. The name is cleared.
//        <sound channel rememberAs delay hold> takes the channel's sound
//            off the channel, saving it under the rememberAs name first.
//            Its <fade> points act on that sound.
//        A <sound> can hold <fade delay to duration end/> points: delay ms
//            after the step starts, fade to the volume (0..1 or
//            "default") over duration ms, then end (none, pause, stop).
//        <fade id group to duration end delay hold> fades a sound.
//        <stop id group delay hold> stops a sound.
//        delay: wait before the step starts (together: from the play;
//            inOrder: after the step before it).
//        hold (inOrder): start the next step this long after this one,
//            instead of when its sound ends.
//
CPlayList::SStep CPlayList::loadStep( const XMLNode & xmlNode, const std::string & context )
{
    SStep step;
    const char * tag = xmlNode.getName();

    if( std::strcmp( tag, "sound" ) == 0 )
    {
        NParseHelper::checkAttributes( xmlNode,
            { "id", "group", "channel", "restoreTo", "rememberAs", "loop", "reset", "volume", "delay", "hold" }, context );

        const bool hasChannel = xmlNode.isAttributeSet( "channel" );
        const bool hasId = xmlNode.isAttributeSet( "id" );
        const bool hasRestoreTo = xmlNode.isAttributeSet( "restoreTo" );
        step.restoreTo = hasRestoreTo ? xmlNode.getAttribute( "restoreTo" ) : "";
        step.rememberAs = xmlNode.isAttributeSet( "rememberAs" ) ? xmlNode.getAttribute( "rememberAs" ) : "";

        if( !hasChannel )
        {
            step.form = ESOUND_PLAIN;
            checkNotAttributes( xmlNode, { "restoreTo", "rememberAs" }, "<sound> without a channel", context );
        }
        else if( hasId && hasRestoreTo )
        {
            throwLoadError( "A playlist channel <sound> takes an id or a restoreTo name, not both", context );
        }
        else if( hasId )
        {
            step.form = ESOUND_IN;
            checkNotAttributes( xmlNode, { "rememberAs" }, "channel <sound> with an id", context );
        }
        else if( hasRestoreTo )
        {
            step.form = ESOUND_RESTORE;
            checkNotAttributes( xmlNode, { "group", "rememberAs" }, "channel <sound restoreTo>", context );
        }
        else
        {
            step.form = ESOUND_OUT;
            checkNotAttributes( xmlNode, { "group", "loop", "reset", "volume" },
                "channel <sound> taking the channel's sound off (no id or restoreTo)", context );
        }

        if( (step.form == ESOUND_PLAIN) || (step.form == ESOUND_IN) )
            step.pSound = findSound( xmlNode, context );

        // Get the channel and register its names now, so saving during the
        // game adds nothing to the maps
        if( hasChannel )
        {
            step.pChannel = &CSoundMgr::Instance().getChannel( xmlNode.getAttribute( "channel" ) );

            if( !step.rememberAs.empty() )
                step.pChannel->registerName( step.rememberAs );

            if( !step.restoreTo.empty() )
                step.pChannel->registerName( step.restoreTo );
        }

        step.loop = NParseHelper::loadBool( xmlNode, "loop", false, context );
        step.reset = NParseHelper::loadBool( xmlNode, "reset", false, context );
        step.volume = loadVolume( xmlNode, "volume", (step.form == ESOUND_RESTORE) ? KEEP_VOLUME : DEFAULT_VOLUME,
                                  DEFAULT_VOLUME, false, context );

        for( int i = 0; i < xmlNode.nChildNode(); ++i )
        {
            const XMLNode fadeNode = xmlNode.getChildNode( i );

            if( std::strcmp( fadeNode.getName(), "fade" ) != 0 )
                throwLoadError( NGenFunc::FormatString( "A playlist <sound> can only hold <fade> points, not <%s>",
                    fadeNode.getName() ), context );

            NParseHelper::checkAttributes( fadeNode, { "delay", "to", "duration", "end" }, context );

            SFadePoint fade;
            fade.delay = loadNumber( fadeNode, "delay", 0.0f, 0.0f, NO_MAX, false, context );
            fade.to = loadVolume( fadeNode, "to", 0.0f, DEFAULT_VOLUME, true, context );
            fade.duration = static_cast<uint32_t>( loadNumber( fadeNode, "duration", 0.0f, 0.0f, NO_MAX, false, context ) );
            fade.end = loadEndAction( fadeNode, "end", context );
            step.fadeVec.push_back( fade );
        }

        std::stable_sort( step.fadeVec.begin(), step.fadeVec.end(),
            []( const SFadePoint & a, const SFadePoint & b ) { return a.delay < b.delay; } );
    }
    else
    {
        if( xmlNode.nChildNode() > 0 )
            throwLoadError( NGenFunc::FormatString( "A playlist <%s> step can't hold elements", tag ), context );

        if( std::strcmp( tag, "fade" ) == 0 )
        {
            NParseHelper::checkAttributes( xmlNode, { "id", "group", "to", "duration", "end", "delay", "hold" }, context );
            step.type = ESTEP_FADE;
            step.pSound = findSound( xmlNode, context );
            step.to = loadVolume( xmlNode, "to", 0.0f, DEFAULT_VOLUME, true, context );
            step.duration = static_cast<uint32_t>( loadNumber( xmlNode, "duration", 0.0f, 0.0f, NO_MAX, false, context ) );
            step.end = loadEndAction( xmlNode, "end", context );
        }
        else if( std::strcmp( tag, "stop" ) == 0 )
        {
            NParseHelper::checkAttributes( xmlNode, { "id", "group", "delay", "hold" }, context );
            step.type = ESTEP_STOP;
            step.pSound = findSound( xmlNode, context );
        }
        else
        {
            throwLoadError( NGenFunc::FormatString( "Unknown playlist step <%s>", tag ), context );
        }
    }

    step.delay = loadNumber( xmlNode, "delay", 0.0f, 0.0f, NO_MAX, false, context );

    if( xmlNode.isAttributeSet( "hold" ) && (m_type != EST_IN_ORDER) )
        throwLoadError( "hold only works in an inOrder playlist", context );

    step.hold = loadNumber( xmlNode, "hold", -1.0f, 0.0f, NO_MAX, false, context );

    return step;
}


//
//  DESC: Find the sound a playlist element names, in its group or the
//        playlist's group. The group has to be loaded already.
//
CSound * CPlayList::findSound( const XMLNode & xmlNode, const std::string & context )
{
    if( !xmlNode.isAttributeSet( "id" ) || (xmlNode.getAttribute( "id" )[0] == '\0') )
        throwLoadError( NGenFunc::FormatString( "Playlist <%s> needs a sound id", xmlNode.getName() ), context );

    const std::string id = xmlNode.getAttribute( "id" );
    const std::string group = xmlNode.isAttributeSet( "group" ) ? xmlNode.getAttribute( "group" ) : m_group;

    if( !CSoundMgr::Instance().isGroupLoaded( group ) )
        throwLoadError( NGenFunc::FormatString( "Playlist sound group %s isn't loaded; load it before this one (sound %s)",
            group, id ), context );

    CSound * pSound = CSoundMgr::Instance().findSound( group, id );
    if( pSound == nullptr )
        throwLoadError( NGenFunc::FormatString( "Playlist sound id \"%s\" does not exist in group %s", id, group ), context );

    if( group != m_group )
        m_groupRefSet.insert( group );

    return pSound;
}


//
//  DESC: Does the playlist run a script (together/inOrder)?
//
bool CPlayList::isScript() const
{
    return (m_type == EST_TOGETHER) || (m_type == EST_IN_ORDER);
}


//
//  DESC: Does the playlist use sounds from this group, other than its own?
//
bool CPlayList::usesGroup( const std::string & group ) const
{
    return m_groupRefSet.contains( group );
}


//
//  DESC: Forget a sound being freed
//
void CPlayList::forget( const CSound * pSound )
{
    for( SStep & step : m_stepVec )
    {
        if( step.pTarget == pSound )
            step.pTarget = nullptr;
    }
}


//
//  DESC: Get the next sound in the playlist
//
CSound & CPlayList::getSound()
{
    if( isScript() )
        throw NExcept::CCriticalException( "Playlist Error!",
            NGenFunc::FormatString( "Playlist runs a script, so it has no single sound; use play or stop (%s, %s).",
                m_id, m_group ) );

    if( !m_soundVec.empty() )
    {
        // Is it time to shuffle?
        if( (m_type == EST_RANDOM) && (m_counter == 0) )
            shuffle();

        m_current = m_orderVec[m_counter];
        m_counter = (m_counter + 1) % m_soundVec.size();

        return m_soundVec[m_current];
    }

    return m_null_Sound;
}


//
//  DESC: Get the sound played last
//
CSound & CPlayList::getCurrentSound()
{
    if( isScript() )
        throw NExcept::CCriticalException( "Playlist Error!",
            NGenFunc::FormatString( "Playlist runs a script, so it has no single sound (%s, %s).", m_id, m_group ) );

    if( !m_soundVec.empty() )
        return m_soundVec[m_current];

    return m_null_Sound;
}


//
//  DESC: Play the playlist. A script starts over, even while running
//        (sounds it started keep playing).
//
void CPlayList::play( bool loop, bool resetVolume )
{
    if( isScript() )
    {
        // Let go of the sounds a frozen run paused
        if( m_frozen )
            resume();

        for( SStep & step : m_stepVec )
        {
            step.started = false;
            step.pTarget = nullptr;
            step.fadeIndex = 0;
        }

        m_running = true;
        m_time = 0.0f;
        m_startedCount = 0;
        m_stepIndex = 0;
        m_nextTime = 0.0f;

        // Steps with no delay start now
        advance();
    }
    else if( !m_soundVec.empty() )
    {
        if( (m_type == EST_RANDOM) && (m_counter == 0) )
            shuffle();

        m_current = m_orderVec[m_counter];
        m_soundVec[m_current].play( loop, resetVolume );
        m_counter = (m_counter + 1) % m_soundVec.size();
    }
}


//
//  DESC: Run the script for the time passed (ms). Returns true when
//        it's done.
//
bool CPlayList::update( float elapsedTime )
{
    bool done = !m_running;

    if( m_running && !m_frozen )
    {
        m_time += elapsedTime;
        done = advance();
    }

    return done;
}


//
//  DESC: Start the steps and fade points that are due. Returns true
//        when the script is done: every step started and no sound held.
//
bool CPlayList::advance()
{
    bool pending = false;

    if( m_type == EST_TOGETHER )
    {
        // Steps that start at the same moment run in the order listed
        for( SStep & step : m_stepVec )
        {
            if( !step.started && (m_time >= step.delay) )
                startStep( step );
        }

        pending = (m_startedCount < m_stepVec.size());
    }
    else
    {
        bool waiting = false;

        while( !waiting && (m_stepIndex < m_stepVec.size()) )
        {
            // Waiting for the last sound to end. A loop never ends, such as
            // a restoreTo step without loop="true" that resumed a paused loop.
            if( m_nextTime < 0.0f )
            {
                const CSound * pTarget = m_stepVec[m_stepIndex - 1].pTarget;
                if( (pTarget != nullptr) && pTarget->isPlaying() && !pTarget->isLooping() )
                    waiting = true;
                else
                    m_nextTime = m_time;
            }

            if( !waiting )
            {
                SStep & step = m_stepVec[m_stepIndex];

                if( m_time < m_nextTime + step.delay )
                {
                    waiting = true;
                }
                else
                {
                    startStep( step );
                    ++m_stepIndex;

                    // A one-shot sound played without a hold: the next step
                    // waits for it to end
                    if( step.hold >= 0.0f )
                        m_nextTime = m_time + step.hold;
                    else if( (step.type == ESTEP_SOUND) && (step.form != ESOUND_OUT) && !step.loop )
                        m_nextTime = -1.0f;
                    else
                        m_nextTime = m_time;
                }
            }
        }

        pending = (m_stepIndex < m_stepVec.size());
    }

    // Fade points, timed from when their step started
    for( SStep & step : m_stepVec )
    {
        if( isHeld( step ) )
        {
            pending = true;

            while( (step.fadeIndex < step.fadeVec.size()) &&
                   (m_time - step.startTime >= step.fadeVec[step.fadeIndex].delay) )
            {
                const SFadePoint & fade = step.fadeVec[step.fadeIndex++];
                step.pTarget->fadeTo( (fade.to == DEFAULT_VOLUME) ? step.pTarget->getDefaultVolume() : fade.to,
                                      fade.duration, fade.end );
                step.fadeId = step.pTarget->getFadeId();
            }
        }
        // The playlist let go of the sound (it ended, was stopped, or left
        // the channel): its fade points don't apply any more
        else if( step.started && (step.type == ESTEP_SOUND) )
        {
            step.fadeIndex = step.fadeVec.size();
        }
    }

    if( !pending )
        m_running = false;

    return !pending;
}


//
//  DESC: Is the playlist holding the step's sound?
//
bool CPlayList::isHeld( const SStep & step ) const
{
    bool held = false;

    if( step.started && (step.type == ESTEP_SOUND) && (step.pTarget != nullptr) &&
        (step.pTarget->isPlaying() || step.pTarget->isPaused()) )
    {
        if( step.form == ESOUND_OUT )
            held = (step.fadeIndex < step.fadeVec.size()) ||
                   (step.pTarget->isFading() && (step.pTarget->getFadeId() == step.fadeId));
        else if( step.form != ESOUND_PLAIN )
            held = (step.pChannel->getSound() == step.pTarget);
        else
            held = true;
    }

    return held;
}


//
//  DESC: Start a script step
//
void CPlayList::startStep( SStep & step )
{
    step.started = true;
    step.startTime = m_time;
    step.fadeIndex = 0;
    ++m_startedCount;

    if( step.type == ESTEP_SOUND )
    {
        if( step.form == ESOUND_OUT )
        {
            // Take the channel's sound off the channel (its fade points act on it)
            step.pTarget = step.pChannel->getSound();

            if( !step.rememberAs.empty() )
                step.pChannel->remember( step.rememberAs );

            step.pChannel->setSound( nullptr );

            // A sound that isn't playing (its type is turned off, or it was
            // stopped) skips its fade points, so give it the volume they
            // would have left it at (they're sorted by delay), such as 0, so
            // a later restoreTo step fades it in
            if( (step.pTarget != nullptr) && !step.fadeVec.empty() &&
                !step.pTarget->isPlaying() && !step.pTarget->isPaused() )
            {
                const SFadePoint & fade = step.fadeVec.back();
                step.pTarget->setVolume( (fade.to == DEFAULT_VOLUME) ? step.pTarget->getDefaultVolume() : fade.to );
            }
        }
        else
        {
            // The sound the step acts on
            step.pTarget = (step.form == ESOUND_RESTORE) ? step.pChannel->take( step.restoreTo ) : step.pSound;

            // Nothing saved under the restoreTo name
            if( step.pTarget != nullptr )
            {
                CSound & target = *step.pTarget;

                if( step.form != ESOUND_PLAIN )
                    step.pChannel->setSound( &target );

                // Set even when the type is turned off, so it starts from this
                // volume when the type is turned back on
                if( step.volume != KEEP_VOLUME )
                    target.setVolume( (step.volume == DEFAULT_VOLUME) ? target.getDefaultVolume() : step.volume );

                // Skip a sound whose type the player turned off (fades and
                // stops still run: a sound that started before its type was
                // turned off still needs them)
                if( target.isTypeEnabled() )
                {
                    if( step.reset )
                        target.stop();

                    // A restored sound that was paused resumes where it was.
                    // One still playing (such as still fading out after the
                    // step that took it off) carries on from where it is,
                    // without the fade it had.
                    if( (step.form == ESOUND_RESTORE) && target.isPaused() )
                        target.resume();
                    else if( (step.form == ESOUND_RESTORE) && target.isPlaying() )
                        target.cancelFade();
                    else
                        target.play( step.loop );
                }
            }
        }
    }
    else if( step.type == ESTEP_FADE )
    {
        step.pSound->fadeTo( (step.to == DEFAULT_VOLUME) ? step.pSound->getDefaultVolume() : step.to,
                             step.duration, step.end );
    }
    else
    {
        step.pSound->stop();
    }
}


//
//  DESC: Fade the sound played last
//
void CPlayList::fadeTo( float volume, uint32_t time, NDefs::ESoundFadeEnd endAction )
{
    getCurrentSound().fadeTo( volume, time, endAction );
}


//
//  DESC: Stop the current sound. A script stops running and stops the
//        sounds it holds.
//
void CPlayList::stop()
{
    if( isScript() )
    {
        m_running = false;
        m_frozen = false;

        for( SStep & step : m_stepVec )
        {
            step.frozenPaused = false;
            if( isHeld( step ) )
                step.pTarget->stop();
        }
    }
    else if( !m_soundVec.empty() )
    {
        m_soundVec[m_current].stop();
    }
}


//
//  DESC: Pause the current sound. A script freezes.
//
void CPlayList::pause()
{
    if( isScript() )
    {
        if( m_running && !m_frozen )
        {
            m_frozen = true;

            for( SStep & step : m_stepVec )
            {
                // Not a sound already fading out to a pause or stop (such as
                // the game crossfading the music channel to the menu music):
                // pausing it now would cut it instead of fading it. A paused
                // sound holds its fade on the audio thread until resumed.
                if( isHeld( step ) && step.pTarget->isPlaying() &&
                    !(step.pTarget->isFading() && (step.pTarget->getFadeEnd() != NDefs::ESND_FADE_NONE)) )
                {
                    step.pTarget->pause();
                    step.frozenPaused = true;
                }
            }
        }
    }
    else if( !m_soundVec.empty() )
    {
        m_soundVec[m_current].pause();
    }
}


//
//  DESC: Resume the current sound. A frozen script continues.
//
void CPlayList::resume()
{
    if( isScript() )
    {
        if( m_frozen )
        {
            m_frozen = false;

            for( SStep & step : m_stepVec )
            {
                if( step.frozenPaused )
                {
                    step.frozenPaused = false;

                    // A sound whose type the player turned off during the
                    // pause is stopped, so the playlist lets go of it instead
                    // of holding a sound that can't resume
                    if( step.pTarget->isPaused() )
                    {
                        if( step.pTarget->isTypeEnabled() )
                            step.pTarget->resume();
                        else
                            step.pTarget->stop();
                    }
                }
            }
        }
    }
    else if( !m_soundVec.empty() )
    {
        m_soundVec[m_current].resume();
    }
}


//
//  DESC: Set/Get volume on the current sound
//
void CPlayList::setVolume( float volume )
{
    getCurrentSound().setVolume( volume );
}

float CPlayList::getVolume()
{
    return getCurrentSound().getVolume();
}


//
//  DESC: Is it playing? A script plays until it's done.
//
bool CPlayList::isPlaying()
{
    bool playing = false;

    if( isScript() )
        playing = m_running && !m_frozen;
    else
        playing = getCurrentSound().isPlaying();

    return playing;
}


//
//  DESC: Is it paused? A script is paused while frozen.
//
bool CPlayList::isPaused()
{
    bool paused = false;

    if( isScript() )
        paused = m_frozen;
    else
        paused = getCurrentSound().isPaused();

    return paused;
}


//
//  DESC: Shuffle the play order with anti-repeat logic. If the new
//        first sound is the old last sound, swap it with another one so
//        the same sound doesn't play twice in a row. The sounds
//        themselves don't move.
//
void CPlayList::shuffle()
{
    if( m_orderVec.size() > 1 )
    {
        // The last sound played
        const uint16_t oldLast = m_orderVec.back();

        std::random_device rd;
        std::default_random_engine g( rd() );
        std::shuffle( m_orderVec.begin(), m_orderVec.end(), g );

        if( m_orderVec.front() == oldLast )
        {
            std::uniform_int_distribution<size_t> other( 1, m_orderVec.size() - 1 );
            std::swap( m_orderVec.front(), m_orderVec[other( g )] );
        }
    }
}
