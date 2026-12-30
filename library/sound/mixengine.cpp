
//
//  FILE:  mixengine.cpp
//  DESC:  Audio mix engine singleton — owns the audio device,
//         provides the mix callback, manages multi-bus
//         playback with per-channel and per-bus controls.
//

// Physical component dependency
#include <sound/mixengine.h>

// Game lib dependencies
#include <sound/iaudiodevice.h>
#include <sound/audiodevicefactory.h>
#include <sound/wavcodec.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstring>
#include <cmath>
#include <algorithm>

// SIMD intrinsics for audio mixing and clamping. The x86 test matches
// common/matrix.h; NEON is used on ARM, scalar otherwise.
#if defined(__x86_64__) || defined(_M_X64) || defined(__SSE__)
#define MIXENGINE_USE_SSE
#include <xmmintrin.h>
#elif defined(__ARM_NEON) || defined(__aarch64__)
#define MIXENGINE_USE_NEON
#include <arm_neon.h>
#endif


//
//  DESC: Constructor
//
CMixEngine::CMixEngine() :
    m_busStart{},
    m_busCount{},
    m_masterVolume( 1.0f ),
    m_nextChannel{},
    m_playSerial( 0 ),
    m_streamThreadRunning( false ),
    m_globalPaused( false )
{
}


//
//  DESC: Destructor
//
CMixEngine::~CMixEngine()
{
    shutdown();
}


//
//  DESC: Get the start index and channel count for a bus pool
//
void CMixEngine::getBusPool( NDefs::EMixBus bus, uint16_t & start, uint16_t & count ) const
{
    start = 0;
    count = 0;

    if( isValidBus( bus ) )
    {
        start = m_busStart[bus];
        count = m_busCount[bus];
    }
}


//
//  DESC: Acquire a channel on a bus: a free one, else replace the oldest
//        active non-looping, unpaused channel. Looping and paused channels
//        are not stolen while any non-looping channel can be replaced.
//
int CMixEngine::acquireChannel( NDefs::EMixBus bus )
{
    uint16_t start, count;
    getBusPool( bus, start, count );

    if( count == 0 )
        return -1;

    // Prefer a free channel, scanning from the next round-robin slot
    int channel = -1;
    const uint16_t offset = m_nextChannel[bus] % count;

    for( uint16_t i = 0; i < count; ++i )
    {
        const uint16_t candidate = (offset + i) % count;
        if( !m_channels[start + candidate].playing )
        {
            channel = start + candidate;
            break;
        }
    }

    // All channels are active: replace the oldest one-shot, never a loop
    // or a paused sound (such as the primed player thrust loop or a paused
    // looping sound) while one-shots remain.
    if( channel < 0 )
    {
        uint64_t oldestOrder = 0;
        bool found = false;

        for( uint16_t i = 0; i < count; ++i )
        {
            const int candidate = start + i;
            const SMixChannel & ch = m_channels[candidate];

            if( !ch.paused && (ch.loopCount == 0) &&
                (!found || (ch.startOrder < oldestOrder)) )
            {
                channel = candidate;
                oldestOrder = ch.startOrder;
                found = true;
            }
        }
    }

    // Every channel is looping or paused; leave those persistent sounds
    // alone rather than silently cutting them off.
    if( channel < 0 )
        return -1;

    m_nextChannel[bus] = static_cast<uint16_t>( (channel - start + 1) % count );

    // Stop whatever was playing on this channel and invalidate its handles
    SMixChannel & ch = m_channels[channel];
    ch.reset();
    ch.generation++;
    ch.startOrder = ++m_playSerial;

    return channel;
}


//
//  DESC: Get the channel a handle refers to, or nullptr if the handle
//        is stale. Caller must hold m_mutex.
//
CMixEngine::SMixChannel * CMixEngine::getChannel( const SSoundHandle & handle )
{
    SMixChannel * pChannel = nullptr;

    if( (handle.channel >= 0) && (static_cast<size_t>(handle.channel) < m_channels.size()) &&
        (m_channels[handle.channel].generation == handle.generation) )
    {
        pChannel = &m_channels[handle.channel];
    }

    return pChannel;
}

const CMixEngine::SMixChannel * CMixEngine::getChannel( const SSoundHandle & handle ) const
{
    const SMixChannel * pChannel = nullptr;

    if( (handle.channel >= 0) && (static_cast<size_t>(handle.channel) < m_channels.size()) &&
        (m_channels[handle.channel].generation == handle.generation) )
    {
        pChannel = &m_channels[handle.channel];
    }

    return pChannel;
}


