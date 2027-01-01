//
//  FILE:  runstate.cpp
//  DESC:  CRunState Class State. Runs the game for the
//         rest of the session.
//

// Physical component dependency
#include "runstate.h"

// Game lib dependencies
#include <objectdata/objectdatamanager.h>
#include <managers/actionmanager.h>
#include <managers/cameramanager.h>
#include <strategy/strategymanager.h>
#include <strategy/strategyloader.h>
#include <strategy/strategy.h>
#include <node/compositenode.h>
#include <node/nodedefs.h>
#include <sprite/sprite.h>
#include <collision/collisioncomponent2d.h>
#include <common/camera.h>
#include <common/color.h>
#include <common/point.h>
#include <common/size.h>
#include <gui/menumanager.h>
#include <gui/menu.h>
#include <gui/uicontrol.h>
#include <gui/uibuttonlist.h>
#include <gui/uiprogressbar.h>
#include <gui/uidefs.h>
#include <sound/soundmanager.h>
#include <system/device.h>
#include <system/eventqueue.h>
#include <utilities/settings.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>
#include <script/scriptmanager.h>
#include <script/scriptparam.h>

// Game dependencies
#include "statedefs.h"
#include "gamedefs.h"

// Standard lib dependencies
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace
{
    // Movement directions, as the JavaScript engine numbers them
    constexpr int MOVE_NULL = -1;
    constexpr int MOVE_LEFT = 0;
    constexpr int MOVE_RIGHT = 1;
    constexpr int MOVE_LEFT_RIGHT = 2;
    constexpr int MOVE_UP = 2;
    constexpr int MOVE_DOWN = 3;

    constexpr float CAMERA_EASING_SPEED = 10.f;
    constexpr float CAMERA_EASING_OFFSET = 350.f;
    constexpr float CAMERA_EASING_SOFT_LIMIT = 400.f;
    constexpr float CAMERA_EASING_BRAKE_DIST = 120.f;
    constexpr float CAMERA_EASING_BRAKE_ACCEL =
        (CAMERA_EASING_SPEED * CAMERA_EASING_SPEED) / (2.f * CAMERA_EASING_BRAKE_DIST);
    constexpr float PLAYER_SCREEN_EDGE = 90.f;
    constexpr float PLAYER_SHIP_TOP_SPEED = 12.f;
    constexpr float PLAYER_SHIP_BOOST_TOP_SPEED = 16.f;
    constexpr int MAX_CLOUDS = 8;
    constexpr float BATTLE_TIME_CROSSFADE_MS = 2000.f;
    constexpr int WRECK00_SHOT_ID = -2;
    constexpr int HEALTH_CHARACTER = -50;
    constexpr int HEALTH_HELP = -51;
    constexpr int WRECK00_SHIP_HIT_VALUE = 1;
    constexpr int MINI_BOSS_00_SHIP_HIT_VALUE = 5;
    constexpr int MINI_BOSS_01_SHIP_HIT_VALUE = 3;
    constexpr int MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT = 30;
    constexpr int MINI_BOSS_00_MAX_SHIP_HIT_COUNT = 60;
    constexpr int MINI_BOSS_00_SHIP_HIT_INC = 5;
    constexpr int MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT = 10;
    constexpr int MINI_BOSS_01_MAX_SHIP_HIT_COUNT = 60;
    constexpr int MINI_BOSS_01_SHIP_HIT_INC = 5;
    constexpr int WRECK00_SHIP_HIT_COUNT = 3;
    constexpr double WRECK00_RAM_COOLDOWN = 500.0;
    constexpr float WRECK00_SHOT_DAMAGE = 10.f;
    constexpr float WRECK00_AGGRESSIVE_SHOT_DAMAGE = 20.f;
    constexpr float WRECK00_RAM_DAMAGE = 15.f;
    constexpr float PEST00_RAM_DAMAGE = 15.f;
    constexpr float PEST01_RAM_DAMAGE = 15.f;
    constexpr float MINI_BOSS_RAM_DAMAGE = 15.f;
    constexpr float BOSS00_RAM_DAMAGE = 15.f;
    constexpr float HEALTH_CHARACTER_HEAL = 30.f;
    constexpr int BUILDING_SAVE_BONUS = 2;
    constexpr float BUILDING_SAVE_HEAL = 10.f;
    constexpr int PEST00_SHIP_HIT_VALUE = 2;
    constexpr int PEST00_SHIP_HIT_COUNT = 3;
    constexpr double PEST00_RAM_COOLDOWN = 500.0;
    constexpr int PEST01_SHIP_HIT_VALUE = 1;
    constexpr int PEST01_SWARM_BONUS = 3;
    constexpr int PEST_RUN_THRESHOLD = 2;
    constexpr int PEST_BATTLE_SPAWN_RUN = 15;
    constexpr int PEST_SPAWN_TIME_MIN = 20000;
    constexpr int PEST_SPAWN_TIME_MAX = 50000;
    constexpr int MAX_PEST_STREAK = 2;
    constexpr int BOSS00_SHIP_HIT_VALUE = 10;
    constexpr int MINI_BOSS_00_RUN_THRESHOLD = 5;
    constexpr int MINI_BOSS_01_RUN_THRESHOLD = 3;
    constexpr int MAX_WRECK00 = 30;
    constexpr int MIN_WRECK00 = 6;
    constexpr int HEALTH_CHAR_THRESHOLD = 3;
    constexpr int CLOUD_MIN_Y = -150;
    constexpr int CLOUD_MAX_Y = 300;
    constexpr float LOOPING_BKG_WRAP_DIST = 1280.f;
    constexpr float BUILDINGS_WRAP_RENDER_MIN = -4900.f;
    constexpr float BUILDINGS_WRAP_RENDER_MAX = 5000.f;
    constexpr float ENEMY_WRAP_RENDER_DIST = 4500.f;
    constexpr float GAMEPLAY_LOOPING_WRAP_DIST = 5600.f;
    constexpr float RADAR_SCALE = 0.1f;
    constexpr float RADAR_STRIP_HEIGHT = 66.f;
    constexpr float DEFAULT_SHIP_PROGRESS_BAR_VALUE = 100.f;
    constexpr float DEFAULT_SHIP_BOOST_BAR_VALUE = 3000.f;
    constexpr float DEFAULT_SHIP_SHIELD_BAR_VALUE = 1000.f;
    constexpr float SHIELD_RECHARGE_SPEED = 0.05f;
    constexpr int GAME_START_MENU_DEFAULT_MSG = 0;
    constexpr int REWARD_FEATURE_UNLIMITED_BOOST = 1;
    constexpr int REWARD_FEATURE_DOUBLE_HEALTH = 2;
    constexpr int REWARD_FEATURE_HEAL_OVER_TIME = 3;
    constexpr int REWARD_FEATURE_RAPID_FIRE = 4;
    constexpr int REWARD_FEATURE_SHIELD_OVERDRIVE = 5;
    constexpr float SHIELD_OVERDRIVE_SCALE = 1.5f;
    constexpr float RAPID_FIRE_INTERVAL = 150.f;
    constexpr int MAX_MINI_BOSS_STREAK = 2;
    constexpr bool GOD_MODE = false;

    // Enemy damage and ids, ready for the enemy phases
    constexpr float MINI_BOSS_00_MINE_DAMAGE = 5.f;
    constexpr float PEST00_MISSILE_DAMAGE = 5.f;
    constexpr float PEST01_SHOT_DAMAGE = 5.f;
    constexpr float BOSS00_MISSILE_DAMAGE = 20.f;
    constexpr int PLAYER_SHIP_ID = 0;
    constexpr int PLAYER_SHOT_ID = 1;
    constexpr int WRECK00_SHIP_ID = -3;
    constexpr int MINI_BOSS_00_SHIP_ID = -4;
    constexpr int MINI_BOSS_01_SHIP_ID = -5;
    constexpr int PEST00_SHIP_ID = -6;
    constexpr int PEST00_SHOT_ID = -7;
    constexpr int MINI_BOSS_00_MINE_ID = -8;
    constexpr int PEST01_SHIP_ID = -9;
    constexpr int PEST01_SHOT_ID = -10;
    constexpr int BOSS00_SHIP_ID = -20;
    constexpr int BOSS00_SHOT_ID = -21;

    // Boss constants used by the hooks ready for Phase 8
    constexpr int BOSS00_WRECK00_SPAWN_SLOWDOWN = 4;
    constexpr float BOSS00_CAMERA_EASING_SPEED = 25.f;
    constexpr float BOSS00_CAMERA_EASING_RAMP_SEC = 0.5f;
    constexpr float BOSS00_LOCK_BRAKE_SEC = 0.4f;
    constexpr float BOSS00_BRAKE_START_DIST = 640.f;
    // Lock when the boss is within 200px of center, so its 668px body fits on the screen with room on both sides
    constexpr float BOSS00_SCREEN_LOCK_INSET = 440.f;
    constexpr float BOSS00_SCREEN_LOCK_EDGE = 60.f;

    //
    //  DESC: Random engine for the run state
    //
    std::mt19937 & randomEngine()
    {
        static std::mt19937 engine( std::random_device{}() );
        return engine;
    }

    //
    //  DESC: Random integer in [min, max], as genFunc.randomInt()
    //
    int randomInt( int min, int max )
    {
        std::uniform_int_distribution<int> dist( min, max );
        return dist( randomEngine() );
    }

    //
    //  DESC: Random float in [min, max), as genFunc.randomArbitrary()
    //
    float randomFloat( float min, float max )
    {
        std::uniform_real_distribution<float> dist( min, max );
        return dist( randomEngine() );
    }

    //
    //  DESC: Wrap a delta to the shortest distance within a wrap span
    //
    float wrapDelta( float delta, float span )
    {
        if( delta > (span * 0.5f) )
            delta -= span;
        else if( delta < (-span * 0.5f) )
            delta += span;

        return delta;
    }

    //
    //  DESC: Convert 0-255 RGB values to the renderer's normalized color
    //
    CColor<float> makeColor( float r, float g, float b, float a = 1.f )
    {
        CColor<float> color( r, g, b, a );
        color.convert();
        return color;
    }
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

    // Create the run strategies and their nodes (including the enemy and
    // enemy-shot strategies)
    CStrategyLoader::Instance().loadGroup( "-run-" );

}   // Load


//
//  DESC: Constructer
//
CRunState::CRunState()
    : m_scriptComponent(),
      m_musicTimer(),
      m_battleTimeTimer(),
      m_wreck00SpawnTimer(),
      m_miniBossSpawnTimer(),
      m_healthSpawnTimer(),
      m_wreck00MaxTimer(),
      m_pestSpawnTimer(),
      m_gameStartStopToggle(false),
      m_restartPicked(false),
      m_shootHeld(false),
      m_unlimitedBoost(GOD_MODE),
      m_rapidFire(false),
      m_shieldOverdrive(false),
      m_rapidFireTime(0),
      m_slowHealTimer(),
      m_bkgStrategy(nullptr),
      m_buildingsBackStrategy(nullptr),
      m_buildingsFrontStrategy(nullptr),
      m_buildingsStrategy(nullptr),
      m_forgroundStrategy(nullptr),
      m_lowerHudStrategy(nullptr),
      m_upperHudStrategy(nullptr),
      m_enemyStrategy(nullptr),
      m_enemyShotStrategy(nullptr),
      m_playerStrategy(nullptr),
      m_hudRunFont(nullptr),
      m_hudProgressBar(nullptr),
      m_playerShip(),
      m_playerRun(1),
      m_easingX(),
      m_easingY(),
      m_cameraEasingX(),
      m_moveActionIds{},
      m_shootId(-1),
      m_boostId(-1),
      m_shieldId(-1),
      m_moveDirX(MOVE_NULL),
      m_moveDirY(MOVE_NULL),
      m_lastMoveDirX(MOVE_NULL),
      m_lastMoveAction(NDefs::EAP_IDLE),
      m_cloudAry(),
      m_cloudSpeed(),
      m_hudBkColor(),
      m_hudFrameColor(),
      m_healthCharYOffsetAry{80.f, 102.f, 45.f, 86.f, 110.f, 68.f, 66.f, 98.f},
      m_healthCharYOffsets(),
      m_buildingsbackCamera(nullptr),
      m_buildingsfrontCamera(nullptr),
      m_buildingsCamera(nullptr),
      m_forgroundCamera(nullptr),
      m_runCamera(nullptr),
      m_radarCamera1(nullptr),
      m_radarCamera2(nullptr),
      m_wrapAroundCamera(nullptr),
      m_trainCamera(nullptr),
      m_radarCamAry{},
      m_train(),
      m_wreck00Max(MIN_WRECK00),
      m_ramTimes(),
      m_wreckHitCounts(),
      m_allowMiniBoss(false),
      m_lastMiniBossType(),
      m_miniBossStreakCount(0),
      m_foughtMiniBoss00(false),
      m_foughtMiniBoss01(false),
      m_miniBoss00ShipHitCount(MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT),
      m_miniBoss01ShipHitCount(MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT),
      m_miniBossHitCounts(),
      m_lastPestType(),
      m_pestStreakCount(0),
      m_swarmActive(false),
      m_bossBattleActive(false),
      m_bossSprite(nullptr),
      m_bossScreenLock(false),
      m_bossBrake(false),
      m_bossBrakeDone(false),
      m_wreck00BossSpawnTick(0),
      m_musicAry(),
      m_musicCounter(0),
      m_battleTimeIndex(0),
      m_battleTimeFromIndex(0),
      m_battleTimeToIndex(0),
      m_battleTimeTransitioning(false),
      m_battleTimeFadeElapsed(0.f),
      m_battleTimeFadeAlpha(0.f),
      m_hudBkColorLerp(),
      m_hudFrameColorLerp()
{
}   // Constructer


//
//  DESC: Destructor
//
CRunState::~CRunState()
{
    // The collision signal slot captured this state
    CCollisionComponent2D::clearSignal();

}   // Destructor


