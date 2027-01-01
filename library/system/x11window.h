
//
//  FILE:  x11window.h
//  DESC:  X11 window implementation using Xlib
//

#ifndef __x11window_h__
#define __x11window_h__

#ifdef __linux__

// Standard lib dependencies
#include <memory>

// Game lib dependencies
#include <system/iwindow.h>

// Forward declaration(s)
typedef struct _XDisplay Display;
typedef unsigned long XID;
typedef XID Window;
typedef XID Atom;

class CX11Window : public IWindow
{
public:

    // Constructor
    CX11Window();

    // Destructor
    ~CX11Window();

    // Create the window
    void Create(int width, int height, const char* title = "") override;

    // Destroy the window
    void Destroy() override;

    // Show or hide the window
    void Show(bool visible) override;

    // Show or hide the mouse pointer over the window
    void SetMouseVisible(bool visible) override;

    // Confine or release the mouse pointer to the window
    void SetMouseLocked(bool locked) override;

    // Can the mouse pointer be locked to the window
    bool CanLockMouse() const override;

    // Set the window title
    void SetTitle(const std::string& title) override;

    // Set full screen mode
    void SetFullScreen(bool fullscreen) override;

    // Set the windowed size of the client area
    void SetSize(int width, int height) override;

    // Center a windowed window of the given client size on the screen
    void CenterWindow(int width, int height) override;

    // Get the size of the X screen
    void GetDesktopSize(int & width, int & height) override;

    // Poll native events and push them to the event queue
    void PollEvents() override;

    // Get the Vulkan instance extension the window's surface needs
    const char* GetVulkanSurfaceExtension() const override;

    // Create a Vulkan surface for the window
    VkSurfaceKHR CreateVulkanSurface(VkInstance instance) override;

private:

    // Read the frame extents the window manager publishes on the window
    bool ReadFrameExtents(long & left, long & right, long & top, long & bottom);

    // Whether the window manager has the full screen state on the window
    bool IsFullScreenState() const;

    // Apply the current cursor visibility and pointer confinement state
    void ApplyMouseCursor();
    void ApplyMouseLock();

    // Send the window's requested full screen state to the window manager
    void ApplyFullScreenState();

    // Move the window so its frame of the given client size is centered
    void ApplyCenter(int width, int height, long frameLeft, long frameRight,
        long frameTop, long frameBottom);

    // Center again once the window manager finishes leaving full screen
    void UpdatePendingCenter();

    // X11 display connection
    Display* m_pDisplay;

    // X11 window handle
    Window m_window;

    // Blank cursor used while the pointer is hidden
    XID m_blankCursor;

    // Mouse pointer state
    bool m_focused;
    bool m_mouseHidden;
    bool m_mouseLocked;
    bool m_pointerGrabbed;

    // WM_DELETE_WINDOW atom for clean close
    Atom m_wmDeleteMessage;

    // The size of the last resize event, or the created size
    int m_width;
    int m_height;

    // Whether the window has been mapped
    bool m_mapped;

    // Track fullscreen state
    bool m_fullscreen;

    // The frame extents last read from the window manager. Full screen
    // clears them, so keep the windowed values to center with while the
    // change is still being processed.
    long m_frameLeft;
    long m_frameRight;
    long m_frameTop;
    long m_frameBottom;

    // A center request waiting for the window manager to leave full screen
    bool m_centerPending;
    int m_centerWidth;
    int m_centerHeight;
};

#endif

#endif