//
//  DESC: Initialize the mix engine and open the audio device
//
void CMixEngine::init( uint32_t sampleRate, uint16_t channels, uint16_t bufferFrames,
                       const std::array<uint16_t, NDefs::MIX_BUS_MAX> & poolSizes )
{
    m_spec.sampleRate   = sampleRate;
    m_spec.channels     = channels;
    m_spec.bufferFrames = bufferFrames;

    // Lay out the channel pools back to back, one per bus. The channel
    // list is sized here, before the audio thread starts, and never again.
    uint16_t totalChannels = 0;
    for( int bus = 0; bus < NDefs::MIX_BUS_MAX; ++bus )
    {
        m_busStart[bus] = totalChannels;
        m_busCount[bus] = poolSizes[bus];
        totalChannels += poolSizes[bus];
    }

    // Reset all state
    m_channels.assign( totalChannels, SMixChannel{} );
    for( auto & bs : m_busState )
        bs = SBusState{};
    m_masterVolume = 1.0f;
    m_globalPaused = false;
    m_playSerial = 0;
    std::memset( m_nextChannel, 0, sizeof(m_nextChannel) );

    // One stream slot per channel. Ring buffers are allocated the first time
    // a stream plays on the channel.
    m_streamSlots.clear();
    for( uint16_t i = 0; i < totalChannels; ++i )
        m_streamSlots.push_back( std::make_unique<SStreamSlot>() );

    // Start the thread that decodes streams
    m_streamThreadRunning = true;
    m_streamThread = std::thread( &CMixEngine::streamThreadLoop, this );

    // Create the platform audio device and open it with our callback
    m_pDevice = CreateAudioDevice();
    m_pDevice->open( m_spec, audioCallback, this );

    NGenFunc::PostDebugMsg( NGenFunc::FormatString(
        "Mix engine initialized: %d Hz, %d ch, %d frames/buffer, mix channels: %d music, %d ambient, %d dialog, %d effect",
        m_spec.sampleRate, m_spec.channels, m_spec.bufferFrames,
        poolSizes[NDefs::MUSIC], poolSizes[NDefs::AMBIENT], poolSizes[NDefs::DIALOG], poolSizes[NDefs::EFFECT] ) );
}


//
//  DESC: Shut down the mix engine and close the audio device
//
void CMixEngine::shutdown()
{
    // Stop all playback FIRST under the mutex — the audio thread may
    // still be running and sound data may already be freed.
    {
        std::lock_guard<std::mutex> lock( m_mutex );
        for( auto & ch : m_channels )
            ch.reset();
    }

    // Stop the stream thread, then free the stream slots and their
    // decoders. No channel refers to a slot any more.
    if( m_streamThread.joinable() )
    {
        {
            std::lock_guard<std::mutex> lock( m_streamThreadMutex );
            m_streamThreadRunning = false;
        }
        m_streamThreadCV.notify_one();
        m_streamThread.join();
    }

    m_streamSlots.clear();

    // Now safe to close the device and join the audio thread
    if( m_pDevice )
    {
        m_pDevice->close();
        m_pDevice.reset();
    }
}


//
//  DESC: Play a sound on a bus. Returns a handle for per-channel
//        control; the handle's channel is -1 if no channel was free.
//
SSoundHandle CMixEngine::playSound( const SWavData & wavData, NDefs::EMixBus bus, bool loop, float volume, float rate )
{
    SSoundHandle handle;

    // An empty sound has nothing to play, and looping it would never advance
    if( isValidBus( bus ) && (wavData.frameCount > 0) )
    {
        std::lock_guard<std::mutex> lock( m_mutex );

        const int channel = acquireChannel( bus );
        if( channel >= 0 )
        {
            SMixChannel & ch = m_channels[channel];
            ch.pData       = wavData.samples.data();
            ch.frameCount  = wavData.frameCount;
            ch.position    = 0;
            ch.posFrac     = 0;
            ch.rate        = std::max( 1u, static_cast<uint32_t>( std::lround( rate * RATE_ONE ) ) );
            ch.srcChannels = wavData.channels;
            ch.volume      = std::clamp( volume, 0.0f, 1.0f );
            ch.loopCount   = loop ? -1 : 0;
            ch.bus         = bus;
            ch.playing     = true;
            ch.paused      = false;
            ch.fading      = false;

            handle.channel    = static_cast<int16_t>( channel );
            handle.generation = ch.generation;
        }
    }

    return handle;
}