//
//  DESC: Activate the strategies and open the game start menu
//
void CRunState::Init()
{
    // Set the collision callback signal
    CCollisionComponent2D::setSignal(
        [this]( CSprite & checker, CSprite & hit )
        {
            collisionCallBack( checker, hit );
        } );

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

    // Prepare the world strategies to run
    m_bkgStrategy = &CStrategyMgr::Instance().activateStrategy( "_background_" );
    m_buildingsBackStrategy = &CStrategyMgr::Instance().activateStrategy( "_buildingsback_" );
    m_buildingsFrontStrategy = &CStrategyMgr::Instance().activateStrategy( "_buildingsfront_" );
    m_buildingsStrategy = &CStrategyMgr::Instance().activateStrategy( "_buildings_" );
    m_forgroundStrategy = &CStrategyMgr::Instance().activateStrategy( "_forground_" );

    // Acquire the strategies handled outside of the manager
    m_lowerHudStrategy = &CStrategyMgr::Instance().getStrategy( "_lower_hud_" );
    m_upperHudStrategy = &CStrategyMgr::Instance().getStrategy( "_upper_hud_" );
    m_hudRunFont = m_upperHudStrategy->getNode( "run_font" )->getSprite();
    m_hudProgressBar = static_cast<CUIProgressBar *>(
        m_upperHudStrategy->getNode( "run_progress_bar" )->getControl() );
    m_enemyStrategy = &CStrategyMgr::Instance().getStrategy( "_enemy_" );
    m_enemyShotStrategy = &CStrategyMgr::Instance().getStrategy( "_enemy_shot_" );
    m_playerStrategy = &CStrategyMgr::Instance().getStrategy( "_player_ship_" );

    // Register the AI scripts and load the enemy AI trees on the main
    // thread, in the (run) script group where the AI classes live. The
    // JavaScript game does this in its load().
    CScriptMgr::Instance().prepareSpawn( "Run_RegisterAndLoadAI", "(run)" );

    // Randomly distribute the clouds
    initClouds();

    // Init the HUD background colors
    m_hudBkColor = {
        makeColor( 0, 150, 255 ),
        makeColor( 114, 114, 216 ),
        makeColor( 255, 190, 163 ) };

    // Init the HUD frame colors
    m_hudFrameColor = {
        makeColor( 48, 97, 153 ),
        makeColor( 56, 56, 108 ),
        makeColor( 125, 83, 94 ) };

    // Get the cameras and reinit
    m_buildingsbackCamera = &CCameraMgr::Instance().get( "buildingsbackCamera" );
    m_buildingsfrontCamera = &CCameraMgr::Instance().get( "buildingsfrontCamera" );
    m_buildingsCamera = &CCameraMgr::Instance().get( "buildingsCamera" );
    m_forgroundCamera = &CCameraMgr::Instance().get( "forgroundCamera" );
    m_runCamera = &CCameraMgr::Instance().get( "runCamera" );
    m_radarCamera1 = &CCameraMgr::Instance().get( "radarCamera1" );
    m_radarCamera2 = &CCameraMgr::Instance().get( "radarCamera2" );
    m_wrapAroundCamera = &CCameraMgr::Instance().get( "wrapAroundCamera" );
    m_trainCamera = &CCameraMgr::Instance().get( "trainCamera" );

    resetCameras();

    CCameraMgr::Instance().clearTransList();
    CCameraMgr::Instance().addToTransListVec( {
        "buildingsbackCamera", "buildingsfrontCamera", "buildingsCamera", "forgroundCamera",
        "runCamera", "radarCamera1", "radarCamera2", "wrapAroundCamera", "menuCamera" } );

    // The radar cameras keep their XML projection height (66), matching the
    // radar strip so the building bottoms line up with the strip's bottom line.
    m_radarCamAry = { m_radarCamera1, m_radarCamera2 };

    // Move the buildings into the active list so the health-character offsets
    // (and later the AI) can see the sprites
    m_buildingsStrategy->update();
    initHealthCharYOffsets();

    // Init the player ship
    initPlayerShip();

    // Init the misc objects
    initMiscObjects();

    // The run starts on the default Daytime Battle (restarts apply the game over menu's picker)
    setBattleTime( 0 );

    m_hudProgressBar->setProgressBarMaxValue( 10.f );
    m_hudProgressBar->setProgressBarValue( 0.f );
    m_playerRun = 1;

    // Player/camera movement
    m_easingX.clear();
    m_easingY.clear();
    m_cameraEasingX.clear();

    m_moveActionIds = {
        CActionMgr::Instance().getActionId( "left" ),
        CActionMgr::Instance().getActionId( "right" ),
        CActionMgr::Instance().getActionId( "up" ),
        CActionMgr::Instance().getActionId( "down" ) };
    m_shootId = CActionMgr::Instance().getActionId( "shoot" );
    m_boostId = CActionMgr::Instance().getActionId( "boost" );
    m_shieldId = CActionMgr::Instance().getActionId( "shield" );

    m_moveDirX = MOVE_NULL;
    m_moveDirY = MOVE_NULL;
    m_lastMoveDirX = MOVE_NULL;
    m_lastMoveAction = NDefs::EAP_IDLE;

    // Rewards
    m_unlimitedBoost = GOD_MODE;
    m_rapidFire = false;
    m_shieldOverdrive = false;

    // Prime the thrust loop; the ship movement resumes and pauses it
    CSoundMgr::Instance().play( "(run)", "player_thrust", true );
    CSoundMgr::Instance().pause( "(run)", "player_thrust" );

    m_gameStartStopToggle = false;
    m_restartPicked = false;

    // The music rotation's tracks in random order; the first is the
    // gameplay music channel's current track
    std::array<int, 3> order = { 0, 1, 2 };
    for( int i = static_cast<int>(order.size()) - 1; i > 0; --i )
    {
        const int j = randomInt( 0, i );
        std::swap( order[i], order[j] );
    }

    m_musicAry = {
        "LOOP_Techno_in_Space_" + std::to_string( order[0] ),
        "LOOP_Techno_in_Space_" + std::to_string( order[1] ),
        "LOOP_Techno_in_Space_" + std::to_string( order[2] ) };
    m_musicCounter = 0;

    resetMusicChannel();

}   // Init


//
//  DESC: Resize the world and place the clouds at random
//
void CRunState::initClouds()
{
    m_cloudAry.clear();
    m_cloudSpeed.clear();

    for( int i = 0; i < MAX_CLOUDS; ++i )
    {
        CSprite * pSprite = m_bkgStrategy->getNode( "cloud_" + std::to_string( i ) )->getSprite();

        m_cloudAry.push_back( pSprite );
        m_cloudSpeed.push_back( randomFloat( 0.001f, 0.02f ) );

        pSprite->setPos(
            static_cast<float>( randomInt( -640, 640 ) ),
            static_cast<float>( randomInt( CLOUD_MIN_Y, CLOUD_MAX_Y ) ) );
        pSprite->setScale(
            static_cast<float>( randomInt( 2, 4 ) ),
            static_cast<float>( randomInt( 2, 4 ) ) );

        if( randomInt( 0, 1 ) != 0 )
            pSprite->setRot( 0, 180 );
    }

}   // initClouds


//
//  DESC: Store on each building the Y offset the health character stands at
//        (picked by the number at the end of the building's object name)
//
void CRunState::initHealthCharYOffsets()
{
    m_healthCharYOffsets.clear();

    for( const auto & upNode : m_buildingsStrategy->getActiveNodes() )
    {
        if( upNode->getType() != ENodeType::SPRITE )
            continue;

        const std::string & name = upNode->getSprite()->GetObjectData().GetName();
        const size_t digitPos = name.find_last_not_of( "0123456789" );
        if( (digitPos != std::string::npos) && ((digitPos + 1) < name.size()) )
        {
            const int typeNum = std::stoi( name.substr( digitPos + 1 ) );
            if( (typeNum >= 1) && (typeNum <= static_cast<int>(m_healthCharYOffsetAry.size())) )
            {
                m_healthCharYOffsets[upNode->getUniqueId()] = m_healthCharYOffsetAry[typeNum - 1];
            }
        }
    }

}   // initHealthCharYOffsets


//
//  DESC: Init the player ship
//
void CRunState::initPlayerShip()
{
    m_playerStrategy = &CStrategyMgr::Instance().getStrategy( "_player_ship_" );

    // Get the nodes and sprites we need to call and tuck them under the node
    m_playerShip.strategy = m_playerStrategy;
    m_playerShip.node = m_playerStrategy->getNode( "player_ship" );
    m_playerShip.object = m_playerShip.node->findChild( NGenFunc::CalcCRC16( "playerShip_object" ) )->getObject();
    m_playerShip.sprite = m_playerShip.node->getSprite();
    m_playerShip.progressBar = static_cast<CUIProgressBar *>(
        m_playerShip.node->findChild( NGenFunc::CalcCRC16( "UIProgressBar" ) )->getControl() );
    m_playerShip.boostBar = static_cast<CUIProgressBar *>(
        m_playerShip.node->findChild( NGenFunc::CalcCRC16( "UIBoostBar" ) )->getControl() );
    m_playerShip.shieldBar = static_cast<CUIProgressBar *>(
        m_playerShip.node->findChild( NGenFunc::CalcCRC16( "UIShieldBar" ) )->getControl() );
    m_playerShip.shieldSprite = m_playerShip.node->findChild( NGenFunc::CalcCRC16( "player_shield" ) )->getSprite();
    m_playerShip.fireTailSprite = m_playerShip.node->findChild( NGenFunc::CalcCRC16( "player_fire_tail" ) )->getSprite();
    m_playerShip.fireTailPaused = true;
    m_playerShip.fireTailSprite->prepare( "fireTailAnim" );
    m_playerShip.fireTailSprite->setVisible( false );

    m_playerShip.speed = PLAYER_SHIP_TOP_SPEED;
    m_playerShip.boostSpeed = 0;
    m_playerShip.boostButtonPress = NDefs::EAP_UP;
    m_playerShip.waitForFullBoostCharge = false;
    m_playerShip.shieldButtonPress = NDefs::EAP_UP;
    m_playerShip.waitForFullShieldCharge = false;
    m_playerShip.collisionTimer.Reset( 1000.0 );
    m_playerShip.collisionTimer.Resume();
    m_playerShip.collisionTimer.SetExpired();

    m_playerShip.progressBar->setProgressBarMaxValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE );
    m_playerShip.progressBar->setProgressBarValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE );

    m_playerShip.boostBar->setProgressBarMaxValue( DEFAULT_SHIP_BOOST_BAR_VALUE );
    m_playerShip.boostBar->setProgressBarValue( DEFAULT_SHIP_BOOST_BAR_VALUE );

    m_playerShip.shieldBar->setProgressBarMaxValue( DEFAULT_SHIP_SHIELD_BAR_VALUE );
    m_playerShip.shieldBar->setProgressBarValue( DEFAULT_SHIP_SHIELD_BAR_VALUE );

    // This part is needed for the reload
    m_playerShip.object->setRot();
    m_playerShip.sprite->setPos();
    m_playerShip.sprite->setRot();
    m_playerShip.sprite->getCollisionComponent()->setEnable( true );
    m_playerShip.progressBar->setVisible( false );
    m_playerShip.boostBar->setVisible( false );
    setShield( false );
    m_playerShip.shieldBar->setVisible( false );

}   // initPlayerShip


//
//  DESC: Init the misc objects
//
void CRunState::initMiscObjects()
{
    // The slow heal reward is inactive until setupRewards picks it
    m_slowHealTimer.Reset( 2000.0 );
    m_slowHealTimer.Disable();
    m_musicTimer.Reset( 300000.0 );
    m_battleTimeTimer.Reset( 180000.0 );

    // Battle time (0 Daytime, 1 Nighttime, 2 Dawn) and its live crossfade state
    m_battleTimeIndex = 0;
    m_battleTimeFromIndex = 0;
    m_battleTimeToIndex = 0;
    m_battleTimeTransitioning = false;
    m_battleTimeFadeElapsed = 0.f;
    m_battleTimeFadeAlpha = 0.f;
    m_hudBkColorLerp.reset();
    m_hudFrameColorLerp.reset();

    m_wreck00SpawnTimer.Reset( 2500.0 );
    m_miniBossSpawnTimer.Reset( randomInt( 30000, 130000 ) );
    m_miniBossSpawnTimer.Disable();
    m_lastMiniBossType.clear();
    m_miniBossStreakCount = 0;
    m_lastPestType.clear();
    m_pestStreakCount = 0;
    m_healthSpawnTimer.Reset( randomInt( 20000, 60000 ) );
    m_healthSpawnTimer.Disable();
    m_wreck00MaxTimer.Reset( 20000.0 );
    m_wreck00Max = MIN_WRECK00;
    m_pestSpawnTimer.Reset( randomInt( PEST_SPAWN_TIME_MIN, PEST_SPAWN_TIME_MAX ) );
    m_pestSpawnTimer.Disable();

    // The boss battle takes the place of the next mini-boss once the player
    // has fought both mini-bosses
    m_foughtMiniBoss00 = false;
    m_foughtMiniBoss01 = false;

    // Boss battle in progress
    m_bossBattleActive = false;
    m_wreck00BossSpawnTick = 0;

    // Boss head sprite and screen lock state
    m_bossSprite = nullptr;
    m_bossScreenLock = false;
    m_bossBrake = false;
    m_bossBrakeDone = false;

    // Fire button held (for the Rapid Fire reward)
    m_shootHeld = false;
    m_rapidFireTime = 0;

    m_miniBoss00ShipHitCount = MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT;
    m_miniBoss01ShipHitCount = MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT;

    m_train.strategy = nullptr;
    m_train.timer.Reset( randomInt( 10000, 25000 ) );
    m_train.sprite = nullptr;
    m_train.node = nullptr;
    m_train.dir = 0;
    m_train.camera = m_trainCamera;

    m_allowMiniBoss = false;
    m_swarmActive = false;

    // Per-node state for the next run
    m_ramTimes.clear();
    m_wreckHitCounts.clear();
    m_miniBossHitCounts.clear();

    // The game start menu is up (first start and restart): the music and
    // spawn timers don't run until it closes
    pauseGameTimers();

}   // initMiscObjects


