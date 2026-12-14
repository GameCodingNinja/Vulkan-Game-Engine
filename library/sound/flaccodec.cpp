
//
//  FILE:  flaccodec.cpp
//  DESC:  FLAC codec — loads FLAC files into
//         interleaved F32 PCM data via dr_flac
//

// Physical component dependency
#include <sound/flaccodec.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// dr_flac — header-only FLAC decoder (public domain)
#define DR_FLAC_IMPLEMENTATION
#include "dr_libs/dr_flac.h"


//
//  DESC: Load a FLAC file as interleaved F32 PCM
//
SWavData NFlacCodec::load( const std::string & filePath )
{
    unsigned int channels = 0;
    unsigned int sampleRate = 0;
    drflac_uint64 totalFrames = 0;

    // Decode entire file to interleaved F32 in one call
    float * pSamples = drflac_open_file_and_read_pcm_frames_f32(
        filePath.c_str(), &channels, &sampleRate, &totalFrames, nullptr );

    if( !pSamples )
        throw NExcept::CCriticalException( "FLAC Load Error!",
            NGenFunc::FormatString( "Failed to decode FLAC file (%s).\n\n%s\nLine: %d",
                filePath.c_str(), __FUNCTION__, __LINE__ ) );

    // Build output
    SWavData wavData;
    wavData.sampleRate = sampleRate;
    wavData.channels   = static_cast<uint16_t>( channels );
    wavData.frameCount = static_cast<uint32_t>( totalFrames );

    // Copy from dr_flac's malloc'd buffer to our vector
    const uint64_t totalSamples = totalFrames * channels;
    wavData.samples.assign( pSamples, pSamples + totalSamples );

    // Free dr_flac's buffer
    drflac_free( pSamples, nullptr );

    NGenFunc::PostDebugMsg( NGenFunc::FormatString(
        "FLAC loaded: %s (%d Hz, %d ch, %d frames)",
        filePath.c_str(), wavData.sampleRate, wavData.channels, wavData.frameCount ) );

    return wavData;
}


namespace
{
    //
    //  DESC: Decodes FLAC from file bytes in memory
    //
    class CFlacStreamDecoder : public IStreamDecoder
    {
    public:

        CFlacStreamDecoder( const CStreamData & spData, const std::string & filePath ) :
            m_spData( spData )
        {
            m_pFlac = drflac_open_memory( m_spData->data(), m_spData->size(), nullptr );

            if( m_pFlac == nullptr )
                throw NExcept::CCriticalException( "FLAC Stream Error!",
                    NGenFunc::FormatString( "Failed to open FLAC file for streaming (%s).\n\n%s\nLine: %d",
                        filePath, __FUNCTION__, __LINE__ ) );

            m_sampleRate = m_pFlac->sampleRate;
            m_channels = static_cast<uint16_t>( m_pFlac->channels );
        }

        ~CFlacStreamDecoder() override
        {
            drflac_close( m_pFlac );
        }

        uint32_t read( float * pOut, uint32_t frames ) override
        {
            return static_cast<uint32_t>( drflac_read_pcm_frames_f32( m_pFlac, frames, pOut ) );
        }

        void rewind() override
        {
            drflac_seek_to_pcm_frame( m_pFlac, 0 );
        }

    private:

        CStreamData m_spData;
        drflac * m_pFlac = nullptr;
    };
}


//
//  DESC: Open a decoder over FLAC file bytes in memory
//
std::unique_ptr<IStreamDecoder> NFlacCodec::openStream( const CStreamData & spData, const std::string & filePath )
{
    return std::make_unique<CFlacStreamDecoder>( spData, filePath );
}