//
//  DESC: Stream a sound on a bus. Returns a handle for per-channel
//        control; the handle's channel is -1 if no channel was free.
//
SSoundHandle CMixEngine::playStream( std::unique_ptr<IStreamDecoder> upDecoder, NDefs::EMixBus bus, bool loop, float volume )
{
    SSoundHandle handle;

    if( (upDecoder == nullptr) || (upDecoder->getChannels() == 0) || (upDecoder->getChannels() > STREAM_MAX_CHANNELS) )
        throw NExcept::CCriticalException( "Sound Stream Error!", "Streams must be mono or stereo." );

    if( isValidBus( bus ) )
    {
        // Take a channel. Whatever played on it stops, which releases its stream slot.
        int channel = -1;
        uint16_t generation = 0;
        {
            std::lock_guard<std::mutex> lock( m_mutex );
            channel = acquireChannel( bus );
            if( channel >= 0 )
                generation = m_channels[channel].generation;
        }

        if( channel >= 0 )
        {
            SStreamSlot & slot = *m_streamSlots[channel];

            // Set up the slot and decode the start of the stream. The audio
            // thread doesn't read this slot until the channel points to it.
            std::lock_guard<std::mutex> slotLock( slot.mutex );

            const uint16_t srcCh = upDecoder->getChannels();
            slot.step        = static_cast<double>(upDecoder->getSampleRate()) / m_spec.sampleRate;
            slot.upDecoder   = std::move( upDecoder );
            slot.generation  = generation;
            slot.loop        = loop;
            slot.channels    = srcCh;
            slot.resamplePos = 0.0;
            slot.havePrev    = false;
            slot.decodeBuf.resize( (STREAM_DECODE_FRAMES + 1) * srcCh );
            slot.resampleBuf.resize( static_cast<size_t>((STREAM_DECODE_FRAMES + 1) / slot.step + 2.0) * srcCh );
            slot.ring.resize( STREAM_RING_FRAMES * STREAM_MAX_CHANNELS );
            slot.writeFrame.store( 0, std::memory_order_relaxed );
            slot.readFrame.store( 0, std::memory_order_relaxed );
            slot.endOfStream.store( false, std::memory_order_relaxed );
            slot.underruns.store( 0, std::memory_order_relaxed );
            slot.active.store( true, std::memory_order_release );

            fillStream( slot, STREAM_PREFILL_FRAMES );

            // Start the channel, unless another sound took it in the meantime
            std::lock_guard<std::mutex> lock( m_mutex );

            SMixChannel & ch = m_channels[channel];
            if( ch.generation == generation )
            {
                ch.pStream     = &slot;
                ch.srcChannels = srcCh;
                ch.volume      = std::clamp( volume, 0.0f, 1.0f );
                ch.bus         = bus;
                ch.playing     = true;

                handle.channel    = static_cast<int16_t>( channel );
                handle.generation = generation;
            }
            // Release the slot if no newer stream has set it up
            else if( slot.generation == generation )
            {
                slot.active.store( false, std::memory_order_release );
            }
        }
    }

    return handle;
}


//
//  DESC: Per-channel controls. Stale handles are ignored.
//
void CMixEngine::stopChannel( const SSoundHandle & handle )
{
    std::lock_guard<std::mutex> lock( m_mutex );

    SMixChannel * pChannel = getChannel( handle );
    if( pChannel != nullptr )
        pChannel->reset();
}

void CMixEngine::pauseChannel( const SSoundHandle & handle )
{
    std::lock_guard<std::mutex> lock( m_mutex );

    SMixChannel * pChannel = getChannel( handle );
    if( pChannel != nullptr )
        pChannel->paused = true;
}

void CMixEngine::resumeChannel( const SSoundHandle & handle )
{
    std::lock_guard<std::mutex> lock( m_mutex );

    // While pauseAll() is in effect the channel stays silent until resumeAll()
    SMixChannel * pChannel = getChannel( handle );
    if( pChannel != nullptr )
        pChannel->paused = false;
}

void CMixEngine::setChannelVolume( const SSoundHandle & handle, float volume )
{
    std::lock_guard<std::mutex> lock( m_mutex );

    SMixChannel * pChannel = getChannel( handle );
    if( pChannel != nullptr )
    {
        pChannel->volume = std::clamp( volume, 0.0f, 1.0f );
        pChannel->fading = false;
    }
}

bool CMixEngine::getChannelVolume( const SSoundHandle & handle, float & volume ) const
{
    std::lock_guard<std::mutex> lock( m_mutex );

    // A channel that finished or stopped no longer has the sound's volume
    const SMixChannel * pChannel = getChannel( handle );
    const bool valid = (pChannel != nullptr) && pChannel->playing;
    if( valid )
        volume = pChannel->volume;

    return valid;
}

bool CMixEngine::isChannelPlaying( const SSoundHandle & handle ) const
{
    std::lock_guard<std::mutex> lock( m_mutex );

    const SMixChannel * pChannel = getChannel( handle );
    return (pChannel != nullptr) && pChannel->playing && !pChannel->paused;
}

bool CMixEngine::isChannelPaused( const SSoundHandle & handle ) const
{
    std::lock_guard<std::mutex> lock( m_mutex );

    const SMixChannel * pChannel = getChannel( handle );
    return (pChannel != nullptr) && pChannel->playing && pChannel->paused;
}

bool CMixEngine::isChannelFading( const SSoundHandle & handle ) const
{
    std::lock_guard<std::mutex> lock( m_mutex );

    const SMixChannel * pChannel = getChannel( handle );
    return (pChannel != nullptr) && pChannel->playing && pChannel->fading;
}