//
//  DESC: Release the strategy-owned pointers before deleting the reloaded
//        strategies
//
void CRunState::releaseLevelHandles()
{
    m_buildingsStrategy = nullptr;
    m_playerStrategy = nullptr;
    m_enemyStrategy = nullptr;
    m_enemyShotStrategy = nullptr;

    m_playerShip.strategy = nullptr;
    m_playerShip.node = nullptr;
    m_playerShip.object = nullptr;
    m_playerShip.sprite = nullptr;
    m_playerShip.progressBar = nullptr;
    m_playerShip.boostBar = nullptr;
    m_playerShip.shieldBar = nullptr;
    m_playerShip.shieldSprite = nullptr;
    m_playerShip.fireTailSprite = nullptr;

    m_train.strategy = nullptr;
    m_train.sprite = nullptr;
    m_train.node = nullptr;
    m_train.dir = 0;

    m_bossSprite = nullptr;
    m_healthCharYOffsets.clear();

}   // releaseLevelHandles


//
//  DESC: Reset the level cameras to their loaded transforms
//
void CRunState::resetCameras()
{
    m_buildingsbackCamera->reset();
    m_buildingsfrontCamera->reset();
    m_buildingsCamera->reset();
    m_runCamera->reset();
    m_radarCamera1->reset();
    m_radarCamera2->reset();
    m_wrapAroundCamera->reset();

}   // resetCameras


//
//  DESC: Point the music channel at the rotation's current track
//
void CRunState::resetMusicChannel()
{
    CSoundMgr::Instance().setChannelSound(
        "music", &CSoundMgr::Instance().getSound( "(music)", getRotationMusic() ) );
    CSoundMgr::Instance().clearChannelMemory( "music" );

}   // resetMusicChannel


//
//  DESC: Pause the music change and spawn timers (a menu is up)
//
void CRunState::pauseGameTimers()
{
    m_musicTimer.Pause();
    m_battleTimeTimer.Pause();
    m_wreck00SpawnTimer.Pause();
    m_miniBossSpawnTimer.Pause();
    m_train.timer.Pause();
    m_healthSpawnTimer.Pause();
    m_wreck00MaxTimer.Pause();
    m_pestSpawnTimer.Pause();

}   // pauseGameTimers


//
//  DESC: Resume the music change and spawn timers (the menus closed)
//
void CRunState::resumeGameTimers()
{
    m_musicTimer.Resume();
    m_battleTimeTimer.Resume();
    m_wreck00SpawnTimer.Resume();
    m_miniBossSpawnTimer.Resume();
    m_train.timer.Resume();
    m_healthSpawnTimer.Resume();
    m_wreck00MaxTimer.Resume();
    m_pestSpawnTimer.Resume();

}   // resumeGameTimers


//
//  DESC: Raise or drop the player ship shield
//
void CRunState::setShield( bool on )
{
    // Kept on the ship so the enemy collision scripts know whether to check
    // the ship's children (where the shield is) while the shield is up.
    m_playerShip.shieldOn = on;
    m_playerShip.shieldSprite->setVisible( on );
    m_playerShip.shieldSprite->getCollisionComponent()->setEnable( on );

    // The ship can't be hit while the shield is up, so only the shield
    // collides. The ship's collision enable is its alive flag and stays
    // alone. The shield has the same filter mask as the ship.
    const uint32_t shieldMask = m_playerShip.shieldSprite->getCollisionComponent()->getFilterMaskBits();
    m_playerShip.sprite->getCollisionComponent()->setFilterMaskBits( on ? 0 : shieldMask );

    if( on )
        m_playerShip.shieldBar->setVisible( true );

}   // setShield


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
        if( m_playerShip.progressBar != nullptr )
        {
            m_playerShip.progressBar->setProgressBarMaxValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            m_playerShip.progressBar->setProgressBarValue( DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            m_playerShip.progressBar->setScale( 0.6f, 0.5f );
        }
    }
    else if( featureIndex == REWARD_FEATURE_HEAL_OVER_TIME )
    {
        m_slowHealTimer.Reset( 2000.0 );
    }
    else if( featureIndex == REWARD_FEATURE_RAPID_FIRE )
    {
        m_rapidFire = true;
    }
    else if( featureIndex == REWARD_FEATURE_SHIELD_OVERDRIVE )
    {
        m_shieldOverdrive = true;

        if( m_playerShip.shieldBar != nullptr )
        {
            m_playerShip.shieldBar->setProgressBarMaxValue( DEFAULT_SHIP_SHIELD_BAR_VALUE * SHIELD_OVERDRIVE_SCALE );
            m_playerShip.shieldBar->setProgressBarValue( DEFAULT_SHIP_SHIELD_BAR_VALUE * SHIELD_OVERDRIVE_SCALE );
        }
    }

    setBattleTime( battleTimeIndex );

}   // setupRewards


//
//  DESC: Set the battle time (day, night, dawn) immediately: every
//        environment sprite's frame variant and alpha, and the HUD colors
//
void CRunState::setBattleTime( int index )
{
    int colorIndex = index;
    if( (colorIndex < 0) || (colorIndex >= static_cast<int>(m_hudBkColor.size())) )
        colorIndex = 0;

    m_battleTimeIndex = colorIndex;
    setEnvironmentFrameAndAlpha( colorIndex, 1.f );
    setHudColors( m_hudBkColor[colorIndex], m_hudFrameColor[colorIndex] );

}   // setBattleTime


//
//  DESC: Set the frame and alpha of every environment sprite (background,
//        clouds, city layers, foreground and train) for a battle time
//        crossfade pass
//
void CRunState::setEnvironmentFrameAndAlpha( int frameIndex, float alpha )
{
    if( m_bkgStrategy != nullptr )
        setStrategyFrame( *m_bkgStrategy, frameIndex, alpha );

    if( m_buildingsBackStrategy != nullptr )
        setStrategyFrame( *m_buildingsBackStrategy, frameIndex, alpha );

    if( m_buildingsFrontStrategy != nullptr )
        setStrategyFrame( *m_buildingsFrontStrategy, frameIndex, alpha );

    if( m_buildingsStrategy != nullptr )
        setStrategyFrame( *m_buildingsStrategy, frameIndex, alpha );

    if( m_forgroundStrategy != nullptr )
        setStrategyFrame( *m_forgroundStrategy, frameIndex, alpha );

    // Set the train's frame and alpha directly as the JavaScript game does,
    // even while the reloaded train strategy is inactive
    CNode * pTrainNode = CStrategyMgr::Instance().getStrategy( "_train_" ).getNode( "train" );
    if( (pTrainNode != nullptr) && (pTrainNode->getSprite() != nullptr) )
    {
        CSprite * pTrainSprite = pTrainNode->getSprite();
        if( (frameIndex >= 0) && (frameIndex < static_cast<int>(pTrainSprite->getFrameCount())) )
            pTrainSprite->setFrame( static_cast<uint>( frameIndex ) );

        pTrainSprite->setAlpha( alpha, true );
    }

}   // setEnvironmentFrameAndAlpha


//
//  DESC: Set the HUD colors from a background color and a frame/font color
//
void CRunState::setHudColors( const CColor<float> & bkColor, const CColor<float> & frameColor )
{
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

}   // setHudColors


//
//  DESC: Start crossfading to the next battle time (the new theme fades in
//        over the current one)
//
void CRunState::startBattleTimeTransition( int nextIndex )
{
    m_battleTimeFromIndex = m_battleTimeIndex;
    m_battleTimeToIndex = nextIndex;
    m_battleTimeFadeElapsed = 0.f;
    m_battleTimeFadeAlpha = 0.f;
    m_battleTimeTransitioning = true;
    setBattleTimeHudLerp( 0.f );

}   // startBattleTimeTransition


//
//  DESC: Step the battle time crossfade. Runs only while gameplay is active
//        (menus pause it)
//
void CRunState::updateBattleTimeTransition()
{
    if( !m_battleTimeTransitioning )
        return;

    m_battleTimeFadeElapsed += static_cast<float>( CHighResTimer::Instance().GetElapsedTime() );

    const float t = m_battleTimeFadeElapsed / BATTLE_TIME_CROSSFADE_MS;
    if( t >= 1.f )
    {
        m_battleTimeTransitioning = false;
        m_battleTimeFadeElapsed = 0.f;
        m_battleTimeFadeAlpha = 1.f;
        setBattleTime( m_battleTimeToIndex );
        return;
    }

    // Smooth ease
    m_battleTimeFadeAlpha = t * t * (3.f - 2.f * t);
    setBattleTimeHudLerp( m_battleTimeFadeAlpha );

}   // updateBattleTimeTransition


//
//  DESC: Interpolate the HUD colors from the old battle time to the new one
//        (t 0..1)
//
void CRunState::setBattleTimeHudLerp( float t )
{
    setColorLerp( m_hudBkColorLerp, m_hudBkColor[m_battleTimeFromIndex],
        m_hudBkColor[m_battleTimeToIndex], t );
    setColorLerp( m_hudFrameColorLerp, m_hudFrameColor[m_battleTimeFromIndex],
        m_hudFrameColor[m_battleTimeToIndex], t );
    setHudColors( m_hudBkColorLerp, m_hudFrameColorLerp );

}   // setBattleTimeHudLerp


//
//  DESC: Write the color between from and to (t 0..1) into out
//
void CRunState::setColorLerp( CColor<float> & out, const CColor<float> & from,
    const CColor<float> & to, float t )
{
    out.r = from.r + (to.r - from.r) * t;
    out.g = from.g + (to.g - from.g) * t;
    out.b = from.b + (to.b - from.b) * t;
    out.a = from.a + (to.a - from.a) * t;

}   // setColorLerp


//
//  DESC: Render the environment layers (background, city layers, foreground
//        and train), including the wrap-around copies near the wrap point
//
void CRunState::renderEnvironment()
{
    CStrategyMgr::Instance().render();

    const float buildingsX = m_buildingsCamera->getPos().x;

    // Render with the wrap around camera when we exceed the range of the buildings
    if( (buildingsX < BUILDINGS_WRAP_RENDER_MIN) || (buildingsX > BUILDINGS_WRAP_RENDER_MAX) )
    {
        m_buildingsStrategy->render( *m_wrapAroundCamera );
        m_forgroundStrategy->render( *m_forgroundCamera );

        if( m_train.strategy != nullptr )
            m_train.strategy->render( *m_train.camera );
    }

}   // renderEnvironment


