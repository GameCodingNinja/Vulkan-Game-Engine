
//
//  FILE:  device.cpp
//  DESC:  Class used for window management. Owns the window and starts
//         Vulkan for it.
//

// Physical component dependency
#include <system/device.h>

// Standard lib dependencies
#include <algorithm>

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/settings.h>
#include <utilities/genfunc.h>
#include <common/size.h>
#include <common/rect.h>
#include <managers/cameramanager.h>
#include <system/windowfactory.h>
#include <system/iwindow.h>
#include <vulkan/vulkandevice.h>
#include <vulkan/vulkanrender.h>

//
//  DESC: Constructer
//
CDevice::CDevice()
{
}

//
//  DESC: destructer
//
CDevice::~CDevice()
{
}

//
//  DESC: Create the window and Vulkan
//
void CDevice::create()
{
    // Get the window size
    const CSize<int> size( CSettings::Instance().getSize() );

    // Create the native window
    m_upWindow = CreateNativeWindow();
    m_upWindow->Create( size.getW(), size.getH() );

    // Start Vulkan, make the swapchain for the window, and get the
    // renderer's pipelines and texture array ready for loading
    CVulkanDevice::Instance().create( *m_upWindow, size );
    CVulkanRender::Instance().init();
    CVulkanRender::Instance().setDisplaySize( size );

    // Set the full screen
    if( CSettings::Instance().getFullScreen() )
        setFullScreen( CSettings::Instance().getFullScreen() );
}


//
//  DESC: Show/Hide the Window
//
void CDevice::showWindow( bool visible )
{
    // A hidden window never shows its last present, so wait for it first
    if( !visible )
        CVulkanDevice::Instance().waitForLastPresent();

    m_upWindow->Show( visible );

    // Center a windowed startup window once it is shown. A full screen
    // startup fills the display instead.
    if( visible && !CSettings::Instance().getFullScreen() )
    {
        const CSize<int> size( CSettings::Instance().getResolution() );
        m_upWindow->CenterWindow( size.getW(), size.getH() );
    }
}

//
//  DESC: Show/Hide the mouse pointer over the window
//
void CDevice::setMouseVisible( bool visible )
{
    if( m_upWindow != nullptr )
        m_upWindow->SetMouseVisible( visible );
}

//
//  DESC: Confine/Release the mouse pointer to the window
//
void CDevice::setMouseLocked( bool locked )
{
    if( m_upWindow != nullptr )
        m_upWindow->SetMouseLocked( locked );
}

//
//  DESC: Can the mouse pointer be locked to the window
//
bool CDevice::canLockMouse() const
{
    return (m_upWindow != nullptr) && m_upWindow->CanLockMouse();
}

//
//  DESC: Set full screen or windowed mode. Windowed mode sets the picked
//        resolution again, since a window manager restores the size the
//        window had when it went full screen, and centers the window.
//
void CDevice::setFullScreen( bool fullscreen )
{
    m_upWindow->SetFullScreen( fullscreen );

    if( !fullscreen )
    {
        const CSize<int> size( CSettings::Instance().getResolution() );
        m_upWindow->SetSize( size.getW(), size.getH() );
        m_upWindow->CenterWindow( size.getW(), size.getH() );
    }
}


//
//  DESC: Pick the windowed size, then set full screen or windowed mode.
//        The window sends EVENT_WINDOW_RESIZE when its size changes.
//
void CDevice::changeResolution( const CSize<float> & size, bool fullscreen )
{
    CSettings::Instance().setResolution( size );

    setFullScreen( fullscreen );
}


//
//  DESC: Get the window sizes the player can pick, smallest first: common
//        sizes that fit the desktop, and the picked resolution. The
//        swapchain is made at the window size, so a desktop's display modes
//        don't apply.
//
std::vector< CSize<int> > CDevice::getScreenResolutions() const
{
    static const CSize<int> commonSizeAry[] = {
        {1024, 768}, {1280, 720}, {1280, 800}, {1280, 1024}, {1366, 768},
        {1440, 900}, {1600, 900}, {1680, 1050}, {1920, 1080}, {1920, 1200},
        {2560, 1080}, {2560, 1440}, {2560, 1600}, {3440, 1440}, {3840, 2160} };

    int desktopW(0), desktopH(0);
    m_upWindow->GetDesktopSize( desktopW, desktopH );

    std::vector< CSize<int> > resVec;

    for( const auto & size : commonSizeAry )
    {
        // An unknown desktop size keeps them all
        if( (desktopW == 0) || ((size.w <= desktopW) && (size.h <= desktopH)) )
            resVec.push_back( size );
    }

    const CSize<int> picked( CSettings::Instance().getResolution() );
    if( std::find( resVec.begin(), resVec.end(), picked ) == resVec.end() )
    {
        resVec.push_back( picked );
        std::sort( resVec.begin(), resVec.end(),
            []( const CSize<int> & a, const CSize<int> & b ){ return (a.w < b.w) || ((a.w == b.w) && (a.h < b.h)); } );
    }

    return resVec;
}

//
//  DESC: Handle the resolution change
//
void CDevice::handleResolutionChange( int width, int height )
{
    // Recreate the swapchain for the new size
    CVulkanDevice::Instance().recreateSwapchain( CSize<int>(width, height) );
    CVulkanRender::Instance().setDisplaySize( CSize<int>(width, height) );

    // Update the settings with the new size and recalculate ratios
    CSettings::Instance().setSize( CSize<float>(width, height) );
    CSettings::Instance().calcRatio();

    // Rebuild all camera projection matrixes
    CCameraMgr::Instance().rebuildProjectionMatrix();
}

//
//  DESC: Get the native window
//
IWindow * CDevice::getNativeWindow()
{
    return m_upWindow.get();
}

//
//  DESC: Set a 2D viewport from a design-space rect (x, y, width, height,
//        from the top left). The rect is mapped through the aspect-locked
//        display rect to window pixels, as the JavaScript engine's radar
//        strip maps its camera pass.
//  PARAM: float x, y - top left in design coordinates
//         float width, height - size in design coordinates
//
void CDevice::setViewport( float x, float y, float width, float height )
{
    const CSize<float> & deviceSize = CSettings::Instance().getDeviceSize();
    const CSize<float> & halfDisplay = CVulkanRender::Instance().getHalfDisplay();
    const CSize<float> & displayOffset = CVulkanRender::Instance().getDisplayOffset();

    const float scaleX = (halfDisplay.w * 2.f) / deviceSize.w;
    const float scaleY = (halfDisplay.h * 2.f) / deviceSize.h;

    CRect<float> rect(
        displayOffset.w + x * scaleX,
        displayOffset.h + y * scaleY,
        displayOffset.w + (x + width) * scaleX,
        displayOffset.h + (y + height) * scaleY );

    CVulkanRender::Instance().setViewport( rect );
}

//
//  DESC: Restore the full 2D display viewport
//
void CDevice::clearViewport()
{
    CVulkanRender::Instance().clearViewport();
}