void CMixEngine::fadeChannelTo( const SSoundHandle & handle, float target, uint32_t durationMs, NDefs::ESoundFadeEnd endAction )
{
    std::lock_guard<std::mutex> lock( m_mutex );

    SMixChannel * pChannel = getChannel( handle );
    if( (pChannel != nullptr) && pChannel->playing )
    {
        pChannel->fadeTarget = std::clamp( target, 0.0f, 1.0f );
        pChannel->fadeEnd    = endAction;

        if( durationMs > 0 )
        {
            // Starts from the current volume, so a fade can replace a fade
            const float frames = static_cast<float>( durationMs ) * m_spec.sampleRate / 1000.0f;
            pChannel->fadeDelta = (pChannel->fadeTarget - pChannel->volume) / frames;
            pChannel->fading    = true;
        }
        else
        {
            finishFade( *pChannel );
        }
    }
}


//
//  DESC: Finish a channel's fade: set the final volume and do its end
//        action. Caller holds m_mutex.
//
void CMixEngine::finishFade( SMixChannel & channel )
{
    channel.volume = channel.fadeTarget;
    channel.fading = false;

    if( channel.fadeEnd == NDefs::ESND_FADE_STOP )
    {
        // reset() also hands a stream back to the stream thread
        channel.reset();
    }
    else if( channel.fadeEnd == NDefs::ESND_FADE_PAUSE )
    {
        channel.paused = true;
    }
}


//
//  DESC: Per-bus controls
//
void CMixEngine::setBusVolume( NDefs::EMixBus bus, float volume )
{
    if( !isValidBus( bus ) ) return;
    std::lock_guard<std::mutex> lock( m_mutex );
    m_busState[bus].volume = std::clamp( volume, 0.0f, 1.0f );
}

float CMixEngine::getBusVolume( NDefs::EMixBus bus ) const
{
    if( !isValidBus( bus ) ) return 0.0f;
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_busState[bus].volume;
}

void CMixEngine::setBusEnabled( NDefs::EMixBus bus, bool enabled )
{
    if( !isValidBus( bus ) ) return;
    std::lock_guard<std::mutex> lock( m_mutex );
    m_busState[bus].enabled = enabled;
}

bool CMixEngine::isBusEnabled( NDefs::EMixBus bus ) const
{
    if( !isValidBus( bus ) ) return false;
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_busState[bus].enabled;
}

void CMixEngine::pauseBus( NDefs::EMixBus bus )
{
    if( !isValidBus( bus ) ) return;
    std::lock_guard<std::mutex> lock( m_mutex );
    m_busState[bus].paused = true;
}

void CMixEngine::resumeBus( NDefs::EMixBus bus )
{
    if( !isValidBus( bus ) ) return;
    std::lock_guard<std::mutex> lock( m_mutex );
    m_busState[bus].paused = false;
}

void CMixEngine::stopBus( NDefs::EMixBus bus )
{
    if( !isValidBus( bus ) ) return;
    std::lock_guard<std::mutex> lock( m_mutex );

    uint16_t start, count;
    getBusPool( bus, start, count );

    for( uint16_t i = start; i < start + count; ++i )
        m_channels[i].reset();
}

bool CMixEngine::isBusPlaying( NDefs::EMixBus bus ) const
{
    bool playing = false;

    if( isValidBus( bus ) )
    {
        std::lock_guard<std::mutex> lock( m_mutex );

        // A paused bus is silent, so none of its channels count as playing
        if( !m_busState[bus].paused )
        {
            uint16_t start, count;
            getBusPool( bus, start, count );

            for( uint16_t i = start; i < start + count; ++i )
            {
                if( m_channels[i].playing && !m_channels[i].paused )
                    playing = true;
            }
        }
    }

    return playing;
}

bool CMixEngine::isBusPaused( NDefs::EMixBus bus ) const
{
    if( !isValidBus( bus ) ) return false;
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_busState[bus].paused;
}


//
//  DESC: Master volume
//
void CMixEngine::setMasterVolume( float volume )
{
    std::lock_guard<std::mutex> lock( m_mutex );
    m_masterVolume = std::clamp( volume, 0.0f, 1.0f );
}

float CMixEngine::getMasterVolume() const
{
    std::lock_guard<std::mutex> lock( m_mutex );
    return m_masterVolume;
}


//
//  DESC: Global controls
//
void CMixEngine::pauseAll()
{
    // mixCallback() mixes nothing while this is set, so every channel holds
    // its position and fade. Channels' own pause state is left alone: a
    // channel the game pauses or resumes meanwhile keeps that after
    // resumeAll().
    m_globalPaused = true;
}

void CMixEngine::resumeAll()
{
    m_globalPaused = false;
}

void CMixEngine::stopAll()
{
    std::lock_guard<std::mutex> lock( m_mutex );

    for( auto & ch : m_channels )
        ch.reset();
}

bool CMixEngine::isPlaying() const
{
    std::lock_guard<std::mutex> lock( m_mutex );

    for( const auto & ch : m_channels )
    {
        if( ch.playing && !ch.paused )
            return true;
    }
    return false;
}


