
//
//  FILE:  game.cpp
//  DESC:  CGame class
//

// Physical component dependency
#include "game.h"

// Standard lib dependencies
#include <stdio.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/statcounter.h>
#include <utilities/threadpool.h>
#include <system/device.h>
#include <system/iwindow.h>
#include <system/iframebuffer.h>
#include <system/eventqueue.h>
#include <system/gamepadmanager.h>
#include <vulkan/vulkandevice.h>
#include <softwareRender/softwareRender.h>
#include <managers/cameramanager.h>
#include <managers/shadermanager.h>
#include <managers/actionmanager.h>
#include <sound/soundmanager.h>
#include <script/scriptmanager.h>
#include <gui/menumanager.h>
#include <physics/physicsworldmanager2d.h>
#include <strategy/strategymanager.h>

// Game dependencies
#include "../state/startupstate.h"
#include "../state/runstate.h"
#include "softshader.h"

//
//  DESC: Constructer
//
CGame::CGame()
    : m_pWindow(nullptr),
      m_pFrameBuffer(nullptr),
      m_gameRunning(false)
{
}   // constructor


//
//  DESC: destructer
//
CGame::~CGame()
{
    // Free the state, the strategies, and the menus first so their sprites
    // recycle their script contexts
    spGameState.reset();
    CStrategyMgr::Instance().clear();
    CMenuMgr::Instance().clear();

    // Free the physics worlds after their bodies' nodes, and before the
    // script engine, since a world holds its contact scripts
    CPhysicsWorldMgr2D::Instance().clear();

    // Shut down the script engine
    CScriptMgr::Instance().cleanup();

    // Clean up the sound system before the device is destroyed
    CSoundMgr::Instance().cleanup();

    // Close the gamepads
    CGamepadMgr::Instance().cleanup();

    // Free Vulkan while the window it presents to still exists
    CVulkanDevice::Instance().destroy();

}	// destructer


//
//  DESC: Load the settings and cameras, start the systems, and create
//        the game window. Runs inside main()'s try block so a load error
//        reaches DisplayErrorMsg().
//
void CGame::Create()
{
    // Load the settings file
    CSettings::Instance().loadFromXML("data/settings/settings.cfg");

    // Register game-side shaders before any object data is loaded
    CShaderMgr::Instance().registerShader( "default",         NShader::shaderDefault );
    CShaderMgr::Instance().registerShader( "colorMod",        NShader::shaderColorMod );
    CShaderMgr::Instance().registerShader( "alphaTest",       NShader::shaderAlphaTest );
    CShaderMgr::Instance().registerShader( "colorModulation", NShader::shaderColorModulation );
    CShaderMgr::Instance().registerShader( "grayscale",       NShader::shaderGrayscale );
    CShaderMgr::Instance().registerShader( "alphaBlend",      NShader::shaderAlphaBlend );
    CShaderMgr::Instance().registerShader( "colorAlphaBlend", NShader::shaderColorAlphaBlend );
    CShaderMgr::Instance().registerShader( "tintAlphaBlend",  NShader::shaderTintAlphaBlend );
    CShaderMgr::Instance().registerShader( "solidAlphaBlend", NShader::shaderSolidAlphaBlend );

    // Load the camera data early because many objects init the default camera in their constructor
    CCameraMgr::Instance().load( "data/objects/camera.lst" );

    // Initialize the sound system
    CSoundMgr::Instance().init();

    // Init the thread pool
    CThreadPool::Instance().init( 2, -2 );

    // Create the window
    CDevice::Instance().Create();

    // Open the gamepads
    CGamepadMgr::Instance().init( "data/settings/gamecontrollerdb.txt" );

    // Get local copy of the window handle
    m_pWindow = CDevice::Instance().GetNativeWindow();
    m_pFrameBuffer = CDevice::Instance().GetFrameBuffer();

    // Game start init
    Init();

}   // Create


//
//  DESC: Init the game
//
void CGame::Init()
{
    // Show the window
    CDevice::Instance().ShowWindow( true );

    // Display a black screen. Flip() presents through Vulkan.
    m_pFrameBuffer->Clear();
    m_pFrameBuffer->Flip();

    // Create the startup state
    spGameState.reset( new CStartUpState );
    spGameState->Init();

    // Let the games begin
    StartGame();

}	// Init


//
//  DESC: Handle the state change
//
void CGame::DoStateChange()
{
    // The startup state is the only one that changes state
    if( spGameState->DoStateChange() )
    {
        spGameState.reset( new CRunState );
        spGameState->Init();
    }

}   // DoStateChange */


