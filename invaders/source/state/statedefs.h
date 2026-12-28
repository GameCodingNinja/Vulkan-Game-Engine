//
//  FILE:  statedefs.h
//  DESC:  Game state events. They start at 0x9000, after the menu
//         events, and match data/scripts/state_defs.as and the JS game.
//

#ifndef __state_defs_h__
#define __state_defs_h__

namespace NStateDefs
{
    constexpr int ESE_USER_EVENTS = 0x9000;
    constexpr int ESE_FADE_IN_COMPLETE = 0x9001;       // Sent from the ScreenFade script
    constexpr int ESE_FADE_OUT_COMPLETE = 0x9002;      // Sent from the ScreenFade script
    constexpr int ESE_THREAD_LOAD_COMPLETE = 0x9003;   // Sent from the load thread when it's done, or when it failed
    constexpr int ESE_SHOW_GAME_OVER_MENU = 0x9004;
    constexpr int ESE_FADE_IN_START = 0x9005;
    constexpr int ESE_FADE_OUT_START = 0x9006;
    constexpr int ESE_ASSET_LOAD_COMPLETE = 0x9007;
    constexpr int ESE_FADE_GAME_STATE_CHANGE = 0x9008;
    constexpr int ESE_GAME_RELOAD = 0x9009;
}

#endif  // __state_defs_h__
