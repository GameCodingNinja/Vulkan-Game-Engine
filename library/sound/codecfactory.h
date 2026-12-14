
//
//  FILE:  codecfactory.h
//  DESC:  Codec factory — auto-detects audio format by
//         magic bytes and loads via the appropriate codec
//

#ifndef __codec_factory_h__
#define __codec_factory_h__

// Game lib dependencies
#include <sound/wavcodec.h>
#include <sound/istreamdecoder.h>

// Standard lib dependencies
#include <string>

namespace NCodecFactory
{
    // Load any supported audio file (WAV, OGG, MP3, FLAC).
    // Format is detected automatically from the file's magic bytes.
    SWavData load( const std::string & filePath );

    // Read a whole audio file into memory, still compressed, for streaming
    CStreamData loadStreamData( const std::string & filePath );

    // Open a decoder over file bytes from loadStreamData(). The format is
    // detected from the magic bytes; only the compressed formats (OGG, MP3,
    // FLAC) stream, and WAV throws. filePath names the file in errors.
    std::unique_ptr<IStreamDecoder> openStream( const CStreamData & spData, const std::string & filePath );
}

#endif
