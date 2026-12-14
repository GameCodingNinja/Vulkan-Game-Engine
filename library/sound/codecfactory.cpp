
//
//  FILE:  codecfactory.cpp
//  DESC:  Codec factory — auto-detects audio format by
//         magic bytes and loads via the appropriate codec
//

// Physical component dependency
#include <sound/codecfactory.h>

// Game lib dependencies
#include <sound/wavcodec.h>
#include <sound/oggcodec.h>
#include <sound/mp3codec.h>
#include <sound/flaccodec.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <fstream>
#include <cstring>
#include <iterator>
#include <algorithm>

namespace
{
    //
    //  DESC: Supported audio format types
    //
    enum EAudioFormat
    {
        FORMAT_UNKNOWN = 0,
        FORMAT_WAV,
        FORMAT_OGG,
        FORMAT_MP3,
        FORMAT_FLAC
    };


    //
    //  DESC: Detect audio format from the first 12 bytes of a file
    //
    EAudioFormat detectFormat( const uint8_t (&header)[12] )
    {
        // RIFF....WAVE → WAV
        if( std::memcmp( header, "RIFF", 4 ) == 0 &&
            std::memcmp( header + 8, "WAVE", 4 ) == 0 )
            return FORMAT_WAV;

        // OggS → OGG Vorbis
        if( std::memcmp( header, "OggS", 4 ) == 0 )
            return FORMAT_OGG;

        // fLaC → FLAC
        if( std::memcmp( header, "fLaC", 4 ) == 0 )
            return FORMAT_FLAC;

        // ID3 tag (ID3v2) → MP3
        if( std::memcmp( header, "ID3", 3 ) == 0 )
            return FORMAT_MP3;

        // MP3 frame sync: 0xFF followed by 0xE0-0xFF (11 sync bits set)
        if( header[0] == 0xFF && (header[1] & 0xE0) == 0xE0 )
            return FORMAT_MP3;

        return FORMAT_UNKNOWN;
    }
}


//
//  DESC: Load any supported audio file, auto-detecting format
//
SWavData NCodecFactory::load( const std::string & filePath )
{
    uint8_t header[12] = {};
    std::ifstream file( filePath, std::ios::binary );
    file.read( reinterpret_cast<char*>(header), sizeof(header) );

    NGenFunc::IncLoadCount();

    switch( detectFormat( header ) )
    {
        case FORMAT_WAV:
            return NWavCodec::load( filePath );

        case FORMAT_OGG:
            return NOggCodec::load( filePath );

        case FORMAT_MP3:
            return NMp3Codec::load( filePath );

        case FORMAT_FLAC:
            return NFlacCodec::load( filePath );

        default:
            throw NExcept::CCriticalException( "Audio Load Error!",
                NGenFunc::FormatString( "Unrecognized audio format in file (%s).\n\n%s\nLine: %d",
                    filePath.c_str(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Read a whole audio file into memory, still compressed
//
CStreamData NCodecFactory::loadStreamData( const std::string & filePath )
{
    std::ifstream file( filePath, std::ios::binary );
    if( !file.is_open() )
        throw NExcept::CCriticalException( "Audio Load Error!",
            NGenFunc::FormatString( "Failed to open audio file (%s).\n\n%s\nLine: %d",
                filePath, __FUNCTION__, __LINE__ ) );

    NGenFunc::IncLoadCount();

    return std::make_shared<const std::vector<uint8_t>>(
        std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
}


//
//  DESC: Open a decoder over file bytes in memory, auto-detecting format
//
std::unique_ptr<IStreamDecoder> NCodecFactory::openStream( const CStreamData & spData, const std::string & filePath )
{
    uint8_t header[12] = {};
    std::memcpy( header, spData->data(), std::min<size_t>( sizeof(header), spData->size() ) );

    switch( detectFormat( header ) )
    {
        case FORMAT_WAV:
            throw NExcept::CCriticalException( "Audio Stream Error!",
                NGenFunc::FormatString( "WAV files are uncompressed and can't be streamed; remove stream=\"true\" (%s).\n\n%s\nLine: %d",
                    filePath, __FUNCTION__, __LINE__ ) );

        case FORMAT_OGG:
            return NOggCodec::openStream( spData, filePath );

        case FORMAT_MP3:
            return NMp3Codec::openStream( spData, filePath );

        case FORMAT_FLAC:
            return NFlacCodec::openStream( spData, filePath );

        default:
            throw NExcept::CCriticalException( "Audio Stream Error!",
                NGenFunc::FormatString( "Unrecognized audio format in file (%s).\n\n%s\nLine: %d",
                    filePath, __FUNCTION__, __LINE__ ) );
    }
}
