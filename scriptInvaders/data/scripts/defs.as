
//
//  FILE:  defs.as
//  DESC:  Common defines, ported from the Vulkan engine's defs.as.
//         NEvents names this engine's event types (system/event.h)
//         instead of SDL's, and NKeyCodes uses its key codes.
//

namespace NEvents
{
    shared enum EEvents
    {
        EVENT_NONE                = 0,

        // Application events
        EVENT_QUIT                = 0x100,

        // Window events
        EVENT_WINDOW_RESIZE       = 0x200,
        EVENT_WINDOW_FOCUS_GAINED = 0x201,
        EVENT_WINDOW_FOCUS_LOST   = 0x202,

        // Keyboard events
        EVENT_KEY_DOWN            = 0x300,
        EVENT_KEY_UP              = 0x301,

        // Mouse events
        EVENT_MOUSE_MOTION        = 0x400,
        EVENT_MOUSE_BUTTON_DOWN   = 0x401,
        EVENT_MOUSE_BUTTON_UP     = 0x402,
        EVENT_MOUSE_WHEEL         = 0x403,

        // Gamepad events
        EVENT_GAMEPAD_ADDED       = 0x500,
        EVENT_GAMEPAD_REMOVED     = 0x501,
        EVENT_GAMEPAD_BUTTON_DOWN = 0x502,
        EVENT_GAMEPAD_BUTTON_UP   = 0x503,
        EVENT_GAMEPAD_AXIS        = 0x504,

        // User events
        EVENT_USER                = 0x8000
    }
}

namespace NKeyCodes
{
    shared enum EKeyCodes
    {
        KEYCODE_RETURN = 0x0D,
        KEYCODE_ESCAPE = 0x1B
    }
}

namespace NDeviceId
{
    shared enum EDeviceId
    {
        DEVICE_NULL=-1,
        KEYBOARD,
        MOUSE,
        GAMEPAD,
        MAX_UNIQUE_DEVICES
    };
}
