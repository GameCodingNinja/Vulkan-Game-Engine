//
//  FILE:  runstate.cpp
//  DESC:  CRunState Class State. Runs the game for the
//         rest of the session.
//

// Physical component dependency
#include "runstate.h"

// Game lib dependencies
#include <objectdata/objectdatamanager.h>
#include <managers/lightmanager.h>
#include <managers/actionmanager.h>
#include <strategy/strategymanager.h>
#include <strategy/strategyloader.h>
#include <strategy/strategy.h>
#include <sprite/sprite.h>
#include <common/color.h>
#include <gui/menumanager.h>
#include <gui/menu.h>
#include <gui/uicontrol.h>
#include <gui/uibuttonlist.h>
#include <gui/uiprogressbar.h>
#include <gui/uidefs.h>
#include <sound/soundmanager.h>
#include <system/eventqueue.h>
#include <utilities/settings.h>
#include <script/scriptparam.h>

// Game dependencies
#include "statedefs.h"
#include "gamedefs.h"

// Standard lib dependencies
#include <vector>

namespace
{
    // The game start menu's default messages
    constexpr int GAME_START_MENU_DEFAULT_MSG = 0;

    // The game over menu's reward choices
    constexpr int REWARD_FEATURE_UNLIMITED_BOOST = 1;
    constexpr int REWARD_FEATURE_DOUBLE_HEALTH = 2;
    constexpr int REWARD_FEATURE_HEAL_OVER_TIME = 3;
    constexpr int REWARD_FEATURE_RAPID_FIRE = 4;
    constexpr int REWARD_FEATURE_SHIELD_OVERDRIVE = 5;

    // The player ship's bar values
    constexpr float DEFAULT_SHIP_PROGRESS_BAR_VALUE = 100.0f;
    constexpr float DEFAULT_SHIP_SHIELD_BAR_VALUE = 1000.0f;
    constexpr float SHIELD_OVERDRIVE_SCALE = 1.5f;
    constexpr int RAPID_FIRE_INTERVAL = 150;

    // Developer switch: the player takes no damage and has unlimited boost
    constexpr bool GOD_MODE = false;
}

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void CRunState::Load()
{
    // Load all of the meshes and materials in these groups
    CObjectDataMgr::Instance().LoadGroupLst( {"(run)", "(menu)"} );

    CLightMgr::Instance().LoadGroup( "(default)" );

    // Create the _run_ strategies and their nodes
    CStrategyLoader::Instance().loadGroup( "-run-" );

}   // Load


//
//  DESC: Constructer
//
CRunState::CRunState()
    : m_gameStartStopToggle(false),
      m_restartPicked(false),
      m_shootHeld(false),
      m_shieldButtonPress(NDefs::EAP_UP),
      m_shieldOn(false),
      m_unlimitedBoost(GOD_MODE),
      m_rapidFire(false),
      m_shieldOverdrive(false),
      m_rapidFireTime(0),
      m_slowHealTimer(),
      m_healthBar(nullptr),
      m_shieldBar(nullptr),
      m_bkgStrategy(nullptr),
      m_buildingsBackStrategy(nullptr),
      m_buildingsFrontStrategy(nullptr),
      m_buildingsStrategy(nullptr),
      m_forgroundStrategy(nullptr),
      m_lowerHudStrategy(nullptr),
      m_upperHudStrategy(nullptr)
{
}	// Constructer


