
//
//  FILE:  iwindow.h
//  DESC:  Pure virtual window interface
//

#ifndef __iwindow_h__
#define __iwindow_h__

// Standard lib dependencies
#include <string>

// Vulkan dependencies
#include <vulkan/vulkan.h>

class IWindow
{
public:

    virtual ~IWindow() = default;

    // Create the window
    virtual void Create(int width, int height, const char* title = "") = 0;

    // Destroy the window
    virtual void Destroy() = 0;

    // Show or hide the window
    virtual void Show(bool visible) = 0;

    // Show or hide the mouse pointer over the window
    virtual void SetMouseVisible(bool visible) = 0;

    // Confine or release the mouse pointer to the window
    virtual void SetMouseLocked(bool locked) = 0;

    // Can the mouse pointer be locked to the window on this platform/window
    virtual bool CanLockMouse() const = 0;

    // Set the window title
    virtual void SetTitle(const std::string& title) = 0;

    // Set full screen mode
    virtual void SetFullScreen(bool fullscreen) = 0;

    // Set the windowed size of the client area. The window sends
    // EVENT_WINDOW_RESIZE when it changes. In full screen it's the size
    // to go back to.
    virtual void SetSize(int width, int height) = 0;

    // Center a windowed window of the given client size on its screen
    virtual void CenterWindow(int width, int height) = 0;

    // Get the size of the desktop the window is on. 0 x 0 when unknown.
    virtual void GetDesktopSize(int & width, int & height) = 0;

    // Poll native events and push them to the event queue
    virtual void PollEvents() = 0;

    // Get the Vulkan instance extension the window's surface needs
    virtual const char* GetVulkanSurfaceExtension() const = 0;

    // Create a Vulkan surface for the window. The caller destroys it
    // before the window.
    virtual VkSurfaceKHR CreateVulkanSurface(VkInstance instance) = 0;
};

#endif