//
//  DESC: Set every active sprite of a strategy to a frame variant and alpha
//
void CRunState::setStrategyFrame( CStrategy & rStrategy, int frame, float alpha )
{
    for( const auto & upNode : rStrategy.getActiveNodes() )
    {
        if( upNode->getType() == ENodeType::SPRITE )
        {
            CSprite * pSprite = upNode->getSprite();
            if( pSprite != nullptr )
            {
                if( (frame >= 0) && (frame < static_cast<int>(pSprite->getFrameCount())) )
                    pSprite->setFrame( static_cast<uint>( frame ) );

                pSprite->setAlpha( alpha, true );
            }
        }
    }

}   // setStrategyFrame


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

}   // displayGameStartMenu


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

    // Back to the rotation's track (a game over in a boss battle leaves the
    // boss music current)
    resetMusicChannel();

    // Clear the (run) group's AI state before its strategies reload
    CScriptMgr::Instance().call( "(run)", "Run_ClearRunAI" );

    releaseLevelHandles();
    CStrategyMgr::Instance().deleteStrategyLst(
        {"_buildings_", "_enemy_", "_enemy_shot_", "_player_ship_", "_train_"} );

    CStrategyLoader::Instance().loadGroup( "-reload-" );

    // Activate the reloaded buildings and move their nodes into the active
    // list so the offsets (and later the AI) can see the sprites
    m_buildingsStrategy = &CStrategyMgr::Instance().activateStrategy( "_buildings_" );
    m_buildingsStrategy->update();
    initHealthCharYOffsets();

    // Reactivate the manual strategies
    m_enemyStrategy = &CStrategyMgr::Instance().getStrategy( "_enemy_" );
    m_enemyShotStrategy = &CStrategyMgr::Instance().getStrategy( "_enemy_shot_" );

    // Init the player ship
    initPlayerShip();

    // Activate the new ship node now: the game start menu is up during the
    // reload fade, so RunState::Update() won't update the player strategy
    // until the menu closes
    m_playerStrategy->update();

    // Init misc objects
    initMiscObjects();

    CStrategyMgr::Instance().sort();

    // Reset cameras and the radar list
    resetCameras();
    m_radarCamAry = { m_radarCamera1, m_radarCamera2 };

    // Reset input and easing
    m_moveDirX = MOVE_NULL;
    m_moveDirY = MOVE_NULL;
    m_lastMoveDirX = MOVE_NULL;
    m_lastMoveAction = NDefs::EAP_IDLE;

    m_easingX.clear();
    m_easingY.clear();
    m_cameraEasingX.clear();

    // Reset the HUD and run
    m_hudRunFont->createFontString( "Level 1" );
    m_hudProgressBar->setProgressBarMaxValue( 10.f );
    m_hudProgressBar->setProgressBarValue( 0.f );
    m_playerRun = 1;

    // Setup the rewards chosen on the game over menu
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

}   // restartGame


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
                m_lowerHudStrategy->update();
                m_upperHudStrategy->update();
                m_enemyStrategy->update();
                m_playerStrategy->update();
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
                    m_playerShip.shieldButtonPress = NDefs::EAP_UP;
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

                    if( (pMenu != nullptr) &&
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
        else if( rEvent.type == NGameDefs::EGE_BOSS_DEFEATED )
        {
            endBossMusic();
            m_bossSprite = nullptr;

            // Re-enable mini-boss spawns with a restarted timer
            m_miniBossSpawnTimer.Reset();
            m_foughtMiniBoss00 = false;
            m_foughtMiniBoss01 = false;
        }
        else if( rEvent.type == NGameDefs::EGE_BUILDING_DESTROYED )
        {
            bool allToBeDeleted = true;

            if( m_buildingsStrategy != nullptr )
            {
                for( const auto & upNode : m_buildingsStrategy->getActiveNodes() )
                {
                    if( upNode->getHeadState() != CCompositeNode::EHeadState::DELETING )
                    {
                        allToBeDeleted = false;
                        break;
                    }
                }
            }

            if( allToBeDeleted )
                NGenFunc::DispatchEvent( NStateDefs::ESE_SHOW_GAME_OVER_MENU );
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
    else
    {
        if( rEvent.type == EVENT_WINDOW_FOCUS_LOST )
        {
            // The window lost the focus: pause the game behind the pause menu,
            // not while a menu is already up
            if( !CMenuMgr::Instance().isActive() )
                CMenuMgr::Instance().transitionMenu( "pause_tree" );
        }
        else
        {
            // Fire button released (checked even when a menu is up, so it can't get stuck held)
            if( CActionMgr::Instance().wasAction( m_shootId, NDefs::EAP_UP ) )
                m_shootHeld = false;

            // Shield button released (checked even when a menu is up, so it can't get stuck on)
            if( CActionMgr::Instance().wasAction( m_shieldId, NDefs::EAP_UP ) )
            {
                m_playerShip.shieldButtonPress = NDefs::EAP_UP;
                setShield( false );
            }

            const bool shipAlive = (m_playerShip.sprite != nullptr) &&
                (m_playerShip.sprite->getCollisionComponent() != nullptr) &&
                m_playerShip.sprite->getCollisionComponent()->isEnabled();

            if( !CMenuMgr::Instance().isActive() && shipAlive )
            {
                // Handle the ship movement
                handleShipMovement( rEvent );

                if( CActionMgr::Instance().wasAction( m_shootId, NDefs::EAP_DOWN ) )
                {
                    firePlayerShot();

                    // With Rapid Fire, keep firing while the button is held
                    m_shootHeld = true;
                    m_rapidFireTime = RAPID_FIRE_INTERVAL;
                }
                else if( (CActionMgr::Instance().wasAction( m_boostId, NDefs::EAP_DOWN )) && !m_bossBrake )
                {
                    m_playerShip.boostButtonPress = NDefs::EAP_DOWN;
                    handleBoostActivation();
                }
                else if( CActionMgr::Instance().wasAction( m_boostId, NDefs::EAP_UP ) )
                {
                    handleBoostRelease();
                }

                // Shield. After a full drain, it can't come back up until the
                // bar is full again (except with Shield Overdrive).
                if( CActionMgr::Instance().wasAction( m_shieldId, NDefs::EAP_DOWN ) )
                {
                    m_playerShip.shieldButtonPress = NDefs::EAP_DOWN;

                    // Needs some charge, so an empty bar doesn't flash the shield up for a frame
                    if( !isBarMin( *m_playerShip.shieldBar ) &&
                        (!m_playerShip.waitForFullShieldCharge || isBarMax( *m_playerShip.shieldBar )) )
                    {
                        m_playerShip.waitForFullShieldCharge = false;
                        setShield( true );
                    }
                }
            }
            // Movement and boost releases are checked even when a menu is up
            else if( CMenuMgr::Instance().isActive() && shipAlive )
            {
                handleShipMovement( rEvent );

                if( CActionMgr::Instance().wasAction( m_boostId, NDefs::EAP_UP ) )
                    handleBoostRelease();
            }
        }
    }

}   // HandleEvent


//
//  DESC: The press state of an action in the current event
//
NDefs::EActionPress CRunState::getActionPress( int actionId ) const
{
    if( CActionMgr::Instance().wasAction( actionId, NDefs::EAP_DOWN ) )
        return NDefs::EAP_DOWN;

    if( CActionMgr::Instance().wasAction( actionId, NDefs::EAP_UP ) )
        return NDefs::EAP_UP;

    return NDefs::EAP_IDLE;

}   // getActionPress


//
//  DESC: Fire a player shot
//
void CRunState::firePlayerShot()
{
    CCompositeNode * pNode = m_playerStrategy->create( "player_shot" );
    if( (pNode != nullptr) && (pNode->getSprite() != nullptr) )
    {
        const CScriptParam param( m_easingX.getValue() );
        pNode->getSprite()->prepare( "shoot", std::span<const CScriptParam>( &param, 1 ) );
    }

    CSoundMgr::Instance().play( "(run)", "player_gun_1" );

}   // firePlayerShot


//
//  DESC: Handle the boost button release
//
void CRunState::handleBoostRelease()
{
    m_playerShip.boostSpeed = 0;
    m_playerShip.boostButtonPress = NDefs::EAP_UP;

    if( (m_lastMoveAction == NDefs::EAP_DOWN) && !m_bossBrake )
        easeToCruiseSpeed();

}   // handleBoostRelease


//
//  DESC: Handle boost activation
//
void CRunState::handleBoostActivation()
{
    if( m_lastMoveAction == NDefs::EAP_DOWN )
    {
        if( m_unlimitedBoost || !m_playerShip.waitForFullBoostCharge ||
            isBarMax( *m_playerShip.boostBar ) )
        {
            m_playerShip.waitForFullBoostCharge = false;
            m_playerShip.boostSpeed = PLAYER_SHIP_BOOST_TOP_SPEED;

            // Shown with unlimited boost too, but then it stays full
            m_playerShip.boostBar->setVisible( true );

            easeToCruiseSpeed();
        }
    }

}   // handleBoostActivation


//
//  DESC: Ease the player ship to its speed (plus the boost) in the direction
//        it last moved
//
void CRunState::easeToCruiseSpeed()
{
    m_easingX.init(
        m_easingX.getValue(),
        ((m_lastMoveDirX == MOVE_LEFT) ? -1.f : 1.f) * (m_playerShip.speed + m_playerShip.boostSpeed),
        2.f, NEasing::linear );

}   // easeToCruiseSpeed


//
//  DESC: Something hit the player ship: the explosion and its sound, or only
//        the impact sound on the shield
//
void CRunState::playerHitEffect( CSprite & sprite, const std::string & soundId, bool shieldHit )
{
    if( shieldHit )
    {
        CSoundMgr::Instance().play( "(run)", "player_impact" );
    }
    else
    {
        const CScriptParam param( sprite.getScriptRef() );
        m_playerShip.sprite->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );
        CSoundMgr::Instance().play( "(run)", soundId );
    }

}   // playerHitEffect


//
//  DESC: Damage the player ship (not when the shield took the hit, or in god
//        mode)
//
void CRunState::damagePlayer( float amount, bool shieldHit )
{
    if( !GOD_MODE && !shieldHit )
    {
        m_playerShip.progressBar->incProgressBarValue( -amount );
        m_playerShip.progressBar->setVisible( true );
    }

}   // damagePlayer


//
//  DESC: A wreck00 was hit by a player shot or rammed by the player ship
//
void CRunState::wreck00Hit( CSprite & sprite, CSprite & hitBySprite )
{
    // Execute the scripts that handle being hit
    const CScriptParam param( hitBySprite.getScriptRef() );
    sprite.prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );

    const int hitCount = incWreckHit( *sprite.getNode() );

    // In passive mode (frame 0), one hit kills
    if( sprite.getCurrentFrame() == 0 )
    {
        sprite.getCollisionComponent()->setEnable( false );
        sprite.prepare( "die", std::span<const CScriptParam>( &param, 1 ) );
        updateHudProgress( static_cast<float>( WRECK00_SHIP_HIT_VALUE ) );
    }
    // In aggressive mode (frame 1), takes multiple hits to kill
    else if( hitCount == WRECK00_SHIP_HIT_COUNT )
    {
        const int saveBonus = buildingSaveBonus( sprite );   // before the die script lets go of the building
        sprite.getCollisionComponent()->setEnable( false );
        sprite.prepare( "die", std::span<const CScriptParam>( &param, 1 ) );
        updateHudProgress( static_cast<float>( (WRECK00_SHIP_HIT_VALUE * 2) + saveBonus ) );
    }

}   // wreck00Hit


//
//  DESC: A wreck00 killed while attacking a building saved it: heal the
//        player and return the bonus points
//
int CRunState::buildingSaveBonus( CSprite & sprite )
{
    // The wreck00 AI's state helper answers whether it is attacking a building
    if( !CScriptMgr::Instance().callBool(
            "(run)", "Wreck00_IsShaking", static_cast<int>( sprite.getNode()->getUniqueId() ) ) )
    {
        return 0;
    }

    if( !isBarMax( *m_playerShip.progressBar ) )
    {
        m_playerShip.progressBar->incProgressBarValue( BUILDING_SAVE_HEAL );

        if( isBarMax( *m_playerShip.progressBar ) )
            m_playerShip.progressBar->setVisible( false );
    }

    return BUILDING_SAVE_BONUS;

}   // buildingSaveBonus


//
//  DESC: Update the HUD progress and run text
//
void CRunState::updateHudProgress( float value )
{
    if( isBarMax( *m_hudProgressBar ) )
    {
        m_hudProgressBar->setProgressBarValue( 0.f );
        m_hudProgressBar->setProgressBarMaxValue( m_hudProgressBar->getProgressBarMaxValue() + 1.f );
        m_playerRun += static_cast<int>( value );

        m_hudRunFont->createFontString( "Level " + std::to_string( m_playerRun ) );

        CSoundMgr::Instance().play( "(run)", "run_up" );

        // Enable mini-boss spawns when the earliest run threshold is reached
        if( (m_playerRun >= MINI_BOSS_01_RUN_THRESHOLD) && !m_allowMiniBoss )
        {
            m_miniBossSpawnTimer.Reset();
            m_allowMiniBoss = true;
        }

        // Enable pest spawns
        if( (m_playerRun >= PEST_RUN_THRESHOLD) && m_pestSpawnTimer.IsDisabled() )
            m_pestSpawnTimer.Reset();

        // Enable health character
        if( (m_playerRun == HEALTH_CHAR_THRESHOLD) && m_healthSpawnTimer.IsDisabled() )
            m_healthSpawnTimer.Reset();

        // Adjust how fast wreck00 is spawned
        if( (m_playerRun == 5) && (m_wreck00SpawnTimer.GetInterval() > 2300.0) )
            m_wreck00SpawnTimer.Reset( 2250.0 );
        else if( (m_playerRun == 10) && (m_wreck00SpawnTimer.GetInterval() > 2100.0) )
            m_wreck00SpawnTimer.Reset( 2000.0 );
        else if( (m_playerRun == 20) && (m_wreck00SpawnTimer.GetInterval() > 1800.0) )
            m_wreck00SpawnTimer.Reset( 1750.0 );
        else if( (m_playerRun == 40) && (m_wreck00SpawnTimer.GetInterval() > 1600.0) )
            m_wreck00SpawnTimer.Reset( 1500.0 );
    }

    m_hudProgressBar->incProgressBarValue( value );

}   // updateHudProgress


//
//  DESC: Handle changing the music every 5 minutes
//
void CRunState::handleMusicChange()
{
    // Change out the music every 5 minutes (not during the boss battle)
    if( !m_bossBattleActive && m_musicTimer.Expired( true ) )
    {
        // Crossfade from the current game music to the next one
        m_musicCounter = (m_musicCounter + 1) % static_cast<int>( m_musicAry.size() );
        CSoundMgr::Instance().playOnChannel(
            "music", CSoundMgr::Instance().getSound( "(music)", getRotationMusic() ),
            500, NDefs::ESND_FADE_STOP );
    }

}   // handleMusicChange


//
//  DESC: Handle changing the battle time every 3 minutes (also during a
//        boss battle)
//
void CRunState::handleBattleTimeChange()
{
    if( m_battleTimeTimer.Expired( true ) )
    {
        // Crossfade to the next battle time: Daytime -> Nighttime -> Dawn -> Daytime
        startBattleTimeTransition(
            (m_battleTimeIndex + 1) % static_cast<int>( m_hudBkColor.size() ) );
    }

}   // handleBattleTimeChange


//
//  DESC: Get the rotation's current track
//
const std::string & CRunState::getRotationMusic() const
{
    return m_musicAry[m_musicCounter];

}   // getRotationMusic


//
//  DESC: Spawn the boss and start the boss battle
//
void CRunState::spawnBoss()
{
    // Spawn above the screen. The AI moves it over a building far from the
    // player and descends.
    CCompositeNode * pNode = m_enemyStrategy->create( "boss00_ship" );
    if( (pNode != nullptr) && (pNode->getSprite() != nullptr) )
    {
        pNode->getSprite()->setPos( 0.f, CSettings::Instance().getDeviceSize().h );
        m_bossSprite = pNode->getSprite();
    }

    // Boss battle music
    startBossMusic();

}   // spawnBoss


//
//  DESC: Boss battle started: sound the alarm and crossfade to the boss music
//
void CRunState::startBossMusic()
{
    if( m_bossBattleActive )
        return;

    m_bossBattleActive = true;
    CSoundMgr::Instance().play( "(run)", "boss_battle_start" );

}   // startBossMusic


//
//  DESC: Boss defeated: crossfade back to the interrupted game music
//
void CRunState::endBossMusic()
{
    if( m_bossBattleActive )
    {
        m_bossBattleActive = false;
        CSoundMgr::Instance().play( "(run)", "boss_battle_end" );

        // Restart the 5 minute music rotation so it doesn't swap tracks right after the boss
        m_musicTimer.Reset();
    }

}   // endBossMusic


//
//  DESC: Handle the ship movement
//
void CRunState::handleShipMovement( const CEvent & rEvent )
{
    (void)rEvent;

    const float dir = -m_runCamera->getPos().x - m_playerShip.sprite->getPos().x;

    for( int i = 0; i < static_cast<int>( m_moveActionIds.size() ); ++i )
    {
        const NDefs::EActionPress actionResult = getActionPress( m_moveActionIds[i] );

        // While a menu is up only the releases are handled
        if( (actionResult == NDefs::EAP_DOWN) && CMenuMgr::Instance().isActive() )
            continue;

        if( actionResult != NDefs::EAP_IDLE )
        {
            // Left or right
            if( i < MOVE_LEFT_RIGHT )
            {
                // Only act on action press for the last button down
                if( (actionResult == NDefs::EAP_UP) && (i != m_lastMoveDirX) )
                    continue;

                // Flip the ship to face the direction (facing right is the default orientation)
                if( i == MOVE_LEFT )
                    m_playerShip.object->setRot( 0, 180 );
                else
                    m_playerShip.object->setRot();

                m_moveDirX = i;
                m_lastMoveDirX = i;
                m_lastMoveAction = actionResult;

                // The camera easing positions the player ship at the end of
                // the screen facing inwards
                if( actionResult == NDefs::EAP_DOWN )
                {
                    m_playerShip.fireTailSprite->setVisible( true );
                    m_playerShip.fireTailPaused = false;
                    CSoundMgr::Instance().resume( "(run)", "player_thrust" );

                    // Ignored during the boss slow-down
                    if( !m_bossBrake )
                    {
                        easeToCruiseSpeed();

                        // Don't allow any more camera easing, in this direction,
                        // after a certain point
                        if( (i == MOVE_LEFT) ? (dir > -CAMERA_EASING_OFFSET) : (dir < CAMERA_EASING_OFFSET) )
                            startCameraEasing( i );
                    }
                }
                else
                {
                    m_playerShip.fireTailSprite->setVisible( false );
                    m_playerShip.fireTailPaused = true;
                    CSoundMgr::Instance().pause( "(run)", "player_thrust" );

                    // Ignored during the boss slow-down
                    if( !m_bossBrake )
                    {
                        m_easingX.init( m_easingX.getValue(), 0.f, 3.f, NEasing::linear );
                        m_cameraEasingX.init( m_cameraEasingX.getValue(), 0.f, 1.f, NEasing::linear );
                        m_playerShip.boostSpeed = 0;
                    }
                }

                if( (m_playerShip.boostButtonPress == NDefs::EAP_DOWN) && !m_bossBrake )
                    handleBoostActivation();
            }
            // Up or down
            else
            {
                if( actionResult == NDefs::EAP_DOWN )
                    m_easingY.init( m_easingY.getValue(), (i == MOVE_UP) ? 7.f : -7.f, 0.5f, NEasing::linear );
                else
                    m_easingY.init( m_easingY.getValue(), 0.f, 0.25f, NEasing::linear );

                m_moveDirY = i;
            }

            break;
        }
    }

}   // handleShipMovement


