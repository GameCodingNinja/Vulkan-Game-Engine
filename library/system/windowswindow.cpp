
//
//  FILE:  windowswindow.cpp
//  DESC:  Windows window implementation using Win32 API
//

#ifdef _WIN32

// Physical component dependency
#include <system/windowswindow.h>

// Standard lib dependencies
#include <cstring>

// Vulkan dependencies. The window's header already includes vulkan.h,
// so include the platform's surface header directly.
#include <vulkan/vulkan_win32.h>

// Game lib dependencies
#include <system/event.h>
#include <system/eventqueue.h>
#include <managers/actionmanager.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>


//
//  DESC: Static WndProc — routes messages to the instance
//
static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CWindowsWindow* pWindow = nullptr;

    if( msg == WM_NCCREATE )
    {
        // Store the instance pointer passed via CreateWindowEx
        CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
        pWindow = static_cast<CWindowsWindow*>(pCreate->lpCreateParams);
        SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pWindow));
    }
    else
    {
        pWindow = reinterpret_cast<CWindowsWindow*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));
    }

    if( pWindow != nullptr )
        return pWindow->HandleMessage(hWnd, msg, wParam, lParam);

    return DefWindowProc(hWnd, msg, wParam, lParam);
}


//
//  DESC: Translate Win32 virtual key code to engine key code
//        For now, pass through the VK code directly.
//
static EKeyCode TranslateVirtualKey(WPARAM vk)
{
    // Printable ASCII: Windows VK codes for 0-9 and A-Z match ASCII uppercase.
    // Our EKeyCode uses lowercase for letters, so convert.
    if( vk >= 'A' && vk <= 'Z' )
        return static_cast<EKeyCode>(vk - 'A' + KEY_A);

    if( vk >= '0' && vk <= '9' )
        return static_cast<EKeyCode>(vk);

    switch( vk )
    {
        case VK_BACK:       return KEY_BACKSPACE;
        case VK_TAB:        return KEY_TAB;
        case VK_RETURN:     return KEY_RETURN;
        case VK_ESCAPE:     return KEY_ESCAPE;
        case VK_SPACE:      return KEY_SPACE;
        case VK_DELETE:     return KEY_DELETE;

        // Navigation
        case VK_UP:         return KEY_UP;
        case VK_DOWN:       return KEY_DOWN;
        case VK_LEFT:       return KEY_LEFT;
        case VK_RIGHT:      return KEY_RIGHT;
        case VK_INSERT:     return KEY_INSERT;
        case VK_HOME:       return KEY_HOME;
        case VK_END:        return KEY_END;
        case VK_PRIOR:      return KEY_PAGEUP;
        case VK_NEXT:       return KEY_PAGEDOWN;

        // Function keys
        case VK_F1:         return KEY_F1;
        case VK_F2:         return KEY_F2;
        case VK_F3:         return KEY_F3;
        case VK_F4:         return KEY_F4;
        case VK_F5:         return KEY_F5;
        case VK_F6:         return KEY_F6;
        case VK_F7:         return KEY_F7;
        case VK_F8:         return KEY_F8;
        case VK_F9:         return KEY_F9;
        case VK_F10:        return KEY_F10;
        case VK_F11:        return KEY_F11;
        case VK_F12:        return KEY_F12;

        // Modifiers
        case VK_LSHIFT:     return KEY_LSHIFT;
        case VK_RSHIFT:     return KEY_RSHIFT;
        case VK_LCONTROL:   return KEY_LCTRL;
        case VK_RCONTROL:   return KEY_RCTRL;
        case VK_LMENU:      return KEY_LALT;
        case VK_RMENU:      return KEY_RALT;

        // Lock keys
        case VK_CAPITAL:    return KEY_CAPSLOCK;
        case VK_NUMLOCK:    return KEY_NUMLOCK;
        case VK_SCROLL:     return KEY_SCROLLLOCK;

        // Special
        case VK_SNAPSHOT:   return KEY_PRINTSCREEN;
        case VK_PAUSE:      return KEY_PAUSE;

        // Numpad
        case VK_NUMPAD0:    return KEY_KP_0;
        case VK_NUMPAD1:    return KEY_KP_1;
        case VK_NUMPAD2:    return KEY_KP_2;
        case VK_NUMPAD3:    return KEY_KP_3;
        case VK_NUMPAD4:    return KEY_KP_4;
        case VK_NUMPAD5:    return KEY_KP_5;
        case VK_NUMPAD6:    return KEY_KP_6;
        case VK_NUMPAD7:    return KEY_KP_7;
        case VK_NUMPAD8:    return KEY_KP_8;
        case VK_NUMPAD9:    return KEY_KP_9;
        case VK_DECIMAL:    return KEY_KP_PERIOD;
        case VK_DIVIDE:     return KEY_KP_DIVIDE;
        case VK_MULTIPLY:   return KEY_KP_MULTIPLY;
        case VK_SUBTRACT:   return KEY_KP_MINUS;
        case VK_ADD:        return KEY_KP_PLUS;

        // Punctuation (OEM keys — US layout)
        case VK_OEM_1:      return KEY_SEMICOLON;
        case VK_OEM_PLUS:   return KEY_EQUALS;
        case VK_OEM_COMMA:  return KEY_COMMA;
        case VK_OEM_MINUS:  return KEY_MINUS;
        case VK_OEM_PERIOD: return KEY_PERIOD;
        case VK_OEM_2:      return KEY_SLASH;
        case VK_OEM_3:      return KEY_GRAVE;
        case VK_OEM_4:      return KEY_LEFTBRACKET;
        case VK_OEM_5:      return KEY_BACKSLASH;
        case VK_OEM_6:      return KEY_RIGHTBRACKET;
        case VK_OEM_7:      return KEY_APOSTROPHE;

        default:            return KEY_UNKNOWN;
    }

}