//
//  DESC: Activate the strategies and open the game start menu
//
void CRunState::Init()
{
    // Start the fade script
    const std::vector<CScriptParam> fadeParams = {
        CScriptParam( 0.0f ),
        CScriptParam( 1.0f ),
        CScriptParam( 500.0f ),
        CScriptParam( NStateDefs::ESE_FADE_GAME_STATE_CHANGE ) };
    m_scriptComponent.prepare( "(state)", "ScreenFade", fadeParams );

    // Clear the event queue
    CEventQueue::Instance().Clear();

    // Clear the last device used so that the button on the start game menu
    // is active by default
    CActionMgr::Instance().resetLastUsedDevice();

    // Unblock the menu messaging and activate needed trees
    CMenuMgr::Instance().allow();
    CMenuMgr::Instance().activateTree( "pause_tree" );
    CMenuMgr::Instance().activateTree( "game_start_tree" );
    CMenuMgr::Instance().activateTree( "game_over_tree" );
    CMenuMgr::Instance().transitionMenu( "game_start_tree" );

    // Prepare the strategies to run. The run world's strategies replace the
    // placeholder shell when they load.
    CStrategyMgr::Instance().activateStrategyLst( {"_run_"} );

    // Set the run's defaults
    m_gameStartStopToggle = false;
    m_restartPicked = false;
    m_shootHeld = false;
    m_shieldButtonPress = NDefs::EAP_UP;
    m_shieldOn = false;

    // The game over menu's picks: rewards and battle time
    m_unlimitedBoost = GOD_MODE;
    m_rapidFire = false;
    m_shieldOverdrive = false;
    m_rapidFireTime = 0;
    m_slowHealTimer.Reset( 2000 );
    m_slowHealTimer.Resume();
    m_slowHealTimer.Disable();

    // The game start menu is up (first start and restart): the music and spawn
    // timers don't run until it closes
    pauseGameTimers();

}	// Init


//
//  DESC: Pause the music change and spawn timers (a menu is up)
//
void CRunState::pauseGameTimers()
{
    m_musicTimer.Pause();
    m_wreck00SpawnTimer.Pause();
    m_miniBossSpawnTimer.Pause();
    m_trainTimer.Pause();
    m_healthSpawnTimer.Pause();
    m_wreck00MaxTimer.Pause();
    m_pestSpawnTimer.Pause();

}	// pauseGameTimers


//
//  DESC: Resume the music change and spawn timers (the menus closed)
//
void CRunState::resumeGameTimers()
{
    m_musicTimer.Resume();
    m_wreck00SpawnTimer.Resume();
    m_miniBossSpawnTimer.Resume();
    m_trainTimer.Resume();
    m_healthSpawnTimer.Resume();
    m_wreck00MaxTimer.Resume();
    m_pestSpawnTimer.Resume();

}	// resumeGameTimers


//
//  DESC: Raise or drop the player ship shield
//
void CRunState::setShield( bool on )
{
    // The shield sprite, collision mask, and bar are set by the run world's
    // player ship setup. Opening a menu only needs the state flag cleared.
    m_shieldOn = on;

}	// setShield


