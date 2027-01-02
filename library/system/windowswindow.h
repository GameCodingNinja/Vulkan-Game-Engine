
//
//  FILE:  windowswindow.h
//  DESC:  Windows window implementation using Win32 API
//

#ifndef __windowswindow_h__
#define __windowswindow_h__

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// Standard lib dependencies
#include <memory>
#include <string>

// Game lib dependencies
#include <system/iwindow.h>

// Forward declaration(s)
class CWindowsWindow : public IWindow
{
public:

    // Constructor
    CWindowsWindow();

    // Destructor
    ~CWindowsWindow();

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

    // Get the size of the monitor the window is on
    void GetDesktopSize(int & width, int & height) override;

    // Poll native events and push them to the event queue
    void PollEvents() override;

    // Get the Vulkan instance extension the window's surface needs
    const char* GetVulkanSurfaceExtension() const override;

    // Create a Vulkan surface for the window
    VkSurfaceKHR CreateVulkanSurface(VkInstance instance) override;

    // Win32 window procedure (must be public for static callback)
    LRESULT HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:

    // Apply the current cursor visibility and pointer confinement state
    void ApplyMouseCursor();
    void ApplyMouseLock();

    // Window handle
    HWND m_hWnd;

    // Window class name
    std::string m_className;

    // The size of the last resize event, or the created size
    int m_width;
    int m_height;

    // Track state
    bool m_fullscreen;
    bool m_focused;
    bool m_mouseHidden;
    bool m_mouseLocked;
    bool m_clipApplied;

    // Saved window placement for fullscreen toggle
    WINDOWPLACEMENT m_savedPlacement;
    LONG m_savedStyle;

    // Last forwarded mouse move position, to drop cursor-lock moves
    POINT m_lastMousePos;
};

#endif

#endif
