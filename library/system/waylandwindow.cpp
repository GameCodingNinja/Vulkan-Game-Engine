
//
//  FILE:  waylandwindow.cpp
//  DESC:  Wayland window implementation
//

#ifdef __linux__

// Physical component dependency
#include <system/waylandwindow.h>

// Wayland lib dependencies
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <system/xdg-shell-client-protocol.h>
#include <system/xdg-decoration-client-protocol.h>
#include <system/plasma-shell-client-protocol.h>
#include <system/pointer-constraints-unstable-v1-client-protocol.h>
#include <system/cursor-shape-v1-client-protocol.h>

// Vulkan dependencies. The window's header already includes vulkan.h,
// so include the platform's surface header directly.
#include <vulkan/vulkan_wayland.h>

// Standard lib dependencies
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <poll.h>
#include <thread>


// Game lib dependencies
#include <system/event.h>
#include <system/eventqueue.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>


//
//  DESC: Translate Linux evdev key code to engine EKeyCode.
//        Uses raw numeric evdev values to avoid #include conflicts
//        with linux/input-event-codes.h which defines KEY_* macros.
//
static EKeyCode TranslateEvdevKey(uint32_t key)
{
    switch( key )
    {
        case 1:   return KEY_ESCAPE;        // KEY_ESC
        case 2:   return KEY_1;
        case 3:   return KEY_2;
        case 4:   return KEY_3;
        case 5:   return KEY_4;
        case 6:   return KEY_5;
        case 7:   return KEY_6;
        case 8:   return KEY_7;
        case 9:   return KEY_8;
        case 10:  return KEY_9;
        case 11:  return KEY_0;
        case 12:  return KEY_MINUS;
        case 13:  return KEY_EQUALS;
        case 14:  return KEY_BACKSPACE;
        case 15:  return KEY_TAB;
        case 16:  return KEY_Q;
        case 17:  return KEY_W;
        case 18:  return KEY_E;
        case 19:  return KEY_R;
        case 20:  return KEY_T;
        case 21:  return KEY_Y;
        case 22:  return KEY_U;
        case 23:  return KEY_I;
        case 24:  return KEY_O;
        case 25:  return KEY_P;
        case 26:  return KEY_LEFTBRACKET;
        case 27:  return KEY_RIGHTBRACKET;
        case 28:  return KEY_RETURN;
        case 29:  return KEY_LCTRL;
        case 30:  return KEY_A;
        case 31:  return KEY_S;
        case 32:  return KEY_D;
        case 33:  return KEY_F;
        case 34:  return KEY_G;
        case 35:  return KEY_H;
        case 36:  return KEY_J;
        case 37:  return KEY_K;
        case 38:  return KEY_L;
        case 39:  return KEY_SEMICOLON;
        case 40:  return KEY_APOSTROPHE;
        case 41:  return KEY_GRAVE;
        case 42:  return KEY_LSHIFT;
        case 43:  return KEY_BACKSLASH;
        case 44:  return KEY_Z;
        case 45:  return KEY_X;
        case 46:  return KEY_C;
        case 47:  return KEY_V;
        case 48:  return KEY_B;
        case 49:  return KEY_N;
        case 50:  return KEY_M;
        case 51:  return KEY_COMMA;
        case 52:  return KEY_PERIOD;
        case 53:  return KEY_SLASH;
        case 54:  return KEY_RSHIFT;
        case 55:  return KEY_KP_MULTIPLY;
        case 56:  return KEY_LALT;
        case 57:  return KEY_SPACE;
        case 58:  return KEY_CAPSLOCK;
        case 59:  return KEY_F1;
        case 60:  return KEY_F2;
        case 61:  return KEY_F3;
        case 62:  return KEY_F4;
        case 63:  return KEY_F5;
        case 64:  return KEY_F6;
        case 65:  return KEY_F7;
        case 66:  return KEY_F8;
        case 67:  return KEY_F9;
        case 68:  return KEY_F10;
        case 69:  return KEY_NUMLOCK;
        case 70:  return KEY_SCROLLLOCK;
        case 71:  return KEY_KP_7;
        case 72:  return KEY_KP_8;
        case 73:  return KEY_KP_9;
        case 74:  return KEY_KP_MINUS;
        case 75:  return KEY_KP_4;
        case 76:  return KEY_KP_5;
        case 77:  return KEY_KP_6;
        case 78:  return KEY_KP_PLUS;
        case 79:  return KEY_KP_1;
        case 80:  return KEY_KP_2;
        case 81:  return KEY_KP_3;
        case 82:  return KEY_KP_0;
        case 83:  return KEY_KP_PERIOD;
        case 87:  return KEY_F11;
        case 88:  return KEY_F12;
        case 96:  return KEY_KP_ENTER;
        case 97:  return KEY_RCTRL;
        case 98:  return KEY_KP_DIVIDE;
        case 99:  return KEY_PRINTSCREEN;
        case 100: return KEY_RALT;
        case 102: return KEY_HOME;
        case 103: return KEY_UP;
        case 104: return KEY_PAGEUP;
        case 105: return KEY_LEFT;
        case 106: return KEY_RIGHT;
        case 107: return KEY_END;
        case 108: return KEY_DOWN;
        case 109: return KEY_PAGEDOWN;
        case 110: return KEY_INSERT;
        case 111: return KEY_DELETE;
        case 119: return KEY_PAUSE;
        default:  return KEY_UNKNOWN;
    }
}


// ======================================================================
//  Wayland listener C callbacks — forward to the CWaylandWindow instance
// ======================================================================

// --- Registry ---
static void RegistryGlobal(void* data, struct wl_registry* registry,
    uint32_t name, const char* interface, uint32_t version)
{
    static_cast<CWaylandWindow*>(data)->OnRegistryGlobal(registry, name, interface, version);
}

static void RegistryGlobalRemove(void* /*data*/, struct wl_registry* /*registry*/, uint32_t /*name*/)
{
}

static const struct wl_registry_listener registryListener = {
    RegistryGlobal,
    RegistryGlobalRemove
};


// --- xdg_wm_base ---
static void WmBasePing(void* data, struct xdg_wm_base* wmBase, uint32_t serial)
{
    static_cast<CWaylandWindow*>(data)->OnWmBasePing(wmBase, serial);
}

static const struct xdg_wm_base_listener wmBaseListener = {
    WmBasePing
};


// --- xdg_surface ---
static void XdgSurfaceConfigure(void* data, struct xdg_surface* surface, uint32_t serial)
{
    static_cast<CWaylandWindow*>(data)->OnXdgSurfaceConfigure(surface, serial);
}

static const struct xdg_surface_listener xdgSurfaceListener = {
    XdgSurfaceConfigure
};