//
//  DESC: Is a building free for the health character? Not destroyed and not
//        targeted by an enemy.
//
bool CRunState::isBuildingFree( CNode & rBuilding )
{
    bool result = false;

    if( (rBuilding.getType() == ENodeType::SPRITE) && (rBuilding.getSprite() != nullptr) )
    {
        result = CScriptMgr::Instance().callBool(
            "(run)", "Run_IsBuildingFree", static_cast<int>( rBuilding.getUniqueId() ) );
    }

    return result;

}   // isBuildingFree


//
//  DESC: Track the health character's target building in the (run) scripts
//
void CRunState::setHealthTarget( CNode & rBuilding )
{
    asIScriptFunction * pScriptFunc = CScriptMgr::Instance().getPtrToFunc(
        "(run)", "HealthCharacter_SetTarget" );
    const CScriptParam param( static_cast<int>( rBuilding.getUniqueId() ) );
    CScriptMgr::Instance().call( pScriptFunc, std::span<const CScriptParam>( &param, 1 ) );

}   // setHealthTarget


//
//  DESC: Release the health character's target building
//
void CRunState::clearHealthTarget()
{
    CScriptMgr::Instance().call( "(run)", "HealthCharacter_ClearTarget" );

}   // clearHealthTarget


//
//  DESC: Handle the enemy spawn
//
void CRunState::handleEnemySpawn()
{
    // The swarm is gone (all killed): the Pest spawn timer starts over
    if( m_swarmActive && (countPest01() == 0) )
    {
        m_swarmActive = false;
        m_pestSpawnTimer.Reset( randomInt( PEST_SPAWN_TIME_MIN, PEST_SPAWN_TIME_MAX ) );
    }

    // Create a Pest (from run PEST_RUN_THRESHOLD): pest00 or the pest01
    // swarm, picked at random, but after MAX_PEST_STREAK of the same one in
    // a row the other one spawns next (like the mini-bosses). One Pest at a
    // time, and none while a mini-boss or the boss is out until the run
    // reaches PEST_BATTLE_SPAWN_RUN: if it expires then, the timer just goes
    // round again. The timer restarts when pest00 dies (collisionCallBack())
    // or the swarm is gone (above).
    if( m_pestSpawnTimer.Expired( true ) )
    {
        m_pestSpawnTimer.Reset( randomInt( PEST_SPAWN_TIME_MIN, PEST_SPAWN_TIME_MAX ) );

        if( ((m_playerRun >= PEST_BATTLE_SPAWN_RUN) ||
             (!m_bossBattleActive && !isMiniBossActive())) &&
            (countPests() == 0) )
        {
            std::string pestType = (randomFloat( 0.f, 1.f ) < 0.5f) ?
                "pest01_ship" : "pest00_ship";

            if( (pestType == m_lastPestType) && (m_pestStreakCount >= MAX_PEST_STREAK) )
            {
                pestType = (pestType == "pest01_ship") ?
                    "pest00_ship" : "pest01_ship";
            }

            if( pestType == m_lastPestType )
            {
                ++m_pestStreakCount;
            }
            else
            {
                m_lastPestType = pestType;
                m_pestStreakCount = 1;
            }

            if( pestType == "pest01_ship" )
            {
                spawnSwarm();
            }
            else
            {
                // Its AI positions it above the screen
                CCompositeNode * pNode = m_enemyStrategy->create( "pest00_ship" );
                if( (pNode != nullptr) && (pNode->getSprite() != nullptr) )
                    pNode->getSprite()->setPos( 0.f, CSettings::Instance().getDeviceSize().h );
            }
        }
    }

    // Create wreck00 and position it outside of the view. During the boss
    // battle only every Nth spawn tick spawns one (much slower).
    if( m_wreck00SpawnTimer.Expired( true ) )
    {
        if( ((static_cast<int>(m_enemyStrategy->getActiveCount()) - countPests()) < m_wreck00Max) &&
            (!m_bossBattleActive ||
             ((++m_wreck00BossSpawnTick % BOSS00_WRECK00_SPAWN_SLOWDOWN) == 0)) )
        {
            CCompositeNode * pNode = m_enemyStrategy->create( "wreck00_ship" );
            if( (pNode != nullptr) && (pNode->getSprite() != nullptr) )
                pNode->getSprite()->setPos( 0.f, CSettings::Instance().getDeviceSize().h );
        }

        if( (m_wreck00MaxTimer.Expired( true )) && (m_wreck00Max < MAX_WRECK00) )
            ++m_wreck00Max;
    }
    // Create a mini-boss and position it outside of the view
    else if( m_miniBossSpawnTimer.Expired( false, true ) )
    {
        m_miniBossSpawnTimer.Disable();

        // Once the player has fought both mini-bosses, the boss battle takes
        // this mini-boss's turn. The timer stays disabled during the battle
        // until the boss is defeated.
        if( m_foughtMiniBoss00 && m_foughtMiniBoss01 )
        {
            spawnBoss();
            return;
        }

        // Determine which mini-boss to spawn based on run thresholds
        std::string miniBossType = "mini_boss_00_ship";
        if( m_playerRun >= MINI_BOSS_00_RUN_THRESHOLD )
        {
            miniBossType = (randomInt( 0, 9 ) < 6) ? "mini_boss_01_ship" : "mini_boss_00_ship";
            if( (miniBossType == m_lastMiniBossType) && (m_miniBossStreakCount >= MAX_MINI_BOSS_STREAK) )
            {
                if( miniBossType == "mini_boss_01_ship" )
                    miniBossType = "mini_boss_00_ship";
                else
                    miniBossType = "mini_boss_01_ship";
            }
        }

        // Track which mini-bosses the player has fought since the last boss battle
        if( miniBossType == "mini_boss_00_ship" )
            m_foughtMiniBoss00 = true;
        else
            m_foughtMiniBoss01 = true;

        if( miniBossType == m_lastMiniBossType )
        {
            ++m_miniBossStreakCount;
        }
        else
        {
            m_lastMiniBossType = miniBossType;
            m_miniBossStreakCount = 1;
        }

        float spawnX = m_playerShip.sprite->getPos().x + GAMEPLAY_LOOPING_WRAP_DIST;
        if( spawnX > GAMEPLAY_LOOPING_WRAP_DIST )
            spawnX -= GAMEPLAY_LOOPING_WRAP_DIST * 2.f;

        CCompositeNode * pNode = m_enemyStrategy->create( miniBossType );
        if( (pNode != nullptr) && (pNode->getSprite() != nullptr) )
        {
            pNode->getSprite()->setPos(
                spawnX,
                CSettings::Instance().getDeviceSize().h + (pNode->getRadius() / 2.f) );
            pNode->getSprite()->setRot();

            if( randomInt( 0, 1 ) == 0 )
                pNode->getSprite()->setRot( 0, 180 );
        }
    }
    // Create a health character and position it on a building
    else if( m_healthSpawnTimer.Expired( false, false ) )
    {
        if( m_buildingsStrategy != nullptr )
        {
            const auto buildings = m_buildingsStrategy->getActiveNodes();

            // Pick a random building out of the free ones (not targeted,
            // not destroyed)
            int freeCount = 0;
            for( const auto & upNode : buildings )
            {
                if( isBuildingFree( *upNode ) )
                    ++freeCount;
            }

            // If none are free, we'll try again next time
            if( freeCount > 0 )
            {
                int index = randomInt( 0, freeCount - 1 );
                CNode * pTargetBuilding = nullptr;

                for( const auto & upNode : buildings )
                {
                    if( isBuildingFree( *upNode ) && ((index--) == 0) )
                    {
                        pTargetBuilding = upNode.get();
                        break;
                    }
                }

                if( pTargetBuilding != nullptr )
                {
                    CSoundMgr::Instance().play( "(run)", "health_char_spawn" );

                    CCompositeNode * pHelpNode = m_enemyStrategy->create( "help" );
                    CCompositeNode * pHealthNode = m_enemyStrategy->create( "health_character" );

                    if( (pHelpNode != nullptr) && (pHealthNode != nullptr) )
                    {
                        float offsetY = 0.f;

                        const auto offsetIter = m_healthCharYOffsets.find( pTargetBuilding->getUniqueId() );
                        if( offsetIter != m_healthCharYOffsets.end() )
                            offsetY = offsetIter->second;

                        const CPoint<float> & targetPos = pTargetBuilding->getObject()->getPos();

                        pHealthNode->getSprite()->setPos( targetPos.x, targetPos.y + offsetY );
                        pHelpNode->getSprite()->setPos( targetPos.x, targetPos.y + offsetY + 90.f );
                        setHealthTarget( *pTargetBuilding );
                        m_healthSpawnTimer.Disable();
                    }
                }
            }
        }
    }

}   // handleEnemySpawn


//
//  DESC: Start the camera easing that slides the player ship to the back of
//        the screen when it moves in moveDir
//
void CRunState::startCameraEasing( int moveDir )
{
    bool fastCameraEasing = false;

    if( m_bossBattleActive && (m_bossSprite != nullptr) )
    {
        // Wrap-aware screen distance from the ship to the boss
        float bossDeltaX = (m_bossSprite->getPos().x + m_buildingsCamera->getPos().x) -
            (m_playerShip.sprite->getPos().x + m_runCamera->getPos().x);
        bossDeltaX = wrapDelta( bossDeltaX, GAMEPLAY_LOOPING_WRAP_DIST * 2.f );

        fastCameraEasing = ((moveDir == MOVE_RIGHT) == (bossDeltaX > 0.f));
    }

    const float cameraEasingSpeed = fastCameraEasing ? BOSS00_CAMERA_EASING_SPEED : CAMERA_EASING_SPEED;

    m_cameraEasingX.init(
        m_cameraEasingX.getValue(),
        (moveDir == MOVE_LEFT) ? -cameraEasingSpeed : cameraEasingSpeed,
        fastCameraEasing ? BOSS00_CAMERA_EASING_RAMP_SEC : 1.f, NEasing::linear );

}   // startCameraEasing


//
//  DESC: Boss battle screen lock. Once the boss is in view while it attacks
//        a building, the screen stops scrolling and only the player ship
//        moves, until the boss stops attacking or flies off. Returns true
//        while the screen is locked.
//
bool CRunState::handleBossScreenLock()
{
    const CSize<float> & halfSize = CSettings::Instance().getDeviceSizeHalf();

    if( m_bossBattleActive && (m_bossSprite != nullptr) )
    {
        // Read the boss's vulnerable state directly, as the JavaScript game
        // reads bossSprite.vulnerable
        const bool bossVulnerable = CScriptMgr::Instance().callBool(
            "(run)", "Boss00_IsVulnerable",
            static_cast<int>( m_bossSprite->getNode()->getUniqueId() ) );

        const float bossRadius = static_cast<CCompositeNode *>( m_bossSprite->getNode() )->getRadius();

        // Boss X on the screen (camera pos is the negated world position)
        float bossScreenX = m_bossSprite->getPos().x + m_buildingsCamera->getPos().x;
        bossScreenX = wrapDelta( bossScreenX, GAMEPLAY_LOOPING_WRAP_DIST * 2.f );

        // Coming into view: slow the ship down once, before the lock.
        // Only while the boss is over its building attacking (vulnerable),
        // not while it travels, so chasing a boss that flies off isn't
        // interrupted. Re-armed for each attack and once the boss is off the
        // side of the screen.
        if( !bossVulnerable )
        {
            m_bossBrakeDone = false;
        }
        else if( !m_bossBrakeDone )
        {
            if( (std::fabs( bossScreenX ) < BOSS00_BRAKE_START_DIST) &&
                m_buildingsCamera->inViewY( m_bossSprite->getTransPos(), bossRadius ) &&
                startBossBrake( bossScreenX ) )
            {
                m_bossBrakeDone = true;
            }
        }
        else if( std::fabs( bossScreenX ) > (halfSize.w + BOSS00_SCREEN_LOCK_INSET) )
        {
            m_bossBrakeDone = false;
        }

        // Lock once the boss body is on the screen while it's over its
        // building attacking (vulnerable: down, not traveling). Unlock as
        // soon as it stops attacking (ex: it leaves for the next building)
        // so the player has full control to chase it, or once it's completely
        // off the side of the screen.
        if( !m_bossScreenLock )
        {
            if( bossVulnerable &&
                (std::fabs( bossScreenX ) < (halfSize.w - BOSS00_SCREEN_LOCK_INSET)) &&
                m_buildingsCamera->inViewY( m_bossSprite->getTransPos(), bossRadius ) )
            {
                m_bossScreenLock = true;

                // The boss can become vulnerable while the ship is already on
                // top of it (so the entry brake didn't stop it), or boost can
                // be pressed again after that brake: stop the ship when the
                // lock starts so the boost can't carry it through the boss to
                // the far screen edge.
                if( !m_bossBrake && (m_easingX.getValue() != 0.f) &&
                    (!m_bossBrakeDone || (m_playerShip.boostSpeed != 0.f)) )
                {
                    const float shipEase = m_easingX.getValue();
                    const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;
                    const bool towardBoss = (shipEase > 0.f) ? (bossScreenX >= shipScreenX) :
                                                               (bossScreenX <= shipScreenX);
                    float stopDist;
                    if( towardBoss )
                    {
                        stopDist = std::fabs( bossScreenX - shipScreenX );
                    }
                    else
                    {
                        // Moving away from the boss toward the screen edge
                        const float limitX = halfSize.w - PLAYER_SCREEN_EDGE;
                        stopDist = (shipEase > 0.f) ? (limitX - shipScreenX) : (limitX + shipScreenX);
                    }
                    stopShipForBoss( stopDist );
                }

                m_bossBrakeDone = true;
            }
        }
        else if( !bossVulnerable ||
            (std::fabs( bossScreenX ) > (halfSize.w + BOSS00_SCREEN_LOCK_INSET)) )
        {
            endBossScreenLock();
        }
    }
    else
    {
        m_bossBrakeDone = false;

        if( m_bossScreenLock )
            endBossScreenLock();
    }

    // The slow-down finished (left/right/boost input was ignored during it):
    // give the control back. If a direction is held, speed up in it like a
    // thrust press does, else let the camera easing settle.
    if( m_bossBrake && m_easingX.isFinished() )
    {
        m_bossBrake = false;

        if( m_lastMoveAction == NDefs::EAP_DOWN )
        {
            easeToCruiseSpeed();

            const float dir = -m_runCamera->getPos().x - m_playerShip.sprite->getPos().x;
            if( (m_lastMoveDirX == MOVE_LEFT) ? (dir > -CAMERA_EASING_OFFSET) : (dir < CAMERA_EASING_OFFSET) )
                startCameraEasing( m_lastMoveDirX );
        }
        else
        {
            m_cameraEasingX.init( m_cameraEasingX.getValue(), 0.f, 1.f, NEasing::linear );
        }
    }

    // While locked the cameras don't move, so the ship's own easingX moves it
    // across the screen.
    if( m_bossScreenLock )
        handleBossLockEdgeBrake();

    return m_bossScreenLock;

}   // handleBossScreenLock