//
//  DESC: Translate a key message to an engine key code. The message only
//        says shift, ctrl, or alt, so the scan code and extended-key bit
//        tell left from right, and the main enter key from the numpad's.
//
static EKeyCode TranslateKeyMessage(WPARAM vk, LPARAM lParam)
{
    const bool extended = (lParam & 0x01000000) != 0;
    EKeyCode keyCode = TranslateVirtualKey(vk);

    if( vk == VK_SHIFT )
        keyCode = (MapVirtualKey((lParam >> 16) & 0xFF, MAPVK_VSC_TO_VK_EX) == VK_RSHIFT) ? KEY_RSHIFT : KEY_LSHIFT;

    else if( vk == VK_CONTROL )
        keyCode = extended ? KEY_RCTRL : KEY_LCTRL;

    else if( vk == VK_MENU )
        keyCode = extended ? KEY_RALT : KEY_LALT;

    else if( (vk == VK_RETURN) && extended )
        keyCode = KEY_KP_ENTER;

    return keyCode;

}


//
//  DESC: Map Win32 mouse button message to button index
//        1=left, 2=middle, 3=right
//
static EMouseButton MapMouseButton(UINT msg)
{
    switch( msg )
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:   return MOUSE_BUTTON_LEFT;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:   return MOUSE_BUTTON_MIDDLE;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:   return MOUSE_BUTTON_RIGHT;
        default:              return static_cast<EMouseButton>(0);
    }

}


//
//  DESC: Constructor
//
CWindowsWindow::CWindowsWindow() :
    m_hWnd(nullptr),
    m_className("VulkanGameWindow"),
    m_width(0),
    m_height(0),
    m_fullscreen(false),
    m_focused(false),
    m_mouseHidden(false),
    m_mouseLocked(false),
    m_clipApplied(false),
    m_savedStyle(0),
    m_lastMousePos{0, 0}
{
    std::memset(&m_savedPlacement, 0, sizeof(m_savedPlacement));
    m_savedPlacement.length = sizeof(WINDOWPLACEMENT);

}


//
//  DESC: Destructor
//
CWindowsWindow::~CWindowsWindow()
{
    Destroy();

}


//
//  DESC: Create the window
//
void CWindowsWindow::Create(int width, int height, const char* title)
{
    HINSTANCE hInstance = GetModuleHandle(nullptr);

    // Register window class
    WNDCLASSEXA wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = m_className.c_str();

    if( !RegisterClassExA(&wc) )
    {
        DWORD err = GetLastError();
        throw NExcept::CCriticalException("Windows Window Error!",
            NGenFunc::FormatString("Failed to register window class. GetLastError: %d", err));
    }

    // Calculate window rect to get the desired client area size
    RECT rect = { 0, 0, width, height };
    DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&rect, style, FALSE);

    int windowWidth = rect.right - rect.left;
    int windowHeight = rect.bottom - rect.top;

    // Center the window on the screen
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - windowWidth) / 2;
    int posY = (screenH - windowHeight) / 2;

    // Create the window (pass 'this' so WndProc can find us)
    m_hWnd = CreateWindowExA(
        0,
        m_className.c_str(),
        (title != nullptr) ? title : "",
        style,
        posX, posY,
        windowWidth, windowHeight,
        nullptr,        // parent
        nullptr,        // menu
        hInstance,
        this );         // lpParam → stored in GWLP_USERDATA

    if( m_hWnd == nullptr )
    {
        DWORD err = GetLastError();
        throw NExcept::CCriticalException("Windows Window Error!",
            NGenFunc::FormatString("Failed to create window. GetLastError: %d", err));
    }

    m_width = width;
    m_height = height;

    GetCursorPos(&m_lastMousePos);

}