//
//  DESC: Static callback trampoline — IAudioDevice calls this
//
void CMixEngine::audioCallback( void * pUserData, float * pBuffer, uint32_t frames )
{
    static_cast<CMixEngine*>( pUserData )->mixCallback( pBuffer, frames );
}


//
//  DESC: Add frames of interleaved source samples to the output
//        buffer. Uses SSE on x86 or NEON on ARM/AArch64 when source and
//        device channel counts match, scalar path with conversion otherwise.
//
void CMixEngine::mixFrames( float * pDst, const float * pSrc, uint16_t srcCh, uint32_t frames, float volume ) const
{
    const uint16_t deviceCh = m_spec.channels;

    if( srcCh == deviceCh )
    {
        const uint32_t totalSamples = frames * deviceCh;
        uint32_t i = 0;

#if defined(MIXENGINE_USE_SSE)
        // SSE path — channel counts match, process 4 samples at a time
        const __m128 vol4 = _mm_set1_ps( volume );
        for( ; i + 4 <= totalSamples; i += 4 )
        {
            __m128 src = _mm_loadu_ps( pSrc + i );
            __m128 dst = _mm_loadu_ps( pDst + i );
            dst = _mm_add_ps( dst, _mm_mul_ps( src, vol4 ) );
            _mm_storeu_ps( pDst + i, dst );
        }
#elif defined(MIXENGINE_USE_NEON)
        // NEON path — channel counts match, process 4 samples at a time
        const float32x4_t vol4 = vdupq_n_f32( volume );
        for( ; i + 4 <= totalSamples; i += 4 )
        {
            float32x4_t src = vld1q_f32( pSrc + i );
            float32x4_t dst = vld1q_f32( pDst + i );
            dst = vmlaq_f32( dst, src, vol4 );
            vst1q_f32( pDst + i, dst );
        }
#endif

        // Remainder (0–3 samples), or the whole buffer without SIMD
        for( ; i < totalSamples; ++i )
            pDst[i] += pSrc[i] * volume;
    }
    else if( srcCh == 1 && deviceCh == 2 )
    {
        // Mono → stereo: duplicate
        for( uint32_t i = 0; i < frames; ++i )
        {
            const float sample = pSrc[i] * volume;
            pDst[i * 2]     += sample;
            pDst[i * 2 + 1] += sample;
        }
    }
    else if( srcCh == 2 && deviceCh == 1 )
    {
        // Stereo → mono: average
        const float halfVol = 0.5f * volume;
        for( uint32_t i = 0; i < frames; ++i )
            pDst[i] += (pSrc[i * 2] + pSrc[i * 2 + 1]) * halfVol;
    }
    else
    {
        // General: copy available channels, duplicate last for extras
        const uint16_t lastSrc = srcCh - 1;
        for( uint32_t i = 0; i < frames; ++i )
        {
            const float * pSrcFrame = pSrc + i * srcCh;
            float * pDstFrame       = pDst + i * deviceCh;
            for( uint16_t ch = 0; ch < deviceCh; ++ch )
                pDstFrame[ch] += pSrcFrame[(ch < lastSrc) ? ch : lastSrc] * volume;
        }
    }
}


//
//  DESC: Mix a single channel into the output buffer.
//
void CMixEngine::mixChannel( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames )
{
    const uint16_t deviceCh = m_spec.channels;
    const uint16_t srcCh    = channel.srcChannels;
    uint32_t framesWritten  = 0;

    while( framesWritten < frames && channel.playing )
    {
        const uint32_t srcRemaining = channel.frameCount - channel.position;
        const uint32_t framesToMix  = std::min( frames - framesWritten, srcRemaining );

        mixFrames( pBuffer + framesWritten * deviceCh, channel.pData + channel.position * srcCh,
                   srcCh, framesToMix, effectiveVol );

        framesWritten += framesToMix;
        channel.position += framesToMix;

        if( channel.position >= channel.frameCount )
            endOfSound( channel );
    }
}