//
//  DESC: The boss is coming into view: slow the ship down fast (once) if it
//        flies toward the boss. Returns true when it started the slow-down.
//  PARAM: float bossScreenX - the boss's X on the screen
//  RET: true if the slow-down started
//
bool CRunState::startBossBrake( float bossScreenX )
{
    const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;
    const float shipEase = m_easingX.getValue();

    if( shipEase == 0.f )
        return false;

    const bool towardBoss = (shipEase > 0.f) ? (bossScreenX >= shipScreenX) :
                                               (bossScreenX <= shipScreenX);
    if( !towardBoss )
        return false;

    stopShipForBoss( std::fabs( bossScreenX - shipScreenX ) );
    return true;

}   // startBossBrake


//
//  DESC: Drop boost and slow the ship's horizontal movement to a stop over
//        the lock brake time. When closer to the stop point than the normal
//        brake distance, the slowdown is shortened so the ship stops there.
//  PARAM: float stopDist - distance to the stop point, or < 0 for no limit
//
void CRunState::stopShipForBoss( float stopDist )
{
    if( m_bossBrake )
        return;

    const float shipEase = m_easingX.getValue();
    if( shipEase == 0.f )
        return;

    m_playerShip.boostSpeed = 0.f;

    const float absEase = std::fabs( shipEase );
    const double timeScale = CHighResTimer::Instance().GetTimeScale();
    if( (stopDist >= 0.f) && (stopDist <= (absEase * static_cast<float>( timeScale ))) )
    {
        m_easingX.init( 0.f, 0.f, 0.f, NEasing::linear );
        m_bossBrake = true;
        return;
    }

    float brakeTime = BOSS00_LOCK_BRAKE_SEC;
    if( stopDist >= 0.f )
    {
        // This frame still moves at the current speed; cover the rest of
        // stopDist with the linear slowdown (speed is px per target frame)
        const double elapsed = CHighResTimer::Instance().GetElapsedTime();
        const double targetFrameTime = elapsed / timeScale;
        const float remaining = stopDist - (absEase * static_cast<float>( timeScale ));
        const float stopTime = static_cast<float>(
            (2.0 * remaining * targetFrameTime) / (absEase * 1000.0) );
        if( stopTime < brakeTime )
            brakeTime = stopTime;
    }

    m_easingX.init( shipEase, 0.f, brakeTime, NEasing::linear );
    m_bossBrake = true;

}   // stopShipForBoss


//
//  DESC: While the boss screen is locked the cameras don't move, so the ship's
//        easingX moves it across the screen. Brake it smoothly toward the
//        normal screen edge limit like the camera easing brake outside the
//        lock, so it stops there instead of running into the hard clamp with
//        full speed (which also left the outward speed stored, holding the
//        ship at the wall when reversing). The locked hard clamp
//        (BOSS00_SCREEN_LOCK_EDGE) stays as a safety net.
//
void CRunState::handleBossLockEdgeBrake()
{
    // A boss slow-down already controls the stop (and stops before the boss or at the edge)
    if( m_bossBrake )
        return;

    const float shipEase = m_easingX.getValue();
    if( shipEase == 0.f )
        return;

    const CSize<float> & halfSize = CSettings::Instance().getDeviceSizeHalf();
    const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;
    const float limitX = halfSize.w - PLAYER_SCREEN_EDGE;

    // Distance left to the limit on the side the ship is moving toward
    const float distLeft = (shipEase > 0.f) ? (limitX - shipScreenX) : (limitX + shipScreenX);
    const float absEase = std::fabs( shipEase );
    const double timeScale = CHighResTimer::Instance().GetTimeScale();

    // At the limit, or about to pass it this frame: drop the speed, so
    // reversing moves away immediately
    if( distLeft <= (absEase * static_cast<float>( timeScale )) )
    {
        m_easingX.init( 0.f, 0.f, 0.f, NEasing::linear );
        return;
    }

    // Brake when it can't stop in the remaining distance at the normal edge deceleration
    if( distLeft < ((absEase * absEase) / (2.f * CAMERA_EASING_BRAKE_ACCEL)) )
    {
        // Linear slowdown to 0 over the time it takes to cover distLeft
        // (speed is px per target frame)
        const double elapsed = CHighResTimer::Instance().GetElapsedTime();
        const double targetFrameTime = elapsed / timeScale;
        const float stopTime = static_cast<float>(
            (2.0 * distLeft * targetFrameTime) / (absEase * 1000.0) );
        m_easingX.init( shipEase, 0.f, stopTime, NEasing::linear );
    }

}   // handleBossLockEdgeBrake


//
//  DESC: End the boss screen lock: drop the facing camera easing it ignored,
//        and slide the ship back like a thrust press does if it's moving
//
void CRunState::endBossScreenLock()
{
    m_bossScreenLock = false;
    m_cameraEasingX.clear();

    const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;

    if( (m_lastMoveDirX == MOVE_LEFT) && (m_easingX.getValue() < 0.f) && (shipScreenX < CAMERA_EASING_OFFSET) )
    {
        m_moveDirX = MOVE_LEFT;
        startCameraEasing( MOVE_LEFT );
    }
    else if( (m_lastMoveDirX == MOVE_RIGHT) && (m_easingX.getValue() > 0.f) && (shipScreenX > -CAMERA_EASING_OFFSET) )
    {
        m_moveDirX = MOVE_RIGHT;
        startCameraEasing( MOVE_RIGHT );
    }

}   // endBossScreenLock


//
//  DESC: Handle the train spawn
//
void CRunState::handleTrainSpawn( float easingVal )
{
    if( m_train.strategy != nullptr )
    {
        const double elapsed = CHighResTimer::Instance().GetElapsedTime();

        // If a train is active, move it
        m_train.sprite->incPos( (m_train.dir * elapsed) - easingVal );

        // Delete the train if it exits the side of the screen it's moving towards
        const CSize<float> & half = CSettings::Instance().getDeviceSizeHalf();

        if( ((m_train.dir == 1) && ((m_train.sprite->getTransPos().x - m_train.node->getRadius()) > half.w)) ||
            ((m_train.dir == -1) && ((m_train.sprite->getTransPos().x + m_train.node->getRadius()) < -half.w)) )
        {
            CStrategyMgr::Instance().deactivateStrategy( "_train_" );
            m_train.strategy = nullptr;
            m_train.sprite = nullptr;
            m_train.node = nullptr;
            m_train.timer.Reset( randomInt( 10000, 25000 ) );
        }
    }
    // If we've been without a train for a long enough period, activate the strategy
    else if( m_train.timer.Expired( false, true ) )
    {
        m_train.strategy = &CStrategyMgr::Instance().activateStrategy( "_train_" );
        m_train.node = m_train.strategy->getNode( "train" );
        m_train.sprite = m_train.node->getSprite();

        const CSize<float> & half = CSettings::Instance().getDeviceSizeHalf();

        if( randomInt( 0, 1 ) == 0 )
        {
            m_train.dir = -1;
            m_train.sprite->setPos( half.w + m_train.node->getRadius(), -298.f );
        }
        else
        {
            m_train.dir = 1;
            m_train.sprite->setPos( -(half.w + m_train.node->getRadius()), -298.f );
        }
    }

}   // handleTrainSpawn


//
//  DESC: Handle the cloud movement
//
void CRunState::handleCloudMovement()
{
    const double elapsed = CHighResTimer::Instance().GetElapsedTime();
    const CSize<float> & half = CSettings::Instance().getDeviceSizeHalf();

    for( int i = 0; i < MAX_CLOUDS; ++i )
    {
        CSprite * pSprite = m_cloudAry[i];

        pSprite->incPos( static_cast<float>( elapsed ) * m_cloudSpeed[i] );

        if( (pSprite->getPos().x - (pSprite->getSize().w / 2.f)) > half.w )
        {
            pSprite->setScale(
                static_cast<float>( randomInt( 2, 4 ) ),
                static_cast<float>( randomInt( 2, 4 ) ) );
            m_cloudSpeed[i] = randomFloat( 0.001f, 0.02f );
            pSprite->setPos(
                -((pSprite->getSize().w / 2.f) + half.w),
                static_cast<float>( randomInt( CLOUD_MIN_Y, CLOUD_MAX_Y ) ) );

            // Flip the sprite?
            pSprite->setRot( 0, 0 );
            if( randomInt( 0, 1 ) != 0 )
                pSprite->setRot( 0, 180 );
        }
    }

}   // handleCloudMovement


//
//  DESC: Handle the radar movement
//
void CRunState::handleRadarMovement( float easingVal )
{
    m_radarCamAry[0]->incPos( easingVal * RADAR_SCALE );

    const float radarSpan = (GAMEPLAY_LOOPING_WRAP_DIST * 2.f) * RADAR_SCALE;

    if( m_radarCamAry[0]->getPos().x > -68.f )
    {
        m_radarCamAry[1]->setPos( -(m_radarCamAry[0]->getPos().x - radarSpan) );
    }
    else
    {
        m_radarCamAry[1]->setPos( -(m_radarCamAry[0]->getPos().x + radarSpan) );
    }

    // Wrap the radar by flipping the camera. This must be last otherwise the
    // radar cameras get out-of-sync with the run camera
    if( m_radarCamAry[1]->getPos().x > -68.f )
        std::swap( m_radarCamAry[0], m_radarCamAry[1] );

}   // handleRadarMovement


//
//  DESC: Progress bar helpers
//
bool CRunState::isBarMin( const CUIProgressBar & bar ) const
{
    return bar.getProgressBarValue() <= bar.getProgressBarMinValue();
}

bool CRunState::isBarMax( const CUIProgressBar & bar ) const
{
    return bar.getProgressBarValue() >= bar.getProgressBarMaxValue();
}


//
//  DESC: Check a per-enemy ram cooldown, by node unique id
//
bool CRunState::canCollide( CNode & node, double cooldown )
{
    const uint32_t id = node.getUniqueId();
    const double now = CHighResTimer::Instance().GetTime();

    auto iter = m_ramTimes.find( id );
    if( iter != m_ramTimes.end() )
    {
        if( (now - iter->second) <= cooldown )
            return false;

        iter->second = now;
        return true;
    }

    m_ramTimes.emplace( id, now );
    return true;

}   // canCollide


//
//  DESC: Count a hit on a wreck00, by node unique id
//
int CRunState::incWreckHit( CNode & node )
{
    const uint32_t id = node.getUniqueId();

    auto iter = m_wreckHitCounts.find( id );
    if( iter != m_wreckHitCounts.end() )
    {
        ++iter->second;
        return iter->second;
    }

    m_wreckHitCounts.emplace( id, 1 );
    return 1;

}   // incWreckHit


//
//  DESC: Count a hit on a mini-boss, by node unique id
//
int CRunState::incMiniBossHit( CNode & node )
{
    const uint32_t id = node.getUniqueId();

    auto iter = m_miniBossHitCounts.find( id );
    if( iter != m_miniBossHitCounts.end() )
    {
        ++iter->second;
        return iter->second;
    }

    m_miniBossHitCounts.emplace( id, 1 );
    return 1;

}   // incMiniBossHit


//
//  DESC: Take the health character and its help marker off the run
//
void CRunState::destroyHealthCharacter()
{
    if( m_enemyStrategy == nullptr )
        return;

    const auto nodes = m_enemyStrategy->getActiveNodes();

    for( size_t i = 0; i < nodes.size(); ++i )
    {
        CCompositeNode * pNode = nodes[i].get();
        const int id = pNode->getId();

        if( (id == HEALTH_CHARACTER) || (id == HEALTH_HELP) )
            m_enemyStrategy->destroy( pNode );
    }

}   // destroyHealthCharacter


//
//  DESC: Number of living Pests (pest00 and pest01 members)
//
int CRunState::countPests() const
{
    int pestCount = 0;

    if( m_enemyStrategy != nullptr )
    {
        for( const auto & upNode : m_enemyStrategy->getActiveNodes() )
        {
            const int id = upNode->getId();

            if( ((id == PEST00_SHIP_ID) || (id == PEST01_SHIP_ID)) &&
                (upNode->getSprite() != nullptr) &&
                (upNode->getSprite()->getCollisionComponent() != nullptr) &&
                upNode->getSprite()->getCollisionComponent()->isEnabled() )
            {
                ++pestCount;
            }
        }
    }

    return pestCount;

}   // countPests