//
//  DESC: Destroy the window and free resources
//
void CWindowsWindow::Destroy()
{
    if( m_hWnd != nullptr )
    {
        m_focused = false;
        m_mouseHidden = false;
        m_mouseLocked = false;
        ApplyMouseLock();
        ApplyMouseCursor();

        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }

    UnregisterClassA(m_className.c_str(), GetModuleHandle(nullptr));

}


//
//  DESC: Show or hide the window
//
void CWindowsWindow::Show(bool visible)
{
    if( m_hWnd == nullptr )
        return;

    if( !visible )
    {
        m_focused = false;
        m_mouseHidden = false;
        m_mouseLocked = false;
        ApplyMouseLock();
        ApplyMouseCursor();
    }

    ShowWindow(m_hWnd, visible ? SW_SHOW : SW_HIDE);
    if( visible )
        UpdateWindow(m_hWnd);

}


//
//  DESC: Show or hide the mouse pointer over the window
//
void CWindowsWindow::SetMouseVisible(bool visible)
{
    if( m_hWnd == nullptr )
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
void CWindowsWindow::SetMouseLocked(bool locked)
{
    if( m_hWnd == nullptr )
        return;

    if( locked == m_mouseLocked )
        return;

    m_mouseLocked = locked;
    ApplyMouseLock();
}


//
//  DESC: Can the mouse pointer be locked to the window
//
bool CWindowsWindow::CanLockMouse() const
{
    return true;
}


//
//  DESC: Apply the cursor visibility for the current focus state
//
void CWindowsWindow::ApplyMouseCursor()
{
    if( m_hWnd == nullptr )
        return;

    POINT point;
    if( GetCursorPos(&point) && (WindowFromPoint(point) == m_hWnd) )
    {
        if( m_mouseHidden && m_focused )
            SetCursor(nullptr);
        else
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
    }
}


//
//  DESC: Clip or release the pointer to the client area
//
void CWindowsWindow::ApplyMouseLock()
{
    if( m_hWnd == nullptr )
        return;

    if( m_mouseLocked && m_focused && !m_fullscreen )
    {
        RECT rect;
        if( GetClientRect(m_hWnd, &rect) )
        {
            POINT topLeft = { rect.left, rect.top };
            POINT bottomRight = { rect.right, rect.bottom };
            ClientToScreen(m_hWnd, &topLeft);
            ClientToScreen(m_hWnd, &bottomRight);

            if( (bottomRight.x > topLeft.x) && (bottomRight.y > topLeft.y) )
            {
                RECT clipRect = { topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
                if( ClipCursor(&clipRect) )
                    m_clipApplied = true;
            }
        }
    }
    else if( m_clipApplied )
    {
        ClipCursor(nullptr);
        m_clipApplied = false;
    }
}


//
//  DESC: Set the window title
//
void CWindowsWindow::SetTitle(const std::string& title)
{
    if( m_hWnd != nullptr )
        SetWindowTextA(m_hWnd, title.c_str());

}


//
//  DESC: Set full screen mode
//        Saves/restores window placement and style for toggling
//
void CWindowsWindow::SetFullScreen(bool fullscreen)
{
    if( m_hWnd == nullptr || m_fullscreen == fullscreen )
        return;

    const bool leavingFullScreen = m_fullscreen && !fullscreen;
    m_fullscreen = fullscreen;

    if( fullscreen )
    {
        // Save current window state
        m_savedStyle = GetWindowLong(m_hWnd, GWL_STYLE);
        GetWindowPlacement(m_hWnd, &m_savedPlacement);

        // Remove window decorations and go fullscreen
        SetWindowLong(m_hWnd, GWL_STYLE, m_savedStyle & ~WS_OVERLAPPEDWINDOW);

        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTOPRIMARY), &mi);

        SetWindowPos(m_hWnd, HWND_TOP,
            mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    else
    {
        // Restore window decorations and position
        SetWindowLong(m_hWnd, GWL_STYLE, m_savedStyle);
        SetWindowPlacement(m_hWnd, &m_savedPlacement);
        SetWindowPos(m_hWnd, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }

    if( leavingFullScreen )
    {
        // Windowed mode needs the mouse: show and unlock it until the player
        // uses the mouse or gamepad again, which reapplies the menu cursor.
        SetMouseLocked( false );
        SetMouseVisible( true );
        CActionMgr::Instance().resetLastUsedDevice();
    }

    ApplyMouseLock();

}


//
//  DESC: Set the windowed size of the client area. WM_SIZE sends the
//        resize event. In full screen it changes the saved placement,
//        so leaving full screen restores to this size.
//
void CWindowsWindow::SetSize(int width, int height)
{
    if( m_hWnd != nullptr )
    {
        const LONG style = m_fullscreen ? m_savedStyle : GetWindowLong(m_hWnd, GWL_STYLE);

        RECT rect = { 0, 0, width, height };
        AdjustWindowRect(&rect, style, FALSE);

        if( m_fullscreen )
        {
            m_savedPlacement.rcNormalPosition.right = m_savedPlacement.rcNormalPosition.left + (rect.right - rect.left);
            m_savedPlacement.rcNormalPosition.bottom = m_savedPlacement.rcNormalPosition.top + (rect.bottom - rect.top);
        }
        else
        {
            SetWindowPos(m_hWnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
        }
    }
}


//
//  DESC: Center a windowed window of the given client size on the monitor
//        the window is on
//
void CWindowsWindow::CenterWindow(int width, int height)
{
    if( m_hWnd != nullptr )
    {
        const LONG style = m_fullscreen ? m_savedStyle : GetWindowLong(m_hWnd, GWL_STYLE);

        RECT rect = { 0, 0, width, height };
        AdjustWindowRect(&rect, style, FALSE);
        const int windowWidth = rect.right - rect.left;
        const int windowHeight = rect.bottom - rect.top;

        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if( GetMonitorInfo(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTOPRIMARY), &mi) )
        {
            const int monitorW = mi.rcMonitor.right - mi.rcMonitor.left;
            const int monitorH = mi.rcMonitor.bottom - mi.rcMonitor.top;
            const int x = mi.rcMonitor.left + ((monitorW - windowWidth) / 2);
            const int y = mi.rcMonitor.top + ((monitorH - windowHeight) / 2);

            SetWindowPos(m_hWnd, nullptr, x, y, 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
        }
    }
}


//
//  DESC: Get the size of the monitor the window is on
//
void CWindowsWindow::GetDesktopSize(int & width, int & height)
{
    width = 0;
    height = 0;

    if( m_hWnd != nullptr )
    {
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);

        if( GetMonitorInfo(MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTOPRIMARY), &mi) )
        {
            width = mi.rcMonitor.right - mi.rcMonitor.left;
            height = mi.rcMonitor.bottom - mi.rcMonitor.top;
        }
    }
}


//
//  DESC: Poll Win32 messages and push to the event queue
//
void CWindowsWindow::PollEvents()
{
    MSG msg;

    while( PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) )
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

}


//
//  DESC: Get the Vulkan instance extension the window's surface needs
//
const char* CWindowsWindow::GetVulkanSurfaceExtension() const
{
    return VK_KHR_WIN32_SURFACE_EXTENSION_NAME;

}


//
//  DESC: Create a Vulkan surface for the window
//  PARAM: VkInstance instance - the instance the surface belongs to
//
VkSurfaceKHR CWindowsWindow::CreateVulkanSurface(VkInstance instance)
{
    VkWin32SurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    createInfo.hinstance = GetModuleHandle(nullptr);
    createInfo.hwnd = m_hWnd;

    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if( vkCreateWin32SurfaceKHR(instance, &createInfo, nullptr, &surface) != VK_SUCCESS )
        throw NExcept::CCriticalException("Windows Window Error!",
            "Failed to create the Vulkan surface.");

    return surface;

}


//
//  DESC: Handle Win32 messages — translate to engine events
//
LRESULT CWindowsWindow::HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CEvent event;
    std::memset(&event, 0, sizeof(event));

    switch( msg )
    {
        case WM_CLOSE:
        {
            event.type = EVENT_QUIT;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_SIZE:
        {
            int newWidth = LOWORD(lParam);
            int newHeight = HIWORD(lParam);

            // Only push the event on actual size changes with valid dimensions
            if( newWidth > 0 && newHeight > 0 &&
                (newWidth != m_width || newHeight != m_height) )
            {
                m_width = newWidth;
                m_height = newHeight;

                event.resize.type = EVENT_WINDOW_RESIZE;
                event.resize.width = newWidth;
                event.resize.height = newHeight;
                CEventQueue::Instance().PushEvent(event);
            }

            ApplyMouseLock();
            return 0;
        }

        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        {
            m_focused = (msg == WM_SETFOCUS);
            ApplyMouseCursor();
            ApplyMouseLock();

            event.type = (msg == WM_SETFOCUS) ? EVENT_WINDOW_FOCUS_GAINED : EVENT_WINDOW_FOCUS_LOST;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_SETCURSOR:
        {
            if( LOWORD(lParam) == HTCLIENT )
            {
                if( m_mouseHidden && m_focused )
                    SetCursor(nullptr);
                else
                    SetCursor(LoadCursor(nullptr, IDC_ARROW));

                return TRUE;
            }
            break;
        }

        case WM_MOVE:
        case WM_DISPLAYCHANGE:
        {
            ApplyMouseLock();
            break;
        }

        case WM_KEYDOWN:
        {
            event.key.type = EVENT_KEY_DOWN;
            event.key.keyCode = TranslateKeyMessage(wParam, lParam);
            event.key.repeat = (lParam & 0x40000000) != 0;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_KEYUP:
        {
            event.key.type = EVENT_KEY_UP;
            event.key.keyCode = TranslateKeyMessage(wParam, lParam);
            event.key.repeat = false;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        // Alt, F10, and keys held with alt. DefWindowProc still gets them so alt+F4 closes the window.
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        {
            event.key.type = (msg == WM_SYSKEYDOWN) ? EVENT_KEY_DOWN : EVENT_KEY_UP;
            event.key.keyCode = TranslateKeyMessage(wParam, lParam);
            event.key.repeat = (msg == WM_SYSKEYDOWN) && ((lParam & 0x40000000) != 0);
            CEventQueue::Instance().PushEvent(event);
            break;
        }

        // Wheel messages give the mouse position in screen coordinates
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        {
            POINT point = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            ScreenToClient(hWnd, &point);

            const float notches = (float)GET_WHEEL_DELTA_WPARAM(wParam) / (float)WHEEL_DELTA;

            event.wheel.type = EVENT_MOUSE_WHEEL;
            event.wheel.y = (msg == WM_MOUSEWHEEL) ? notches : 0.f;
            event.wheel.x = (msg == WM_MOUSEHWHEEL) ? notches : 0.f;
            event.wheel.mouseX = point.x;
            event.wheel.mouseY = point.y;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        {
            event.button.type = (msg == WM_XBUTTONDOWN) ? EVENT_MOUSE_BUTTON_DOWN : EVENT_MOUSE_BUTTON_UP;
            event.button.button = (GET_XBUTTON_WPARAM(wParam) == XBUTTON2) ? MOUSE_BUTTON_X2 : MOUSE_BUTTON_X1;
            event.button.x = (short)LOWORD(lParam);
            event.button.y = (short)HIWORD(lParam);
            CEventQueue::Instance().PushEvent(event);
            return TRUE;
        }

        case WM_MOUSEMOVE:
        {
            // ClipCursor and window moves can report a move while the cursor
            // is in the same place; ignore those so they don't switch the menu
            // back to the mouse while the gamepad is being used.
            POINT screenPos = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            ClientToScreen(m_hWnd, &screenPos);
            if( (screenPos.x == m_lastMousePos.x) && (screenPos.y == m_lastMousePos.y) )
                return 0;

            m_lastMousePos = screenPos;

            event.motion.type = EVENT_MOUSE_MOTION;
            event.motion.x = LOWORD(lParam);
            event.motion.y = HIWORD(lParam);
            event.motion.xrel = 0;
            event.motion.yrel = 0;
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        {
            event.button.type = EVENT_MOUSE_BUTTON_DOWN;
            event.button.button = MapMouseButton(msg);
            event.button.x = LOWORD(lParam);
            event.button.y = HIWORD(lParam);
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
        {
            event.button.type = EVENT_MOUSE_BUTTON_UP;
            event.button.button = MapMouseButton(msg);
            event.button.x = LOWORD(lParam);
            event.button.y = HIWORD(lParam);
            CEventQueue::Instance().PushEvent(event);
            return 0;
        }

        case WM_DESTROY:
        {
            PostQuitMessage(0);
            return 0;
        }

        default:
            break;
    }

    return DefWindowProc(hWnd, msg, wParam, lParam);

}

#endif
