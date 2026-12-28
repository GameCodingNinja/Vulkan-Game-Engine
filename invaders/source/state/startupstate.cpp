//
//  FILE:  startupstate.cpp
//  DESC:  CStartUpState Class State. Shows the startup screen
//         while the rest of the assets load on a thread.
//

// Physical component dependency
#include "startupstate.h"

// Game lib dependencies
#include <objectdata/objectdatamanager.h>
#include <managers/lightmanager.h>
#include <managers/fontmanager.h>
#include <managers/actionmanager.h>
#include <gui/menumanager.h>
#include <gui/uiprogressbar.h>
#include <strategy/strategymanager.h>
#include <strategy/strategyloader.h>
#include <node/compositenode.h>
#include <sound/soundmanager.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <script/scriptsize.h>
#include <script/scriptpoint.h>
#include <script/scriptparam.h>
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
#include <script/scriptai.h>
#include <script/scriptuicontrol.h>
#include <script/scriptmenu.h>
#include <script/scriptmenumanager.h>
#include <script/scriptstrategy.h>
#include <script/scriptcamera.h>
#include <script/scriptcollision.h>
#include <script/scriptphysics.h>
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>
#include <utilities/highresolutiontimer.h>
#include <ai/aimanager.h>

// Game dependencies
#include "runstate.h"
#include "statedefs.h"

// AngelScript lib dependencies
#include <scriptstdstring/scriptstdstring.h>
#include <scriptarray/scriptarray.h>
#include <scriptmath/scriptmath.h>

// Standard lib dependencies
#include <exception>
#include <vector>

// The number of files AssetLoad() loads, which fill the loading bar, as
// the JavaScript engine's STARTUP_ASSET_COUNT does. The load logs the real
// count when it's done; update this when it changes.
constexpr int LOAD_FILE_COUNT = 176;

// Minimum time the logo stays visible (ms), and the post-load progress hold
constexpr double MIN_LOAD_TIME = 1500.0;
constexpr double POST_LOAD_HOLD_TIME = 500.0;

//
//  DESC: Constructer
//
CStartUpState::CStartUpState()
    : m_pLoadBar(nullptr),
      m_loadCountStart(0),
      m_loadStartTime(0.0),
      m_fadeOutReadyTime(0.0),
      m_loadStarted(false),
      m_fadeOutPending(false),
      m_fadeOutStarted(false),
      m_changeState(false),
      m_startupLoaded(false),
      m_startupStrategyLoaded(false),
      m_cleanupDone(false)
{
}	// Constructer


//
//  DESC: Load and show the startup screen, then load the rest of the
//        assets on a thread
//
void CStartUpState::Init()
{
    // Load the startup screen assets
    CObjectDataMgr::Instance().LoadListTableFromJSON( "data/objects/2d/objectDataList/dataListTable.json" );
    CObjectDataMgr::Instance().LoadGroup( "(startup)" );
    m_startupLoaded = true;

    // The strategy and loader list tables. The load thread only reads them.
    CStrategyMgr::Instance().LoadListTableFromJSON( "data/objects/strategy/strategyListTable.json" );
    CStrategyLoader::Instance().LoadListTableFromJSON( "data/objects/strategy/loaderListTable.json" );

    // Construct the AI manager on the main thread, before the load thread
    // registers the script AI bindings and checks its thread id
    (void)CAIMgr::Instance();

    // Create the script engine and register only what the fade scripts
    // use. The load thread registers the rest.
    CScriptMgr::Instance().init();
    RegisterStdString( CScriptMgr::Instance().getEnginePtr() );
    RegisterScriptArray( CScriptMgr::Instance().getEnginePtr(), true );
    RegisterStdStringUtils( CScriptMgr::Instance().getEnginePtr() );
    NScriptGlobals::Register();
    NScriptColor::Register();
    NScriptVisual::Register();
    NScriptHighResolutionTimer::Register();
    NScriptEasing::Register();

    // Load the state scripts for the fades. The load thread builds the other
    // groups; no script runs on this thread while it does.
    CScriptMgr::Instance().LoadListTableFromJSON( "data/scripts/scriptListTable.lst" );
    CScriptMgr::Instance().loadGroup( "(state)" );

    // The startup screen is the _startup_ strategy: the logo and the loading
    // bar. Its nodes have no fonts or scripts.
    CStrategyLoader::Instance().load( "data/objects/strategy/state/startup.loader" );
    m_startupStrategyLoaded = true;

    // The loading_bar node must hold a progress bar control
    m_pLoadBar = dynamic_cast<CUIProgressBar *>(
        CStrategyMgr::Instance().getStrategy( "_startup_" ).getNode( "loading_bar" )->getControl() );

    if( m_pLoadBar == nullptr )
        throw NExcept::CCriticalException( "Startup Error!",
            NGenFunc::FormatString( "The loading_bar node isn't a uiProgressBar (_startup_).\n\n%s\nLine: %d",
                __FUNCTION__, __LINE__ ) );

    m_pLoadBar->setProgressBarMaxValue( LOAD_FILE_COUNT );
    m_pLoadBar->setProgressBarValue( 0 );

    // No actions until the load thread has the key and mouse bindings.
    // CActionMgr::handleEvent() doesn't read the bindings while it's off.
    CActionMgr::Instance().enableAction( false );

    // The loading bar counts the files loaded from here on. Nothing loads
    // files between here and the load thread.
    m_loadCountStart = NGenFunc::GetLoadCount();

    // Start the fade in. The load thread starts when it's done.
    const std::vector<CScriptParam> fadeParams = {
        CScriptParam( 0.0f ),
        CScriptParam( 1.0f ),
        CScriptParam( 500.0f ),
        CScriptParam( NStateDefs::ESE_FADE_GAME_STATE_CHANGE ) };
    m_scriptComponent.prepare( "(state)", "ScreenFade", fadeParams );

    // Reset the elapsed time before entering the render loop
    CHighResTimer::Instance().CalcElapsedTime();

}	// Init