//
//  DESC: Mix a channel whose rate isn't 1.0. Each output frame blends
//        the two source frames around a 16.16 fixed-point position.
//
void CMixEngine::mixChannelPitched( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames )
{
    const uint16_t deviceCh = m_spec.channels;
    const uint16_t srcCh    = channel.srcChannels;
    const uint16_t lastSrc  = srcCh - 1;
    const uint64_t rate     = channel.rate;
    const float fracScale   = 1.0f / RATE_ONE;
    const float halfVol     = 0.5f * effectiveVol;
    uint32_t framesWritten  = 0;

    while( framesWritten < frames && channel.playing )
    {
        const float * pData    = channel.pData;
        const uint32_t lastIdx = channel.frameCount - 1;
        const uint64_t end     = static_cast<uint64_t>( channel.frameCount ) << 16;
        uint64_t pos = (static_cast<uint64_t>( channel.position ) << 16) | channel.posFrac;

        // Output frames left before the end of the sound, rounded up
        const uint32_t framesToMix = static_cast<uint32_t>(
            std::min<uint64_t>( frames - framesWritten, (end - pos + rate - 1) / rate ) );

        // The last frame blends into the first when the sound loops, else holds
        const float * pEnd = (channel.loopCount != 0) ? pData : pData + lastIdx * srcCh;
        float * pDst = pBuffer + framesWritten * deviceCh;

        if( srcCh == deviceCh )
        {
            for( uint32_t i = 0; i < framesToMix; ++i )
            {
                const uint32_t idx = static_cast<uint32_t>( pos >> 16 );
                const float frac   = static_cast<float>( pos & 0xFFFF ) * fracScale;
                const float * pA   = pData + idx * srcCh;
                const float * pB   = (idx < lastIdx) ? pA + srcCh : pEnd;

                for( uint16_t ch = 0; ch < srcCh; ++ch )
                    pDst[ch] += (pA[ch] + (pB[ch] - pA[ch]) * frac) * effectiveVol;

                pDst += deviceCh;
                pos += rate;
            }
        }
        else if( srcCh == 1 && deviceCh == 2 )
        {
            // Mono → stereo: duplicate
            for( uint32_t i = 0; i < framesToMix; ++i )
            {
                const uint32_t idx = static_cast<uint32_t>( pos >> 16 );
                const float frac   = static_cast<float>( pos & 0xFFFF ) * fracScale;
                const float * pA   = pData + idx;
                const float * pB   = (idx < lastIdx) ? pA + 1 : pEnd;
                const float sample = (pA[0] + (pB[0] - pA[0]) * frac) * effectiveVol;

                pDst[0] += sample;
                pDst[1] += sample;
                pDst += 2;
                pos += rate;
            }
        }
        else if( srcCh == 2 && deviceCh == 1 )
        {
            // Stereo → mono: average
            for( uint32_t i = 0; i < framesToMix; ++i )
            {
                const uint32_t idx = static_cast<uint32_t>( pos >> 16 );
                const float frac   = static_cast<float>( pos & 0xFFFF ) * fracScale;
                const float * pA   = pData + idx * 2;
                const float * pB   = (idx < lastIdx) ? pA + 2 : pEnd;

                pDst[0] += ((pA[0] + (pB[0] - pA[0]) * frac) + (pA[1] + (pB[1] - pA[1]) * frac)) * halfVol;
                pDst += 1;
                pos += rate;
            }
        }
        else
        {
            // General: copy available channels, duplicate last for extras
            for( uint32_t i = 0; i < framesToMix; ++i )
            {
                const uint32_t idx = static_cast<uint32_t>( pos >> 16 );
                const float frac   = static_cast<float>( pos & 0xFFFF ) * fracScale;
                const float * pA   = pData + idx * srcCh;
                const float * pB   = (idx < lastIdx) ? pA + srcCh : pEnd;

                for( uint16_t ch = 0; ch < deviceCh; ++ch )
                {
                    const uint16_t sc = (ch < lastSrc) ? ch : lastSrc;
                    pDst[ch] += (pA[sc] + (pB[sc] - pA[sc]) * frac) * effectiveVol;
                }

                pDst += deviceCh;
                pos += rate;
            }
        }

        framesWritten += framesToMix;
        channel.position = static_cast<uint32_t>( pos >> 16 );
        channel.posFrac  = static_cast<uint32_t>( pos & 0xFFFF );

        if( pos >= end )
            endOfSound( channel );
    }
}


//
//  DESC: Advance a channel's position by frames of output without
//        mixing, looping or stopping at the end as playback would
//
void CMixEngine::advanceChannel( SMixChannel & channel, uint32_t frames )
{
    uint64_t remaining = static_cast<uint64_t>( frames ) * channel.rate;

    while( remaining > 0 && channel.playing )
    {
        const uint64_t end = static_cast<uint64_t>( channel.frameCount ) << 16;
        uint64_t pos = (static_cast<uint64_t>( channel.position ) << 16) | channel.posFrac;
        const uint64_t step = std::min( remaining, end - pos );

        pos += step;
        remaining -= step;
        channel.position = static_cast<uint32_t>( pos >> 16 );
        channel.posFrac  = static_cast<uint32_t>( pos & 0xFFFF );

        if( pos >= end )
            endOfSound( channel );
    }
}


//
//  DESC: Handle a channel reaching the end of its sound. A loop keeps
//        any position past the end so pitched sounds stay in time.
//
void CMixEngine::endOfSound( SMixChannel & channel )
{
    if( channel.loopCount != 0 )
    {
        // -1 loops until stopped; a positive count loops that many more times
        if( channel.loopCount > 0 )
            channel.loopCount--;

        channel.position %= channel.frameCount;
    }
    else
    {
        // Done
        channel.playing  = false;
        channel.position = 0;
        channel.posFrac  = 0;
    }
}


