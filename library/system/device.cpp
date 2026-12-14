
//
//  FILE:  device.cpp
//  DESC:  Class used for window management. Owns the window, starts
//         Vulkan for it, and owns the CPU frame the software renderer
//         draws 3D into until the Vulkan renderer draws 3D.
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
#include <softwareRender/softwareRender.h>
#include <managers/cameramanager.h>
#include <system/windowfactory.h>
#include <system/iwindow.h>
#include <system/vulkanframebuffer.h>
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
//  DESC: Create the window, Vulkan, and the frame buffer
//
void CDevice::Create()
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

    // The software renderer draws 3D into a CPU frame nothing shows
    m_upFrameBuffer = std::make_unique<CVulkanFrameBuffer>( size.getW(), size.getH() );
    CSoftwareRender::Instance().setSurface( m_upFrameBuffer.get() );

    // Set the full screen
    if( CSettings::Instance().getFullScreen() )
        SetFullScreen( CSettings::Instance().getFullScreen() );
}


//
//  DESC: Show/Hide the Window
//
void CDevice::ShowWindow( bool visible )
{
    m_upWindow->Show( visible );
}

//
//  DESC: Set full screen or windowed mode. Windowed mode sets the picked
//        resolution again, since a window manager restores the size the
//        window had when it went full screen.
//
void CDevice::SetFullScreen( bool fullscreen )
{
    m_upWindow->SetFullScreen( fullscreen );

    if( !fullscreen )
    {
        const CSize<int> size( CSettings::Instance().getResolution() );
        m_upWindow->SetSize( size.getW(), size.getH() );
    }
}


//
//  DESC: Pick the windowed size, then set full screen or windowed mode.
//        The window sends EVENT_WINDOW_RESIZE when its size changes.
//
void CDevice::ChangeResolution( const CSize<float> & size, bool fullscreen )
{
    CSettings::Instance().setResolution( size );

    SetFullScreen( fullscreen );
}


//
//  DESC: Get the window sizes the player can pick, smallest first: common
//        sizes that fit the desktop, and the picked resolution. A software
//        renderer draws at the window size, so a desktop's display modes
//        don't apply.
//
std::vector< CSize<int> > CDevice::GetScreenResolutions() const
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
void CDevice::HandleResolutionChange( int width, int height )
{
    // Resize the framebuffer and the swapchain to the new dimensions
    m_upFrameBuffer->Resize( width, height );
    CVulkanDevice::Instance().recreateSwapchain( CSize<int>(width, height) );
    CVulkanRender::Instance().setDisplaySize( CSize<int>(width, height) );

    // Update the settings with the new size and recalculate ratios
    CSettings::Instance().setSize( CSize<float>(width, height) );
    CSettings::Instance().calcRatio();

    // Set the software render surface to the resized framebuffer
    CSoftwareRender::Instance().setSurface( m_upFrameBuffer.get() );

    // Rebuild all camera projection matrixes
    CCameraMgr::Instance().rebuildProjectionMatrix();
}

//
//  DESC: Get the native window
//
IWindow * CDevice::GetNativeWindow()
{
    return m_upWindow.get();
}