//
//  DESC: Handle events
//
void CRunState::HandleEvent( const CEvent & rEvent )
{
    // The menu manager sees every event, as in the JavaScript game
    CMenuMgr::Instance().handleEvent( rEvent );

    if( rEvent.type >= EVENT_USER )
    {
        if( rEvent.type == NStateDefs::ESE_FADE_IN_START )
        {
            // Force an update on the start of the fade in so that the game elements are drawn
            if( rEvent.user.code == NStateDefs::ESE_FADE_GAME_STATE_CHANGE )
            {
                // Do a pre-update of all strategies so they display before the game starts
                CStrategyMgr::Instance().update();
            }
        }
        else if( rEvent.type == NMenuEvent::TRANS_IN )
        {
            if( rEvent.user.code == NTransCode::BEGIN )
            {
                if( CSettings::Instance().getSoundMusicEnabled() )
                {
                    CSound & rAmbient = CSoundMgr::Instance().getSound( "(music)", "LOOP_Synthetic_Humanity" );

                    // Crossfade from the game music to the ambient music
                    if( rAmbient.isPaused() )
                    {
                        CSoundMgr::Instance().crossfade(
                            CSoundMgr::Instance().getChannelSound( "music" ),
                            &rAmbient, 500, NDefs::ESND_FADE_PAUSE );
                    }
                }

                if( m_gameStartStopToggle )
                {
                    m_gameStartStopToggle = !m_gameStartStopToggle;

                    // The fire button release can be missed while paused (ex: focus lost)
                    m_shootHeld = false;

                    // So can the shield release: drop the shield and let the bar recharge
                    m_shieldButtonPress = NDefs::EAP_UP;
                    setShield( false );

                    pauseGameTimers();

                    // Pause the looping run sounds (enemy loops, boss alarm, thrust)
                    CSoundMgr::Instance().pauseLoopingSounds( "(run)" );
                }
            }
        }
        else if( rEvent.type == NMenuEvent::TRANS_OUT )
        {
            if( rEvent.user.code == NTransCode::END )
            {
                if( CMenuMgr::Instance().getActiveTree() == nullptr )
                {
                    const CMenu * pMenu = static_cast<const CMenu *>( rEvent.user.data1 );

                    if( pMenu != nullptr &&
                        CSettings::Instance().getSoundEnabled() &&
                        CSettings::Instance().getSoundMusicEnabled() &&
                        ((pMenu->getName() == "game_start_menu") ||
                         (pMenu->getName() == "pause_menu") ||
                         (pMenu->getName() == "settings_menu") ||
                         (pMenu->getName() == "key_bindings_menu")) )
                    {
                        // Crossfade from the ambient music to the game music
                        CSoundMgr::Instance().crossfade(
                            &CSoundMgr::Instance().getSound( "(music)", "LOOP_Synthetic_Humanity" ),
                            CSoundMgr::Instance().getChannelSound( "music" ), 500, NDefs::ESND_FADE_PAUSE );
                    }

                    if( !m_gameStartStopToggle )
                    {
                        m_gameStartStopToggle = !m_gameStartStopToggle;

                        resumeGameTimers();

                        // Resume the looping sounds the pause menu paused (not the ones stopped since, ex: by a restart)
                        CSoundMgr::Instance().resumeLoopingSounds( "(run)" );
                    }
                }
            }
        }
        else if( rEvent.type == NStateDefs::ESE_SHOW_GAME_OVER_MENU )
        {
            m_restartPicked = false;

            // Discard the rest of the frame's events (another building could
            // report the game over again) and start from the first device
            CEventQueue::Instance().Clear();
            CActionMgr::Instance().resetLastUsedDevice();

            CMenuMgr::Instance().transitionMenu( "game_over_tree" );

            // Crossfade from the game music to the ambient music
            CSoundMgr::Instance().crossfade(
                CSoundMgr::Instance().getChannelSound( "music" ),
                &CSoundMgr::Instance().getSound( "(music)", "LOOP_Synthetic_Humanity" ),
                500, NDefs::ESND_FADE_PAUSE );

            // Fade out the mini-bosses' loops
            if( CSoundMgr::Instance().isPlaying( "(run)", "mini_boss_00_loop_sound" ) )
            {
                CSoundMgr::Instance().fadeTo( "(run)", "mini_boss_00_loop_sound",
                    0.0f, 2000, NDefs::ESND_FADE_STOP );
            }

            if( CSoundMgr::Instance().isPlaying( "(run)", "mini_boss_01_loop_sound" ) )
            {
                CSoundMgr::Instance().fadeTo( "(run)", "mini_boss_01_loop_sound",
                    0.0f, 2000, NDefs::ESND_FADE_STOP );
            }

            if( CSoundMgr::Instance().isPlaying( "(run)", "boss_alarm" ) )
            {
                CSoundMgr::Instance().fadeTo( "(run)", "boss_alarm",
                    0.0f, 2000, NDefs::ESND_FADE_STOP );
            }
        }
        else if( rEvent.type == NGameDefs::EGE_RESTART )
        {
            // Only the first restart pick of a game over counts: a second
            // press during the fade would start another fade and restart twice
            if( !m_restartPicked )
            {
                m_restartPicked = true;

                const std::vector<CScriptParam> reloadParams = {
                    CScriptParam( 1.0f ),
                    CScriptParam( 0.0f ),
                    CScriptParam( 500.0f ),
                    CScriptParam( NStateDefs::ESE_GAME_RELOAD ) };
                m_scriptComponent.prepare( "(state)", "ScreenFade", reloadParams );
            }
        }
        else if( (rEvent.type == NStateDefs::ESE_FADE_OUT_COMPLETE) &&
                 (rEvent.user.code == NStateDefs::ESE_GAME_RELOAD) )
        {
            // The game over menu stays up while restartGame reloads so gameplay
            // doesn't run behind the fade; restartGame closes it when ready.
            restartGame();
        }
    }
    else if( rEvent.type == EVENT_WINDOW_FOCUS_LOST )
    {
        // The window lost the focus: pause the game behind the pause menu,
        // not while a menu is already up
        if( !CMenuMgr::Instance().isActive() )
            CMenuMgr::Instance().transitionMenu( "pause_tree" );
    }

}	// HandleEvent


