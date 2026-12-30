
//
//  FILE:  mixengine.h
//  DESC:  Audio mix engine singleton — owns the audio device,
//         provides the mix callback, manages multi-bus
//         playback with per-channel and per-bus controls.
//

#ifndef __mix_engine_h__
#define __mix_engine_h__

// Game lib dependencies
#include <sound/audiospec.h>
#include <sound/sounddefs.h>
#include <sound/istreamdecoder.h>

// Standard lib dependencies
#include <memory>
#include <mutex>
#include <atomic>
#include <array>
#include <vector>
#include <thread>
#include <condition_variable>
#include <cstdint>

// Forward declaration(s)
class IAudioDevice;
struct SWavData;

class CMixEngine
{
public:

    // Get the instance of the singleton class
    static CMixEngine & Instance()
    {
        static CMixEngine mixEngine;
        return mixEngine;
    }

    // Initialize the mix engine and open the audio device. poolSizes is the
    // number of mixer channels for each bus, indexed by NDefs::EMixBus.
    void init( uint32_t sampleRate, uint16_t channels, uint16_t bufferFrames,
               const std::array<uint16_t, NDefs::MIX_BUS_MAX> & poolSizes );

    // Shut down the mix engine and close the audio device
    void shutdown();

    // Play a sound on a bus. Returns a handle for per-channel control.
    // Caller must keep wavData alive for the duration of playback.
    // Rate is the playback speed: 2.0 plays an octave higher in half the time.
    SSoundHandle playSound( const SWavData & wavData, NDefs::EMixBus bus, bool loop = false, float volume = 1.0f, float rate = 1.0f );

    // Stream a sound on a bus, decoding it a little at a time on the stream
    // thread. Takes ownership of the decoder, which must be mono or stereo.
    // Returns a handle for per-channel control.
    SSoundHandle playStream( std::unique_ptr<IStreamDecoder> upDecoder, NDefs::EMixBus bus, bool loop = false, float volume = 1.0f );

    // Per-channel controls. A handle whose channel has since been given to
    // another sound is ignored.
    void stopChannel( const SSoundHandle & handle );
    void pauseChannel( const SSoundHandle & handle );
    void resumeChannel( const SSoundHandle & handle );
    bool isChannelPlaying( const SSoundHandle & handle ) const;
    bool isChannelPaused( const SSoundHandle & handle ) const;
    bool isChannelFading( const SSoundHandle & handle ) const;

    // Set a channel's volume (0.0–1.0), canceling any fade it has
    void setChannelVolume( const SSoundHandle & handle, float volume );

    // Get a channel's current volume, mid-fade included. Returns false for
    // a stale handle or a channel that isn't playing or paused.
    bool getChannelVolume( const SSoundHandle & handle, float & volume ) const;

    // Fade a channel's volume from where it is to the target over
    // durationMs on the audio thread, then do endAction. A paused channel
    // holds its fade until resumed. A duration of 0 sets the volume and
    // does endAction now.
    void fadeChannelTo( const SSoundHandle & handle, float target, uint32_t durationMs, NDefs::ESoundFadeEnd endAction );

    // Per-bus controls
    void setBusVolume( NDefs::EMixBus bus, float volume );
    float getBusVolume( NDefs::EMixBus bus ) const;
    void setBusEnabled( NDefs::EMixBus bus, bool enabled );
    bool isBusEnabled( NDefs::EMixBus bus ) const;
    void pauseBus( NDefs::EMixBus bus );
    void resumeBus( NDefs::EMixBus bus );
    void stopBus( NDefs::EMixBus bus );
    bool isBusPlaying( NDefs::EMixBus bus ) const;
    bool isBusPaused( NDefs::EMixBus bus ) const;

    // Master volume
    void setMasterVolume( float volume );
    float getMasterVolume() const;

    // Global controls. pauseAll() silences the whole mix, holding every
    // channel's position and fade, until resumeAll(). It doesn't change any
    // channel's own pause state, so a channel paused or resumed meanwhile
    // keeps that state after resumeAll().
    void pauseAll();
    void resumeAll();
    void stopAll();

    // Is any channel currently playing?
    bool isPlaying() const;

    // Get the active audio spec
    const SAudioSpec & getSpec() const { return m_spec; }

