
//
//  FILE:  x11window.cpp
//  DESC:  X11 window implementation using Xlib
//

#ifdef __linux__

// Physical component dependency
#include <system/x11window.h>

// Standard lib dependencies
#include <cstring>

// X11 lib dependencies
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>

// Vulkan dependencies. The window's header already includes vulkan.h,
// so include the platform's surface header directly.
#include <vulkan/vulkan_xlib.h>

// Game lib dependencies
#include <system/event.h>
#include <system/eventqueue.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Translate X11 keysym to engine key code
//        For now, pass through the X11 keysym directly.
//        A full mapping table can be added later.
//
static EKeyCode TranslateKeysym(KeySym sym)
{
    // Printable ASCII maps directly
    if( sym >= 0x20 && sym <= 0x7E )
        return static_cast<EKeyCode>(sym);

    switch( sym )
    {
        case XK_BackSpace:    return KEY_BACKSPACE;
        case XK_Tab:          return KEY_TAB;
        case XK_Return:       return KEY_RETURN;
        case XK_Escape:       return KEY_ESCAPE;
        case XK_Delete:       return KEY_DELETE;
        case XK_Up:           return KEY_UP;
        case XK_Down:         return KEY_DOWN;
        case XK_Left:         return KEY_LEFT;
        case XK_Right:        return KEY_RIGHT;
        case XK_Insert:       return KEY_INSERT;
        case XK_Home:         return KEY_HOME;
        case XK_End:          return KEY_END;
        case XK_Page_Up:      return KEY_PAGEUP;
        case XK_Page_Down:    return KEY_PAGEDOWN;
        case XK_F1:           return KEY_F1;
        case XK_F2:           return KEY_F2;
        case XK_F3:           return KEY_F3;
        case XK_F4:           return KEY_F4;
        case XK_F5:           return KEY_F5;
        case XK_F6:           return KEY_F6;
        case XK_F7:           return KEY_F7;
        case XK_F8:           return KEY_F8;
        case XK_F9:           return KEY_F9;
        case XK_F10:          return KEY_F10;
        case XK_F11:          return KEY_F11;
        case XK_F12:          return KEY_F12;
        case XK_Shift_L:      return KEY_LSHIFT;
        case XK_Shift_R:      return KEY_RSHIFT;
        case XK_Control_L:    return KEY_LCTRL;
        case XK_Control_R:    return KEY_RCTRL;
        case XK_Alt_L:        return KEY_LALT;
        case XK_Alt_R:        return KEY_RALT;
        case XK_Caps_Lock:    return KEY_CAPSLOCK;
        case XK_Num_Lock:     return KEY_NUMLOCK;
        case XK_Scroll_Lock:  return KEY_SCROLLLOCK;
        case XK_Print:        return KEY_PRINTSCREEN;
        case XK_Pause:        return KEY_PAUSE;
        case XK_KP_0:         return KEY_KP_0;
        case XK_KP_1:         return KEY_KP_1;
        case XK_KP_2:         return KEY_KP_2;
        case XK_KP_3:         return KEY_KP_3;
        case XK_KP_4:         return KEY_KP_4;
        case XK_KP_5:         return KEY_KP_5;
        case XK_KP_6:         return KEY_KP_6;
        case XK_KP_7:         return KEY_KP_7;
        case XK_KP_8:         return KEY_KP_8;
        case XK_KP_9:         return KEY_KP_9;
        case XK_KP_Decimal:   return KEY_KP_PERIOD;
        case XK_KP_Divide:    return KEY_KP_DIVIDE;
        case XK_KP_Multiply:  return KEY_KP_MULTIPLY;
        case XK_KP_Subtract:  return KEY_KP_MINUS;
        case XK_KP_Add:       return KEY_KP_PLUS;
        case XK_KP_Enter:     return KEY_KP_ENTER;
        case XK_KP_Equal:     return KEY_KP_EQUALS;
        default:              return KEY_UNKNOWN;
    }

}


