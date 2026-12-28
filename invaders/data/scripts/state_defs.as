//
//  FILE:  state_defs.as
//  DESC:  State event defines. They start at 0x9000, after the menu events,
//         and match source/state/statedefs.h.
//

namespace NStateDefs
{
    shared enum EStateEvent
    {
        ESE_USER_EVENTS = 0x9000,
        ESE_FADE_IN_COMPLETE,
        ESE_FADE_OUT_COMPLETE,
        ESE_THREAD_LOAD_COMPLETE,
        ESE_SHOW_GAME_OVER_MENU,
        ESE_FADE_IN_START,
        ESE_FADE_OUT_START,
        ESE_ASSET_LOAD_COMPLETE,
        ESE_FADE_GAME_STATE_CHANGE,
        ESE_GAME_RELOAD,
    }
}