//
//  DESC: Number of living pest01 swarm members
//
int CRunState::countPest01() const
{
    int pestCount = 0;

    if( m_enemyStrategy != nullptr )
    {
        for( const auto & upNode : m_enemyStrategy->getActiveNodes() )
        {
            if( (upNode->getId() == PEST01_SHIP_ID) &&
                (upNode->getSprite() != nullptr) &&
                (upNode->getSprite()->getCollisionComponent() != nullptr) &&
                upNode->getSprite()->getCollisionComponent()->isEnabled() )
            {
                ++pestCount;
            }
        }
    }

    return pestCount;

}   // countPest01


//
//  DESC: Is a mini-boss out?
//
bool CRunState::isMiniBossActive() const
{
    bool active = false;

    if( m_enemyStrategy != nullptr )
    {
        for( const auto & upNode : m_enemyStrategy->getActiveNodes() )
        {
            const int id = upNode->getId();

            if( (id == MINI_BOSS_00_SHIP_ID) || (id == MINI_BOSS_01_SHIP_ID) )
            {
                active = true;
                break;
            }
        }
    }

    return active;

}   // isMiniBossActive


//
//  DESC: Spawn the pest01 swarm above the screen, away from the player
//
void CRunState::spawnSwarm()
{
    CScriptMgr::Instance().call( "(run)", "Run_SpawnPest01Swarm" );
    m_swarmActive = true;

}   // spawnSwarm


//
//  DESC: A pest01 swarm member was killed (by a shot or a ram)
//
void CRunState::pest01Killed( CSprite & sprite, CSprite & killerSprite )
{
    // Disturb the swarm and take the member out of it now
    CScriptMgr::Instance().callBool(
        "(run)", "Pest01_Killed", static_cast<int>( sprite.getNode()->getUniqueId() ) );

    sprite.getCollisionComponent()->setEnable( false );

    const CScriptParam param( killerSprite.getScriptRef() );
    sprite.prepare( "die", std::span<const CScriptParam>( &param, 1 ) );

    updateHudProgress( static_cast<float>(
        PEST01_SHIP_HIT_VALUE + ((countPest01() == 0) ? PEST01_SWARM_BONUS : 0) ) );

}   // pest01Killed


//
//  DESC: handle collisions
//
void CRunState::collisionCallBack( CSprite & spriteA, CSprite & spriteB )
{
    // The shield was hit: handled like a hit on the player ship, except the
    // ship takes no damage and there's no explosion, just the impact sound
    bool shieldHit = (&spriteB == m_playerShip.shieldSprite);
    CSprite * pHitShip = shieldHit ? m_playerShip.sprite : &spriteB;
    CSprite * pChecker = &spriteA;

    // Player ship was involved in a collision
    if( pHitShip->getNode()->getId() == PLAYER_SHIP_ID )
    {
        pChecker->getCollisionComponent()->setEnable( false );

        // Player hit by wreck00 projectile
        if( pChecker->getNode()->getId() == WRECK00_SHOT_ID )
        {
            // Was player hit by an aggressive shot? Takes more damage
            damagePlayer(
                (pChecker->getCurrentFrame() == 1) ? WRECK00_AGGRESSIVE_SHOT_DAMAGE : WRECK00_SHOT_DAMAGE,
                shieldHit );
            playerHitEffect( *pChecker, "player_hit", shieldHit );
            pChecker->prepare( "hit" );
        }
        // Player hit by a boss00 missile
        else if( pChecker->getNode()->getId() == BOSS00_SHOT_ID )
        {
            damagePlayer( BOSS00_MISSILE_DAMAGE, shieldHit );
            playerHitEffect( *pChecker, "player_hit", shieldHit );
            pChecker->prepare( "hit" );
        }
        // Player collides into wreck00
        else if( pChecker->getNode()->getId() == WRECK00_SHIP_ID )
        {
            // Re-enable collision for wreck00 for the aggressive type
            pChecker->getCollisionComponent()->setEnable( true );

            // Each wreck00 has its own short ram cooldown
            if( canCollide( *pChecker->getNode(), WRECK00_RAM_COOLDOWN ) )
            {
                damagePlayer( WRECK00_RAM_DAMAGE, shieldHit );
                wreck00Hit( *pChecker, *pHitShip );
                playerHitEffect( *pChecker, "EXPLOSION_Metllic", shieldHit );
            }
        }
        // Player hit by a mini_boss_00 mine
        else if( pChecker->getNode()->getId() == MINI_BOSS_00_MINE_ID )
        {
            damagePlayer( MINI_BOSS_00_MINE_DAMAGE, shieldHit );
            playerHitEffect( *pChecker, "player_hit", shieldHit );
            pChecker->prepare( "hit" );
        }
        // Player hit by a pest00 missile
        else if( pChecker->getNode()->getId() == PEST00_SHOT_ID )
        {
            damagePlayer( PEST00_MISSILE_DAMAGE, shieldHit );
            playerHitEffect( *pChecker, "player_hit", shieldHit );
            pChecker->prepare( "hit" );
        }
        // Player collides into pest00
        else if( pChecker->getNode()->getId() == PEST00_SHIP_ID )
        {
            // Keep pest00 collidable (the top of this branch disabled it)
            pChecker->getCollisionComponent()->setEnable( true );

            // Its own short ram cooldown, like wreck00, so one ram counts once
            if( canCollide( *pChecker->getNode(), PEST00_RAM_COOLDOWN ) )
            {
                damagePlayer( PEST00_RAM_DAMAGE, shieldHit );
                playerHitEffect( *pChecker, "EXPLOSION_Metllic", shieldHit );
            }
        }
        // Player hit by a pest01 shot
        else if( pChecker->getNode()->getId() == PEST01_SHOT_ID )
        {
            damagePlayer( PEST01_SHOT_DAMAGE, shieldHit );
            playerHitEffect( *pChecker, "player_hit", shieldHit );
            pChecker->prepare( "hit" );
        }
        // Player collides into a pest01 swarm member: it disturbs the swarm
        // and the member dies
        else if( pChecker->getNode()->getId() == PEST01_SHIP_ID )
        {
            damagePlayer( PEST01_RAM_DAMAGE, shieldHit );
            playerHitEffect( *pChecker, "EXPLOSION_Metllic", shieldHit );
            pest01Killed( *pChecker, *pHitShip );
        }
        // Player collides into mini_boss_00 or mini_boss_01
        else if( (pChecker->getNode()->getId() == MINI_BOSS_00_SHIP_ID) ||
                 (pChecker->getNode()->getId() == MINI_BOSS_01_SHIP_ID) )
        {
            pChecker->getCollisionComponent()->setEnable( true );

            if( m_playerShip.collisionTimer.Expired( true ) )
            {
                damagePlayer( MINI_BOSS_RAM_DAMAGE, shieldHit );
                playerHitEffect( *pChecker, "EXPLOSION_Metllic", shieldHit );
            }
        }
        // Player collides into the boss
        else if( pChecker->getNode()->getId() == BOSS00_SHIP_ID )
        {
            // Keep the boss collidable (the top of this branch disabled it)
            pChecker->getCollisionComponent()->setEnable( true );

            if( m_playerShip.collisionTimer.Expired( true ) )
            {
                damagePlayer( BOSS00_RAM_DAMAGE, shieldHit );
                playerHitEffect( *pChecker, "EXPLOSION_Metllic", shieldHit );
            }
        }
        // Player collides with health character
        else if( pChecker->getNode()->getId() == HEALTH_CHARACTER )
        {
            // We are done with these sprites, queue them up to be recycled
            destroyHealthCharacter();
            CSoundMgr::Instance().play( "(run)", "exclamation_male_b" );
            m_healthSpawnTimer.Reset();

            // Release its lock on the building
            clearHealthTarget();

            if( !isBarMax( *m_playerShip.progressBar ) )
            {
                m_playerShip.progressBar->incProgressBarValue( HEALTH_CHARACTER_HEAL );

                if( isBarMax( *m_playerShip.progressBar ) )
                    m_playerShip.progressBar->setVisible( false );
            }
        }

        // Player ship is to die from the hit/collision above
        if( isBarMin( *m_playerShip.progressBar ) &&
            m_playerShip.sprite->getCollisionComponent()->isEnabled() )
        {
            m_playerShip.sprite->getCollisionComponent()->setEnable( false );
            m_playerShip.progressBar->setVisible( false );
            m_playerShip.boostBar->setVisible( false );
            m_playerShip.shieldBar->setVisible( false );
            m_playerShip.fireTailSprite->setVisible( false );
            m_playerShip.fireTailPaused = true;
            CSoundMgr::Instance().pause( "(run)", "player_thrust" );
            m_playerShip.sprite->prepare( "die" );
        }
    }
    // Player shot wreck00 ship
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == WRECK00_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // Re-enable collision for wreck00 for the aggressive type
        pHitShip->getCollisionComponent()->setEnable( true );

        wreck00Hit( *pHitShip, *pChecker );

        CSoundMgr::Instance().play( "(run)", "enemy_explosion" );
    }
    // Player shot pest00 ship
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == PEST00_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // Execute the script that handles being hit (the explosion)
        const CScriptParam param( pChecker->getScriptRef() );
        pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );

        // Spinning: the hit slows the spin a step (fewer missiles); enough
        // stop the spin, one hit from death. Otherwise counts toward its hit
        // count. A false result means it survived (or was absorbed by spin).
        if( CScriptMgr::Instance().callBool(
                "(run)", "Pest00_ApplyShotHit", static_cast<int>( pHitShip->getNode()->getUniqueId() ) ) )
        {
            pHitShip->getCollisionComponent()->setEnable( false );
            pHitShip->prepare( "die", std::span<const CScriptParam>( &param, 1 ) );
            updateHudProgress( static_cast<float>( PEST00_SHIP_HIT_VALUE ) );

            // The spawn timer for the next pest00 starts when this one dies
            m_pestSpawnTimer.Reset( randomInt( PEST_SPAWN_TIME_MIN, PEST_SPAWN_TIME_MAX ) );
        }

        CSoundMgr::Instance().play( "(run)", "enemy_explosion" );
    }
    // Player shot a pest01 swarm member
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == PEST01_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // Execute the script that handles being hit (the explosion)
        const CScriptParam param( pChecker->getScriptRef() );
        pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );
        pest01Killed( *pHitShip, *pChecker );

        CSoundMgr::Instance().play( "(run)", "enemy_explosion" );
    }
    // Player shot mini_boss_00 ship
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == MINI_BOSS_00_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // Execute the scripts that handle being hit
        const CScriptParam param( pChecker->getScriptRef() );
        pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );

        const int hits = incMiniBossHit( *pHitShip->getNode() );

        if( hits == m_miniBoss00ShipHitCount )
        {
            pHitShip->getCollisionComponent()->setEnable( false );
            pHitShip->prepare( "die" );
            updateHudProgress( static_cast<float>( MINI_BOSS_00_SHIP_HIT_VALUE ) );

            CSoundMgr::Instance().play( "(run)", "mini_boss_00_descend_to_crash" );
            CSoundMgr::Instance().fadeTo( "(run)", "mini_boss_00_loop_sound",
                0.0f, 2000, NDefs::ESND_FADE_STOP );

            m_miniBossSpawnTimer.Reset();

            // Each kill makes the next mini_boss_00 take more hits
            if( m_miniBoss00ShipHitCount < MINI_BOSS_00_MAX_SHIP_HIT_COUNT )
                m_miniBoss00ShipHitCount += MINI_BOSS_00_SHIP_HIT_INC;
        }

        CSoundMgr::Instance().play( "(run)", "enemy_explosion" );
    }
    // Player shot mini_boss_01 ship
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == MINI_BOSS_01_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // Execute the scripts that handle being hit
        const CScriptParam param( pChecker->getScriptRef() );
        pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );

        const int hits = incMiniBossHit( *pHitShip->getNode() );

        if( hits == m_miniBoss01ShipHitCount )
        {
            pHitShip->getCollisionComponent()->setEnable( false );
            pHitShip->prepare( "die" );
            updateHudProgress( static_cast<float>( MINI_BOSS_01_SHIP_HIT_VALUE ) );

            CSoundMgr::Instance().fadeTo( "(run)", "mini_boss_01_loop_sound",
                0.0f, 2000, NDefs::ESND_FADE_STOP );

            m_miniBossSpawnTimer.Reset();

            // Each kill makes the next mini_boss_01 take more hits
            if( m_miniBoss01ShipHitCount < MINI_BOSS_01_MAX_SHIP_HIT_COUNT )
                m_miniBoss01ShipHitCount += MINI_BOSS_01_SHIP_HIT_INC;
        }

        CSoundMgr::Instance().play( "(run)", "enemy_explosion" );
    }
    // Player shot the BOSS00
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == BOSS00_SHIP_ID) )
    {
        // Stop any more collision detection for the shot
        pChecker->getCollisionComponent()->setEnable( false );

        // The boss only takes damage while attacking a building (hit bar
        // active). Boss00_ApplyShotHit returns true when health is depleted.
        if( CScriptMgr::Instance().callBool(
                "(run)", "Boss00_IsVulnerable", static_cast<int>( pHitShip->getNode()->getUniqueId() ) ) )
        {
            const CScriptParam param( pChecker->getScriptRef() );
            pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );
            CSoundMgr::Instance().play( "(run)", "enemy_explosion" );

            if( CScriptMgr::Instance().callBool(
                    "(run)", "Boss00_ApplyShotHit", static_cast<int>( pHitShip->getNode()->getUniqueId() ) ) )
            {
                pHitShip->getCollisionComponent()->setEnable( false );
                pHitShip->prepare( "die" );
                updateHudProgress( static_cast<float>( BOSS00_SHIP_HIT_VALUE ) );
            }
        }
    }
    // Player shot health character
    else if( (pChecker->getNode()->getId() == PLAYER_SHOT_ID) &&
             (pHitShip->getNode()->getId() == HEALTH_CHARACTER) )
    {
        // Stop any more collision detection for the shot and the health character
        pChecker->getCollisionComponent()->setEnable( false );
        pHitShip->getCollisionComponent()->setEnable( false );

        // Release its lock on the building
        clearHealthTarget();

        // Execute the script that handles being hit
        const CScriptParam param( pChecker->getScriptRef() );
        pHitShip->prepare( "hit", std::span<const CScriptParam>( &param, 1 ) );

        CSoundMgr::Instance().play( "(run)", "scream_male_b" );
        CSoundMgr::Instance().play( "(run)", "gore_splat" );
        m_healthSpawnTimer.Reset();
    }

}   // collisionCallBack


