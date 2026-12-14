
//
//  FILE:  istreamdecoder.h
//  DESC:  Interface for decoding a sound a little at a time
//         from its compressed file bytes held in memory
//

#ifndef __i_stream_decoder_h__
#define __i_stream_decoder_h__

// Standard lib dependencies
#include <memory>
#include <vector>
#include <cstdint>

// The whole file, read into memory. Decoders keep a reference so the bytes
// stay alive for as long as any decoder reads them.
using CStreamData = std::shared_ptr<const std::vector<uint8_t>>;

class IStreamDecoder
{
public:

    virtual ~IStreamDecoder() = default;

    // Decode up to frames interleaved F32 frames into pOut.
    // Returns the number of frames decoded; 0 means the end was reached.
    virtual uint32_t read( float * pOut, uint32_t frames ) = 0;

    // Go back to the first frame
    virtual void rewind() = 0;

    // Get the source format
    uint32_t getSampleRate() const { return m_sampleRate; }
    uint16_t getChannels() const { return m_channels; }

protected:

    uint32_t m_sampleRate = 0;
    uint16_t m_channels = 0;
};

#endif
