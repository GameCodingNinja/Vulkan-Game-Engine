//
//  FILE:  gamedefs.h
//  DESC:  Game event defines. Game events start at 0x9100 and match
//         data/scripts/run/game_defs.as.
//

#ifndef __game_defs_h__
#define __game_defs_h__

namespace NGameDefs
{
    constexpr int EGE_BUILDING_DESTROYED = 0x9100;
    constexpr int EGE_RESTART = 0x9101;
    constexpr int EGE_BOSS_DEFEATED = 0x9106;
}

#endif  // __game_defs_h__
