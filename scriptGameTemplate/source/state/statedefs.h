
//
//  FILE:  statedefs.h
//  DESC:  Game state events. They start at 0x9000, after the menu
//         events, and match data/objects/scripts/state_defs.as and Vulkan.
//

#ifndef __state_defs_h__
#define __state_defs_h__

namespace NStateDefs
{
    constexpr int ESE_USER_EVENTS = 0x9000;
    constexpr int ESE_FADE_IN_COMPLETE = 0x9001;       // Sent from the State_FadeIn script
    constexpr int ESE_FADE_OUT_COMPLETE = 0x9002;      // Sent from the State_FadeOut script
    constexpr int ESE_THREAD_LOAD_COMPLETE = 0x9003;   // Sent from the load thread when it's done, or when it failed
}

#endif  // __state_defs_h__