//
//  DESC: Mix a streaming channel from its ring buffer. Nearly silent
//        channels still consume their frames so the stream keeps time.
//        Called on the audio thread; never blocks or allocates.
//
void CMixEngine::mixStream( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames )
{
    SStreamSlot & slot = *channel.pStream;
    const uint16_t srcCh = slot.channels;

    // Read the end flag before the write position, so a set flag means
    // every decoded frame is already visible
    const bool endOfStream = slot.endOfStream.load( std::memory_order_acquire );
    const uint32_t readFrame  = slot.readFrame.load( std::memory_order_relaxed );
    const uint32_t writeFrame = slot.writeFrame.load( std::memory_order_acquire );
    const uint32_t framesToMix = std::min( frames, writeFrame - readFrame );

    if( effectiveVol >= 0.0001f )
    {
        // The frames may wrap past the end of the ring
        const uint32_t index = readFrame & STREAM_RING_MASK;
        const uint32_t first = std::min( framesToMix, STREAM_RING_FRAMES - index );

        mixFrames( pBuffer, slot.ring.data() + index * srcCh, srcCh, first, effectiveVol );
        mixFrames( pBuffer + first * m_spec.channels, slot.ring.data(), srcCh, framesToMix - first, effectiveVol );
    }

    slot.readFrame.store( readFrame + framesToMix, std::memory_order_release );

    if( framesToMix < frames )
    {
        if( endOfStream )
            channel.reset();
        else
            slot.underruns.fetch_add( 1, std::memory_order_relaxed );
    }
}


//
//  DESC: Stream thread. Tops up the ring buffer of every active stream
//        and frees the decoders of streams that stopped, so the audio
//        thread never decodes or frees.
//
void CMixEngine::streamThreadLoop()
{
    std::unique_lock<std::mutex> threadLock( m_streamThreadMutex );

    while( m_streamThreadRunning )
    {
        threadLock.unlock();

        for( auto & upSlot : m_streamSlots )
        {
            SStreamSlot & slot = *upSlot;
            std::lock_guard<std::mutex> slotLock( slot.mutex );

            if( slot.active.load( std::memory_order_acquire ) )
            {
                fillStream( slot, STREAM_RING_FRAMES );

                const uint32_t underruns = slot.underruns.exchange( 0, std::memory_order_relaxed );
                if( underruns > 0 )
                    NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Sound stream ran dry %u time(s).", underruns ) );
            }
            else if( slot.upDecoder != nullptr )
            {
                slot.upDecoder.reset();
            }
        }

        threadLock.lock();
        m_streamThreadCV.wait_for( threadLock, std::chrono::milliseconds( 10 ), [this]{ return !m_streamThreadRunning; } );
    }
}


//
//  DESC: Decode into a slot's ring until it is full, the stream ends,
//        or at least maxFrames are written. Caller holds slot.mutex.
//
void CMixEngine::fillStream( SStreamSlot & slot, uint32_t maxFrames )
{
    const uint16_t srcCh = slot.channels;
    const bool resample  = (slot.step != 1.0);

    // Most frames one read can add to the ring
    const uint32_t maxOut = static_cast<uint32_t>( slot.resampleBuf.size() / srcCh );

    uint32_t written = 0;
    bool decoding = !slot.endOfStream.load( std::memory_order_relaxed );

    // A looping stream that decodes nothing right after a rewind (an empty
    // or broken file) ends instead of spinning forever
    bool rewound = false;

    while( decoding && (written < maxFrames) )
    {
        const uint32_t used = slot.writeFrame.load( std::memory_order_relaxed ) -
                              slot.readFrame.load( std::memory_order_acquire );

        if( STREAM_RING_FRAMES - used < maxOut )
        {
            decoding = false;
        }
        else
        {
            // Decode after the previous frame kept for resampling
            float * pDecode = slot.decodeBuf.data() + (slot.havePrev ? srcCh : 0);
            const uint32_t decoded = slot.upDecoder->read( pDecode, STREAM_DECODE_FRAMES );

            if( decoded == 0 )
            {
                if( slot.loop && !rewound )
                {
                    slot.upDecoder->rewind();
                    rewound = true;
                }
                else
                {
                    slot.endOfStream.store( true, std::memory_order_release );
                    decoding = false;
                }
            }
            else if( resample )
            {
                const uint32_t outFrames = resampleStream( slot, decoded );
                writeRing( slot, slot.resampleBuf.data(), outFrames );
                written += outFrames;
                rewound = false;
            }
            else
            {
                writeRing( slot, pDecode, decoded );
                written += decoded;
                rewound = false;
            }
        }
    }
}