// --- xdg_toplevel ---
static void ToplevelConfigure(void* data, struct xdg_toplevel* toplevel,
    int32_t width, int32_t height, struct wl_array* states)
{
    static_cast<CWaylandWindow*>(data)->OnToplevelConfigure(toplevel, width, height, states);
}

static void ToplevelClose(void* data, struct xdg_toplevel* toplevel)
{
    static_cast<CWaylandWindow*>(data)->OnToplevelClose(toplevel);
}

static void ToplevelConfigureBounds(void* /*data*/, struct xdg_toplevel* /*toplevel*/,
    int32_t /*width*/, int32_t /*height*/)
{
}

static void ToplevelWmCapabilities(void* /*data*/, struct xdg_toplevel* /*toplevel*/,
    struct wl_array* /*capabilities*/)
{
}

// --- wl_output ---
static void OutputGeometry(void* data, struct wl_output* /*output*/, int32_t x, int32_t y,
    int32_t /*physicalWidth*/, int32_t /*physicalHeight*/, int32_t /*subpixel*/,
    const char* /*make*/, const char* /*model*/, int32_t /*transform*/)
{
    static_cast<CWaylandWindow*>(data)->OnOutputGeometry(x, y);
}

static void OutputMode(void* data, struct wl_output* /*output*/, uint32_t flags,
    int32_t width, int32_t height, int32_t /*refresh*/)
{
    static_cast<CWaylandWindow*>(data)->OnOutputMode(flags, width, height);
}

static void OutputDone(void* /*data*/, struct wl_output* /*output*/)
{
}

static void OutputScale(void* /*data*/, struct wl_output* /*output*/, int32_t /*factor*/)
{
}

static const struct wl_output_listener outputListener = {
    OutputGeometry,
    OutputMode,
    OutputDone,
    OutputScale
};


static const struct xdg_toplevel_listener toplevelListener = {
    ToplevelConfigure,
    ToplevelClose,
    ToplevelConfigureBounds,
    ToplevelWmCapabilities
};


// --- wl_keyboard ---
static void KeyboardKeymap(void* /*data*/, struct wl_keyboard* /*kb*/,
    uint32_t /*format*/, int32_t /*fd*/, uint32_t /*size*/)
{
}

// Keyboard focus entering or leaving the window is the window gaining or
// losing focus
static void KeyboardEnter(void* data, struct wl_keyboard* keyboard,
    uint32_t serial, struct wl_surface* surface, struct wl_array* keys)
{
    static_cast<CWaylandWindow*>(data)->OnKeyboardEnter(keyboard, serial, surface, keys);
}

static void KeyboardLeave(void* data, struct wl_keyboard* keyboard,
    uint32_t serial, struct wl_surface* surface)
{
    static_cast<CWaylandWindow*>(data)->OnKeyboardLeave(keyboard, serial, surface);
}

static void KeyboardKey(void* data, struct wl_keyboard* kb,
    uint32_t serial, uint32_t time, uint32_t key, uint32_t state)
{
    static_cast<CWaylandWindow*>(data)->OnKeyboardKey(kb, serial, time, key, state);
}

static void KeyboardModifiers(void* /*data*/, struct wl_keyboard* /*kb*/,
    uint32_t /*serial*/, uint32_t /*modsDepressed*/, uint32_t /*modsLatched*/,
    uint32_t /*modsLocked*/, uint32_t /*group*/)
{
}

static void KeyboardRepeatInfo(void* /*data*/, struct wl_keyboard* /*kb*/,
    int32_t /*rate*/, int32_t /*delay*/)
{
}

static const struct wl_keyboard_listener keyboardListener = {
    KeyboardKeymap,
    KeyboardEnter,
    KeyboardLeave,
    KeyboardKey,
    KeyboardModifiers,
    KeyboardRepeatInfo
};


// --- wl_pointer ---
static void PointerEnter(void* data, struct wl_pointer* pointer,
    uint32_t serial, struct wl_surface* surface,
    wl_fixed_t sx, wl_fixed_t sy)
{
    static_cast<CWaylandWindow*>(data)->OnPointerEnter(pointer, serial, surface, sx, sy);
}

static void PointerLeave(void* data, struct wl_pointer* pointer,
    uint32_t serial, struct wl_surface* surface)
{
    static_cast<CWaylandWindow*>(data)->OnPointerLeave(pointer, serial, surface);
}

static void PointerMotion(void* data, struct wl_pointer* pointer,
    uint32_t time, wl_fixed_t sx, wl_fixed_t sy)
{
    static_cast<CWaylandWindow*>(data)->OnPointerMotion(
        pointer, time, wl_fixed_to_int(sx), wl_fixed_to_int(sy));
}

static void PointerButton(void* data, struct wl_pointer* pointer,
    uint32_t serial, uint32_t time, uint32_t button, uint32_t state)
{
    static_cast<CWaylandWindow*>(data)->OnPointerButton(pointer, serial, time, button, state);
}

static void PointerAxis(void* data, struct wl_pointer* /*pointer*/,
    uint32_t /*time*/, uint32_t axis, wl_fixed_t value)
{
    static_cast<CWaylandWindow*>(data)->OnPointerAxis(axis, value);
}

static void PointerFrame(void* data, struct wl_pointer* /*pointer*/)
{
    static_cast<CWaylandWindow*>(data)->OnPointerFrame();
}

static void PointerAxisSource(void* /*data*/, struct wl_pointer* /*pointer*/,
    uint32_t /*axis_source*/)
{
}

static void PointerAxisStop(void* /*data*/, struct wl_pointer* /*pointer*/,
    uint32_t /*time*/, uint32_t /*axis*/)
{
}

static void PointerAxisDiscrete(void* data, struct wl_pointer* /*pointer*/,
    uint32_t axis, int32_t discrete)
{
    static_cast<CWaylandWindow*>(data)->OnPointerAxisDiscrete(axis, discrete);
}

static void PointerAxisValue120(void* /*data*/, struct wl_pointer* /*pointer*/,
    uint32_t /*axis*/, int32_t /*value120*/)
{
}

static void PointerAxisRelativeDirection(void* /*data*/, struct wl_pointer* /*pointer*/,
    uint32_t /*axis*/, uint32_t /*direction*/)
{
}

static const struct wl_pointer_listener pointerListener = {
    PointerEnter,
    PointerLeave,
    PointerMotion,
    PointerButton,
    PointerAxis,
    PointerFrame,
    PointerAxisSource,
    PointerAxisStop,
    PointerAxisDiscrete,
    PointerAxisValue120,
    PointerAxisRelativeDirection
};


// --- zwp_confined_pointer_v1 ---
static void ConfinedPointerConfined(void* /*data*/, struct zwp_confined_pointer_v1* /*confined*/)
{
}

