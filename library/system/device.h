
//
//  FILE:  device.h
//  DESC:  Class used for window management. Owns the window and starts
//         Vulkan for it.
//

#ifndef __device_h__
#define __device_h__

// Standard lib dependencies
#include <string>
#include <memory>
#include <vector>

// Game lib dependencies
#include <common/size.h>



// Forward declaration(s)
class IWindow;

class CDevice
{
public:

    // Get the instance
    static CDevice & Instance()
    {
        static CDevice device;
        return device;
    }

    // Create the window and Vulkan
    void Create();

    // Show/Hide the Window
    void ShowWindow( bool visible );

    // Show/Hide the mouse pointer over the window
    void SetMouseVisible( bool visible );

    // Confine/Release the mouse pointer to the window
    void SetMouseLocked( bool locked );

    // Can the mouse pointer be locked to the window
    bool CanLockMouse() const;

    // Get the native window
    IWindow* GetNativeWindow();

    // Set full screen or windowed mode. Windowed mode uses the picked resolution.
    void SetFullScreen( bool fullscreen );

    // Pick the windowed size, then set full screen or windowed mode
    void ChangeResolution( const CSize<float> & size, bool fullscreen );

    // Get the window sizes the player can pick, smallest first: common sizes
    // that fit the desktop, and the picked resolution
    std::vector< CSize<int> > GetScreenResolutions() const;

    // Handle the resolution change
    void HandleResolutionChange( int width, int height );

private:

    // Constructor
    CDevice();

    // Destructor
    virtual ~CDevice();

private:

    // The window we'll be rendering to
    std::unique_ptr<IWindow> m_upWindow;

};

#endif
