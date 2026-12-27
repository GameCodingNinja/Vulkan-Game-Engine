//
//  FILE:  state_defs.as
//  DESC:  State defines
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
    }
}
