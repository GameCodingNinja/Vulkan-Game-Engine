
//
//  FILE:  game.cpp
//  DESC:  CGame class
//

// Physical component dependency
#include "game.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// Game lib dependencies
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/threadpool.h>
#include <system/device.h>
#include <system/iwindow.h>
#include <system/eventqueue.h>
#include <system/gamepadmanager.h>
#include <vulkan/vulkandevice.h>
#include <vulkan/vulkanrender.h>
#include <managers/cameramanager.h>
#include <managers/actionmanager.h>
#include <sound/soundmanager.h>
#include <gui/menumanager.h>
#include <physics/physicsworldmanager2d.h>
#include <strategy/strategymanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptsize.h>
#include <script/scriptpoint.h>
#include <script/scriptcolor.h>
#include <script/scriptvisual.h>
#include <script/scriptbitmask.h>
#include <script/scripttimer.h>
#include <script/scripthighresolutiontimer.h>
#include <script/scripteasing.h>
#include <script/scriptsettings.h>
#include <script/scriptdevice.h>
#include <script/scriptactionmanager.h>
#include <script/scriptsound.h>
#include <script/scriptsprite.h>
#include <script/scriptuicontrol.h>
#include <script/scriptmenu.h>
#include <script/scriptmenumanager.h>
#include <script/scriptstrategy.h>
#include <script/scriptcollision.h>
#include <script/scriptphysics.h>
#include <script/scriptcamera.h>
#include <script/scriptstatcounter.h>
#include <script/scriptobjectdatamanager.h>
#include <script/scriptlightmanager.h>
#include <script/scriptfontmanager.h>
#include <script/scriptscriptmanager.h>
#include <script/scriptai.h>
#include <script/scriptcleanup.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <scriptstdstring/scriptstdstring.h>
#include <scriptarray/scriptarray.h>
#include <scriptdictionary/scriptdictionary.h>
#include <scriptmath/scriptmath.h>

//
//  DESC: Constructer
//
CGame::CGame()
    : m_pWindow(nullptr)
{
}   // constructor


//
//  DESC: destructer
//
CGame::~CGame()
{
    // Wait for any load threads before freeing the managers they load into
    CScriptMgr::Instance().waitForThreads();

    // An error can stop the script's main() mid run
    for( auto pContext : m_pMainContextVec )
    {
        pContext->Abort();
        CScriptMgr::Instance().recycleContext( pContext );
    }

    m_pMainContextVec.clear();

    // Free the strategies and the menus first so their sprites
    // recycle their script contexts
    CStrategyMgr::Instance().clear();
    CMenuMgr::Instance().clear();

    // Free the physics worlds after their bodies' nodes, and before the
    // script engine, since a world holds its contact scripts
    CPhysicsWorldMgr2D::Instance().clear();

    // Shut down the script engine (it clears the cleanup callback)
    CScriptMgr::Instance().cleanup();

    // Clean up the sound system before the device is destroyed
    CSoundMgr::Instance().cleanup();

    // Close the gamepads
    CGamepadMgr::Instance().cleanup();

    // Free Vulkan while the window it presents to still exists. The
    // renderer's textures and buffers go before the device.
    CVulkanRender::Instance().destroy();
    CVulkanDevice::Instance().destroy();

}	// destructer


//
//  DESC: Load the settings and cameras, start the systems, create the
//        game window, and prepare the script's main(). Runs inside
//        main()'s try block so a load error reaches DisplayErrorMsg().
//
void CGame::Create()
{
    // Load the settings file
    CSettings::Instance().loadFromJSON("data/settings/settings.json");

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

    // Show the window
    CDevice::Instance().ShowWindow( true );

    // Apply the first configure's size change, such as full screen at
    // startup, before the black frame so the first buffer has that size.
    // On Wayland, attaching the old windowed-size buffer makes the
    // compositor keep that size even in full screen.
    PollEvents();

    // Display a black screen
    CVulkanRender::Instance().beginFrame();
    CVulkanRender::Instance().endFrame();

    // Keep each event for the scripts' ActionMgr.pollEvent()
    CActionMgr::Instance().enableEventQueue();

    // Create the script engine and register the bindings
    CScriptMgr::Instance().init();
    RegisterScripts();

    // Build the main script group and prepare the script's main()
    CScriptMgr::Instance().LoadListTableFromJSON( "data/objects/scripts/scriptListTable.lst" );
    CScriptMgr::Instance().loadGroup( "(main)" );
    CScriptMgr::Instance().prepare( "(main)", "main", m_pMainContextVec );

    // Reset the elapsed time before entering the game loop
    CHighResTimer::Instance().CalcElapsedTime();

}   // Create


