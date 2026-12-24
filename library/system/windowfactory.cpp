
//
//  FILE:  windowfactory.cpp
//  DESC:  Factory function to create the appropriate
//         native window based on the platform.
//

// Physical component dependency
#include <system/windowfactory.h>

// Game lib dependencies
#include <system/iwindow.h>
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>

#ifdef __linux__
    #include <system/waylandwindow.h>
    #include <system/x11window.h>
    #include <system/pointer-constraints-unstable-v1-client-protocol.h>
    #include <wayland-client.h>
    #include <X11/Xlib.h>
    #include <cstring>
#endif

#ifdef _WIN32
    #include <system/windowswindow.h>
#endif

#ifdef __linux__
//
//  DESC: Check whether the Wayland registry advertises pointer constraints
//
static void RegistryGlobal(void* data, struct wl_registry* /*registry*/,
    uint32_t /*name*/, const char* interface, uint32_t /*version*/)
{
    if( strcmp(interface, zwp_pointer_constraints_v1_interface.name) == 0 )
        *static_cast<bool *>(data) = true;
}

static void RegistryGlobalRemove(void* /*data*/, struct wl_registry* /*registry*/,
    uint32_t /*name*/)
{
}

static const struct wl_registry_listener registryListener = {
    RegistryGlobal,
    RegistryGlobalRemove
};
#endif


//
//  DESC: Create a native window for the current platform
//
std::unique_ptr<IWindow> CreateNativeWindow()
{
    #ifdef __linux__

    // Try Wayland first
    struct wl_display* pDisplay = wl_display_connect(nullptr);
    if( pDisplay != nullptr )
    {
        bool canLockCursor = false;
        struct wl_registry* pRegistry = wl_display_get_registry(pDisplay);
        if( pRegistry != nullptr )
        {
            wl_registry_add_listener(pRegistry, &registryListener, &canLockCursor);
            wl_display_roundtrip(pDisplay);
            wl_registry_destroy(pRegistry);
        }

        wl_display_disconnect(pDisplay);
        NGenFunc::PostDebugMsg("Windowing system: Wayland");
        NGenFunc::PostDebugMsg( std::string("Cursor lock to window: ") + (canLockCursor ? "true" : "false") );
        return std::make_unique<CWaylandWindow>();
    }

    // Fall back to X11
    Display* pX11Display = XOpenDisplay(nullptr);
    if( pX11Display != nullptr )
    {
        XCloseDisplay(pX11Display);
        NGenFunc::PostDebugMsg("Windowing system: X11");
        NGenFunc::PostDebugMsg("Cursor lock to window: true");
        return std::make_unique<CX11Window>();
    }

    throw NExcept::CCriticalException("Window Creation Error!",
        "No display server available. Neither Wayland nor X11 could be connected.");

    #elif defined(_WIN32)

    NGenFunc::PostDebugMsg("Windowing system: Windows");
    NGenFunc::PostDebugMsg("Cursor lock to window: true");
    return std::make_unique<CWindowsWindow>();

    #else

    throw NExcept::CCriticalException("Window Creation Error!",
        "Unsupported platform.");

    #endif
}