//
//  DESC: Map an X11 mouse button to an engine button. 1 to 3 are left,
//        middle, and right, 4 to 7 are the wheel, and 8 and up are the extra
//        buttons. Returns 0 for the wheel and buttons past MOUSE_BUTTON_X8.
//
static EMouseButton MapX11Button(unsigned int button)
{
    EMouseButton result = static_cast<EMouseButton>(0);

    if( button == 1 )
        result = MOUSE_BUTTON_LEFT;

    else if( button == 2 )
        result = MOUSE_BUTTON_MIDDLE;

    else if( button == 3 )
        result = MOUSE_BUTTON_RIGHT;

    else if( (button >= 8) && ((button - 8 + MOUSE_BUTTON_X1) < MOUSE_BUTTON_MAX) )
        result = static_cast<EMouseButton>(button - 8 + MOUSE_BUTTON_X1);

    return result;
}


//
//  DESC: Constructor
//
CX11Window::CX11Window() :
    m_pDisplay(nullptr),
    m_window(0),
    m_wmDeleteMessage(0),
    m_width(0),
    m_height(0),
    m_fullscreen(false)
{
}


//
//  DESC: Destructor
//
CX11Window::~CX11Window()
{
    Destroy();

}


//
//  DESC: Create the window
//
void CX11Window::Create(int width, int height, const char* title)
{
    // Open the X display
    m_pDisplay = XOpenDisplay(nullptr);
    if( m_pDisplay == nullptr )
        throw NExcept::CCriticalException("X11 Window Error!",
            "Failed to open X display.");

    int screen = DefaultScreen(m_pDisplay);
    Window rootWindow = RootWindow(m_pDisplay, screen);
    Visual* pVisual = DefaultVisual(m_pDisplay, screen);
    int depth = DefaultDepth(m_pDisplay, screen);

    // Set window attributes
    XSetWindowAttributes xattr;
    xattr.background_pixel = BlackPixel(m_pDisplay, screen);
    xattr.border_pixel = 0;
    xattr.colormap = XCreateColormap(m_pDisplay, rootWindow, pVisual, AllocNone);
    xattr.event_mask =
        KeyPressMask | KeyReleaseMask |
        ButtonPressMask | ButtonReleaseMask |
        PointerMotionMask |
        StructureNotifyMask |
        FocusChangeMask |
        ExposureMask;

    // Create the window
    m_window = XCreateWindow(
        m_pDisplay,
        rootWindow,
        0, 0,                       // position (WM will override)
        width, height,
        0,                          // border width
        depth,
        InputOutput,
        pVisual,
        CWBackPixel | CWBorderPixel | CWColormap | CWEventMask,
        &xattr );

    if( m_window == 0 )
        throw NExcept::CCriticalException("X11 Window Error!",
            "Failed to create X11 window.");

    // Set the window title
    if( title != nullptr && title[0] != '\0' )
        XStoreName(m_pDisplay, m_window, title);

    // Register for WM_DELETE_WINDOW so clicking X sends ClientMessage
    m_wmDeleteMessage = XInternAtom(m_pDisplay, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(m_pDisplay, m_window, &m_wmDeleteMessage, 1);

    m_width = width;
    m_height = height;

}


//
//  DESC: Destroy the window and free resources
//
void CX11Window::Destroy()
{
    if( m_pDisplay != nullptr )
    {
        if( m_window != 0 )
        {
            XDestroyWindow(m_pDisplay, m_window);
            m_window = 0;
        }

        XCloseDisplay(m_pDisplay);
        m_pDisplay = nullptr;
    }

}


//
//  DESC: Show or hide the window
//
void CX11Window::Show(bool visible)
{
    if( m_pDisplay == nullptr )
        return;

    if( visible )
    {
        XMapWindow(m_pDisplay, m_window);
        XFlush(m_pDisplay);
    }
    else
    {
        XUnmapWindow(m_pDisplay, m_window);
        XFlush(m_pDisplay);
    }

}


//
//  DESC: Set the window title
//
void CX11Window::SetTitle(const std::string& title)
{
    if( m_pDisplay == nullptr )
        return;

    XStoreName(m_pDisplay, m_window, title.c_str());
    XFlush(m_pDisplay);

}


//
//  DESC: Set full screen mode using _NET_WM_STATE_FULLSCREEN
//
void CX11Window::SetFullScreen(bool fullscreen)
{
    if( m_pDisplay == nullptr || m_fullscreen == fullscreen )
        return;

    m_fullscreen = fullscreen;

    Atom wmState = XInternAtom(m_pDisplay, "_NET_WM_STATE", False);
    Atom wmFullscreen = XInternAtom(m_pDisplay, "_NET_WM_STATE_FULLSCREEN", False);

    XEvent xev;
    std::memset(&xev, 0, sizeof(xev));
    xev.type = ClientMessage;
    xev.xclient.window = m_window;
    xev.xclient.message_type = wmState;
    xev.xclient.format = 32;
    xev.xclient.data.l[0] = fullscreen ? 1 : 0;    // _NET_WM_STATE_ADD or _REMOVE
    xev.xclient.data.l[1] = wmFullscreen;
    xev.xclient.data.l[2] = 0;

    XSendEvent(
        m_pDisplay,
        DefaultRootWindow(m_pDisplay),
        False,
        SubstructureRedirectMask | SubstructureNotifyMask,
        &xev );

    XFlush(m_pDisplay);

}


//
//  DESC: Set the windowed size. The ConfigureNotify sends the resize event.
//        In full screen the window manager restores the size it saved
//        when the window left, so the device sets it again after that.
//
void CX11Window::SetSize(int width, int height)
{
    if( (m_pDisplay != nullptr) && !m_fullscreen )
    {
        XResizeWindow(m_pDisplay, m_window, width, height);
        XFlush(m_pDisplay);
    }
}


//
//  DESC: Get the size of the X screen the window is on
//
void CX11Window::GetDesktopSize(int & width, int & height)
{
    width = 0;
    height = 0;

    if( m_pDisplay != nullptr )
    {
        const int screen = DefaultScreen(m_pDisplay);
        width = DisplayWidth(m_pDisplay, screen);
        height = DisplayHeight(m_pDisplay, screen);
    }
}


//
//  DESC: Poll native X11 events and push them to the event queue
//
void CX11Window::PollEvents()
{
    if( m_pDisplay == nullptr )
        return;

    XEvent xev;

    while( XPending(m_pDisplay) > 0 )
    {
        XNextEvent(m_pDisplay, &xev);

        CEvent event;
        std::memset(&event, 0, sizeof(event));

        switch( xev.type )
        {
            case KeyPress:
            {
                KeySym sym = XLookupKeysym(&xev.xkey, 0);
                event.key.type = EVENT_KEY_DOWN;
                event.key.keyCode = TranslateKeysym(sym);
                event.key.repeat = false;
                CEventQueue::Instance().PushEvent(event);
                break;
            }

            case KeyRelease:
            {
                // Check for auto-repeat: if the next event is a KeyPress
                // for the same key at the same time, it's a repeat
                bool isRepeat = false;
                if( XPending(m_pDisplay) > 0 )
                {
                    XEvent nextEvent;
                    XPeekEvent(m_pDisplay, &nextEvent);
                    if( nextEvent.type == KeyPress &&
                        nextEvent.xkey.keycode == xev.xkey.keycode &&
                        nextEvent.xkey.time == xev.xkey.time )
                    {
                        // Consume the paired KeyPress
                        XNextEvent(m_pDisplay, &nextEvent);
                        isRepeat = true;

                        // Push as a repeat key down
                        event.key.type = EVENT_KEY_DOWN;
                        KeySym sym = XLookupKeysym(&xev.xkey, 0);
                        event.key.keyCode = TranslateKeysym(sym);
                        event.key.repeat = true;
                        CEventQueue::Instance().PushEvent(event);
                        break;
                    }
                }

                if( !isRepeat )
                {
                    KeySym sym = XLookupKeysym(&xev.xkey, 0);
                    event.key.type = EVENT_KEY_UP;
                    event.key.keyCode = TranslateKeysym(sym);
                    event.key.repeat = false;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            case ButtonPress:
            {
                // Buttons 4 to 7 are the wheel: up, down, left, right
                if( (xev.xbutton.button >= 4) && (xev.xbutton.button <= 7) )
                {
                    event.wheel.type = EVENT_MOUSE_WHEEL;
                    event.wheel.y = (xev.xbutton.button == 4) ? 1.f : ((xev.xbutton.button == 5) ? -1.f : 0.f);
                    event.wheel.x = (xev.xbutton.button == 7) ? 1.f : ((xev.xbutton.button == 6) ? -1.f : 0.f);
                    event.wheel.mouseX = xev.xbutton.x;
                    event.wheel.mouseY = xev.xbutton.y;
                    CEventQueue::Instance().PushEvent(event);
                }
                else if( MapX11Button(xev.xbutton.button) != 0 )
                {
                    event.button.type = EVENT_MOUSE_BUTTON_DOWN;
                    event.button.button = MapX11Button(xev.xbutton.button);
                    event.button.x = xev.xbutton.x;
                    event.button.y = xev.xbutton.y;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            case ButtonRelease:
            {
                // The wheel buttons (4 to 7) only send a press
                if( MapX11Button(xev.xbutton.button) != 0 )
                {
                    event.button.type = EVENT_MOUSE_BUTTON_UP;
                    event.button.button = MapX11Button(xev.xbutton.button);
                    event.button.x = xev.xbutton.x;
                    event.button.y = xev.xbutton.y;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            case MotionNotify:
            {
                event.motion.type = EVENT_MOUSE_MOTION;
                event.motion.x = xev.xmotion.x;
                event.motion.y = xev.xmotion.y;
                event.motion.xrel = 0;
                event.motion.yrel = 0;
                CEventQueue::Instance().PushEvent(event);
                break;
            }

            case ConfigureNotify:
            {
                int newWidth = xev.xconfigure.width;
                int newHeight = xev.xconfigure.height;

                // Only push the event on actual size changes
                if( (newWidth != m_width) || (newHeight != m_height) )
                {
                    m_width = newWidth;
                    m_height = newHeight;

                    event.resize.type = EVENT_WINDOW_RESIZE;
                    event.resize.width = newWidth;
                    event.resize.height = newHeight;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            case FocusIn:
            case FocusOut:
            {
                // Ignore the focus changes X sends around keyboard grabs
                if( xev.xfocus.mode == NotifyNormal || xev.xfocus.mode == NotifyWhileGrabbed )
                {
                    event.type = (xev.type == FocusIn) ? EVENT_WINDOW_FOCUS_GAINED : EVENT_WINDOW_FOCUS_LOST;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            case ClientMessage:
            {
                if( static_cast<Atom>(xev.xclient.data.l[0]) == m_wmDeleteMessage )
                {
                    event.type = EVENT_QUIT;
                    CEventQueue::Instance().PushEvent(event);
                }
                break;
            }

            default:
                break;
        }
    }

}


//
//  DESC: Get the Vulkan instance extension the window's surface needs
//
const char* CX11Window::GetVulkanSurfaceExtension() const
{
    return VK_KHR_XLIB_SURFACE_EXTENSION_NAME;

}


//
//  DESC: Create a Vulkan surface for the window
//  PARAM: VkInstance instance - the instance the surface belongs to
//
VkSurfaceKHR CX11Window::CreateVulkanSurface(VkInstance instance)
{
    VkXlibSurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
    createInfo.dpy = m_pDisplay;
    createInfo.window = m_window;

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if( vkCreateXlibSurfaceKHR(instance, &createInfo, nullptr, &surface) != VK_SUCCESS )
        throw NExcept::CCriticalException("X11 Window Error!",
            "Failed to create the Vulkan surface.");

    return surface;

}

#endif