    // Get how many channels a bus has, set by init() from settings.cfg
    uint16_t getBusChannelCount( NDefs::EMixBus bus ) const { return isValidBus( bus ) ? m_busCount[bus] : 0; }

private:

    CMixEngine();
    ~CMixEngine();

    // Static callback trampoline for IAudioDevice
    static void audioCallback( void * pUserData, float * pBuffer, uint32_t frames );

    // Instance mix callback — fills the output buffer
    void mixCallback( float * pBuffer, uint32_t frames );

    // Stream ring buffer size in frames. A power of two, so positions wrap
    // with a mask. 32768 frames is about 0.7 seconds at 44.1 kHz.
    static constexpr uint32_t STREAM_RING_FRAMES = 1u << 15;
    static constexpr uint32_t STREAM_RING_MASK   = STREAM_RING_FRAMES - 1;

    // Frames decoded per read, and frames decoded up front when a stream starts
    static constexpr uint32_t STREAM_DECODE_FRAMES  = 1024;
    static constexpr uint32_t STREAM_PREFILL_FRAMES = 8192;

    // Streams are mono or stereo
    static constexpr uint16_t STREAM_MAX_CHANNELS = 2;

    // State for one stream. Each mixer channel has its own slot, used while
    // a stream plays on that channel.
    struct SStreamSlot
    {
        // Guards the decoder and the decode state below. Held by the stream
        // thread while decoding and by playStream() while starting a stream;
        // never taken by the audio thread.
        std::mutex mutex;
        std::unique_ptr<IStreamDecoder> upDecoder;
        uint16_t generation = 0;        // Channel generation of the playStream() call that set up this slot
        bool loop          = false;
        uint16_t channels  = 0;
        double step        = 1.0;       // Source frames per output frame
        double resamplePos = 0.0;       // Resample position, relative to the previous frame
        bool havePrev      = false;     // decodeBuf starts with the last frame of the previous read
        std::vector<float> decodeBuf;   // Previous frame followed by one read of decoded frames
        std::vector<float> resampleBuf; // One read's worth of frames at the device rate

        // Ring of decoded frames at the device rate. The stream thread writes
        // and the audio thread reads; the counters only grow and are masked
        // to index the ring.
        std::vector<float> ring;
        std::atomic<uint32_t> writeFrame{ 0 };
        std::atomic<uint32_t> readFrame{ 0 };
        std::atomic<bool> endOfStream{ false };
        std::atomic<bool> active{ false };      // A channel is playing this stream
        std::atomic<uint32_t> underruns{ 0 };   // Audio thread found the ring empty
    };

    // Playback rate 1.0 in 16.16 fixed point
    static constexpr uint32_t RATE_ONE = 1u << 16;

    // Per-channel state
    struct SMixChannel
    {
        const float * pData  = nullptr;
        uint32_t frameCount  = 0;
        uint32_t position    = 0;
        uint32_t posFrac     = 0;           // Fraction of a frame past position (16 bits), used when rate isn't 1.0
        uint32_t rate        = RATE_ONE;    // Source frames per output frame, 16.16 fixed point
        uint16_t srcChannels = 0;
        float volume         = 1.0f;
        int32_t loopCount    = 0;       // 0 = play once, -1 = loop until stopped
        NDefs::EMixBus bus   = NDefs::EFFECT;
        bool playing         = false;
        bool paused          = false;

        // Fade of volume toward fadeTarget, then fadeEnd
        bool fading          = false;
        float fadeTarget     = 0.0f;
        float fadeDelta      = 0.0f;    // Volume change per frame
        NDefs::ESoundFadeEnd fadeEnd = NDefs::ESND_FADE_NONE;

        // Stream this channel plays, or nullptr when it plays pData
        SStreamSlot * pStream = nullptr;

        // Changes each time the channel is allocated; not cleared by reset()
        uint16_t generation  = 0;

        // Allocation serial: older active channels are replaced first
        uint64_t startOrder  = 0;