static void ConfinedPointerUnconfined(void* /*data*/, struct zwp_confined_pointer_v1* /*confined*/)
{
}

static const struct zwp_confined_pointer_v1_listener confinedPointerListener = {
    ConfinedPointerConfined,
    ConfinedPointerUnconfined
};


// --- wl_seat ---
static void SeatCapabilities(void* data, struct wl_seat* seat, uint32_t caps)
{
    auto* self = static_cast<CWaylandWindow*>(data);

    // This is called when seat capabilities change. We grab keyboard/pointer
    // from within the window class, so we access members via the public
    // listener callbacks below. For simplicity, we handle it directly here
    // by re-calling Create logic. But since we store the seat pointer and
    // bind in Create(), we handle it there instead.
    (void)self;
    (void)seat;
    (void)caps;
}

static void SeatName(void* /*data*/, struct wl_seat* /*seat*/, const char* /*name*/)
{
}

static const struct wl_seat_listener seatListener = {
    SeatCapabilities,
    SeatName
};


// --- wl_callback ---
static void FrameSyncDone(void* data, struct wl_callback* callback, uint32_t time)
{
    static_cast<CWaylandWindow*>(data)->OnFrameSyncDone(callback, time);
}

static const struct wl_callback_listener frameSyncListener = {
    FrameSyncDone
};


// ======================================================================
//  CWaylandWindow implementation
// ======================================================================

//
//  DESC: Constructor
//
CWaylandWindow::CWaylandWindow() :
    m_pDisplay(nullptr),
    m_pRegistry(nullptr),
    m_pCompositor(nullptr),
    m_pSurface(nullptr),
    m_pSeat(nullptr),
    m_pKeyboard(nullptr),
    m_pPointer(nullptr),
    m_pOutput(nullptr),
    m_pShm(nullptr),
    m_pPointerConstraints(nullptr),
    m_pConfinedPointer(nullptr),
    m_pCursorShapeManager(nullptr),
    m_pCursorShapeDevice(nullptr),
    m_pCursorTheme(nullptr),
    m_pDefaultCursor(nullptr),
    m_pCursorSurface(nullptr),
    m_pWmBase(nullptr),
    m_pXdgSurface(nullptr),
    m_pToplevel(nullptr),
    m_pDecorationManager(nullptr),
    m_pDecoration(nullptr),
    m_pPlasmaShell(nullptr),
    m_pPlasmaSurface(nullptr),
    m_configured(false),
    m_fullscreen(false),
    m_width(0),
    m_height(0),
    m_reportedWidth(0),
    m_reportedHeight(0),
    m_windowedWidth(0),
    m_windowedHeight(0),
    m_desktopX(0),
    m_desktopY(0),
    m_desktopWidth(0),
    m_desktopHeight(0),
    m_lastMouseX(0),
    m_lastMouseY(0),
    m_pointerEnterSerial(0),
    m_pointerInside(false),
    m_focused(false),
    m_mouseHidden(false),
    m_mouseLocked(false),
    m_cursorHidden(false),
    m_wheelValue{0.f, 0.f},
    m_wheelDiscrete{0, 0},
    m_wheelHasDiscrete{false, false},
    m_pFrameQueue(nullptr),
    m_pFrameCallbacks{},
    m_hasFrameSyncTime(false),
    m_lastFrameSyncTime{}
{
}


//
//  DESC: Destructor
//
CWaylandWindow::~CWaylandWindow()
{
    Destroy();

}