//
//  DESC: Apply the game over menu's feature pick
//
void CRunState::setupRewards()
{
    CUIButtonList * pFeatureBtnLst = static_cast<CUIButtonList *>(
        CMenuMgr::Instance().getMenu( "game_over_menu" ).getPtrToControl( "feature_btn_lst" ) );
    CUIButtonList * pBattleTimeBtnLst = static_cast<CUIButtonList *>(
        CMenuMgr::Instance().getMenu( "game_over_menu" ).getPtrToControl( "battle_time_btn_lst" ) );

    const int featureIndex = pFeatureBtnLst->getActiveIndex();
    const int battleTimeIndex = pBattleTimeBtnLst->getActiveIndex();

    m_unlimitedBoost = GOD_MODE;
    m_rapidFire = false;
    m_shieldOverdrive = false;

    if( featureIndex == REWARD_FEATURE_UNLIMITED_BOOST )
    {
        m_unlimitedBoost = true;
    }
    else if( featureIndex == REWARD_FEATURE_DOUBLE_HEALTH )
    {
        if( m_healthBar != nullptr )
        {
            m_healthBar->setProgressBarMaxValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            m_healthBar->setProgressBarValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            m_healthBar->setScale( 0.6f, 0.5f );
        }
    }
    else if( featureIndex == REWARD_FEATURE_HEAL_OVER_TIME )
    {
        m_slowHealTimer.Reset( 2000 );
    }
    else if( featureIndex == REWARD_FEATURE_RAPID_FIRE )
    {
        m_rapidFire = true;
    }
    else if( featureIndex == REWARD_FEATURE_SHIELD_OVERDRIVE )
    {
        m_shieldOverdrive = true;

        if( m_shieldBar != nullptr )
        {
            m_shieldBar->setProgressBarMaxValue( DEFAULT_SHIP_SHIELD_BAR_VALUE * SHIELD_OVERDRIVE_SCALE );
            m_shieldBar->setProgressBarValue( DEFAULT_SHIP_SHIELD_BAR_VALUE * SHIELD_OVERDRIVE_SCALE );
        }
    }

    setBattleTime( battleTimeIndex );

}	// setupRewards


//
//  DESC: Set the battle time (day, night, dawn): every world sprite's
//        frame variant, and the HUD colors
//
void CRunState::setBattleTime( int index )
{
    if( m_bkgStrategy != nullptr )
        setStrategyFrame( *m_bkgStrategy, index );

    if( m_buildingsBackStrategy != nullptr )
        setStrategyFrame( *m_buildingsBackStrategy, index );

    if( m_buildingsFrontStrategy != nullptr )
        setStrategyFrame( *m_buildingsFrontStrategy, index );

    if( m_buildingsStrategy != nullptr )
        setStrategyFrame( *m_buildingsStrategy, index );

    if( m_forgroundStrategy != nullptr )
        setStrategyFrame( *m_forgroundStrategy, index );

    // Set the train's frame directly as the JavaScript game does, even while
    // the reloaded train strategy is inactive
    if( m_bkgStrategy != nullptr )
    {
        CNode * pTrainNode = CStrategyMgr::Instance().getStrategy( "_train_" ).getNode( "train" );
        if( (pTrainNode != nullptr) && (pTrainNode->getSprite() != nullptr) )
            pTrainNode->getSprite()->setFrame( static_cast<uint>(index) );
    }

    CColor<float> bkColor( 0, 150, 255, 1 );
    CColor<float> frameColor( 48, 97, 153, 1 );

    if( index == 1 )
    {
        bkColor = CColor<float>( 114, 114, 216, 1 );
        frameColor = CColor<float>( 56, 56, 108, 1 );
    }
    else if( index == 2 )
    {
        bkColor = CColor<float>( 255, 190, 163, 1 );
        frameColor = CColor<float>( 125, 83, 94, 1 );
    }

    // Convert 0-255 colors to the normalized color the renderer uses
    bkColor.convert();
    frameColor.convert();

    if( m_lowerHudStrategy != nullptr )
    {
        m_lowerHudStrategy->getNode( "hud_background" )->getSprite()->setColor( bkColor );
        m_lowerHudStrategy->getNode( "hud_frame" )->getSprite()->setColor( frameColor );
    }

    if( m_upperHudStrategy != nullptr )
    {
        m_upperHudStrategy->getNode( "hud_screen_frame" )->getSprite()->setColor( frameColor );
        m_upperHudStrategy->getNode( "run_background" )->getSprite()->setColor( bkColor );
        m_upperHudStrategy->getNode( "run_frame" )->getSprite()->setColor( frameColor );
        m_upperHudStrategy->getNode( "run_font" )->getSprite()->setColor( frameColor );
    }

}	// setBattleTime


