//
//  FILE:  state_defs.as
//  DESC:  State defines
//

namespace NStateDefs
{
    shared enum EStateEvent
    {
        ESE_USER_EVENTS = 0x9000,
        ESE_FADE_IN_COMPLETE = 0x9001,
        ESE_FADE_OUT_COMPLETE = 0x9002,
        ESE_SHOW_GAME_OVER_MENU = 0x9004,
        ESE_FADE_IN_START = 0x9005,
        ESE_FADE_OUT_START = 0x9006,
        ESE_ASSET_LOAD_COMPLETE = 0x9007,
        ESE_FADE_GAME_STATE_CHANGE = 0x9008,
        ESE_GAME_RELOAD = 0x9009,
    }
}
