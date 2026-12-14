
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

    // Set the window title
    void SetTitle(const std::string& title) override;

    // Set full screen mode
    void SetFullScreen(bool fullscreen) override;

    // Set the windowed size of the client area
    void SetSize(int width, int height) override;

    // Get the size of the X screen
    void GetDesktopSize(int & width, int & height) override;

    // Poll native events and push them to the event queue
    void PollEvents() override;

    // Get the Vulkan instance extension the window's surface needs
    const char* GetVulkanSurfaceExtension() const override;

    // Create a Vulkan surface for the window
    VkSurfaceKHR CreateVulkanSurface(VkInstance instance) override;

private:

    // X11 display connection
    Display* m_pDisplay;

    // X11 window handle
    Window m_window;

    // WM_DELETE_WINDOW atom for clean close
    Atom m_wmDeleteMessage;

    // The size of the last resize event, or the created size
    int m_width;
    int m_height;

    // Track fullscreen state
    bool m_fullscreen;
};

#endif

#endif