//
//  DESC: Register the script bindings in dependency order
//
void CGame::RegisterScripts()
{
    asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

    RegisterStdString( pEngine );
    RegisterScriptArray( pEngine, true );
    RegisterStdStringUtils( pEngine );
    RegisterScriptDictionary( pEngine );
    RegisterScriptMath( pEngine );
    NScriptGlobals::Register();
    NScriptColor::Register();
    NScriptVisual::Register();
    NScriptHighResolutionTimer::Register();
    NScriptEasing::Register();
    NScriptSize::Register();
    NScriptPoint::Register();
    NScriptBitmask::Register();
    NScriptTimer::Register();
    NScriptSettings::Register();
    NScriptDevice::Register();
    NScriptActionManager::Register();
    NScriptSound::Register();
    NScriptSprite::Register();
    NScriptAI::Register();
    NScriptUIControl::Register();
    NScriptMenu::Register();
    NScriptMenuManager::Register();
    NScriptStrategy::Register();
    NScriptCollision::Register();
    NScriptPhysics::Register();
    NScriptCamera::Register();
    NScriptStatCounter::Register();
    NScriptObjectDataManager::Register();
    NScriptLightManager::Register();
    NScriptFontManager::Register();
    NScriptScriptManager::Register();

    // The script cleanup callback: the (run) group registers its cleanup
    // function here and the run state in (main) calls it at restart, since
    // each script group is its own AngelScript module
    NScriptCleanup::Register();

    NScriptGlobals::Throw( pEngine->RegisterGlobalProperty( "CScriptCleanup scriptCleanupCallback", &CScriptCleanup::Instance() ) );

    // The game's own call
    NScriptGlobals::Throw( pEngine->RegisterGlobalFunction(
        "void PollEvents()", asFUNCTION(PollEventsScript), asCALL_GENERIC, this ) );

}   // RegisterScripts


//
//  DESC: PollEvents() script wrapper. The game is the auxiliary pointer.
//
void CGame::PollEventsScript( asIScriptGeneric * pScriptGen )
{
    static_cast<CGame *>(pScriptGen->GetAuxiliary())->PollEvents();

}   // PollEventsScript


//
//  DESC: Poll for game events. The scripts read them with
//        ActionMgr.pollEvent().
//
void CGame::PollEvents()
{
    // The scripts read only this frame's events
    CActionMgr::Instance().clearQueue();

    // Poll native events
    m_pWindow->PollEvents();

    // Read the gamepads
    CGamepadMgr::Instance().poll();

    // Handle events on queue
    CEvent event;
    while( CEventQueue::Instance().PollEvent(event) )
        HandleEvent( event );

    // A drag resize sends many sizes; only the last one matters
    if( m_pendingResize.has_value() )
    {
        CDevice::Instance().HandleResolutionChange( m_pendingResize->w, m_pendingResize->h );
        m_pendingResize.reset();
    }

    // Advance timed sound behavior before the scripts react to this frame
    CSoundMgr::Instance().update();

}   // PollEvents


//
//  DESC: Handle events
//
void CGame::HandleEvent( const CEvent & rEvent )
{
    // Keep the newest size; PollEvents() handles it once after the events,
    // between frames, since recreating the swapchain waits for the GPU
    if( rEvent.type == EVENT_WINDOW_RESIZE )
    {
        m_pendingResize = CSize<int>( rEvent.resize.width, rEvent.resize.height );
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

    // Find the actions the event hit and queue it for the scripts
    CActionMgr::Instance().handleEvent( rEvent );

    // The menus see each event in order
    CMenuMgr::Instance().handleEvent( rEvent );

}	// HandleEvent


//
//  DESC: Run one frame of the scripts: the spawned ones, then the
//        script's main() up to its next Suspend()
//  RET: bool - false once the script's main() returns
//
bool CGame::GameLoop()
{
    // Also rethrows a load thread's error
    CScriptMgr::Instance().update();

    CScriptMgr::Instance().update( m_pMainContextVec );

    return !m_pMainContextVec.empty();

}   // GameLoop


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