//
//  DESC: Linear resample from slot.decodeBuf into slot.resampleBuf.
//        The last source frame and the fractional position carry over
//        to the next read so the output has no seams.
//
uint32_t CMixEngine::resampleStream( SStreamSlot & slot, uint32_t decodedFrames )
{
    const uint16_t srcCh  = slot.channels;
    const float * pSrc    = slot.decodeBuf.data();
    float * pOut          = slot.resampleBuf.data();
    const uint32_t srcFrames = decodedFrames + (slot.havePrev ? 1 : 0);
    const double lastPos  = static_cast<double>(srcFrames - 1);
    const double step     = slot.step;
    double pos            = slot.resamplePos;
    uint32_t outFrames    = 0;

    // Each output frame blends the two source frames around pos
    while( pos < lastPos )
    {
        const uint32_t index = static_cast<uint32_t>( pos );
        const float frac     = static_cast<float>( pos - index );
        const float * pA     = pSrc + index * srcCh;

        for( uint16_t ch = 0; ch < srcCh; ++ch )
            pOut[ch] = pA[ch] + (pA[ch + srcCh] - pA[ch]) * frac;

        pOut += srcCh;
        ++outFrames;
        pos += step;
    }

    // Keep the last source frame at the front for the next read
    std::memcpy( slot.decodeBuf.data(), pSrc + (srcFrames - 1) * srcCh, srcCh * sizeof(float) );
    slot.resamplePos = pos - lastPos;
    slot.havePrev    = true;

    return outFrames;
}


//
//  DESC: Append frames to a slot's ring buffer, wrapping at its end,
//        then publish them to the audio thread
//
void CMixEngine::writeRing( SStreamSlot & slot, const float * pSrc, uint32_t frames )
{
    const uint16_t srcCh = slot.channels;
    const uint32_t writeFrame = slot.writeFrame.load( std::memory_order_relaxed );
    const uint32_t index = writeFrame & STREAM_RING_MASK;
    const uint32_t first = std::min( frames, STREAM_RING_FRAMES - index );

    std::memcpy( slot.ring.data() + index * srcCh, pSrc, first * srcCh * sizeof(float) );
    std::memcpy( slot.ring.data(), pSrc + first * srcCh, (frames - first) * srcCh * sizeof(float) );

    slot.writeFrame.store( writeFrame + frames, std::memory_order_release );
}


//
//  DESC: Instance mix callback — mixes all active channels across
//        all buses into the output buffer. Called on the audio thread.
//        Buffer is pre-zeroed (silence).
//
void CMixEngine::mixCallback( float * pBuffer, uint32_t frames )
{
    // Early out if globally paused (no mutex needed — atomic)
    if( m_globalPaused )
        return;

    std::lock_guard<std::mutex> lock( m_mutex );

    const uint16_t deviceCh    = m_spec.channels;
    const uint32_t totalSamples = frames * deviceCh;

    // Mix each active channel
    for( SMixChannel & channel : m_channels )
    {
        if( !channel.playing || channel.paused )
            continue;

        const SBusState & busState = m_busState[channel.bus];

        if( !busState.enabled || busState.paused )
            continue;

        // Update the fade once per buffer (~23 ms at 44100/1024). Ending it
        // may pause or stop the channel.
        if( channel.fading )
        {
            channel.volume += channel.fadeDelta * frames;

            if( (channel.fadeDelta >= 0.0f) ? (channel.volume >= channel.fadeTarget)
                                            : (channel.volume <= channel.fadeTarget) )
                finishFade( channel );
        }

        // Volume hierarchy: sound × bus × master
        const float effectiveVol = channel.volume * busState.volume * m_masterVolume;

        if( !channel.playing || channel.paused )
        {
            // The fade just ended with a pause or stop
        }
        else if( channel.pStream != nullptr )
        {
            // Streams handle near silence themselves
            mixStream( pBuffer, channel, effectiveVol, frames );
        }
        else if( effectiveVol < 0.0001f )
        {
            // Nearly silent — advance position without mixing to save CPU
            advanceChannel( channel, frames );
        }
        else if( channel.rate == RATE_ONE )
        {
            // Mix this channel into the output buffer
            mixChannel( pBuffer, channel, effectiveVol, frames );
        }
        else
        {
            mixChannelPitched( pBuffer, channel, effectiveVol, frames );
        }
    }

    // Clamp output buffer to [-1.0, 1.0]
    uint32_t i = 0;

#if defined(MIXENGINE_USE_SSE)
    const __m128 minVal = _mm_set1_ps( -1.0f );
    const __m128 maxVal = _mm_set1_ps( 1.0f );

    for( ; i + 4 <= totalSamples; i += 4 )
    {
        __m128 v = _mm_loadu_ps( pBuffer + i );
        v = _mm_max_ps( v, minVal );
        v = _mm_min_ps( v, maxVal );
        _mm_storeu_ps( pBuffer + i, v );
    }
#elif defined(MIXENGINE_USE_NEON)
    const float32x4_t minVal = vdupq_n_f32( -1.0f );
    const float32x4_t maxVal = vdupq_n_f32( 1.0f );

    for( ; i + 4 <= totalSamples; i += 4 )
    {
        float32x4_t v = vld1q_f32( pBuffer + i );
        v = vmaxq_f32( v, minVal );
        v = vminq_f32( v, maxVal );
        vst1q_f32( pBuffer + i, v );
    }
#endif

    for( ; i < totalSamples; ++i )
        pBuffer[i] = std::clamp( pBuffer[i], -1.0f, 1.0f );
}
