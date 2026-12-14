
//
//  FILE:  sound.cpp
//  DESC:  Class to hold the sound data and playback state
//

// Physical component dependency
#include <sound/sound.h>

// Game lib dependencies
#include <sound/mixengine.h>
#include <sound/codecfactory.h>
#include <sound/wavcodec.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <sound/soundmanager.h>

// Standard lib dependencies
#include <cstring>
#include <cmath>
#include <algorithm>
#include <limits>
#include <random>

namespace
{
    // Random numbers for each play's pitch and volume
    std::mt19937 & randomEngine()
    {
        static std::mt19937 engine( std::random_device{}() );
        return engine;
    }
}


//
//  DESC: Constructor
//
CSound::CSound() :
    m_type( EST_NULL ),
    m_bus( NDefs::EFFECT ),
    m_voices( 1 ),
    m_playCount( 0 ),
    m_fadeId( 0 ),
    m_fadeEnd( NDefs::ESND_FADE_NONE ),
    m_loopPaused( false ),
    m_pitchRange( 0.0f ),
    m_volumeRange( 0.0f ),
    m_defaultVolume( 1.0f ),
    m_volume( 1.0f )
{
}


//
//  DESC: Copy Constructor — shares the PCM data via shared_ptr. The
//        copy gets its own idle voices, so it never controls the
//        mixer channels of a sound the original is playing.
//
CSound::CSound( const CSound & sound ) :
    m_type( sound.m_type ),
    m_bus( sound.m_bus ),
    m_spWavData( sound.m_spWavData ),
    m_spStreamData( sound.m_spStreamData ),
    m_file( sound.m_file ),
    m_voices( sound.m_voices.size() ),
    m_playCount( 0 ),
    m_fadeId( 0 ),
    m_fadeEnd( NDefs::ESND_FADE_NONE ),
    m_loopPaused( false ),
    m_pitchRange( sound.m_pitchRange ),
    m_volumeRange( sound.m_volumeRange ),
    m_defaultVolume( sound.m_defaultVolume ),
    m_volume( sound.m_volume )
{
}


//
//  DESC: Destructor
//
CSound::~CSound()
{
    // Don't free the sound here because copies share the data.
    // free() is called explicitly by CSoundMgr::freeGroup().
}


//
//  DESC: Free the sound data and stop playback
//
void CSound::free()
{
    stop();
    m_spWavData.reset();
    m_spStreamData.reset();
}


