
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
    void create();

    // Show/Hide the Window
    void showWindow( bool visible );

    // Show/Hide the mouse pointer over the window
    void setMouseVisible( bool visible );

    // Confine/Release the mouse pointer to the window
    void setMouseLocked( bool locked );

    // Can the mouse pointer be locked to the window
    bool canLockMouse() const;

    // Get the native window
    IWindow* getNativeWindow();

    // Set full screen or windowed mode. Windowed mode uses the picked resolution.
    void setFullScreen( bool fullscreen );

    // Pick the windowed size, then set full screen or windowed mode
    void changeResolution( const CSize<float> & size, bool fullscreen );

    // Get the window sizes the player can pick, smallest first: common sizes
    // that fit the desktop, and the picked resolution
    std::vector< CSize<int> > getScreenResolutions() const;

    // Handle the resolution change
    void handleResolutionChange( int width, int height );

    // Set a 2D viewport from a design-space rect (x, y, width, height,
    // from the top left), mapped through the aspect-locked display rect
    void setViewport( float x, float y, float width, float height );

    // Restore the full 2D display viewport
    void clearViewport();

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
