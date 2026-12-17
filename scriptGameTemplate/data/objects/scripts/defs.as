
//
//  FILE:  defs.as
//  DESC:  Common defines, ported from the Vulkan engine's defs.as.
//         NEvents names this engine's event types (system/event.h)
//         instead of SDL's, and NKeyCodes uses its key codes.
//

const double M_PI       = 3.14159265358979323846; // pi
const double M_PI_2     = 1.57079632679489661923; // pi/2
const double M_PI_4     = 0.78539816339744830962; // pi/4
const double M_1_PI     = 0.31830988618379067154; // 1/pi
const double M_2_PI     = 0.63661977236758134308; // 2/pi
const double M_2_SQRTPI = 1.12837916709551257390; // 2/sqrt(pi)
const double M_SQRT2    = 1.41421356237309504880; // sqrt(2)
const double M_SQRT1_2  = 0.70710678118654752440; // 1/sqrt(2)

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
        KEYCODE_UNKNOWN = 0,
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

namespace NObjectParams
{
    shared enum EObjectParams
    {
        // No parameters
        NONE                = 0x00,

        // Transform parameters
        TRANSLATE           = 0x01,
        ROTATE	            = 0x02,
        SCALE	            = 0x04,
        CENTER_POINT        = 0x08,
        CROP_OFFSET         = 0x10,

        // Translate parameters
        TRANSFORM           = 0x20,
        WAS_TRANSFORMED     = 0x40,

        // Visible bit
        VISIBLE             = 0x100
    }
}

namespace NActionPress
{
    enum EActionPress
    {
        IDLE = 0,
        DOWN,
        UP
    }
}
