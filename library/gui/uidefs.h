
//
//  FILE:  uidefs.h
//  DESC:  GUI defines. The names and values match the Vulkan engine's
//         uidefs.h and uidefs.as so its menu scripts port as written.
//

#ifndef __ui_defs_h__
#define __ui_defs_h__

namespace NUIDefs
{
    enum EUIDefs
    {
        NO_ACTIVE_CONTROL = -1
    };
}

namespace NActiveControl
{
    enum EActiveControl
    {
        FIRST,
        LAST
    };
}

namespace NTransCode
{
    enum ETransCode
    {
        BEGIN,
        END
    };
}

enum class EAction
{
    DEC   = 0,
    INC   = 1,
    UP    = 1,
    DOWN  = 2,
    LEFT  = 4,
    RIGHT = 8,
    ON = true,
    OFF = false
};

enum class EControlType
{
    _NULL,
    LABEL,
    BUTTON,
    BUTTON_LIST,
    CHECK_BOX,
    SLIDER,
    SCROLL_BOX,
    SUB_CONTROL,
    METER,
    TAB_CONTROL,
    PROGRESS_BAR,
    AMOUNT_BUTTON
};

// The order is also the order of the control and sprite script keys
enum class EControlState
{
    _NULL=0,
    ROOT_TRANS_IN,
    TRANS_IN,
    TRANS_OUT,
    DISABLE,
    INACTIVE,
    ACTIVE,
    SELECT,
    CHANGE,
    EXECUTE,
    EVENT
};

enum class EControlActionType
{
    IDLE=-1,
    _NULL,
    TO_TREE,
    TO_MENU,
    BACK,
    CLOSE,
    CHANGE_FOCUS,
    GAME_STATE_CHANGE,
    QUIT_GAME,
    ACTION_EVENT,
    SCRIPT_EXECUTE
};

enum class EMenuState
{
    INACTIVE,
    IDLE,
    ACTIVE
};

// Menu events start at EVENT_USER (0x8000). Game state events start at 0x9000,
// and game gameplay events start at 0x9100. Payloads carry no string pointers:
// a tree or menu target is the CRC16 of its name, transition events carry
// their menu, and control events carry the control, which is only compared,
// never read.
// Constants rather than an enum so they compare with CEvent::type without casts
namespace NMenuEvent
{
    constexpr int USER_EVENTS = 0x8000;
    constexpr int ROOT_TRANS_IN = 0x8001;           // code: NTransCode, data1: the CMenu
    constexpr int TRANS_IN = 0x8002;                // code: NTransCode, data1: the CMenu
    constexpr int TRANS_OUT = 0x8003;               // code: NTransCode, data1: the CMenu
    constexpr int ESCAPE_ACTION = 0x8004;           // code: CRC16 of the tree name
    constexpr int TOGGLE_ACTION = 0x8005;           // code: CRC16 of the tree name, or -1 for none
    constexpr int BACK_ACTION = 0x8006;
    constexpr int TO_TREE = 0x8007;                 // code: CRC16 of the tree name
    constexpr int TO_MENU = 0x8008;                 // code: CRC16 of the menu name, data1: the control
    constexpr int GAME_STATE_CHANGE = 0x8009;       // code: NTransCode, data1: CRC16 of the execution action
    constexpr int UP_ACTION = 0x800A;               // code: EActionPress
    constexpr int DOWN_ACTION = 0x800B;             // code: EActionPress
    constexpr int LEFT_ACTION = 0x800C;             // code: EActionPress
    constexpr int RIGHT_ACTION = 0x800D;            // code: EActionPress
    constexpr int CONTROL_STATE_CHANGE = 0x800E;    // code: EControlState, data1: the control
    constexpr int SELECT_ACTION = 0x800F;           // code: packed CSelectMsgCracker
    constexpr int SELECT_EXECUTE = 0x8010;
    constexpr int SET_ACTIVE_CONTROL = 0x8011;      // code: NActiveControl
    constexpr int REACTIVATE = 0x8012;
    constexpr int SCROLL_UP = 0x8013;
    constexpr int SCROLL_DOWN = 0x8014;
    constexpr int SCROLL_LEFT = 0x8015;
    constexpr int SCROLL_RIGHT = 0x8016;
    constexpr int TAB_LEFT = 0x8017;                // code: EActionPress
    constexpr int TAB_RIGHT = 0x8018;               // code: EActionPress
    constexpr int USER_FOCUS_LOST = 0x8019;
    constexpr int USER_FOCUS_GAINED = 0x801A;
    constexpr int ACTION_EVENT = 0x801B;            // code: CRC16 of the execution action, data1: the control
}

#endif