//
//  DESC: Load the sound from an XML <load> node
//
void CSound::loadFromXML( const XMLNode & xmlNode, const std::string & context )
{
    NParseHelper::checkAttributes( xmlNode,
        { "id", "file", "stream", "defaultVolume", "initVolume", "type", "playOnLoad", "loop",
          "maxVoices", "pitchRange", "volumeRange" },
        context );

    if( !xmlNode.isAttributeSet( "file" ) )
        throw NExcept::CCriticalException( "Sound Load Error!",
            NGenFunc::FormatString( "Sound is missing the file attribute (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );

    // Type selects the mix bus. Defaults to effect.
    m_bus = NDefs::EFFECT;
    if( xmlNode.isAttributeSet( "type" ) )
    {
        const char * type = xmlNode.getAttribute( "type" );

        if( std::strcmp( type, "music" ) == 0 )
            m_bus = NDefs::MUSIC;
        else if( std::strcmp( type, "ambient" ) == 0 )
            m_bus = NDefs::AMBIENT;
        else if( std::strcmp( type, "dialog" ) == 0 )
            m_bus = NDefs::DIALOG;
        else if( std::strcmp( type, "effect" ) == 0 )
            m_bus = NDefs::EFFECT;
        else
            throw NExcept::CCriticalException( "Sound Load Error!",
                NGenFunc::FormatString( "Unknown sound type \"%s\"; use music, ambient, dialog, or effect (%s).\n\n%s\nLine: %d",
                    type, context, __FUNCTION__, __LINE__ ) );
    }

    m_type = NParseHelper::loadBool( xmlNode, "stream", false, context ) ? EST_STREAM : EST_LOADED;

    m_defaultVolume = NParseHelper::loadFloat( xmlNode, "defaultVolume", 1.0f, 0.0f, 1.0f, context );
    m_volume = NParseHelper::loadFloat( xmlNode, "initVolume", m_defaultVolume, 0.0f, 1.0f, context );

    const bool playOnLoad = NParseHelper::loadBool( xmlNode, "playOnLoad", false, context );
    const bool loop = NParseHelper::loadBool( xmlNode, "loop", false, context );

    // How many plays of the sound can overlap. A sound can't use more mixer
    // channels than its type has in settings.cfg <channels>.
    const float maxVoices = NParseHelper::loadFloat( xmlNode, "maxVoices", 1.0f, 1.0f, std::numeric_limits<float>::max(), context );
    if( maxVoices != std::floor( maxVoices ) )
        throw NExcept::CCriticalException( "Sound Load Error!",
            NGenFunc::FormatString( "maxVoices must be a whole number (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );

    // A type with 0 channels in settings.cfg isn't used, so its sounds can't load
    const uint16_t typeChannels = CMixEngine::Instance().getBusChannelCount( m_bus );
    if( typeChannels == 0 )
        throw NExcept::CCriticalException( "Sound Load Error!",
            NGenFunc::FormatString( "This sound's type has 0 channels in settings.cfg <channels>; give the type channels to use it (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );

    if( maxVoices > typeChannels )
        throw NExcept::CCriticalException( "Sound Load Error!",
            NGenFunc::FormatString( "maxVoices is %g, but this sound's type has only %d channels in settings.cfg <channels> (%s).\n\n%s\nLine: %d",
                maxVoices, typeChannels, context, __FUNCTION__, __LINE__ ) );

    m_voices.assign( static_cast<size_t>( maxVoices ), SVoice{} );
    m_playCount = 0;

    // Each play's pitch is random within +/- pitchRange cents, up to 4 octaves.
    // Each play is quieter by a random fraction of up to volumeRange.
    m_pitchRange = NParseHelper::loadFloat( xmlNode, "pitchRange", 0.0f, 0.0f, 4800.0f, context );
    m_volumeRange = NParseHelper::loadFloat( xmlNode, "volumeRange", 0.0f, 0.0f, 1.0f, context );

    // A stream plays one copy at the normal pitch
    if( (m_type == EST_STREAM) && ((m_voices.size() != 1) || (m_pitchRange != 0.0f) || (m_volumeRange != 0.0f)) )
        throw NExcept::CCriticalException( "Sound Load Error!",
            NGenFunc::FormatString( "A streamed sound can't have maxVoices, pitchRange, or volumeRange (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );

    m_file = xmlNode.getAttribute( "file" );

    if( m_type == EST_STREAM )
    {
        // Keep the compressed bytes; each play() decodes them a little at
        // a time. Open a decoder now so a bad file fails at load time.
        m_spStreamData = NCodecFactory::loadStreamData( m_file );
        const uint16_t channels = NCodecFactory::openStream( m_spStreamData, m_file )->getChannels();

        if( (channels == 0) || (channels > 2) )
            throw NExcept::CCriticalException( "Sound Load Error!",
                NGenFunc::FormatString( "Streamed sounds must be mono or stereo; %s has %d channels (%s).\n\n%s\nLine: %d",
                    m_file.c_str(), channels, context, __FUNCTION__, __LINE__ ) );
    }
    else
    {
        // Load via the codec factory (auto-detects WAV, OGG, MP3, FLAC)
        m_spWavData = std::make_shared<SWavData>( NCodecFactory::load( m_file ) );

        // Resample to match the device sample rate if they differ
        NAudioResample::resample( *m_spWavData, CMixEngine::Instance().getSpec().sampleRate );
    }

    if( playOnLoad )
        play( loop );
}


//
//  DESC: Play the sound
//
void CSound::play( bool loop, bool resetVolume )
{
    if( m_spWavData || m_spStreamData )
    {
        CMixEngine & mixEngine = CMixEngine::Instance();

        // Playing cancels a running fade, keeping the volume it reached,
        // and pauseLooping()
        cancelFade();
        m_loopPaused = false;

        // A looping play plays alone, and any play ends a paused or looping play
        bool stopAll = loop;
        for( const SVoice & voice : m_voices )
        {
            if( mixEngine.isChannelPaused( voice.handle ) ||
                (voice.loop && mixEngine.isChannelPlaying( voice.handle )) )
                stopAll = true;
        }

        if( stopAll )
            stop();

        // Use the first free voice, else the oldest play
        SVoice * pVoice = &m_voices.front();
        bool foundFree = false;
        for( SVoice & voice : m_voices )
        {
            if( !foundFree )
            {
                if( !mixEngine.isChannelPlaying( voice.handle ) && !mixEngine.isChannelPaused( voice.handle ) )
                {
                    pVoice = &voice;
                    foundFree = true;
                }
                else if( voice.playOrder < pVoice->playOrder )
                {
                    pVoice = &voice;
                }
            }
        }

        mixEngine.stopChannel( pVoice->handle );
        pVoice->handle = SSoundHandle();

        if( resetVolume )
            setVolume( m_defaultVolume );

        // Pick this play's random pitch and volume (1 and 1 without pitchRange
        // and volumeRange). The mixer channel keeps them through pause and resume.
        std::uniform_real_distribution<float> unit( 0.0f, 1.0f );
        const float cents = (unit( randomEngine() ) * 2.0f - 1.0f) * m_pitchRange;
        const float rate  = std::pow( 2.0f, cents / 1200.0f );
        pVoice->volume    = 1.0f - (unit( randomEngine() ) * m_volumeRange);
        pVoice->loop      = loop;
        pVoice->playOrder = ++m_playCount;

        if( isTypeEnabled() )
        {
            const float volume = m_volume * pVoice->volume;

            if( m_spStreamData )
                pVoice->handle = mixEngine.playStream( NCodecFactory::openStream( m_spStreamData, m_file ), m_bus, loop, volume );
            else
                pVoice->handle = mixEngine.playSound( *m_spWavData, m_bus, loop, volume, rate );

            if( pVoice->handle.channel < 0 )
            {
                NGenFunc::PostDebugMsg( NGenFunc::FormatString(
                    "Sound play error: no channel available.\n\n%s\nLine: %d",
                    __FUNCTION__, __LINE__ ) );
            }
        }
    }
}


//
//  DESC: Resume if paused, else play
//
void CSound::playOrResume( bool loop, bool resetVolume )
{
    if( isPaused() )
        resume();
    else
        play( loop, resetVolume );
}


//
//  DESC: Fade from the current volume to the volume over time (ms),
//        then do endAction. Each voice fades its channel on the audio
//        thread, keeping its play's random volume.
//
void CSound::fadeTo( float volume, uint32_t time, NDefs::ESoundFadeEnd endAction )
{
    CMixEngine & mixEngine = CMixEngine::Instance();
    const float target = std::clamp( volume, 0.0f, 1.0f );

    for( const SVoice & voice : m_voices )
    {
        // A paused voice is silent, so it takes the fade's result now
        // rather than holding the fade (and its end action) until resumed
        const uint32_t voiceTime = mixEngine.isChannelPaused( voice.handle ) ? 0 : time;
        mixEngine.fadeChannelTo( voice.handle, target * voice.volume, voiceTime, endAction );
    }

    // The volume the fade ends at. getVolume() reads the live volume
    // while a voice plays.
    m_volume = target;
    m_fadeEnd = endAction;
    ++m_fadeId;
}


//
//  DESC: Stop a running fade, keeping the volume it reached
//
void CSound::cancelFade()
{
    // Setting the volume cancels each voice's fade
    setVolume( getVolume() );
}


//
//  DESC: Is a fade running?
//
bool CSound::isFading() const
{
    bool fading = false;

    for( const SVoice & voice : m_voices )
    {
        if( CMixEngine::Instance().isChannelFading( voice.handle ) )
            fading = true;
    }

    return fading;
}


//
//  DESC: Pause the sound if it's playing a loop, and remember it for
//        resumeLooping()
//
void CSound::pauseLooping()
{
    if( isLooping() )
    {
        pause();
        m_loopPaused = true;
    }
}


//
//  DESC: Resume the sound if pauseLooping() paused it and it wasn't
//        stopped, replayed, or paused by the game since
//
void CSound::resumeLooping()
{
    if( m_loopPaused && isPaused() )
        resume();

    m_loopPaused = false;
}


//
//  DESC: Stop every voice
//
void CSound::stop()
{
    // Stopping cancels a running fade, keeping the volume it reached,
    // and pauseLooping()
    m_volume = getVolume();
    m_loopPaused = false;

    for( SVoice & voice : m_voices )
    {
        CMixEngine::Instance().stopChannel( voice.handle );
        voice.handle = SSoundHandle();
    }
}


//
//  DESC: Pause every voice
//
void CSound::pause()
{
    // A pause by the game cancels the resume by resumeLooping()
    // (pauseLooping() sets it after this)
    m_loopPaused = false;

    for( const SVoice & voice : m_voices )
        CMixEngine::Instance().pauseChannel( voice.handle );
}


//
//  DESC: Resume every paused voice
//
void CSound::resume()
{
    if( isTypeEnabled() )
    {
        for( const SVoice & voice : m_voices )
            CMixEngine::Instance().resumeChannel( voice.handle );
    }
}


//
//  DESC: Is this sound's type enabled? Checks the all-sound switch and
//        the switch for this sound's type.
//
bool CSound::isTypeEnabled() const
{
    const CSoundMgr & soundMgr = CSoundMgr::Instance();
    return soundMgr.isEnabled() && soundMgr.isTypeEnabled( m_bus );
}


//
//  DESC: Set/Get the volume (0.0–1.0)
//
void CSound::setVolume( float volume )
{
    m_volume = std::clamp( volume, 0.0f, 1.0f );

    // Update the live channel volumes, keeping each play's random volume
    for( const SVoice & voice : m_voices )
        CMixEngine::Instance().setChannelVolume( voice.handle, m_volume * voice.volume );
}

float CSound::getVolume() const
{
    float volume = m_volume;
    bool found = false;

    // During a fade the live volume is on the mixer channels. Each voice's
    // channel volume is the sound volume times its play's random volume.
    for( const SVoice & voice : m_voices )
    {
        float channelVolume = 0.0f;
        if( !found && (voice.volume > 0.0f) && CMixEngine::Instance().getChannelVolume( voice.handle, channelVolume ) )
        {
            volume = std::clamp( channelVolume / voice.volume, 0.0f, 1.0f );
            found = true;
        }
    }

    return volume;
}


//
//  DESC: Get the volume set by defaultVolume in XML (0.0–1.0)
//
float CSound::getDefaultVolume() const
{
    return m_defaultVolume;
}


//
//  DESC: Is any voice playing?
//
bool CSound::isPlaying() const
{
    bool playing = false;

    for( const SVoice & voice : m_voices )
    {
        if( CMixEngine::Instance().isChannelPlaying( voice.handle ) )
            playing = true;
    }

    return playing;
}


//
//  DESC: Is any voice paused?
//
bool CSound::isPaused() const
{
    bool paused = false;

    for( const SVoice & voice : m_voices )
    {
        if( CMixEngine::Instance().isChannelPaused( voice.handle ) )
            paused = true;
    }

    return paused;
}


//
//  DESC: Is any voice playing a loop?
//
bool CSound::isLooping() const
{
    bool looping = false;

    for( const SVoice & voice : m_voices )
    {
        if( voice.loop && CMixEngine::Instance().isChannelPlaying( voice.handle ) )
            looping = true;
    }

    return looping;
}


//
//  DESC: Equality operator — compare by shared data pointer
//
bool CSound::operator == ( const CSound & sound ) const
{
    return ( (m_spWavData == sound.m_spWavData) && (m_spStreamData == sound.m_spStreamData) );
}

bool CSound::operator != ( const CSound & sound ) const
{
    return !( *this == sound );
}