//
//  DESC: Poll for game events
//
void CGame::PollEvents()
{
    // Poll native events
    m_pWindow->PollEvents();

    // Read the gamepads
    CGamepadMgr::Instance().poll();

    // Handle events on queue
    CEvent event;
    while( CEventQueue::Instance().PollEvent(event) )
    {
        // let the game handle the event
        // turns true on quit
        if( HandleEvent( event ) )
        {
            // Stop the game
            m_gameRunning = false;

            // Hide the window to give the impression of a quick exit
            CDevice::Instance().ShowWindow( false );

            break;
        }
    }
}   // PollEvents


//
//  DESC: Handle events
//
bool CGame::HandleEvent( const CEvent & rEvent )
{
    if( rEvent.type == EVENT_QUIT )
        return true;

    // Handle resolution change between frames, not during rendering
    if( rEvent.type == EVENT_WINDOW_RESIZE )
    {
        CDevice::Instance().HandleResolutionChange(
            rEvent.resize.width, rEvent.resize.height );

        // Update the local framebuffer pointer
        m_pFrameBuffer = CDevice::Instance().GetFrameBuffer();
    }
    else if( rEvent.type == EVENT_WINDOW_FOCUS_LOST )
    {
        // Pause all audio and ignore the gamepads while the window is in the background
        CSoundMgr::Instance().pauseAll();
        CGamepadMgr::Instance().setFocus( false );
    }
    else if( rEvent.type == EVENT_WINDOW_FOCUS_GAINED )
    {
        // Sounds that were paused individually stay paused
        CSoundMgr::Instance().resumeAll();
        CGamepadMgr::Instance().setFocus( true );
    }

    // Find the actions the event hit before the state asks about them
    CActionMgr::Instance().handleEvent( rEvent );

    // Handle events
    spGameState->HandleEvent( rEvent );

    return false;

}	// HandleEvent


//
//  DESC: Main game loop
//
bool CGame::GameLoop()
{
    // Handle the state change
    DoStateChange();

    // Poll for game events
    PollEvents();

    // First thing we need to do is get our elapsed time
    CHighResTimer::Instance().CalcElapsedTime();

    if( m_gameRunning )
    {
        // Check for collision and react to it
        ReactToCollision();

        // Update animations, Move sprites, Check for collision
        Update();

        // Transform game objects
        Transform();

        // Do the rendering
        render();

        // Inc the cycle
        CStatCounter::Instance().IncCycle( m_pWindow );
    }

    return m_gameRunning;

}   // GameLoop


//
//  DESC: Check for collision and react to it.
//
void CGame::ReactToCollision()
{

}	// ReactToCollision


//
//  DESC: Update animations
//
void CGame::Update()
{
    // Advance timed sound behavior before the state reacts to this frame
    CSoundMgr::Instance().update();

    // Run the scripts the manager owns, such as spawned ones
    CScriptMgr::Instance().update();

    spGameState->Update();

}	// Update


//
//  DESC: Transform game objects
//
void CGame::Transform()
{
    spGameState->Transform();

}	// Transform


//
//  DESC: Do the rendering
//
void CGame::render()
{
    // Update the software renderer's pixel pointer for the current back buffer
    CSoftwareRender::Instance().setSurface( m_pFrameBuffer );

    m_pFrameBuffer->Clear();

    // Clear the stencil rect 2D masks
    CSoftwareRender::Instance().clearStencilBuffer();

    // Render game content
    spGameState->render();

    // Multiply the frame by the additive color the fade scripts set
    CSoftwareRender::Instance().applyAdditiveColor();

    // Present the frame through Vulkan
    m_pFrameBuffer->Flip();

}   // Render


//
//  DESC: Display error massage
//
void CGame::DisplayErrorMsg( const std::string & title, const std::string & msg )
{
    NGenFunc::PostDebugMsg( "Error: " + title + " - " + msg );

    #ifdef _WIN32
    MessageBoxA( nullptr, msg.c_str(), title.c_str(), MB_OK | MB_ICONERROR );
    #endif

}   // DisplayErrorMsg


//
//  DESC: Start the game
//
void CGame::StartGame()
{
    m_gameRunning = true;

}   // StartGame


//
//  DESC: Stop the game
//
void CGame::StopGame()
{
    m_gameRunning = false;

}   // StopGame


//
//  DESC: Is the game running?
//  RET: bool - true or false if game is running
//
bool CGame::IsGameRunning() const
{
    return m_gameRunning;

}   // IsGameRunning