//
//  DESC: Create the Wayland window
//
void CWaylandWindow::Create(int width, int height, const char* title)
{
    m_width = width;
    m_height = height;
    m_windowedWidth = width;
    m_windowedHeight = height;

    // Connect to the Wayland display
    m_pDisplay = wl_display_connect(nullptr);
    if( m_pDisplay == nullptr )
        throw NExcept::CCriticalException("Wayland Window Error!",
            "Failed to connect to Wayland display.");

    // A dedicated queue keeps frame callbacks separate from input events.
    m_pFrameQueue = wl_display_create_queue(m_pDisplay);

    // Get the registry and bind globals
    m_pRegistry = wl_display_get_registry(m_pDisplay);
    wl_registry_add_listener(m_pRegistry, &registryListener, this);

    // Roundtrip to receive all registry events
    wl_display_roundtrip(m_pDisplay);

    if( m_pCompositor == nullptr )
        throw NExcept::CCriticalException("Wayland Window Error!",
            "Failed to bind wl_compositor.");

    if( m_pWmBase == nullptr )
        throw NExcept::CCriticalException("Wayland Window Error!",
            "Failed to bind xdg_wm_base. Your compositor may not support xdg-shell.");

    // Create the Wayland surface
    m_pSurface = wl_compositor_create_surface(m_pCompositor);
    if( m_pSurface == nullptr )
        throw NExcept::CCriticalException("Wayland Window Error!",
            "Failed to create wl_surface.");

    // Create xdg_surface
    m_pXdgSurface = xdg_wm_base_get_xdg_surface(m_pWmBase, m_pSurface);
    xdg_surface_add_listener(m_pXdgSurface, &xdgSurfaceListener, this);

    // Create xdg_toplevel
    m_pToplevel = xdg_surface_get_toplevel(m_pXdgSurface);
    xdg_toplevel_add_listener(m_pToplevel, &toplevelListener, this);

    // Set title
    if( title != nullptr && title[0] != '\0' )
        xdg_toplevel_set_title(m_pToplevel, title);

    // Request server-side decorations (title bar, close button, etc.)
    if( m_pDecorationManager != nullptr )
    {
        m_pDecoration = zxdg_decoration_manager_v1_get_toplevel_decoration(
            m_pDecorationManager, m_pToplevel);
        zxdg_toplevel_decoration_v1_set_mode(
            m_pDecoration, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }

    // Bind keyboard and pointer from seat
    if( m_pSeat != nullptr )
    {
        m_pKeyboard = wl_seat_get_keyboard(m_pSeat);
        if( m_pKeyboard != nullptr )
            wl_keyboard_add_listener(m_pKeyboard, &keyboardListener, this);

        m_pPointer = wl_seat_get_pointer(m_pSeat);
        if( m_pPointer != nullptr )
        {
            wl_pointer_add_listener(m_pPointer, &pointerListener, this);

            if( m_pCursorShapeManager != nullptr )
                m_pCursorShapeDevice = wp_cursor_shape_manager_v1_get_pointer(
                    m_pCursorShapeManager, m_pPointer);
        }
    }

    // Commit the surface to trigger the configure event
    wl_surface_commit(m_pSurface);

    // Wait for the initial configure
    while( !m_configured )
        wl_display_roundtrip(m_pDisplay);

    m_reportedWidth = m_width;
    m_reportedHeight = m_height;

    // The swapchain is made for the requested size, so report a different
    // configured size, such as a tiled window's
    if( (m_width != width) || (m_height != height) )
    {
        CEvent event;
        std::memset(&event, 0, sizeof(event));
        event.resize.type = EVENT_WINDOW_RESIZE;
        event.resize.width = m_width;
        event.resize.height = m_height;
        CEventQueue::Instance().PushEvent(event);
    }

}


//
//  DESC: Destroy the window and free resources
//
void CWaylandWindow::Destroy()
{
    for( auto & pCallback : m_pFrameCallbacks )
    {
        if( pCallback != nullptr )
        {
            wl_callback_destroy( pCallback );
            pCallback = nullptr;
        }
    }

    if( m_pFrameQueue != nullptr )
    {
        wl_event_queue_destroy( m_pFrameQueue );
        m_pFrameQueue = nullptr;
    }

    m_hasFrameSyncTime = false;

    if( m_pConfinedPointer != nullptr )
    {
        zwp_confined_pointer_v1_destroy(m_pConfinedPointer);
        m_pConfinedPointer = nullptr;
    }

    if( m_pCursorShapeDevice != nullptr )
    {
        wp_cursor_shape_device_v1_destroy(m_pCursorShapeDevice);
        m_pCursorShapeDevice = nullptr;
    }

    if( m_pCursorShapeManager != nullptr )
    {
        wp_cursor_shape_manager_v1_destroy(m_pCursorShapeManager);
        m_pCursorShapeManager = nullptr;
    }

    if( m_pCursorSurface != nullptr )
    {
        wl_surface_destroy(m_pCursorSurface);
        m_pCursorSurface = nullptr;
    }

    if( m_pCursorTheme != nullptr )
    {
        wl_cursor_theme_destroy(m_pCursorTheme);
        m_pCursorTheme = nullptr;
        m_pDefaultCursor = nullptr;
    }

    if( m_pPointerConstraints != nullptr )
    {
        zwp_pointer_constraints_v1_destroy(m_pPointerConstraints);
        m_pPointerConstraints = nullptr;
    }

    if( m_pPlasmaSurface != nullptr )
    {
        org_kde_plasma_surface_destroy(m_pPlasmaSurface);
        m_pPlasmaSurface = nullptr;
    }

    if( m_pPointer != nullptr )
    {
        wl_pointer_destroy(m_pPointer);
        m_pPointer = nullptr;
    }

    if( m_pKeyboard != nullptr )
    {
        wl_keyboard_destroy(m_pKeyboard);
        m_pKeyboard = nullptr;
    }

    if( m_pDecoration != nullptr )
    {
        zxdg_toplevel_decoration_v1_destroy(m_pDecoration);
        m_pDecoration = nullptr;
    }

    if( m_pDecorationManager != nullptr )
    {
        zxdg_decoration_manager_v1_destroy(m_pDecorationManager);
        m_pDecorationManager = nullptr;
    }

    if( m_pToplevel != nullptr )
    {
        xdg_toplevel_destroy(m_pToplevel);
        m_pToplevel = nullptr;
    }

    if( m_pXdgSurface != nullptr )
    {
        xdg_surface_destroy(m_pXdgSurface);
        m_pXdgSurface = nullptr;
    }

    if( m_pSurface != nullptr )
    {
        wl_surface_destroy(m_pSurface);
        m_pSurface = nullptr;
    }

    if( m_pSeat != nullptr )
    {
        wl_seat_destroy(m_pSeat);
        m_pSeat = nullptr;
    }

    if( m_pOutput != nullptr )
    {
        wl_output_destroy(m_pOutput);
        m_pOutput = nullptr;
    }

    if( m_pWmBase != nullptr )
    {
        xdg_wm_base_destroy(m_pWmBase);
        m_pWmBase = nullptr;
    }

    if( m_pShm != nullptr )
    {
        wl_shm_destroy(m_pShm);
        m_pShm = nullptr;
    }

    if( m_pCompositor != nullptr )
    {
        wl_compositor_destroy(m_pCompositor);
        m_pCompositor = nullptr;
    }

    if( m_pRegistry != nullptr )
    {
        wl_registry_destroy(m_pRegistry);
        m_pRegistry = nullptr;
    }

    if( m_pPlasmaShell != nullptr )
    {
        org_kde_plasma_shell_destroy(m_pPlasmaShell);
        m_pPlasmaShell = nullptr;
    }

    if( m_pDisplay != nullptr )
    {
        wl_display_disconnect(m_pDisplay);
        m_pDisplay = nullptr;
    }

    m_pointerInside = false;
    m_focused = false;
    m_mouseHidden = false;
    m_mouseLocked = false;
    m_cursorHidden = false;
    m_pointerEnterSerial = 0;
    m_pDefaultCursor = nullptr;

}


//
//  DESC: Show or hide the window
//        Wayland windows become visible on first commit.
//        To hide, we can unmap by destroying and recreating the
//        xdg surface, but for simplicity we just commit an
//        empty/full surface.
//
void CWaylandWindow::Show(bool visible)
{
    if( m_pSurface == nullptr || m_pDisplay == nullptr )
        return;

    if( visible )
    {
        // The window appears with the first frame Vulkan presents
        wl_display_roundtrip(m_pDisplay);
    }
    else
    {
        m_mouseHidden = false;
        m_mouseLocked = false;
        m_focused = false;
        ApplyMouseCursor();
        m_pointerInside = false;
        ApplyMouseLock();

        // Attach a null buffer to hide
        wl_surface_attach(m_pSurface, nullptr, 0, 0);
        wl_surface_commit(m_pSurface);
        wl_display_flush(m_pDisplay);
    }

}


//
//  DESC: Show or hide the mouse pointer over the window
//
void CWaylandWindow::SetMouseVisible(bool visible)
{
    if( m_pDisplay == nullptr )
        return;

    const bool hidden = !visible;
    if( hidden == m_mouseHidden )
        return;

    m_mouseHidden = hidden;
    ApplyMouseCursor();
}


//
//  DESC: Confine or release the mouse pointer to the window
//
void CWaylandWindow::SetMouseLocked(bool locked)
{
    if( m_pDisplay == nullptr )
        return;

    if( locked == m_mouseLocked )
        return;

    m_mouseLocked = locked;
    ApplyMouseLock();
}


//
//  DESC: Can the mouse pointer be locked to the window
//
bool CWaylandWindow::CanLockMouse() const
{
    return (m_pPointerConstraints != nullptr);
}


//
//  DESC: Whether the cursor may be hidden in the current window state
//
bool CWaylandWindow::CanHideCursor() const
{
    // Without the pointer-constraints protocol, hiding only happens in
    // full screen.
    return m_fullscreen || (m_pPointerConstraints != nullptr);
}


//
//  DESC: Load the default cursor theme and cursor surface on demand
//
bool CWaylandWindow::EnsureDefaultCursor()
{
    if( (m_pDefaultCursor != nullptr) && (m_pCursorSurface != nullptr) )
        return true;

    if( (m_pShm == nullptr) || (m_pCompositor == nullptr) )
        return false;

    if( m_pCursorTheme == nullptr )
    {
        int cursorSize = 24;
        const char * pCursorSize = std::getenv("XCURSOR_SIZE");
        if( pCursorSize != nullptr )
        {
            const int value = std::atoi(pCursorSize);
            if( value > 0 )
                cursorSize = value;
        }

        const char * pTheme = std::getenv("XCURSOR_THEME");
        m_pCursorTheme = wl_cursor_theme_load(pTheme, cursorSize, m_pShm);
        if( m_pCursorTheme == nullptr )
            return false;
    }

    if( m_pDefaultCursor == nullptr )
    {
        m_pDefaultCursor = wl_cursor_theme_get_cursor(m_pCursorTheme, "default");
        if( m_pDefaultCursor == nullptr )
            m_pDefaultCursor = wl_cursor_theme_get_cursor(m_pCursorTheme, "left_ptr");
        if( m_pDefaultCursor == nullptr )
            return false;
    }

    if( m_pCursorSurface == nullptr )
        m_pCursorSurface = wl_compositor_create_surface(m_pCompositor);

    return (m_pCursorSurface != nullptr);
}


//
//  DESC: Show the default cursor (cursor-shape-v1 when available)
//
bool CWaylandWindow::ShowDefaultCursor()
{
    if( (m_pDisplay == nullptr) || (m_pPointer == nullptr) )
        return false;

    if( m_pCursorShapeDevice != nullptr )
    {
        wp_cursor_shape_device_v1_set_shape(
            m_pCursorShapeDevice, m_pointerEnterSerial,
            WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
        return true;
    }

    if( !EnsureDefaultCursor() || (m_pDefaultCursor->image_count < 1) )
        return false;

    const struct wl_cursor_image * pImage = m_pDefaultCursor->images[0];
    wl_surface_attach(m_pCursorSurface, wl_cursor_image_get_buffer(
        const_cast<struct wl_cursor_image *>(pImage)), 0, 0);
    wl_surface_damage(m_pCursorSurface, 0, 0, pImage->width, pImage->height);
    wl_pointer_set_cursor(
        m_pPointer, m_pointerEnterSerial, m_pCursorSurface,
        (int32_t)pImage->hotspot_x, (int32_t)pImage->hotspot_y);
    wl_surface_commit(m_pCursorSurface);
    return true;
}


//
//  DESC: Apply the cursor visibility for the current focus/pointer state
//
void CWaylandWindow::ApplyMouseCursor()
{
    if( (m_pDisplay == nullptr) || (m_pPointer == nullptr) || !m_pointerInside )
        return;

    const bool wantHidden = m_mouseHidden && m_focused && CanHideCursor();

    if( wantHidden == m_cursorHidden )
        return;

    if( wantHidden )
    {
        // Without a way to restore the default cursor, leave it visible.
        if( (m_pCursorShapeDevice == nullptr) && !EnsureDefaultCursor() )
            return;

        wl_pointer_set_cursor(m_pPointer, m_pointerEnterSerial, nullptr, 0, 0);
        m_cursorHidden = true;
        wl_display_flush(m_pDisplay);
    }
    else if( ShowDefaultCursor() )
    {
        m_cursorHidden = false;
        wl_display_flush(m_pDisplay);
    }
}


//
//  DESC: Confine or release the pointer to the window surface
//
void CWaylandWindow::ApplyMouseLock()
{
    if( m_pDisplay == nullptr )
        return;

    const bool wantLocked = m_mouseLocked && m_focused && !m_fullscreen &&
        (m_pPointerConstraints != nullptr) && (m_pSurface != nullptr) && (m_pPointer != nullptr);

    if( wantLocked && (m_pConfinedPointer == nullptr) )
    {
        m_pConfinedPointer = zwp_pointer_constraints_v1_confine_pointer(
            m_pPointerConstraints, m_pSurface, m_pPointer, nullptr,
            ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);

        if( m_pConfinedPointer != nullptr )
            zwp_confined_pointer_v1_add_listener(m_pConfinedPointer, &confinedPointerListener, this);

        wl_display_flush(m_pDisplay);
    }
    else if( !wantLocked && (m_pConfinedPointer != nullptr) )
    {
        zwp_confined_pointer_v1_destroy(m_pConfinedPointer);
        m_pConfinedPointer = nullptr;
        wl_display_flush(m_pDisplay);
    }
}


//
//  DESC: Set the window title
//
void CWaylandWindow::SetTitle(const std::string& title)
{
    if( m_pToplevel != nullptr )
        xdg_toplevel_set_title(m_pToplevel, title.c_str());

}


//
//  DESC: Set full screen mode
//
void CWaylandWindow::SetFullScreen(bool fullscreen)
{
    if( m_pToplevel == nullptr || m_fullscreen == fullscreen )
        return;

    m_fullscreen = fullscreen;

    if( fullscreen )
        xdg_toplevel_set_fullscreen(m_pToplevel, nullptr);
    else
        xdg_toplevel_unset_fullscreen(m_pToplevel);

    ApplyMouseCursor();
    ApplyMouseLock();

}


//
//  DESC: Set the windowed size. In a floating window the next frame uses
//        it; in full screen or maximized it's the size to go back to.
//
void CWaylandWindow::SetSize(int width, int height)
{
    m_windowedWidth = width;
    m_windowedHeight = height;

    if( !m_fullscreen && ((width != m_reportedWidth) || (height != m_reportedHeight)) )
    {
        m_width = width;
        m_height = height;
        m_reportedWidth = width;
        m_reportedHeight = height;

        CEvent event;
        std::memset(&event, 0, sizeof(event));
        event.resize.type = EVENT_WINDOW_RESIZE;
        event.resize.width = width;
        event.resize.height = height;
        CEventQueue::Instance().PushEvent(event);
    }

}


//
//  DESC: Center a windowed window of the given client size on the output.
//        Standard xdg-shell can't position a window; KDE's plasma shell
//        protocol supplies absolute positioning, and other compositors
//        keep their own placement.
//
void CWaylandWindow::CenterWindow(int width, int height)
{
    if( (m_pPlasmaShell != nullptr) && (m_pSurface != nullptr) &&
        (m_desktopWidth > 0) && (m_desktopHeight > 0) )
    {
        if( m_pPlasmaSurface == nullptr )
            m_pPlasmaSurface = org_kde_plasma_shell_get_surface(m_pPlasmaShell, m_pSurface);

        const int x = m_desktopX + ((m_desktopWidth - width) / 2);
        const int y = m_desktopY + ((m_desktopHeight - height) / 2);

        // The position takes effect on the surface's next commit, which the
        // next presented frame makes
        org_kde_plasma_surface_set_position(m_pPlasmaSurface, x, y);
    }
}


//
//  DESC: Get the size of the output's current mode. 0 x 0 until the
//        compositor sends it.
//
void CWaylandWindow::GetDesktopSize(int & width, int & height)
{
    width = m_desktopWidth;
    height = m_desktopHeight;

}


//
//  DESC: Request a compositor frame callback for the frame about to be
//        presented. Called before vkQueuePresentKHR commits the surface.
//        Up to MAX_FRAME_CALLBACKS may be pending so a frame is still
//        reported while one or two earlier frames are still in flight.
//  RET: bool - true when a callback was requested
//
bool CWaylandWindow::BeginFrameSync()
{
    if( (m_pDisplay == nullptr) || (m_pSurface == nullptr) || (m_pFrameQueue == nullptr) )
        return false;

    int slot = -1;
    for( int i = 0; i < MAX_FRAME_CALLBACKS; ++i )
    {
        if( m_pFrameCallbacks[i] == nullptr )
        {
            slot = i;
            break;
        }
    }

    if( slot < 0 )
        return false;

    struct wl_callback* pCallback = wl_surface_frame(m_pSurface);
    if( pCallback == nullptr )
        return false;

    wl_proxy_set_queue( reinterpret_cast<struct wl_proxy *>(pCallback), m_pFrameQueue );
    wl_callback_add_listener( pCallback, &frameSyncListener, this );
    m_pFrameCallbacks[slot] = pCallback;

    return true;
}


//
//  DESC: Take the local time of the latest compositor frame callback that
//        arrived since the previous call.
//  PARAM: time - receives the callback's local steady time
//  RET: bool - true when a new callback time was available
//
bool CWaylandWindow::TakeFrameSyncTime( std::chrono::steady_clock::time_point & time )
{
    if( !m_hasFrameSyncTime )
        return false;

    time = m_lastFrameSyncTime;
    m_hasFrameSyncTime = false;
    return true;
}


//
//  DESC: Frame callback done. Records when the compositor signaled the
//        frame and releases the callback object.
//
void CWaylandWindow::OnFrameSyncDone( struct wl_callback* callback, uint32_t /*time*/ )
{
    for( auto & pCallback : m_pFrameCallbacks )
    {
        if( pCallback == callback )
        {
            pCallback = nullptr;
            break;
        }
    }

    m_lastFrameSyncTime = std::chrono::steady_clock::now();
    m_hasFrameSyncTime = true;

    wl_callback_destroy( callback );
}


//
//  DESC: Dispatch Wayland events while waiting for the next paced frame
//        start. Reading events here timestamps frame callbacks when the
//        compositor sends them, rather than when the next frame polls.
//  PARAM: deadline - steady-clock time to wait until
//
void CWaylandWindow::WaitFramePacing( std::chrono::steady_clock::time_point deadline )
{
    if( m_pDisplay == nullptr )
    {
        std::this_thread::sleep_until( deadline );
        return;
    }

    while( true )
    {
        wl_display_dispatch_pending( m_pDisplay );
        if( m_pFrameQueue != nullptr )
            wl_display_dispatch_queue_pending( m_pDisplay, m_pFrameQueue );

        const auto now = std::chrono::steady_clock::now();
        if( now >= deadline )
            break;

        if( (wl_display_flush(m_pDisplay) < 0) && (errno != EAGAIN) )
            break;

        const auto remaining = std::chrono::ceil<std::chrono::milliseconds>( deadline - now ).count();
        if( remaining <= 0 )
            break;

        while( wl_display_prepare_read(m_pDisplay) != 0 )
        {
            wl_display_dispatch_pending( m_pDisplay );
            if( m_pFrameQueue != nullptr )
                wl_display_dispatch_queue_pending( m_pDisplay, m_pFrameQueue );

            if( std::chrono::steady_clock::now() >= deadline )
                return;
        }

        struct pollfd pfd;
        pfd.fd = wl_display_get_fd( m_pDisplay );
        pfd.events = POLLIN;
        pfd.revents = 0;

        const int pollResult = poll( &pfd, 1, static_cast<int>( remaining ) );
        if( pollResult > 0 )
        {
            if( wl_display_read_events( m_pDisplay ) < 0 )
                break;

            wl_display_dispatch_pending( m_pDisplay );
            if( m_pFrameQueue != nullptr )
                wl_display_dispatch_queue_pending( m_pDisplay, m_pFrameQueue );
        }
        else
        {
            wl_display_cancel_read( m_pDisplay );
            if( (pollResult < 0) && (errno == EINTR) )
                continue;
            break;
        }
    }
}


//
//  DESC: Poll Wayland events and push to the event queue
//
void CWaylandWindow::PollEvents()
{
    if( m_pDisplay == nullptr )
        return;

    // Flush outgoing requests
    wl_display_flush(m_pDisplay);

    // Dispatch any pending events (non-blocking)
    wl_display_dispatch_pending(m_pDisplay);
    if( m_pFrameQueue != nullptr )
        wl_display_dispatch_queue_pending(m_pDisplay, m_pFrameQueue);

    // Read events if available (non-blocking via prepare/read/cancel)
    while( wl_display_prepare_read(m_pDisplay) != 0 )
        wl_display_dispatch_pending(m_pDisplay);

    // Check if there are events to read without blocking
    struct pollfd pfd;
    pfd.fd = wl_display_get_fd(m_pDisplay);
    pfd.events = POLLIN;
    pfd.revents = 0;

    if( poll(&pfd, 1, 0) > 0 )
        wl_display_read_events(m_pDisplay);
    else
        wl_display_cancel_read(m_pDisplay);

    wl_display_dispatch_pending(m_pDisplay);
    if( m_pFrameQueue != nullptr )
        wl_display_dispatch_queue_pending(m_pDisplay, m_pFrameQueue);

}


//
//  DESC: Get the Vulkan instance extension the window's surface needs
//
const char* CWaylandWindow::GetVulkanSurfaceExtension() const
{
    return VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME;

}


//
//  DESC: Create a Vulkan surface for the window
//  PARAM: VkInstance instance - the instance the surface belongs to
//
VkSurfaceKHR CWaylandWindow::CreateVulkanSurface(VkInstance instance)
{
    VkWaylandSurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
    createInfo.display = m_pDisplay;
    createInfo.surface = m_pSurface;

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if( vkCreateWaylandSurfaceKHR(instance, &createInfo, nullptr, &surface) != VK_SUCCESS )
        throw NExcept::CCriticalException("Wayland Window Error!",
            "Failed to create the Vulkan surface.");

    return surface;

}


// ======================================================================
//  Wayland listener callback implementations
// ======================================================================

//
//  DESC: Registry global — bind compositor, shm, seat, xdg_wm_base
//
void CWaylandWindow::OnRegistryGlobal(struct wl_registry* registry,
    uint32_t name, const char* interface, uint32_t version)
{
    if( strcmp(interface, wl_compositor_interface.name) == 0 )
    {
        m_pCompositor = static_cast<struct wl_compositor*>(
            wl_registry_bind(registry, name, &wl_compositor_interface, 4));
    }
    else if( strcmp(interface, wl_seat_interface.name) == 0 )
    {
        m_pSeat = static_cast<struct wl_seat*>(
            wl_registry_bind(registry, name, &wl_seat_interface, 5));
        wl_seat_add_listener(m_pSeat, &seatListener, this);
    }
    else if( strcmp(interface, wl_shm_interface.name) == 0 )
    {
        m_pShm = static_cast<struct wl_shm*>(
            wl_registry_bind(registry, name, &wl_shm_interface, 1));
    }
    else if( strcmp(interface, zwp_pointer_constraints_v1_interface.name) == 0 )
    {
        m_pPointerConstraints = static_cast<struct zwp_pointer_constraints_v1*>(
            wl_registry_bind(registry, name, &zwp_pointer_constraints_v1_interface, 1));
    }
    else if( strcmp(interface, wp_cursor_shape_manager_v1_interface.name) == 0 )
    {
        m_pCursorShapeManager = static_cast<struct wp_cursor_shape_manager_v1*>(
            wl_registry_bind(registry, name, &wp_cursor_shape_manager_v1_interface, 1));
    }
    else if( strcmp(interface, xdg_wm_base_interface.name) == 0 )
    {
        m_pWmBase = static_cast<struct xdg_wm_base*>(
            wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
        xdg_wm_base_add_listener(m_pWmBase, &wmBaseListener, this);
    }
    else if( (strcmp(interface, wl_output_interface.name) == 0) && (m_pOutput == nullptr) )
    {
        // The first output gives the desktop size for the resolution list
        m_pOutput = static_cast<struct wl_output*>(
            wl_registry_bind(registry, name, &wl_output_interface, 2));
        wl_output_add_listener(m_pOutput, &outputListener, this);
    }
    else if( strcmp(interface, zxdg_decoration_manager_v1_interface.name) == 0 )
    {
        m_pDecorationManager = static_cast<struct zxdg_decoration_manager_v1*>(
            wl_registry_bind(registry, name, &zxdg_decoration_manager_v1_interface, 1));
    }
    else if( strcmp(interface, org_kde_plasma_shell_interface.name) == 0 )
    {
        m_pPlasmaShell = static_cast<struct org_kde_plasma_shell*>(
            wl_registry_bind(registry, name, &org_kde_plasma_shell_interface, 1));
    }

}


//
//  DESC: xdg_wm_base ping — must respond to keep the connection alive
//
void CWaylandWindow::OnWmBasePing(struct xdg_wm_base* wmBase, uint32_t serial)
{
    xdg_wm_base_pong(wmBase, serial);

}


//
//  DESC: xdg_surface configure — acknowledge the configuration
//
void CWaylandWindow::OnXdgSurfaceConfigure(struct xdg_surface* surface, uint32_t serial)
{
    xdg_surface_ack_configure(surface, serial);
    m_configured = true;

    // Push a resize event if the size changed
    if( (m_reportedWidth != 0) &&
        ((m_width != m_reportedWidth) || (m_height != m_reportedHeight)) )
    {
        m_reportedWidth = m_width;
        m_reportedHeight = m_height;

        CEvent event;
        std::memset(&event, 0, sizeof(event));
        event.resize.type = EVENT_WINDOW_RESIZE;
        event.resize.width = m_width;
        event.resize.height = m_height;
        CEventQueue::Instance().PushEvent(event);
    }

}


//
//  DESC: xdg_toplevel configure — handle size changes
//
void CWaylandWindow::OnToplevelConfigure(struct xdg_toplevel* /*toplevel*/,
    int32_t width, int32_t height, struct wl_array* states)
{
    // Full screen, maximized, tiled, and a drag resize set the size.
    // Otherwise the window keeps the size the client picked: a compositor
    // leaving full screen sends the size it saved, not the one SetSize() set.
    bool compositorSized = false;
    bool resizing = false;

    const uint32_t * pState = static_cast<const uint32_t *>(states->data);
    const size_t stateCount = states->size / sizeof(uint32_t);

    for( size_t i = 0; i < stateCount; ++i )
    {
        if( pState[i] == XDG_TOPLEVEL_STATE_RESIZING )
            resizing = true;

        if( (pState[i] != XDG_TOPLEVEL_STATE_ACTIVATED) && (pState[i] != XDG_TOPLEVEL_STATE_SUSPENDED) )
            compositorSized = true;
    }

    // If width/height are 0, the compositor is letting us choose
    if( compositorSized && (width > 0) && (height > 0) )
    {
        m_width = width;
        m_height = height;

        // A drag resize is the player picking a new windowed size
        if( resizing )
        {
            m_windowedWidth = width;
            m_windowedHeight = height;
        }
    }
    else
    {
        m_width = m_windowedWidth;
        m_height = m_windowedHeight;
    }

}


//
//  DESC: wl_output geometry - record the output's global position
//
void CWaylandWindow::OnOutputGeometry(int32_t x, int32_t y)
{
    m_desktopX = x;
    m_desktopY = y;

}


//
//  DESC: wl_output mode — record the current mode as the desktop size
//
void CWaylandWindow::OnOutputMode(uint32_t flags, int32_t width, int32_t height)
{
    if( (flags & WL_OUTPUT_MODE_CURRENT) != 0 )
    {
        m_desktopWidth = width;
        m_desktopHeight = height;
    }

}


//
//  DESC: xdg_toplevel close — user clicked the close button
//
void CWaylandWindow::OnToplevelClose(struct xdg_toplevel* /*toplevel*/)
{
    CEvent event;
    std::memset(&event, 0, sizeof(event));
    event.type = EVENT_QUIT;
    CEventQueue::Instance().PushEvent(event);

}


//
//  DESC: Keyboard focus entered the window
//
void CWaylandWindow::OnKeyboardEnter(struct wl_keyboard* /*keyboard*/,
    uint32_t /*serial*/, struct wl_surface* /*surface*/, struct wl_array* /*keys*/)
{
    m_focused = true;
    ApplyMouseCursor();
    ApplyMouseLock();

    CEvent event;
    std::memset(&event, 0, sizeof(event));
    event.type = EVENT_WINDOW_FOCUS_GAINED;
    CEventQueue::Instance().PushEvent(event);

}


//
//  DESC: Keyboard focus left the window
//
void CWaylandWindow::OnKeyboardLeave(struct wl_keyboard* /*keyboard*/,
    uint32_t /*serial*/, struct wl_surface* /*surface*/)
{
    m_focused = false;
    ApplyMouseCursor();
    ApplyMouseLock();

    CEvent event;
    std::memset(&event, 0, sizeof(event));
    event.type = EVENT_WINDOW_FOCUS_LOST;
    CEventQueue::Instance().PushEvent(event);

}


//
//  DESC: Pointer entered the window
//
void CWaylandWindow::OnPointerEnter(struct wl_pointer* /*pointer*/,
    uint32_t serial, struct wl_surface* /*surface*/,
    int32_t /*sx*/, int32_t /*sy*/)
{
    m_pointerInside = true;
    m_pointerEnterSerial = serial;
    m_cursorHidden = false;

    ApplyMouseLock();
    ApplyMouseCursor();

}


//
//  DESC: Pointer left the window
//
void CWaylandWindow::OnPointerLeave(struct wl_pointer* /*pointer*/,
    uint32_t /*serial*/, struct wl_surface* /*surface*/)
{
    m_pointerInside = false;
    m_cursorHidden = false;

}


//
//  DESC: Keyboard key event
//        Wayland key codes are Linux input event codes (evdev).
//        We pass them through directly for now.
//
void CWaylandWindow::OnKeyboardKey(struct wl_keyboard* /*keyboard*/,
    uint32_t /*serial*/, uint32_t /*time*/, uint32_t key, uint32_t state)
{
    CEvent event;
    std::memset(&event, 0, sizeof(event));

    event.key.type = (state == WL_KEYBOARD_KEY_STATE_PRESSED) ? EVENT_KEY_DOWN : EVENT_KEY_UP;
    event.key.keyCode = TranslateEvdevKey(key);
    event.key.repeat = false;

    CEventQueue::Instance().PushEvent(event);

}


//
//  DESC: Pointer motion event
//
void CWaylandWindow::OnPointerMotion(struct wl_pointer* /*pointer*/,
    uint32_t /*time*/, int32_t x, int32_t y)
{
    CEvent event;
    std::memset(&event, 0, sizeof(event));

    event.motion.type = EVENT_MOUSE_MOTION;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = x - m_lastMouseX;
    event.motion.yrel = y - m_lastMouseY;

    m_lastMouseX = x;
    m_lastMouseY = y;

    CEventQueue::Instance().PushEvent(event);

}


//
//  DESC: Pointer button event
//        Wayland uses Linux input event codes for buttons:
//        BTN_LEFT=0x110, BTN_RIGHT=0x111, BTN_MIDDLE=0x112
//        We map to 1=left, 2=middle, 3=right
//
void CWaylandWindow::OnPointerButton(struct wl_pointer* /*pointer*/,
    uint32_t /*serial*/, uint32_t /*time*/, uint32_t button, uint32_t state)
{
    CEvent event;
    std::memset(&event, 0, sizeof(event));

    event.button.type = (state == WL_POINTER_BUTTON_STATE_PRESSED)
        ? EVENT_MOUSE_BUTTON_DOWN : EVENT_MOUSE_BUTTON_UP;

    // Map Linux button codes to EMouseButton. Other buttons are ignored.
    switch( button )
    {
        case 0x110: event.button.button = MOUSE_BUTTON_LEFT; break;    // BTN_LEFT
        case 0x111: event.button.button = MOUSE_BUTTON_RIGHT; break;   // BTN_RIGHT
        case 0x112: event.button.button = MOUSE_BUTTON_MIDDLE; break;  // BTN_MIDDLE
        case 0x113: event.button.button = MOUSE_BUTTON_X1; break;      // BTN_SIDE
        case 0x114: event.button.button = MOUSE_BUTTON_X2; break;      // BTN_EXTRA
        case 0x115: event.button.button = MOUSE_BUTTON_X3; break;      // BTN_FORWARD
        case 0x116: event.button.button = MOUSE_BUTTON_X4; break;      // BTN_BACK
        case 0x117: event.button.button = MOUSE_BUTTON_X5; break;      // BTN_TASK
        default:    event.button.button = static_cast<EMouseButton>(0); break;
    }

    if( event.button.button != 0 )
    {
        event.button.x = m_lastMouseX;
        event.button.y = m_lastMouseY;

        CEventQueue::Instance().PushEvent(event);
    }

}


//
//  DESC: Pointer axis (wheel or touchpad scroll). Collected until the frame event.
//        Axis 0 is vertical, where + is down; axis 1 is horizontal, where + is right.
//
void CWaylandWindow::OnPointerAxis(uint32_t axis, int32_t value)
{
    if( axis < 2 )
        m_wheelValue[axis] += (float)wl_fixed_to_double(value);

}


//
//  DESC: Pointer axis in wheel notches. Sent with the axis event for a mouse wheel.
//
void CWaylandWindow::OnPointerAxisDiscrete(uint32_t axis, int32_t discrete)
{
    if( axis < 2 )
    {
        m_wheelDiscrete[axis] += discrete;
        m_wheelHasDiscrete[axis] = true;
    }

}


//
//  DESC: Pointer frame: the end of a group of pointer events. Send the wheel
//        scroll collected in it. A wheel sends notches; a touchpad sends only
//        smooth amounts, where about 10 is one notch.
//
void CWaylandWindow::OnPointerFrame()
{
    float scroll[2];
    for( int axis = 0; axis < 2; ++axis )
        scroll[axis] = m_wheelHasDiscrete[axis] ? (float)m_wheelDiscrete[axis] : (m_wheelValue[axis] / 10.f);

    if( (scroll[0] != 0.f) || (scroll[1] != 0.f) )
    {
        CEvent event;
        std::memset(&event, 0, sizeof(event));

        // The engine's +y scrolls up
        event.wheel.type = EVENT_MOUSE_WHEEL;
        event.wheel.y = -scroll[0];
        event.wheel.x = scroll[1];
        event.wheel.mouseX = m_lastMouseX;
        event.wheel.mouseY = m_lastMouseY;

        CEventQueue::Instance().PushEvent(event);
    }

    for( int axis = 0; axis < 2; ++axis )
    {
        m_wheelValue[axis] = 0.f;
        m_wheelDiscrete[axis] = 0;
        m_wheelHasDiscrete[axis] = false;
    }

}

#endif
