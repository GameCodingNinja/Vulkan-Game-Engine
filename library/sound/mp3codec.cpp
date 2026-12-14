
//
//  FILE:  mp3codec.cpp
//  DESC:  MP3 codec — loads MP3 files into
//         interleaved F32 PCM data via minimp3
//

// Physical component dependency
#include <sound/mp3codec.h>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// minimp3 — header-only MP3 decoder (CC0)
// Define MINIMP3_FLOAT_OUTPUT so decoded samples are float instead of int16
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"
#define MINIMP3_EX_IMPLEMENTATION
#include "minimp3/minimp3_ex.h"


//
//  DESC: Load an MP3 file as interleaved F32 PCM
//
SWavData NMp3Codec::load( const std::string & filePath )
{
    mp3dec_t dec;
    mp3dec_file_info_t info = {};

    int result = mp3dec_load( &dec, filePath.c_str(), &info, nullptr, nullptr );
    if( result != 0 || !info.buffer || info.samples == 0 )
    {
        if( info.buffer )
            free( info.buffer );

        throw NExcept::CCriticalException( "MP3 Load Error!",
            NGenFunc::FormatString( "Failed to decode MP3 file (%s), error %d.\n\n%s\nLine: %d",
                filePath.c_str(), result, __FUNCTION__, __LINE__ ) );
    }

    // Build output — minimp3 with MINIMP3_FLOAT_OUTPUT gives us float samples directly
    SWavData wavData;
    wavData.sampleRate = static_cast<uint32_t>( info.hz );
    wavData.channels   = static_cast<uint16_t>( info.channels );
    wavData.frameCount = static_cast<uint32_t>( info.samples / info.channels );

    // Copy from minimp3's malloc'd buffer to our vector
    wavData.samples.assign( info.buffer, info.buffer + info.samples );

    // Free minimp3's buffer
    free( info.buffer );

    NGenFunc::PostDebugMsg( NGenFunc::FormatString(
        "MP3 loaded: %s (%d Hz, %d ch, %d frames)",
        filePath.c_str(), wavData.sampleRate, wavData.channels, wavData.frameCount ) );

    return wavData;
}


namespace
{
    //
    //  DESC: Decodes MP3 from file bytes in memory
    //
    class CMp3StreamDecoder : public IStreamDecoder
    {
    public:

        CMp3StreamDecoder( const CStreamData & spData, const std::string & filePath ) :
            m_spData( spData )
        {
            // MP3D_SEEK_TO_SAMPLE makes rewind() land exactly on the first sample
            const int result = mp3dec_ex_open_buf( &m_dec, m_spData->data(), m_spData->size(), MP3D_SEEK_TO_SAMPLE );

            if( (result != 0) || (m_dec.info.channels == 0) )
            {
                mp3dec_ex_close( &m_dec );
                throw NExcept::CCriticalException( "MP3 Stream Error!",
                    NGenFunc::FormatString( "Failed to open MP3 file for streaming (%s), error %d.\n\n%s\nLine: %d",
                        filePath, result, __FUNCTION__, __LINE__ ) );
            }

            m_sampleRate = static_cast<uint32_t>( m_dec.info.hz );
            m_channels = static_cast<uint16_t>( m_dec.info.channels );
        }

        ~CMp3StreamDecoder() override
        {
            mp3dec_ex_close( &m_dec );
        }

        uint32_t read( float * pOut, uint32_t frames ) override
        {
            // minimp3 counts individual samples, not frames
            return static_cast<uint32_t>( mp3dec_ex_read( &m_dec, pOut, frames * m_channels ) / m_channels );
        }

        void rewind() override
        {
            mp3dec_ex_seek( &m_dec, 0 );
        }

    private:

        CStreamData m_spData;
        mp3dec_ex_t m_dec = {};
    };
}


//
//  DESC: Open a decoder over MP3 file bytes in memory
//
std::unique_ptr<IStreamDecoder> NMp3Codec::openStream( const CStreamData & spData, const std::string & filePath )
{
    return std::make_unique<CMp3StreamDecoder>( spData, filePath );
}