//
//  DESC: Destructer
//
CStartUpState::~CStartUpState()
{
    cleanUp();

}	// Destructer


//
//  DESC: Free the startup screen and its data
//
void CStartUpState::cleanUp()
{
    if( m_cleanupDone )
        return;

    m_cleanupDone = true;

    // Stop the fade and wait for the load thread before freeing anything
    m_scriptComponent.resetAndRecycle();

    if( m_loadThread.joinable() )
        m_loadThread.join();

    // Free the startup screen. Its sprites go before their data. Init() may
    // have stopped before loading them.
    if( m_startupStrategyLoaded )
    {
        CStrategyMgr::Instance().deleteStrategy( "_startup_" );
        m_startupStrategyLoaded = false;
    }

    if( m_startupLoaded )
    {
        CObjectDataMgr::Instance().FreeGroup( "(startup)" );
        m_startupLoaded = false;
    }

}	// cleanUp


//
//  DESC: Load the assets. Runs on the load thread.
//  NOTE: Only load what the main thread doesn't touch while it runs.
//        Sounds load on the main thread when this is done because
//        CSoundMgr::update() walks the sound groups every frame.
//
void CStartUpState::AssetLoad()
{
    try
    {
        // Load the fonts first; menus and text need them
        CFontMgr::Instance().loadFromJSON( "data/textures/fonts/font.json" );

        // Load the key and mouse bindings
        CActionMgr::Instance().loadFromJSON( "data/settings/controllerMapping.json" );


        // Register the rest of the script bindings in dependency order.
        // Nothing runs a script until this thread is done.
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
        NScriptCamera::Register();
        NScriptCollision::Register();
        NScriptPhysics::Register();

        // The run's AI scripts use the math functions (abs, sin, sqrt)
        RegisterScriptMath( CScriptMgr::Instance().getEnginePtr() );

        // Load the list tables
        CLightMgr::Instance().LoadListTableFromJSON( "data/objects/lightDataList/dataListTable.json" );
        CMenuMgr::Instance().LoadListTableFromJSON( "data/objects/2d/menu/menuListTable.json" );

        // Build the scripts before the objects whose script lists name them
        CScriptMgr::Instance().loadGroupLst( {"(menu)", "(run)"} );

        // Load the run state assets
        CRunState::Load();

        // Load and init the menus. Init prepares the controls' scripts; none
        // run on the main thread until the load is done.
        CMenuMgr::Instance().loadMenuActionFromJSON( "data/objects/2d/menu/menu_action.json" );
        CMenuMgr::Instance().loadGroup( "(menu)" );
    }
    catch( NExcept::CCriticalException & ex )
    {
        m_errorTitle = ex.GetErrorTitle();
        m_errorMsg = ex.GetErrorMsg();
    }
    catch( std::exception const & ex )
    {
        m_errorTitle = "Standard Exception";
        m_errorMsg = ex.what();
    }
    catch(...)
    {
        m_errorTitle = "Unknown Error";
        m_errorMsg = "Something bad happened and I'm not sure what it was.";
    }

    // Free the data AngelScript keeps for this thread from running the
    // scripts' global initializers
    asThreadCleanup();

    // Let the main thread know the load is done (the event queue
    // also makes the error messages safe for it to read)
    NGenFunc::DispatchEvent( NStateDefs::ESE_THREAD_LOAD_COMPLETE );

}   // AssetLoad


