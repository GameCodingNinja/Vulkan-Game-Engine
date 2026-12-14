
//
//  FILE:  sounddefs.h
//  DESC:  Sound system definitions, enums, and constants
//

#ifndef __sound_defs_h__
#define __sound_defs_h__

// Standard lib dependencies
#include <cstdint>

namespace NDefs
{
    // Mix bus a sound plays on. Selected in XML by the "type" attribute:
    // music, ambient, dialog, effect.
    enum EMixBus : uint8_t
    {
        MUSIC = 0,
        AMBIENT,
        DIALOG,
        EFFECT,
        MIX_BUS_MAX
    };

    // What a sound does when a fade finishes
    enum ESoundFadeEnd : uint8_t
    {
        ESND_FADE_NONE = 0,     // Keep playing at the final volume
        ESND_FADE_PAUSE,        // Pause, so it can be resumed later
        ESND_FADE_STOP          // Stop
    };
}

// Handle to a sound playing on a mixer channel. The generation changes each
// time the channel is handed to a new sound, so a handle to a sound that has
// since been replaced no longer controls that channel.
struct SSoundHandle
{
    int16_t channel = -1;
    uint16_t generation = 0;
};

#endif