//
//  DESC: Set every active sprite of a strategy to a frame variant
//
void CRunState::setStrategyFrame( CStrategy & rStrategy, int frame )
{
    for( const auto & upNode : rStrategy.getActiveNodes() )
    {
        if( (upNode->getType() == ENodeType::SPRITE) &&
            (frame >= 0) &&
            (frame < static_cast<int>(upNode->getSprite()->getFrameCount())) )
        {
            upNode->getSprite()->setFrame( static_cast<uint>(frame) );
        }
    }

}	// setStrategyFrame


//
//  DESC: Set the game start menu's default messages and show it
//
void CRunState::displayGameStartMenu()
{
    CMenu & rMenu = CMenuMgr::Instance().getMenu( "game_start_menu" );
    CUIControl * pBoldFontMsg = rMenu.getPtrToControl( "bold_font_msg" );
    CUIControl * pRegFontMsg = rMenu.getPtrToControl( "reg_font_msg" );

    pBoldFontMsg->createFontString( GAME_START_MENU_DEFAULT_MSG );
    pRegFontMsg->createFontString( GAME_START_MENU_DEFAULT_MSG );

    CMenuMgr::Instance().transitionMenu( "game_start_tree" );

}	// displayGameStartMenu


//
//  DESC: Restart the run after the game over menu's Ok: reload the
//        run's world, apply the menu's picks, and open the game start
//        menu for the new run
//
void CRunState::restartGame()
{
    // The run's sounds stop so the pause menu can't resume them.
    // Re-prime the thrust loop (the ship movement resumes/pauses it).
    CSoundMgr::Instance().stopGroup( "(run)" );
    CSoundMgr::Instance().play( "(run)", "player_thrust", true );
    CSoundMgr::Instance().pause( "(run)", "player_thrust" );

    // The run's world strategies and level, player, and HUD setup reload
    // here when the run world is loaded.

    // The game over menu's picks apply to the new run
    setupRewards();

    // Clear the last device used so that the button on the start game menu
    // is active by default
    CActionMgr::Instance().resetLastUsedDevice();

    // Close the game over menu (left up during the reload) and open the
    // game start menu
    CMenuMgr::Instance().transitionMenu( "game_over_tree" );
    displayGameStartMenu();

    // Fade in after the reload
    const std::vector<CScriptParam> reloadParams = {
        CScriptParam( 0.0f ),
        CScriptParam( 1.0f ),
        CScriptParam( 500.0f ),
        CScriptParam( NStateDefs::ESE_GAME_RELOAD ) };
    m_scriptComponent.prepare( "(state)", "ScreenFade", reloadParams );

}	// restartGame


//
//  DESC: Update objects that require them
//
void CRunState::Update()
{
    // Run the fade script
    m_scriptComponent.update();

    CMenuMgr::Instance().update();

    // The gameplay stops while a menu is up
    if( !CMenuMgr::Instance().isActive() )
        CStrategyMgr::Instance().update();

}	// Update


//
//  DESC: Transform the game objects
//
void CRunState::Transform()
{
    CStrategyMgr::Instance().transform();
    CMenuMgr::Instance().transform();

}	// Transform


//
//  DESC: 2D/3D Render of game content
//
void CRunState::render()
{
    CStrategyMgr::Instance().render();

    // The menus draw on top
    CMenuMgr::Instance().render();
}	// Render