//
//  DESC: Handle events
//
void CStartUpState::HandleEvent( const CEvent & rEvent )
{
    // Event sent from the ScreenFade script: load the rest
    // while the game loop draws the startup screen
    if( (rEvent.type == NStateDefs::ESE_FADE_IN_COMPLETE) &&
        (rEvent.user.code == NStateDefs::ESE_FADE_GAME_STATE_CHANGE) )
    {
        if( !m_loadStarted )
        {
            m_loadStarted = true;
            m_loadStartTime = CHighResTimer::Instance().GetTime();
            m_loadThread = std::jthread( &CStartUpState::AssetLoad, this );
        }
    }
    // Event sent from the load thread
    else if( rEvent.type == NStateDefs::ESE_THREAD_LOAD_COMPLETE )
    {
        // Rethrow any error from the load thread
        if( !m_errorMsg.empty() )
            throw NExcept::CCriticalException( m_errorTitle, m_errorMsg );

        // The real file count, for LOAD_FILE_COUNT
        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "StartUp State load complete!: %d files",
            NGenFunc::GetLoadCount() - m_loadCountStart ) );

        // Load the sound list table and initial sound groups.
        // The music group starts the title music through playOnLoad.
        CSoundMgr::Instance().LoadListTableFromJSON( "data/sound/soundListTable.json" );
        CSoundMgr::Instance().loadGroup( "(menu)" );
        CSoundMgr::Instance().loadGroup( "(music)" );
        CSoundMgr::Instance().loadGroup( "(run)" );

        // The bindings are loaded
        CActionMgr::Instance().enableAction( true );

        // Hold the finished loading bar for 500 ms and keep the logo up
        // for at least MIN_LOAD_TIME before fading out
        const double now = CHighResTimer::Instance().GetTime();
        const double holdTime = now + POST_LOAD_HOLD_TIME;
        const double minTime = m_loadStartTime + MIN_LOAD_TIME;
        m_fadeOutReadyTime = (holdTime > minTime) ? holdTime : minTime;
        m_fadeOutPending = true;
    }
    // Event sent from the ScreenFade script
    else if( (rEvent.type == NStateDefs::ESE_FADE_OUT_COMPLETE) &&
             (rEvent.user.code == NStateDefs::ESE_FADE_GAME_STATE_CHANGE) )
    {
        m_changeState = true;
    }

}   // HandleEvent


//
//  DESC: Set the loading bar from the files loaded so far and update
//        the strategies
//
void CStartUpState::Update()
{
    const int count = NGenFunc::GetLoadCount() - m_loadCountStart;

    if( count != (int)m_pLoadBar->getProgressBarValue() )
        m_pLoadBar->setProgressBarValue( count );

    CStrategyMgr::Instance().update();

    // Start the fade-out once the post-load hold and minimum logo time are done
    if( m_fadeOutPending && !m_fadeOutStarted &&
        (CHighResTimer::Instance().GetTime() >= m_fadeOutReadyTime) )
    {
        m_fadeOutStarted = true;
        m_fadeOutPending = false;

        const std::vector<CScriptParam> fadeParams = {
            CScriptParam( 1.0f ),
            CScriptParam( 0.0f ),
            CScriptParam( 500.0f ),
            CScriptParam( NStateDefs::ESE_FADE_GAME_STATE_CHANGE ) };
        m_scriptComponent.prepare( "(state)", "ScreenFade", fadeParams );
    }

    // Run the fade script
    m_scriptComponent.update();

}   // Update


//
//  DESC: Transform the game objects
//
void CStartUpState::Transform()
{
    CStrategyMgr::Instance().transform();

}	// Transform


//
//  DESC: 2D/3D Render of game content
//
void CStartUpState::render()
{
    CStrategyMgr::Instance().render();
}	// Render


//
//  DESC: Is the state done
//
bool CStartUpState::DoStateChange()
{
    return m_changeState;

}	// DoStateChange