        void reset()
        {
            // Hand a stream back to the stream thread, which frees its decoder
            if( pStream != nullptr )
                pStream->active.store( false, std::memory_order_release );

            pStream = nullptr;
            pData = nullptr; frameCount = 0; position = 0; posFrac = 0; rate = RATE_ONE; srcChannels = 0;
            volume = 1.0f; loopCount = 0; bus = NDefs::EFFECT;
            playing = false; paused = false;
            fading = false; fadeTarget = 0.0f; fadeDelta = 0.0f; fadeEnd = NDefs::ESND_FADE_NONE;
        }
    };

    // Per-bus state
    struct SBusState
    {
        float volume = 1.0f;
        bool enabled = true;
        bool paused  = false;
    };

    // Get the start index and channel count for a bus pool
    void getBusPool( NDefs::EMixBus bus, uint16_t & start, uint16_t & count ) const;

    // Acquire a channel on a bus: a free one, else replace the oldest
    // active non-looping, unpaused channel. Loops and paused channels are
    // kept so persistent sounds aren't stolen by one-shots.
    int acquireChannel( NDefs::EMixBus bus );

    // Get the channel a handle refers to, or nullptr if the handle is stale.
    // Caller must hold m_mutex.
    SMixChannel * getChannel( const SSoundHandle & handle );
    const SMixChannel * getChannel( const SSoundHandle & handle ) const;

    // Mix a single channel into the output buffer (SSE + scalar paths)
    void mixChannel( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames );

    // Mix a streaming channel from its ring buffer. Consumes frames even
    // when nearly silent, and ends the channel when the stream runs out.
    void mixStream( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames );

    // Add frames of interleaved source samples to the output buffer
    void mixFrames( float * pDst, const float * pSrc, uint16_t srcCh, uint32_t frames, float volume ) const;

    // Mix a channel whose rate isn't 1.0, blending neighboring source frames
    void mixChannelPitched( float * pBuffer, SMixChannel & channel, float effectiveVol, uint32_t frames );

    // Advance a channel's position without mixing, for nearly silent channels
    static void advanceChannel( SMixChannel & channel, uint32_t frames );

    // Handle a channel reaching the end of its sound: loop back or stop
    static void endOfSound( SMixChannel & channel );

    // Finish a channel's fade: set the final volume and do its end action
    static void finishFade( SMixChannel & channel );

    // Stream thread: keeps every active stream's ring buffer topped up
    void streamThreadLoop();

    // Decode into a slot's ring until it is full, the stream ends, or
    // maxFrames are written. Caller holds slot.mutex.
    static void fillStream( SStreamSlot & slot, uint32_t maxFrames );

    // Resample decoded frames from slot.decodeBuf into slot.resampleBuf.
    // Returns the number of output frames.
    static uint32_t resampleStream( SStreamSlot & slot, uint32_t decodedFrames );

    // Append frames to a slot's ring buffer
    static void writeRing( SStreamSlot & slot, const float * pSrc, uint32_t frames );

    // Validation helpers
    bool isValidBus( NDefs::EMixBus bus ) const { return bus < NDefs::MIX_BUS_MAX; }

    // Audio device (platform-specific, created via factory)
    std::unique_ptr<IAudioDevice> m_pDevice;

    // Active audio spec
    SAudioSpec m_spec;

    // Channel and bus state. Channels are sized once in init(), grouped by
    // bus: each bus owns m_busCount[bus] channels starting at m_busStart[bus].
    std::vector<SMixChannel> m_channels;
    uint16_t m_busStart[NDefs::MIX_BUS_MAX];
    uint16_t m_busCount[NDefs::MIX_BUS_MAX];
    std::array<SBusState, NDefs::MIX_BUS_MAX> m_busState;
    float m_masterVolume;

    // Round-robin start counters per bus for free-channel allocation
    uint16_t m_nextChannel[NDefs::MIX_BUS_MAX];

    // Counts channel allocations, to order active channels
    uint64_t m_playSerial;

    // One stream slot per channel (slot i belongs to channel i), and the
    // thread that decodes them
    std::vector<std::unique_ptr<SStreamSlot>> m_streamSlots;
    std::thread m_streamThread;
    std::mutex m_streamThreadMutex;
    std::condition_variable m_streamThreadCV;
    bool m_streamThreadRunning;

    // Synchronization
    mutable std::mutex m_mutex;
    std::atomic<bool> m_globalPaused;
};

#endif