//
//  DESC: Update objects that require them
//
void CRunState::Update()
{
    // Run the fade script
    m_scriptComponent.update();

    // Update the menus
    CMenuMgr::Instance().update();

    // The gameplay stops while a menu is up
    if( !CMenuMgr::Instance().isActive() )
    {
        const double elapsed = CHighResTimer::Instance().GetElapsedTime();
        const double timeScale = CHighResTimer::Instance().GetTimeScale();

        m_easingX.execute();
        m_easingY.execute();
        m_cameraEasingX.execute();

        float easingVal = static_cast<float>(
            (m_easingX.getValue() + m_cameraEasingX.getValue()) * timeScale );

        // Smooth edge brake: the camera easing is what slides the ship on the
        // screen, so don't let it push the ship past the soft limit.
        const float camEase = m_cameraEasingX.getValue();
        if( camEase != 0.f )
        {
            // Ship X on the screen (a camera's pos is its negated world position)
            const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;

            // Distance left to the soft limit on the side the easing pushes the ship toward
            const float distLeft = (camEase > 0.f) ?
                (CAMERA_EASING_SOFT_LIMIT + shipScreenX) :
                (CAMERA_EASING_SOFT_LIMIT - shipScreenX);

            // Cap the speed to the braking curve (no cap while still far from the limit)
            const float absEase = std::fabs( camEase );
            if( distLeft < ((absEase * absEase) / (2.f * CAMERA_EASING_BRAKE_ACCEL)) )
            {
                const float brakeEase = std::sqrt(
                    2.f * CAMERA_EASING_BRAKE_ACCEL * std::max( distLeft, 0.f ) );
                easingVal += (((camEase > 0.f) ? brakeEase : -brakeEase) - camEase) * static_cast<float>( timeScale );
            }
        }

        // Boss battle: lock the screen while the boss is in view (only the
        // player ship moves)
        if( handleBossScreenLock() )
            easingVal = 0.f;

        // Handle the enemy spawn
        handleEnemySpawn();

        // Rapid Fire reward: keep firing while the fire button is held
        if( m_rapidFire && m_shootHeld &&
            (m_playerShip.sprite->getCollisionComponent() != nullptr) &&
            m_playerShip.sprite->getCollisionComponent()->isEnabled() )
        {
            m_rapidFireTime -= static_cast<float>( elapsed );
            if( m_rapidFireTime <= 0.f )
            {
                m_rapidFireTime = RAPID_FIRE_INTERVAL;
                firePlayerShot();
            }
        }

        // Handle the train spawn
        handleTrainSpawn( easingVal );

        // Handle the cloud movement
        handleCloudMovement();

        // Handle the radar movement
        handleRadarMovement( easingVal );

        // Handle changing the music every 5 minutes and the battle time every 3 minutes
        handleMusicChange();
        handleBattleTimeChange();

        // Step the battle time crossfade
        updateBattleTimeTransition();

        if( m_slowHealTimer.Expired( true ) )
        {
            if( m_playerShip.progressBar->isVisible() )
            {
                if( isBarMax( *m_playerShip.progressBar ) )
                    m_playerShip.progressBar->setVisible( false );
                else
                    m_playerShip.progressBar->incProgressBarValue( 1.5f );
            }
        }

        if( !m_unlimitedBoost )
        {
            if( (m_playerShip.boostSpeed == PLAYER_SHIP_BOOST_TOP_SPEED) &&
                !isBarMin( *m_playerShip.boostBar ) )
            {
                m_playerShip.boostBar->incProgressBarValue( -static_cast<float>( elapsed ) );

                if( isBarMin( *m_playerShip.boostBar ) )
                {
                    m_playerShip.waitForFullBoostCharge = true;
                    m_playerShip.boostSpeed = 0;
                    easeToCruiseSpeed();
                }
            }
            else if( m_playerShip.boostButtonPress == NDefs::EAP_UP )
            {
                m_playerShip.boostBar->incProgressBarValue( static_cast<float>( elapsed ) * 1.5f );

                if( isBarMax( *m_playerShip.boostBar ) )
                {
                    m_playerShip.boostButtonPress = NDefs::EAP_IDLE;
                    m_playerShip.boostBar->setVisible( false );
                }
            }
        }
        // Unlimited boost: the bar stays full, so hide it as soon as the boost is released
        else if( m_playerShip.boostButtonPress == NDefs::EAP_UP )
        {
            m_playerShip.boostButtonPress = NDefs::EAP_IDLE;
            m_playerShip.boostBar->setVisible( false );
        }

        // Shield bar: drains while the shield is up, recharges slowly while the button is up
        if( m_playerShip.shieldOn )
        {
            m_playerShip.shieldBar->incProgressBarValue( -static_cast<float>( elapsed ) );

            if( isBarMin( *m_playerShip.shieldBar ) )
            {
                // Shield Overdrive doesn't lock the shield out after a full drain
                m_playerShip.waitForFullShieldCharge = !m_shieldOverdrive;
                setShield( false );
            }
        }
        else if( m_playerShip.shieldButtonPress == NDefs::EAP_UP )
        {
            m_playerShip.shieldBar->incProgressBarValue(
                static_cast<float>( elapsed ) * SHIELD_RECHARGE_SPEED *
                (m_shieldOverdrive ? SHIELD_OVERDRIVE_SCALE : 1.f) );

            if( isBarMax( *m_playerShip.shieldBar ) )
            {
                m_playerShip.shieldButtonPress = NDefs::EAP_IDLE;
                m_playerShip.shieldBar->setVisible( false );
            }
        }

        m_runCamera->incPos( easingVal );
        m_forgroundCamera->incPos( easingVal );
        m_buildingsCamera->incPos( easingVal );
        m_buildingsbackCamera->incPos( easingVal * 0.25f );
        m_buildingsfrontCamera->incPos( easingVal * 0.5f );

        // Loop the static backgrounds
        if( m_buildingsbackCamera->getPos().x < -LOOPING_BKG_WRAP_DIST )
            m_buildingsbackCamera->incPos( -(LOOPING_BKG_WRAP_DIST * 2.f) );
        else if( m_buildingsbackCamera->getPos().x > LOOPING_BKG_WRAP_DIST )
            m_buildingsbackCamera->incPos( LOOPING_BKG_WRAP_DIST * 2.f );

        if( m_buildingsfrontCamera->getPos().x < -LOOPING_BKG_WRAP_DIST )
            m_buildingsfrontCamera->incPos( -(LOOPING_BKG_WRAP_DIST * 2.f) );
        else if( m_buildingsfrontCamera->getPos().x > LOOPING_BKG_WRAP_DIST )
            m_buildingsfrontCamera->incPos( LOOPING_BKG_WRAP_DIST * 2.f );

        if( m_forgroundCamera->getPos().x < -LOOPING_BKG_WRAP_DIST )
            m_forgroundCamera->incPos( -(LOOPING_BKG_WRAP_DIST * 2.f) );
        else if( m_forgroundCamera->getPos().x > LOOPING_BKG_WRAP_DIST )
            m_forgroundCamera->incPos( LOOPING_BKG_WRAP_DIST * 2.f );

        // Reset the buildings camera once we are done filling the gap with the wrap around camera
        if( m_buildingsCamera->getPos().x < -6200.f )
            m_buildingsCamera->incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2.f) );
        else if( m_buildingsCamera->getPos().x > 6300.f )
            m_buildingsCamera->incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2.f );

        // Near the wrap point, put the wrap around camera on the copy of the view
        // on the other side of the map
        if( m_buildingsCamera->getPos().x < -ENEMY_WRAP_RENDER_DIST )
            m_wrapAroundCamera->setPos(
                -(m_buildingsCamera->getPos().x + (GAMEPLAY_LOOPING_WRAP_DIST * 2.f)) );
        else if( m_buildingsCamera->getPos().x > ENEMY_WRAP_RENDER_DIST )
            m_wrapAroundCamera->setPos(
                -(m_buildingsCamera->getPos().x - (GAMEPLAY_LOOPING_WRAP_DIST * 2.f)) );

        const CSize<float> & halfSize = CSettings::Instance().getDeviceSizeHalf();

        // Stop the up/down movement
        if( ((m_moveDirY == MOVE_UP) && (m_playerShip.sprite->getTransPos().y > (halfSize.h * 0.73f))) ||
            ((m_moveDirY == MOVE_DOWN) && (m_playerShip.sprite->getTransPos().y < -(halfSize.h * 0.92f))) )
        {
            m_moveDirY = MOVE_NULL;
            m_easingY.init( 0.f, 0.f, 0.f, NEasing::linear, 0.f, 0.f, true );
        }

        m_playerShip.sprite->incPos(
            static_cast<float>( m_easingX.getValue() * timeScale ),
            static_cast<float>( m_easingY.getValue() * timeScale ) );

        // Keep the ship on the screen, in X
        const float shipScreenX = m_playerShip.sprite->getPos().x + m_runCamera->getPos().x;
        const float shipLimitX = halfSize.w -
            (m_bossScreenLock ? BOSS00_SCREEN_LOCK_EDGE : PLAYER_SCREEN_EDGE);

        if( shipScreenX > shipLimitX )
            m_playerShip.sprite->incPos( shipLimitX - shipScreenX );
        else if( shipScreenX < -shipLimitX )
            m_playerShip.sprite->incPos( -shipLimitX - shipScreenX );

        // Loop the player strategy and camera
        if( m_playerShip.sprite->getPos().x < -GAMEPLAY_LOOPING_WRAP_DIST )
        {
            const auto playerNodes = m_playerStrategy->getActiveNodes();
            for( const auto & upNode : playerNodes )
                upNode->getObject()->incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2.f );

            m_runCamera->incPos( GAMEPLAY_LOOPING_WRAP_DIST * 2.f );
        }
        else if( m_playerShip.sprite->getPos().x > GAMEPLAY_LOOPING_WRAP_DIST )
        {
            const auto playerNodes = m_playerStrategy->getActiveNodes();
            for( const auto & upNode : playerNodes )
                upNode->getObject()->incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2.f) );

            m_runCamera->incPos( -(GAMEPLAY_LOOPING_WRAP_DIST * 2.f) );
        }

        CStrategyMgr::Instance().update();
        m_upperHudStrategy->update();
        m_lowerHudStrategy->update();
        m_enemyStrategy->update();
        m_enemyShotStrategy->update();
        m_playerStrategy->update();
    }

}   // Update


//
//  DESC: Transform the game objects
//
void CRunState::Transform()
{
    // Transform the menus and the cameras
    CMenuMgr::Instance().transform();
    CCameraMgr::Instance().transform();

    CStrategyMgr::Instance().transform();
    m_upperHudStrategy->transform();
    m_lowerHudStrategy->transform();
    m_enemyStrategy->transform();
    m_enemyShotStrategy->transform();
    m_playerStrategy->transform();

}   // Transform


//
//  DESC: 2D/3D Render of game content
//
void CRunState::render()
{
    if( m_battleTimeTransitioning )
    {
        // Crossfade: draw the old environment theme, then the new one fading in over it
        setEnvironmentFrameAndAlpha( m_battleTimeFromIndex, 1.f );
        renderEnvironment();
        setEnvironmentFrameAndAlpha( m_battleTimeToIndex, m_battleTimeFadeAlpha );
        renderEnvironment();
        setEnvironmentFrameAndAlpha( m_battleTimeFromIndex, 1.f );
    }
    else
    {
        renderEnvironment();
    }

    const float buildingsX = m_buildingsCamera->getPos().x;

    // Render the enemies across the wrap around in a wider band than the buildings
    if( (buildingsX < -ENEMY_WRAP_RENDER_DIST) || (buildingsX > ENEMY_WRAP_RENDER_DIST) )
    {
        m_enemyStrategy->render( *m_wrapAroundCamera );
        m_enemyShotStrategy->render( *m_wrapAroundCamera );
    }

    m_enemyStrategy->render();
    m_enemyShotStrategy->render();
    m_playerStrategy->render();
    m_lowerHudStrategy->render();

    // Render the top HUD radar map in a design-space viewport matching the
    // radar cameras' 66-pixel projection height (as scriptInvaders does), so
    // the building bottoms line up with the bottom of the radar frame.
    const CSize<float> & deviceSize = CSettings::Instance().getDeviceSize();
    CDevice::Instance().setViewport(
        0.f, 0.f, deviceSize.w, RADAR_STRIP_HEIGHT );

    if( m_battleTimeTransitioning )
    {
        // Crossfade the radar's buildings with the main scene
        setStrategyFrame( *m_buildingsStrategy, m_battleTimeFromIndex, 1.f );
        m_buildingsStrategy->render( *m_radarCamera1 );
        m_buildingsStrategy->render( *m_radarCamera2 );
        setStrategyFrame( *m_buildingsStrategy, m_battleTimeToIndex, m_battleTimeFadeAlpha );
        m_buildingsStrategy->render( *m_radarCamera1 );
        m_buildingsStrategy->render( *m_radarCamera2 );
        setStrategyFrame( *m_buildingsStrategy, m_battleTimeFromIndex, 1.f );
    }
    else
    {
        m_buildingsStrategy->render( *m_radarCamera1 );
        m_buildingsStrategy->render( *m_radarCamera2 );
    }

    m_enemyStrategy->render( *m_radarCamera1 );
    m_enemyShotStrategy->render( *m_radarCamera1 );
    m_playerStrategy->render( *m_radarCamera1 );
    m_enemyStrategy->render( *m_radarCamera2 );
    m_enemyShotStrategy->render( *m_radarCamera2 );
    m_playerStrategy->render( *m_radarCamera2 );

    CDevice::Instance().clearViewport();

    m_upperHudStrategy->render();

    // The menus draw on top
    CMenuMgr::Instance().render();

}   // render
