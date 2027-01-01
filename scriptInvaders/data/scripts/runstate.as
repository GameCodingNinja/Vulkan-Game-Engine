
//
//  FILE:  runstate.as
//  DESC:  CRunState class. Runs the run: the scrolling world, the
//         player ship, the HUD, and the radar strip.
//

// Movement directions, as the JavaScript engine numbers them
const int MOVE_NULL = -1;
const int MOVE_LEFT = 0;
const int MOVE_RIGHT = 1;
const int MOVE_LEFT_RIGHT = 2;
const int MOVE_UP = 2;
const int MOVE_DOWN = 3;

const float CAMERA_EASING_SPEED = 10;
// Camera easing brake, as the JavaScript game: px from the screen center
const float CAMERA_EASING_SOFT_LIMIT = 400;
const float CAMERA_EASING_BRAKE_DIST = 120;
const float CAMERA_EASING_BRAKE_ACCEL = (CAMERA_EASING_SPEED * CAMERA_EASING_SPEED) / (2 * CAMERA_EASING_BRAKE_DIST);
const float PLAYER_SCREEN_EDGE = 90;
const float BATTLE_TIME_CROSSFADE_MS = 2000;

// The game's collision signal callback needs the state
CRunState @gRunState = null;

final class CRunState : iGameState
{
    // World: clouds, their speeds, and the scroll of the background cameras
    array<CSprite @> mClouds;
    array<float> mCloudSpeed;

    // The strategies the manager runs, and the ones the state runs itself
    CStrategy @mBackgroundStrategy = StrategyMgr.getStrategy( "_background_" );
    CStrategy @mPlayerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
    CStrategy @mEnemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
    CStrategy @mEnemyShotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
    CStrategy @mUpperHudStrategy = StrategyMgr.getStrategy( "_upper_hud_" );
    CStrategy @mLowerHudStrategy = StrategyMgr.getStrategy( "_lower_hud_" );
    CStrategy @mBuildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );
    CStrategy @mForgroundStrategy = StrategyMgr.getStrategy( "_forground_" );

    // Camera references, acquired like the JavaScript constructor
    CCamera @mBuildingsbackCamera = CameraMgr.get( "buildingsbackCamera" );
    CCamera @mBuildingsfrontCamera = CameraMgr.get( "buildingsfrontCamera" );
    CCamera @mBuildingsCamera = CameraMgr.get( "buildingsCamera" );
    CCamera @mForgroundCamera = CameraMgr.get( "forgroundCamera" );
    CCamera @mRunCamera = CameraMgr.get( "runCamera" );
    CCamera @mRadarCamera1 = CameraMgr.get( "radarCamera1" );
    CCamera @mRadarCamera2 = CameraMgr.get( "radarCamera2" );
    CCamera @mWrapAroundCamera = CameraMgr.get( "wrapAroundCamera" );
    array<CCamera @> mRadarCamAry = { mRadarCamera1, mRadarCamera2 };

    // The player ship's nodes and controls
    CSprite @mShipSprite = mPlayerStrategy.getNode( "player_ship" ).getSprite();
    CObject @mShipObject = mPlayerStrategy.getNode( "player_ship" ).findChild( "playerShip_object" ).getObject();
    CSprite @mFireTailSprite = mPlayerStrategy.getNode( "player_ship" ).findChild( "player_fire_tail" ).getSprite();
    CSprite @mShieldSprite = mPlayerStrategy.getNode( "player_ship" ).findChild( "player_shield" ).getSprite();
    uiControl @mHealthBar = mPlayerStrategy.getNode( "player_ship" ).findChild( "UIProgressBar" ).getControl();
    uiControl @mBoostBar = mPlayerStrategy.getNode( "player_ship" ).findChild( "UIBoostBar" ).getControl();
    uiControl @mShieldBar = mPlayerStrategy.getNode( "player_ship" ).findChild( "UIShieldBar" ).getControl();
    uiControl @mHudProgressBar = mUpperHudStrategy.getNode( "run_progress_bar" ).getControl();
    CSprite @mHudRunFont = mUpperHudStrategy.getNode( "run_font" ).getSprite();

    // Movement easing
    CEasing mEasingX;
    CEasing mEasingY;
    CEasing mCameraEasingX;
    int mMoveDirX = MOVE_NULL;
    int mMoveDirY = MOVE_NULL;
    int mLastMoveDirX = MOVE_NULL;
    EActionPress mLastMoveAction = EAP_IDLE;

    // Boost and shield
    float mBoostSpeed = 0;
    EActionPress mBoostButtonPress = EAP_UP;
    EActionPress mShieldButtonPress = EAP_UP;
    bool mWaitForFullBoost = false;
    bool mWaitForFullShield = false;
    bool mShieldOn = false;

    // The train
    CTimer mTrainTimer;
    int mTrainDir = 0;
    CStrategy @mTrainStrategy = null;
    CSprite @mTrainSprite = null;
    CNode @mTrainNode = null;
    CCamera @mTrainCamera = CameraMgr.get( "trainCamera" );

    // The run's progress
    int mPlayerRun = 1;

    // Wreck00 respawn: its timer and how many may be out
    CTimer mWreck00SpawnTimer;
    int mWreck00Max = NGameDefs::MIN_WRECK00;
    CTimer mWreck00MaxTimer;

    // Mini-bosses: their spawn timer, the type rotation, and which ones have
    // been fought (their hit counts live in the mini-boss data, like JS)
    CTimer mMiniBossSpawnTimer;
    bool mAllowMiniBoss = false;
    string mLastMiniBossType = "";
    int mMiniBossStreakCount = 0;
    bool mFoughtMiniBoss00 = false;
    bool mFoughtMiniBoss01 = false;

    // The shared mini-boss/boss ram cooldown
    CTimer mCollisionTimer;

    // Pests: one shared spawn timer, the type rotation, and the swarm state
    CTimer mPestSpawnTimer;
    string mLastPestType = "";
    int mPestStreakCount = 0;
    bool mSwarmActive = false;

    // Boss battle: the boss out, the screen lock and brake. Its ram
    // cooldown is the shared mCollisionTimer above.
    CSprite @mBossSprite = null;
    bool mBossBattleActive = false;
    bool mBossScreenLock = false;
    bool mBossBrake = false;
    bool mBossBrakeDone = false;
    int mWreck00BossSpawnTick = 0;

    // The health character's spawn timer (enabled from run 3)
    CTimer mHealthSpawnTimer;

    // The music rotation: its tracks, the current one, and its change timer
    array<string> mMusicAry;
    int mMusicCounter = 0;
    CTimer mMusicTimer;

    // Battle time (0 Daytime, 1 Nighttime, 2 Dawn) and its live crossfade state
    CTimer mBattleTimeTimer;
    int mBattleTimeIndex = 0;
    int mBattleTimeFromIndex = 0;
    int mBattleTimeToIndex = 0;
    bool mBattleTimeTransitioning = false;
    float mBattleTimeFadeElapsed = 0;
    float mBattleTimeFadeAlpha = 0;
    CColor mHudBkColorLerp;
    CColor mHudFrameColorLerp;

    // Cached action ids
    int mLeftId = ActionMgr.getActionId( "left" );
    int mRightId = ActionMgr.getActionId( "right" );
    int mUpId = ActionMgr.getActionId( "up" );
    int mDownId = ActionMgr.getActionId( "down" );
    int mShootId = ActionMgr.getActionId( "shoot" );
    int mBoostId = ActionMgr.getActionId( "boost" );
    int mShieldId = ActionMgr.getActionId( "shield" );

    // Was a menu up last frame (to pause and resume the looping sounds),
    // and the active menu's name for the close crossfade
    bool mMenuWasActive = false;
    string mActiveMenuName = "";

    // A restart was picked on the game over menu (ignores another pick during its fade)
    bool mRestartPicked = false;

    // The game over menu's picks: rewards and battle time
    // PORT: mutable developer switch (OQ6); JS uses the GOD_MODE = false
    // constant. When true, the player takes no damage and has unlimited boost.
    bool mGodMode = false;
    bool mUnlimitedBoost = mGodMode;
    bool mRapidFire = false;
    bool mShieldOverdrive = false;
    bool mShootHeld = false;
    float mRapidFireTime = 0;
    CTimer mSlowHealTimer;

    //
    //  DESC: Set up the run and open the game start menu over it
    //
    void init() override
    {
        @gRunState = this;

        // Set the collision callback signal
        SetCollisionSignal( @runCollisionCallback );

        // Start the fade script. Its start event pre-updates the strategies
        // for the game start menu.
        Spawn( "State_FadeIn" );

        // Clear the event queue. PollEvents() clears its own queue each frame;
        // this mirrors the JavaScript constructor's initial clear.
        ActionMgr.clearQueue();

        // Clear the last device used so that the button on the start game menu
        // is active by default
        ActionMgr.resetLastUsedDevice();

        // Unblock the menu messaging and activate needed trees
        MenuMgr.activateTree( "pause_tree" );
        MenuMgr.activateTree( "game_start_tree" );
        MenuMgr.activateTree( "game_over_tree" );
        MenuMgr.transitionMenu( "game_start_tree" );
        MenuMgr.allow();

        // Register the AI scripts and load the enemy AI trees in the (run)
        // group on the main thread before the strategies activate. PORT:
        // JavaScript loads the AI XML in runState.load() before the strategy
        // loader; this engine's startup load thread (and OQ8 startup count)
        // can't register AI, so it runs synchronously here before any enemy
        // node is active.
        ScriptMgr.call( "(run)", "Run_RegisterAndLoadAI" );

        // Prepare the strategies to run
        initLevel();

        // Randomly distribute the clouds
        initClouds();

        // Init the cameras
        initCameras();

        // Move the buildings into the active list so the AI and health
        // character see them. PORT: the engine's strategy.update() runs the
        // queued activation that JavaScript's addToActiveList() does.
        mBuildingsStrategy.update();

        // Init the player ship
        initPlayerShip();

        // Init the misc objects and transient state
        resetLevelState();

        // Set up the HUD
        initHud();

        // The run starts on the default Daytime Battle (restarts apply the game over menu's picker)
        setBattleTime( 0 );

        // Initial reward flags and movement easings
        mUnlimitedBoost = mGodMode;
        mRapidFire = false;
        mShieldOverdrive = false;

        mEasingX.clear();
        mEasingY.clear();
        mCameraEasingX.clear();

        // Prime the thrust loop paused; ship movement resumes/pauses it
        SoundMgr.play( "(run)", "player_thrust", true );
        SoundMgr.pause( "(run)", "player_thrust" );

        // A restart was picked on the game over menu
        mRestartPicked = false;

        // Shuffle the music rotation and make its first track the channel's
        initMusic();
    }

    //
    //  DESC: Activate and acquire the run's strategies
    //  PARAM: bool reload - the world strategies are still active (a restart),
    //         so only the reloaded buildings need activating
    //
    void initLevel( bool reload = false )
    {
        if( reload )
            StrategyMgr.activateStrategy( "_buildings_" );
        else
            StrategyMgr.activateStrategyLst( {"_background_", "_buildingsback_", "_buildingsfront_", "_buildings_", "_forground_"} );

        @mBackgroundStrategy = StrategyMgr.getStrategy( "_background_" );
        @mPlayerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
        @mEnemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
        @mEnemyShotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
        @mUpperHudStrategy = StrategyMgr.getStrategy( "_upper_hud_" );
        @mLowerHudStrategy = StrategyMgr.getStrategy( "_lower_hud_" );
        @mBuildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );
        @mForgroundStrategy = StrategyMgr.getStrategy( "_forground_" );
    }

    //
    //  DESC: Restore the cameras from their XML data and rebuild the radar
    //        swap list
    //
    void initCameras()
    {
        // PORT: The engine's camera reset restores every camera from
        // camera.lst, including the forground and train cameras that the
        // JavaScript restart callback doesn't reinitialize from XML.
        CameraMgr.reset();
        CameraMgr.clearTransList();
        CameraMgr.addToTransList( "runCamera" );
        CameraMgr.addToTransList( "buildingsCamera" );
        CameraMgr.addToTransList( "buildingsbackCamera" );
        CameraMgr.addToTransList( "buildingsfrontCamera" );
        CameraMgr.addToTransList( "forgroundCamera" );
        CameraMgr.addToTransList( "wrapAroundCamera" );
        CameraMgr.addToTransList( "radarCamera1" );
        CameraMgr.addToTransList( "radarCamera2" );
        CameraMgr.addToTransList( "trainCamera" );

        // Restore the radar swap list (a restart cleared it)
        mRadarCamAry.resize( 0 );
        mRadarCamAry.insertLast( mRadarCamera1 );
        mRadarCamAry.insertLast( mRadarCamera2 );
    }

    //
    //  DESC: Reset the run's timers and transient state for a new run
    //
    void resetLevelState()
    {
        mTrainTimer.reset( randomInt( 10000, 25000 ) );
        mTrainTimer.resume();
        mTrainDir = 0;
        @mTrainStrategy = null;
        @mTrainSprite = null;
        @mTrainNode = null;

        mWreck00SpawnTimer.reset( 2500 );
        mWreck00SpawnTimer.resume();
        mWreck00Max = NGameDefs::MIN_WRECK00;
        mWreck00MaxTimer.reset( 20000 );
        mWreck00MaxTimer.resume();

        mMiniBossSpawnTimer.reset( randomInt( 30000, 130000 ) );
        mMiniBossSpawnTimer.resume();
        mMiniBossSpawnTimer.disable();
        mAllowMiniBoss = false;
        mLastMiniBossType = "";
        mMiniBossStreakCount = 0;
        mFoughtMiniBoss00 = false;
        mFoughtMiniBoss01 = false;

        mPestSpawnTimer.reset( randomInt( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX ) );
        mPestSpawnTimer.resume();
        mPestSpawnTimer.disable();
        mLastPestType = "";
        mPestStreakCount = 0;
        mSwarmActive = false;

        @mBossSprite = null;
        mBossBattleActive = false;
        mBossScreenLock = false;
        mBossBrake = false;
        mBossBrakeDone = false;
        mWreck00BossSpawnTick = 0;

        mHealthSpawnTimer.reset( randomInt( 20000, 60000 ) );
        mHealthSpawnTimer.resume();
        mHealthSpawnTimer.disable();

        mMusicTimer.reset( 300000 );
        mMusicTimer.resume();

        // Battle time (0 Daytime, 1 Nighttime, 2 Dawn) and its live crossfade state
        mBattleTimeTimer.reset( 180000 );
        mBattleTimeTimer.resume();
        mBattleTimeIndex = 0;
        mBattleTimeFromIndex = 0;
        mBattleTimeToIndex = 0;
        mBattleTimeTransitioning = false;
        mBattleTimeFadeElapsed = 0;
        mBattleTimeFadeAlpha = 0;
        mHudBkColorLerp = CColor( 1, 1, 1, 1 );
        mHudFrameColorLerp = CColor( 1, 1, 1, 1 );

        mShootHeld = false;
        mRapidFireTime = 0;
        mSlowHealTimer.reset( 2000 );
        mSlowHealTimer.resume();
        mSlowHealTimer.disable();

        mMoveDirX = MOVE_NULL;
        mMoveDirY = MOVE_NULL;
        mLastMoveDirX = MOVE_NULL;
        mLastMoveAction = EAP_IDLE;

        mBoostSpeed = 0;
        mBoostButtonPress = EAP_UP;
        mShieldButtonPress = EAP_UP;
        mWaitForFullBoost = false;
        mWaitForFullShield = false;

        // The game start menu is up, so the first update doesn't crossfade
        // (the polling equivalent of JS's gameStartStopToggle = false and
        // pauseGameTimers() in the constructor/initMiscObjects)
        mMenuWasActive = true;
        pauseGameTimers();
    }

    //
    //  DESC: Pause the music/battle time change and spawn timers (a menu is up)
    //
    void pauseGameTimers()
    {
        mMusicTimer.pause();
        mBattleTimeTimer.pause();
        mWreck00SpawnTimer.pause();
        mMiniBossSpawnTimer.pause();
        mTrainTimer.pause();
        mHealthSpawnTimer.pause();
        mWreck00MaxTimer.pause();
        mPestSpawnTimer.pause();
    }

    //
    //  DESC: Resume the music/battle time change and spawn timers (the menus closed)
    //
    void resumeGameTimers()
    {
        mMusicTimer.resume();
        mBattleTimeTimer.resume();
        mWreck00SpawnTimer.resume();
        mMiniBossSpawnTimer.resume();
        mTrainTimer.resume();
        mHealthSpawnTimer.resume();
        mWreck00MaxTimer.resume();
        mPestSpawnTimer.resume();
    }

    //
    //  DESC: Let go of every handle into the run's strategies, before
    //        they are deleted or the managers go
    //
    void releaseLevelHandles()
    {
        mRadarCamAry.resize( 0 );

        @mPlayerStrategy = null;
        @mEnemyStrategy = null;
        @mEnemyShotStrategy = null;
        @mUpperHudStrategy = null;
        @mLowerHudStrategy = null;
        @mBuildingsStrategy = null;
        @mForgroundStrategy = null;

        @mShipSprite = null;
        @mShipObject = null;
        @mFireTailSprite = null;
        @mShieldSprite = null;
        @mHealthBar = null;
        @mBoostBar = null;
        @mShieldBar = null;
        @mHudProgressBar = null;
        @mHudRunFont = null;

        @mTrainStrategy = null;
        @mTrainSprite = null;
        @mTrainNode = null;
    }

    //
    //  DESC: Free the state's handles before the managers go
    //
    void destroy() override
    {
        SetCollisionSignal( null );
        @gRunState = null;

        releaseLevelHandles();
        mClouds.resize( 0 );
        mCloudSpeed.resize( 0 );
    }

    //
    //  DESC: Place the clouds at random, as the JavaScript run does
    //
    void initClouds()
    {
        for( int i = 0; i < NGameDefs::MAX_CLOUDS; ++i )
        {
            CSprite @sprite = mBackgroundStrategy.getNode( "cloud_" + i ).getSprite();

            mClouds.insertLast( sprite );
            mCloudSpeed.insertLast( RandomArbitrary( 0.001, 0.02 ) );
            sprite.setPos( float(randomInt( -640, 640 )),
                float(randomInt( NGameDefs::CLOUD_MIN_Y, NGameDefs::CLOUD_MAX_Y )) );
            sprite.setScale( float(randomInt( 2, 4 )), float(randomInt( 2, 4 )) );
            if( randomInt( 0, 1 ) != 0 )
                sprite.setRot( 0, 180 );
        }
    }

    //
    //  DESC: Get the player ship's nodes and set its bars up
    //
    void initPlayerShip()
    {
        CNode @shipNode = mPlayerStrategy.getNode( "player_ship" );
        @mShipSprite = shipNode.getSprite();
        @mShipObject = shipNode.findChild( "playerShip_object" ).getObject();
        @mFireTailSprite = shipNode.findChild( "player_fire_tail" ).getSprite();
        mFireTailSprite.prepare( "fireTailAnim" );
        @mShieldSprite = shipNode.findChild( "player_shield" ).getSprite();
        @mHealthBar = shipNode.findChild( "UIProgressBar" ).getControl();
        @mBoostBar = shipNode.findChild( "UIBoostBar" ).getControl();
        @mShieldBar = shipNode.findChild( "UIShieldBar" ).getControl();

        mHealthBar.setProgressBarMaxValue( NGameDefs::DEFAULT_SHIP_PROGRESS_BAR_VALUE );
        mHealthBar.setProgressBarValue( NGameDefs::DEFAULT_SHIP_PROGRESS_BAR_VALUE );

        mBoostBar.setProgressBarMaxValue( NGameDefs::DEFAULT_SHIP_BOOST_BAR_VALUE );
        mBoostBar.setProgressBarValue( NGameDefs::DEFAULT_SHIP_BOOST_BAR_VALUE );

        mShieldBar.setProgressBarMaxValue( NGameDefs::DEFAULT_SHIP_SHIELD_BAR_VALUE );
        mShieldBar.setProgressBarValue( NGameDefs::DEFAULT_SHIP_SHIELD_BAR_VALUE );

        mShipObject.setRot();
        mShipSprite.setPos();
        mShipSprite.setRot();
        mShipSprite.setCollisionEnable( true );

        mHealthBar.setVisible( false );
        mBoostBar.setVisible( false );
        setShield( false );
        mShieldBar.setVisible( false );
        mFireTailSprite.setVisible( false );

        mBoostButtonPress = EAP_UP;
        mWaitForFullBoost = false;
        mShieldButtonPress = EAP_UP;
        mWaitForFullShield = false;

        // Shared mini-boss/boss ram cooldown, starting expired
        mCollisionTimer.reset( NGameDefs::MINI_BOSS_RAM_COOLDOWN );
        mCollisionTimer.resume();
        mCollisionTimer.setExpired();
    }

    //
    //  DESC: Set up the run text and progress bar
    //
    void initHud()
    {
        @mHudProgressBar = mUpperHudStrategy.getNode( "run_progress_bar" ).getControl();
        @mHudRunFont = mUpperHudStrategy.getNode( "run_font" ).getSprite();

        mHudProgressBar.setProgressBarMaxValue( 10 );
        mHudProgressBar.setProgressBarValue( 0 );

        mPlayerRun = 1;
        mHudRunFont.createFontString( "Level 1" );
    }

    //
    //  DESC: Shuffle the music rotation and make its first track the
    //        music channel's (it plays when the game start menu closes)
    //
    void initMusic()
    {
        array<int> order = { 0, 1, 2 };
        ShuffleIntArray( order );

        mMusicAry.resize( 0 );
        for( uint i = 0; i < order.length(); ++i )
            mMusicAry.insertLast( "LOOP_Techno_in_Space_" + formatInt( order[i] ) );

        mMusicCounter = 0;

        resetMusicChannel();
    }

    //
    //  DESC: Point the music channel at the rotation's current track
    //        without playing it (it starts when the game start menu closes)
    //
    void resetMusicChannel()
    {
        SoundMgr.setChannelSound( "music", SoundMgr.getSound( "(music)", getRotationMusic() ) );
        SoundMgr.clearChannelMemory( "music" );
    }

    //
    //  DESC: The rotation's current track
    //
    string getRotationMusic()
    {
        return mMusicAry[mMusicCounter];
    }

    //
    //  DESC: Change the music every 5 minutes (not during the boss battle)
    //
    void handleMusicChange()
    {
        if( !mBossBattleActive && mMusicTimer.expired(true) )
        {
            mMusicCounter = (mMusicCounter + 1) % int(mMusicAry.length());
            SoundMgr.playOnChannel( "music", SoundMgr.getSound( "(music)", getRotationMusic() ), 500, NDefs::ESND_FADE_STOP );
        }
    }

    //
    //  DESC: Change the battle time every 3 minutes (also during a boss battle)
    //
    void handleBattleTimeChange()
    {
        if( mBattleTimeTimer.expired(true) )
        {
            startBattleTimeTransition( (mBattleTimeIndex + 1) % 3 );
        }
    }

    //
    //  DESC: Is a progress bar at its min or max
    //
    bool isBarMin( uiControl @bar )
    {
        return bar.getProgressBarValue() <= bar.getProgressBarMinValue();
    }

    bool isBarMax( uiControl @bar )
    {
        return bar.getProgressBarValue() >= bar.getProgressBarMaxValue();
    }

    //
    //  DESC: Turn the shield on or off. The ship can't be hit while it's
    //        up, so its collision mask is cleared and only the shield's
    //        (which has the same mask) collides.
    //
    void setShield( bool on )
    {
        mShieldOn = on;
        mShieldSprite.setVisible( on );
        mShieldSprite.setCollisionEnable( on );
        mShipSprite.setCollisionFilterMaskBits( on ? 0 : mShieldSprite.getCollisionFilterMaskBits() );

        if( on )
            mShieldBar.setVisible( true );
    }

    //
    //  DESC: The window lost the focus, the pause menu changed, or a gameplay
    //        action was pressed or released
    //
    void handleEvent( const CEvent &in event ) override
    {
        if( (event.type == EVENT_WINDOW_FOCUS_LOST) && !MenuMgr.isActive() )
            MenuMgr.transitionMenu( "pause_tree" );

        if( event.type == NStateDefs::ESE_FADE_IN_START )
        {
            // Force an update on the start of the fade in so that the game
            // elements are drawn before the game starts
            if( event.getCode() == NStateDefs::ESE_FADE_GAME_STATE_CHANGE )
            {
                StrategyMgr.update();
                mLowerHudStrategy.update();
                mUpperHudStrategy.update();
                mEnemyStrategy.update();
                mPlayerStrategy.update();
            }
        }
        else if( event.type == NGameDefs::EGE_BUILDING_DESTROYED )
        {
            // Every building has finished falling (JS scans all buildings
            // for toBeDeleted): the same path as the player's death
            if( ScriptMgr.callBool( "(run)", "Run_AllBuildingsToBeDeleted" ) )
                DispatchEvent( NStateDefs::ESE_SHOW_GAME_OVER_MENU );
        }
        else if( event.type == NGameDefs::EGE_BOSS_DEFEATED )
        {
            endBossMusic();
            @mBossSprite = null;

            // Mini-boss spawns come back; both have to be fought again
            mMiniBossSpawnTimer.reset();
            mFoughtMiniBoss00 = false;
            mFoughtMiniBoss01 = false;
        }
        else if( event.type == NStateDefs::ESE_SHOW_GAME_OVER_MENU )
        {
            mRestartPicked = false;

            // Discard the rest of the frame's events (another building could
            // report the game over again) and start from the first device
            ActionMgr.clearQueue();
            ActionMgr.resetLastUsedDevice();

            MenuMgr.transitionMenu( "game_over_tree" );

            // Crossfade from the game music to the ambient music
            SoundMgr.crossfade( SoundMgr.getChannelSound( "music" ),
                SoundMgr.getSound( "(music)", "LOOP_Synthetic_Humanity" ), 500, NDefs::ESND_FADE_PAUSE );

            // Fade out the mini-bosses' loops
            if( SoundMgr.isPlaying( "(run)", "mini_boss_00_loop_sound" ) )
                SoundMgr.fadeTo( "(run)", "mini_boss_00_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

            if( SoundMgr.isPlaying( "(run)", "mini_boss_01_loop_sound" ) )
                SoundMgr.fadeTo( "(run)", "mini_boss_01_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

            if( SoundMgr.isPlaying( "(run)", "boss_alarm" ) )
                SoundMgr.fadeTo( "(run)", "boss_alarm", 0.0, 2000, NDefs::ESND_FADE_STOP );
        }
        else if( event.type == NMenuEvent::ACTION_EVENT )
        {
            // Only the first restart pick of a game over counts: a second
            // press during the fade would start another fade and restart twice
            if( (event.getCode() == CalcCRC16( "restart_game" )) && !mRestartPicked )
            {
                mRestartPicked = true;
                Spawn( "runRestartFade" );
            }
        }
        else if( event.type == NStateDefs::ESE_FADE_OUT_COMPLETE )
        {
            // PORT: runRestartFade() resets and fades the run inline after
            // its fade-out coroutine returns. The event still carries the
            // fade type (ESE_GAME_RELOAD) as in the JavaScript game.
        }
        // Gameplay input. User events are state/menu events, not input
        // (JS checks event instanceof GenericEvent).
        else if( event.type < EVENT_USER )
        {
            // Fire button released (checked even when a menu is up, so it
            // can't get stuck held)
            if( ActionMgr.wasAction( event, mShootId, EAP_UP ) )
                mShootHeld = false;

            // Shield button released (checked even when a menu is up, so it
            // can't get stuck on)
            if( ActionMgr.wasAction( event, mShieldId, EAP_UP ) )
            {
                mShieldButtonPress = EAP_UP;
                setShield( false );
            }

            if( !MenuMgr.isActive() && mShipSprite.isCollisionEnabled() )
            {
                // Handle the ship movement
                handleShipMovement( event );

                if( ActionMgr.wasAction( event, mShootId, EAP_DOWN ) )
                {
                    firePlayerShot();

                    // With Rapid Fire, keep firing while the button is held
                    // (see update())
                    mShootHeld = true;
                    mRapidFireTime = NGameDefs::RAPID_FIRE_INTERVAL;
                }
                // Boost is ignored during the boss slow-down (a release
                // still lets the boost bar recharge)
                else if( ActionMgr.wasAction( event, mBoostId, EAP_DOWN ) && !mBossBrake )
                {
                    mBoostButtonPress = EAP_DOWN;
                    handleBoostActivation();
                }
                else if( ActionMgr.wasAction( event, mBoostId, EAP_UP ) )
                {
                    handleBoostRelease();
                }

                // Shield. After a full drain, it can't come back up until the
                // bar is full again (except with Shield Overdrive). The bar
                // only recharges while the button is up, so holding it stalls
                // the recharge.
                if( ActionMgr.wasAction( event, mShieldId, EAP_DOWN ) )
                {
                    mShieldButtonPress = EAP_DOWN;

                    // Needs some charge, so an empty bar doesn't flash the
                    // shield up for a frame
                    if( !isBarMin( mShieldBar ) &&
                        (!mWaitForFullShield || isBarMax( mShieldBar )) )
                    {
                        mWaitForFullShield = false;
                        setShield( true );
                    }
                }
            }
            // Movement and boost releases are checked even when a menu is up,
            // so the ship doesn't keep flying after the menu closes. Presses
            // wait for the menu to close (see handleShipMovement()).
            else if( MenuMgr.isActive() && mShipSprite.isCollisionEnabled() )
            {
                handleShipMovement( event );

                if( ActionMgr.wasAction( event, mBoostId, EAP_UP ) )
                    handleBoostRelease();
            }
        }
    }

    //
    //  DESC: The press state of an action in an event, as the JavaScript
    //        engine's wasAction() returns it
    //
    EActionPress getActionPress( const CEvent &in event, int actionId )
    {
        if( ActionMgr.wasAction( event, actionId, EAP_DOWN ) )
            return EAP_DOWN;

        if( ActionMgr.wasAction( event, actionId, EAP_UP ) )
            return EAP_UP;

        return EAP_IDLE;
    }

    //
    //  DESC: Left/right/up/down presses and releases set the easing targets
    //
    void handleShipMovement( const CEvent &in event )
    {
        const int dir = int(-mPlayerStrategy.getCamera().getPos().x - mShipSprite.getPos().x);

        for( int i = 0; i < 4; ++i )
        {
            const int actionId = (i == MOVE_LEFT) ? mLeftId : (i == MOVE_RIGHT) ? mRightId : (i == MOVE_UP) ? mUpId : mDownId;
            const EActionPress actionResult = getActionPress( event, actionId );

            // While a menu is up only the releases are handled
            if( actionResult == EAP_DOWN && MenuMgr.isActive() )
                continue;

            if( actionResult != EAP_IDLE )
            {
                if( i < MOVE_LEFT_RIGHT )
                {
                    // Only act on the release of the last button that went down
                    if( actionResult == EAP_UP && i != mLastMoveDirX )
                        continue;

                    // Flip the ship to face the direction (right is the default)
                    if( i == MOVE_LEFT )
                        mShipObject.setRot( 0, 180 );
                    else
                        mShipObject.setRot();

                    mMoveDirX = i;
                    mLastMoveDirX = i;
                    mLastMoveAction = actionResult;

                    if( actionResult == EAP_DOWN )
                    {
                        mFireTailSprite.setVisible( true );
                        SoundMgr.resume( "(run)", "player_thrust" );

                        // Ignored during the boss slow-down (applied when it ends)
                        if( !mBossBrake )
                        {
                            easeToCruiseSpeed();

                            // Don't ease the camera any more in this direction past a point
                            if( (i == MOVE_LEFT) ? (dir > -NGameDefs::CAMERA_EASING_OFFSET) : (dir < NGameDefs::CAMERA_EASING_OFFSET) )
                                startCameraEasing( i );
                        }
                    }
                    else
                    {
                        mFireTailSprite.setVisible( false );
                        SoundMgr.pause( "(run)", "player_thrust" );

                        // Ignored during the boss slow-down (applied when it ends)
                        if( !mBossBrake )
                        {
                            mEasingX.init( mEasingX.getValue(), 0, 3, NEasing::linear );
                            mCameraEasingX.init( mCameraEasingX.getValue(), 0, 1, NEasing::linear );
                            mBoostSpeed = 0;
                        }
                    }

                    if( (mBoostButtonPress == EAP_DOWN) && !mBossBrake )
                        handleBoostActivation();
                }
                else
                {
                    if( actionResult == EAP_DOWN )
                        mEasingY.init( mEasingY.getValue(), (i == MOVE_UP) ? 7 : -7, 0.5, NEasing::linear );
                    else
                        mEasingY.init( mEasingY.getValue(), 0, 0.25, NEasing::linear );

                    mMoveDirY = i;
                }

                break;
            }
        }
    }

    //
    //  DESC: Ease the ship to its speed (plus the boost) in the direction it last moved
    //
    void easeToCruiseSpeed()
    {
        mEasingX.init( mEasingX.getValue(),
            ((mLastMoveDirX == MOVE_LEFT) ? -1 : 1) * (NGameDefs::PLAYER_SHIP_TOP_SPEED + mBoostSpeed),
            2, NEasing::linear );
    }

    //
    //  DESC: Start moving the camera along with the ship
    //
    void startCameraEasing( int moveDir )
    {
        bool fastCameraEasing = false;

        // During the boss battle, ease faster toward the boss so the ship is
        // at its normal position by the time the boss is in view
        if( mBossBattleActive && (mBossSprite !is null) )
        {
            float bossDeltaX = (mBossSprite.getPos().x + mBuildingsCamera.getPos().x) -
                (mShipSprite.getPos().x + mRunCamera.getPos().x);
            bossDeltaX = WrapDelta( bossDeltaX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            fastCameraEasing = ((moveDir == MOVE_RIGHT) == (bossDeltaX > 0));
        }

        const float cameraEasingSpeed = fastCameraEasing ? NGameDefs::BOSS00_CAMERA_EASING_SPEED : CAMERA_EASING_SPEED;

        mCameraEasingX.init( mCameraEasingX.getValue(),
            (moveDir == MOVE_LEFT) ? -cameraEasingSpeed : cameraEasingSpeed,
            fastCameraEasing ? NGameDefs::BOSS00_CAMERA_EASING_RAMP_SEC : 1, NEasing::linear );
    }

    //
    //  DESC: Fire a shot from the player ship
    //
    void firePlayerShot()
    {
        CNode @shotNode = mPlayerStrategy.create( "player_shot" );
        if( shotNode !is null )
        {
            shotNode.getSprite().prepare( "shoot", mEasingX.getValue() );
            SoundMgr.play( "(run)", "player_gun_1" );
        }
    }

    //
    //  DESC: Boost pressed: go faster (needs a charged bar or a full one)
    //
    void handleBoostActivation()
    {
        if( mLastMoveAction == EAP_DOWN )
        {
            if( mUnlimitedBoost || !mWaitForFullBoost || isBarMax( mBoostBar ) )
            {
                mWaitForFullBoost = false;
                mBoostSpeed = NGameDefs::PLAYER_SHIP_BOOST_TOP_SPEED;

                // Shown with unlimited boost too, but then it stays full
                mBoostBar.setVisible( true );
                easeToCruiseSpeed();
            }
        }
    }

    //
    //  DESC: Boost released
    //
    void handleBoostRelease()
    {
        mBoostSpeed = 0;
        mBoostButtonPress = EAP_UP;

        // During the boss slow-down the brake owns the ship's easing
        if( (mLastMoveAction == EAP_DOWN) && !mBossBrake )
            easeToCruiseSpeed();
    }

    //
    //  DESC: Update the menus, and the world while no menu is up
    //
    void update() override
    {
        MenuMgr.update();

        // Pause the run's looping sounds behind a menu, as the JavaScript game does.
        // PORT: the engine has no script-facing menu transition event carrying the
        // menu pointer, so edge-detecting MenuMgr.isActive() here drives the same
        // pause/resume and crossfade work as JS's EME_MENU_TRANS_IN/OUT handlers.
        const bool menuActive = MenuMgr.isActive();

        // Keep the showing menu's name for the close crossfade check, the
        // equivalent of JS event.arg[1].name on TRANS_OUT
        if( menuActive )
            mActiveMenuName = MenuMgr.getActiveMenu().getName();

        if( menuActive != mMenuWasActive )
        {
            if( menuActive )
            {
                // Crossfade from the game music to the ambient music only if
                // the ambient music is paused, as in JS
                if( Settings.getSoundMusicEnabled() &&
                    SoundMgr.isPaused( "(music)", "LOOP_Synthetic_Humanity" ) )
                {
                    SoundMgr.crossfade( SoundMgr.getChannelSound( "music" ),
                        SoundMgr.getSound( "(music)", "LOOP_Synthetic_Humanity" ), 500, NDefs::ESND_FADE_PAUSE );
                }

                // A release can be missed while paused: drop the fire/shield state
                mShootHeld = false;
                mShieldButtonPress = EAP_UP;
                setShield( false );

                pauseGameTimers();
                SoundMgr.pauseLoopingSounds( "(run)" );
            }
            else
            {
                // Crossfade from the ambient music to the game music only when
                // one of the gameplay menus closed
                if( Settings.getSoundEnabled() && Settings.getSoundMusicEnabled() &&
                    ((mActiveMenuName == "game_start_menu") ||
                     (mActiveMenuName == "pause_menu") ||
                     (mActiveMenuName == "settings_menu") ||
                     (mActiveMenuName == "key_bindings_menu")) )
                {
                    SoundMgr.crossfade( SoundMgr.getSound( "(music)", "LOOP_Synthetic_Humanity" ),
                        SoundMgr.getChannelSound( "music" ), 500, NDefs::ESND_FADE_PAUSE );
                }

                resumeGameTimers();
                SoundMgr.resumeLoopingSounds( "(run)" );
            }

            mMenuWasActive = menuActive;
        }

        if( !menuActive )
        {
            const float elapsed = HighResTimer.getElapsedTime();

            mEasingX.execute();
            mEasingY.execute();
            mCameraEasingX.execute();

            float easingVal = (mEasingX.getValue() + mCameraEasingX.getValue()) * HighResTimer.getTimeScale();

            // Smooth edge brake: the camera easing slides the ship on the screen,
            // so cap its move to a braking curve near the soft limit. The easing
            // itself is left alone.
            const float camEase = mCameraEasingX.getValue();
            if( camEase != 0 )
            {
                const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;
                const float distLeft = (camEase > 0) ? (CAMERA_EASING_SOFT_LIMIT + shipScreenX) : (CAMERA_EASING_SOFT_LIMIT - shipScreenX);
                const float absEase = abs( camEase );

                if( distLeft < (absEase * absEase) / (2 * CAMERA_EASING_BRAKE_ACCEL) )
                {
                    const float brakeEase = sqrt( 2 * CAMERA_EASING_BRAKE_ACCEL * ((distLeft > 0) ? distLeft : 0) );
                    easingVal += (((camEase > 0) ? brakeEase : -brakeEase) - camEase) * HighResTimer.getTimeScale();
                }
            }

            // Boss battle: lock the screen while the boss is in view (only the
            // player ship moves)
            if( handleBossScreenLock() )
                easingVal = 0;

            // Spawn enemies, as the JavaScript game's update() does
            handleEnemySpawn();

            // Rapid Fire: keep firing while the button is held
            if( mRapidFire && mShootHeld && mShipSprite.isCollisionEnabled() )
            {
                mRapidFireTime -= elapsed;
                if( mRapidFireTime <= 0 )
                {
                    mRapidFireTime = NGameDefs::RAPID_FIRE_INTERVAL;
                    firePlayerShot();
                }
            }

            // Spawn and move the train
            handleTrainSpawn( easingVal );

            // Move the clouds
            handleCloudMovement();

            // Move the radar strip with the run camera
            handleRadarMovement( easingVal );

            // Change the music every 5 minutes and the battle time every 3 minutes
            handleMusicChange();
            handleBattleTimeChange();

            // Step the battle time crossfade
            updateBattleTimeTransition();

            // Slow Heal Over Time: a small heal every 2 seconds. At full
            // health the bar goes, as the JavaScript game hides it.
            if( !mSlowHealTimer.isDisabled() && mSlowHealTimer.expired(true) )
            {
                if( mHealthBar.isVisible() )
                {
                    if( isBarMax( mHealthBar ) )
                        mHealthBar.setVisible( false );
                    else
                        mHealthBar.incProgressBarValue( 1.5 );
                }
            }

            // Boost bar: drain while boosting, recharge while the button is up.
            if( !mUnlimitedBoost )
            {
                if( (mBoostSpeed == NGameDefs::PLAYER_SHIP_BOOST_TOP_SPEED) && !isBarMin( mBoostBar ) )
                {
                    mBoostBar.incProgressBarValue( -elapsed );

                    if( isBarMin( mBoostBar ) )
                    {
                        mWaitForFullBoost = true;
                        mBoostSpeed = 0;
                        easeToCruiseSpeed();
                    }
                }
                else if( mBoostButtonPress == EAP_UP )
                {
                    mBoostBar.incProgressBarValue( elapsed * 1.5 );

                    if( isBarMax( mBoostBar ) )
                    {
                        mBoostButtonPress = EAP_IDLE;
                        mBoostBar.setVisible( false );
                    }
                }
            }
            // Unlimited boost: the bar stays full, so hide it once released
            else if( mBoostButtonPress == EAP_UP )
            {
                mBoostButtonPress = EAP_IDLE;
                mBoostBar.setVisible( false );
            }

            // Shield bar: drain while the shield is up, recharge while the button is up
            if( mShieldOn )
            {
                mShieldBar.incProgressBarValue( -elapsed );

                if( isBarMin( mShieldBar ) )
                {
                    mWaitForFullShield = !mShieldOverdrive;
                    setShield( false );
                }
            }
            else if( mShieldButtonPress == EAP_UP )
            {
                mShieldBar.incProgressBarValue( elapsed * NGameDefs::SHIELD_RECHARGE_SPEED * (mShieldOverdrive ? NGameDefs::SHIELD_OVERDRIVE_SCALE : 1) );

                if( isBarMax( mShieldBar ) )
                {
                    mShieldButtonPress = EAP_IDLE;
                    mShieldBar.setVisible( false );
                }
            }

            // Move the cameras with the ship
            mRunCamera.incPos( easingVal );
            mForgroundCamera.incPos( easingVal );
            mBuildingsCamera.incPos( easingVal );
            mBuildingsbackCamera.incPos( easingVal * 0.25 );
            mBuildingsfrontCamera.incPos( easingVal * 0.5 );

            // Loop the static backgrounds
            wrapCameraIfPast( mBuildingsbackCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );
            wrapCameraIfPast( mBuildingsfrontCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );
            wrapCameraIfPast( mForgroundCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );

            // Reset the buildings camera once the wrap-around camera fills the gap
            if( mBuildingsCamera.getPos().x < -6200 )
                mBuildingsCamera.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            else if( mBuildingsCamera.getPos().x > 6300 )
                mBuildingsCamera.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            // Near the wrap point, put the wrap-around camera on the other side's view
            if( mBuildingsCamera.getPos().x < -NGameDefs::ENEMY_WRAP_RENDER_DIST )
                mWrapAroundCamera.setPos( -(mBuildingsCamera.getPos().x + (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2)) );
            else if( mBuildingsCamera.getPos().x > NGameDefs::ENEMY_WRAP_RENDER_DIST )
                mWrapAroundCamera.setPos( -(mBuildingsCamera.getPos().x - (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2)) );

            // Stop the up/down movement at the screen's edges. The rendered
            // (transformed) position is used, as the JavaScript game does.
            const CSize halfSize = Settings.getDeviceSizeHalf();
            const CPoint shipPos = mShipSprite.getTransPos();
            if( ((mMoveDirY == MOVE_UP) && (shipPos.y > (halfSize.h * 0.73))) ||
                ((mMoveDirY == MOVE_DOWN) && (shipPos.y < -(halfSize.h * 0.92))) )
            {
                mMoveDirY = MOVE_NULL;
                mEasingY.init( 0, 0, 0, NEasing::linear, 0, 0, true );
            }

            // Move the ship
            const float timeScale = HighResTimer.getTimeScale();
            mShipSprite.incPos( mEasingX.getValue() * timeScale, mEasingY.getValue() * timeScale );

            // Keep the ship on the screen, in X. Tighter while the boss screen is
            // locked, so the fight keeps the ship in view
            {
                const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;
                const float shipLimitX = halfSize.w - (mBossScreenLock ? float(NGameDefs::BOSS00_SCREEN_LOCK_EDGE) : PLAYER_SCREEN_EDGE);

                if( shipScreenX > shipLimitX )
                    mShipSprite.incPos( shipLimitX - shipScreenX );
                else if( shipScreenX < -shipLimitX )
                    mShipSprite.incPos( -shipLimitX - shipScreenX );
            }

            // Loop the player strategy and the run camera
            if( mShipSprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            {
                for( uint i = 0; i < mPlayerStrategy.getActiveCount(); ++i )
                    mPlayerStrategy.getActiveNode( i ).getObject().incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

                mRunCamera.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
            }
            else if( mShipSprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            {
                for( uint i = 0; i < mPlayerStrategy.getActiveCount(); ++i )
                    mPlayerStrategy.getActiveNode( i ).getObject().incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

                mRunCamera.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
            }

            // Update the strategies
            StrategyMgr.update();
            mUpperHudStrategy.update();
            mLowerHudStrategy.update();
            mEnemyStrategy.update();
            mEnemyShotStrategy.update();
            mPlayerStrategy.update();
        }
    }

    //
    //  DESC: Run the enemy spawn timers, as the JavaScript game's
    //        handleEnemySpawn() does: the swarm-gone Pest timer reset and
    //        Pest spawn timer, then one of wreck00, mini-boss, or health
    //        character. Called near the top of each gameplay frame, before the
    //        player and cameras move.
    //
    void handleEnemySpawn()
    {
        // The swarm is gone (all killed): the Pest spawn timer starts over
        if( mSwarmActive && (countPest01() == 0) )
        {
            mSwarmActive = false;
            mPestSpawnTimer.reset( randomInt( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX ) );
        }

        // Pests, one at a time (enabled from run 2)
        if( mPestSpawnTimer.expired(true) )
        {
            mPestSpawnTimer.reset( randomInt( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX ) );

                // None while a mini-boss or the boss is out, until the run
                // reaches the battle spawn run
                if( ((mPlayerRun >= NGameDefs::PEST_BATTLE_SPAWN_RUN) || (!mBossBattleActive && !isMiniBossActive())) &&
                    (countPests() == 0) )
                {
                    string pestType = (RandomArbitrary( 0, 1 ) < 0.5) ? "pest01_ship" : "pest00_ship";

                    // After a streak of one, the other spawns next
                    if( (pestType == mLastPestType) && (mPestStreakCount >= NGameDefs::MAX_PEST_STREAK) )
                        pestType = (pestType == "pest01_ship") ? "pest00_ship" : "pest01_ship";

                    if( pestType == mLastPestType )
                        mPestStreakCount++;
                    else
                    {
                        mLastPestType = pestType;
                        mPestStreakCount = 1;
                    }

                    if( pestType == "pest01_ship" )
                    {
                        ScriptMgr.call( "(run)", "Run_SpawnPest01Swarm" );
                        mSwarmActive = true;
                    }
                    else
                    {
                        // Its AI positions it above the screen
                        CNode @pestNode = mEnemyStrategy.create( "pest00_ship" );
                        if( pestNode !is null )
                            pestNode.getSprite().setPos( 0, Settings.getDeviceSize().h );
                    }
                }
        }

        // Spawn the wreck00 enemies, above the view: the AI moves them in
        // its first update, after this frame's transform, so the collision
        // check must not see them at 0,0 (the JavaScript game does the same)
        if( mWreck00SpawnTimer.expired(true) )
        {
            if( ((int(mEnemyStrategy.getActiveCount()) - countPests()) < mWreck00Max) &&
                (!mBossBattleActive || ((++mWreck00BossSpawnTick % int(NGameDefs::BOSS00_WRECK00_SPAWN_SLOWDOWN)) == 0)) )
            {
                CNode @wreckNode = mEnemyStrategy.create( "wreck00_ship" );
                if( wreckNode !is null )
                    wreckNode.getSprite().setPos( 0, Settings.getDeviceSize().h );
            }

            if( mWreck00MaxTimer.expired(true) && (mWreck00Max < NGameDefs::MAX_WRECK00) )
                mWreck00Max++;
        }
        // Mini-bosses, one at a time (enabled from run 3). The timer is
        // disabled until its death resets it.
        else if( mMiniBossSpawnTimer.expired(false, true) )
        {
            spawnMiniBoss();
        }
        // The health character spawns from run 3. Like the JavaScript
        // game's timer, it stays expired until a spawn succeeds.
        else if( mHealthSpawnTimer.expired(false, false) )
        {
            if( ScriptMgr.callBool( "(run)", "Run_TrySpawnHealthCharacter" ) )
                mHealthSpawnTimer.disable();
        }
    }

    //
    //  DESC: Boss battle screen lock. Once the boss is in view while it attacks
    //        a building, the screen stops scrolling and only the player ship
    //        moves, until the boss stops attacking or flies off. Returns true
    //        while the screen is locked.
    //
    bool handleBossScreenLock()
    {
        const CSize halfSize = Settings.getDeviceSizeHalf();

        if( mBossBattleActive && (mBossSprite !is null) )
        {
            // Read the boss's vulnerable state directly, as the JavaScript
            // game reads bossSprite.vulnerable
            const bool bossVulnerable = ScriptMgr.callBool( "(run)", "Boss00_IsVulnerable",
                int(mBossSprite.getNode().getUniqueId()) );

            // Boss X on the screen (camera pos is the negated world position)
            float bossScreenX = mBossSprite.getPos().x + mBuildingsCamera.getPos().x;
            bossScreenX = WrapDelta( bossScreenX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            // Coming into view: slow the ship down once, before the lock.
            // Re-armed for each attack and once the boss is off the side
            // of the screen.
            if( !bossVulnerable )
            {
                mBossBrakeDone = false;
            }
            else if( !mBossBrakeDone )
            {
                if( (abs( bossScreenX ) < NGameDefs::BOSS00_BRAKE_START_DIST) &&
                    mBuildingsCamera.inViewY( mBossSprite.getTransPos(), mBossSprite.getNode().getRadius() ) &&
                    startBossBrake( bossScreenX ) )
                {
                    mBossBrakeDone = true;
                }
            }
            else if( abs( bossScreenX ) > (halfSize.w + NGameDefs::BOSS00_SCREEN_LOCK_INSET) )
            {
                mBossBrakeDone = false;
            }

            // Lock while it's over its building attacking, unlock when it stops
            if( !mBossScreenLock )
            {
                if( bossVulnerable &&
                    (abs( bossScreenX ) < (halfSize.w - NGameDefs::BOSS00_SCREEN_LOCK_INSET)) &&
                    mBuildingsCamera.inViewY( mBossSprite.getTransPos(), mBossSprite.getNode().getRadius() ) )
                {
                    mBossScreenLock = true;

                    // The boss can become vulnerable while the ship is already
                    // on top of it (so the entry brake didn't stop it), or
                    // boost can be pressed again after that brake: stop the
                    // ship when the lock starts so the boost can't carry it
                    // through the boss to the far screen edge.
                    if( !mBossBrake && (mEasingX.getValue() != 0) &&
                        (!mBossBrakeDone || (mBoostSpeed != 0)) )
                    {
                        const float shipEase = mEasingX.getValue();
                        const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;
                        const bool towardBoss = (shipEase > 0) ? (bossScreenX >= shipScreenX) :
                                                                 (bossScreenX <= shipScreenX);
                        float stopDist = 0;
                        if( towardBoss )
                        {
                            stopDist = abs( bossScreenX - shipScreenX );
                        }
                        else
                        {
                            // Moving away from the boss toward the screen edge
                            const float limitX = halfSize.w - PLAYER_SCREEN_EDGE;
                            stopDist = (shipEase > 0) ? (limitX - shipScreenX) : (limitX + shipScreenX);
                        }
                        stopShipForBoss( stopDist );
                    }

                    mBossBrakeDone = true;
                }
            }
            else if( !bossVulnerable ||
                (abs( bossScreenX ) > (halfSize.w + NGameDefs::BOSS00_SCREEN_LOCK_INSET)) )
            {
                endBossScreenLock();
            }
        }
        else
        {
            mBossBrakeDone = false;

            if( mBossScreenLock )
                endBossScreenLock();
        }

        // The slow-down finished: give the control back
        if( mBossBrake && mEasingX.isFinished() )
        {
            mBossBrake = false;

            if( mLastMoveAction == EAP_DOWN )
            {
                easeToCruiseSpeed();

                const float dir = -mRunCamera.getPos().x - mShipSprite.getPos().x;
                if( (mLastMoveDirX == MOVE_LEFT) ? (dir > -NGameDefs::CAMERA_EASING_OFFSET) : (dir < NGameDefs::CAMERA_EASING_OFFSET) )
                    startCameraEasing( mLastMoveDirX );
            }
            else
            {
                mCameraEasingX.init( mCameraEasingX.getValue(), 0, 1, NEasing::linear );
            }
        }

        // While locked the cameras don't move, so the ship's own easingX moves
        // it across the screen.
        if( mBossScreenLock )
            handleBossLockEdgeBrake();

        return mBossScreenLock;
    }

    //
    //  DESC: The boss is coming into view: slow the ship down fast (once) if
    //        it flies toward the boss. Returns true when it started the
    //        slow-down.
    //
    bool startBossBrake( float bossScreenX )
    {
        const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;
        const float shipEase = mEasingX.getValue();

        if( shipEase == 0 )
            return false;

        const bool towardBoss = (shipEase > 0) ? (bossScreenX >= shipScreenX) :
                                                 (bossScreenX <= shipScreenX);
        if( !towardBoss )
            return false;

        stopShipForBoss( abs( bossScreenX - shipScreenX ) );
        return true;
    }

    //
    //  DESC: Drop boost and slow the ship's horizontal movement to a stop over
    //        the lock brake time. When closer to the stop point than the
    //        normal brake distance, the slowdown is shortened so the ship
    //        stops there.
    //
    void stopShipForBoss( float stopDist )
    {
        if( mBossBrake )
            return;

        const float shipEase = mEasingX.getValue();
        if( shipEase == 0 )
            return;

        mBoostSpeed = 0;

        const float absEase = abs( shipEase );
        const double timeScale = HighResTimer.getTimeScale();
        if( (stopDist >= 0) && (stopDist <= (absEase * float(timeScale))) )
        {
            mEasingX.init( 0, 0, 0, NEasing::linear );
            mBossBrake = true;
            return;
        }

        float brakeTime = NGameDefs::BOSS00_LOCK_BRAKE_SEC;
        if( stopDist >= 0 )
        {
            // This frame still moves at the current speed; cover the rest of
            // stopDist with the linear slowdown (speed is px per target frame)
            const double elapsed = HighResTimer.getElapsedTime();
            const double targetFrameTime = elapsed / timeScale;
            const float remaining = stopDist - (absEase * float(timeScale));
            const float stopTime = float( (2.0 * remaining * targetFrameTime) / (absEase * 1000.0) );
            if( stopTime < brakeTime )
                brakeTime = stopTime;
        }

        mEasingX.init( shipEase, 0, brakeTime, NEasing::linear );
        mBossBrake = true;
    }

    //
    //  DESC: While the boss screen is locked the cameras don't move, so the
    //        ship's easingX moves it across the screen. Brake it smoothly
    //        toward the normal screen edge limit like the camera easing brake
    //        outside the lock, so it stops there instead of running into the
    //        hard clamp with full speed (which also left the outward speed
    //        stored, holding the ship at the wall when reversing). The locked
    //        hard clamp (BOSS00_SCREEN_LOCK_EDGE) stays as a safety net.
    //
    void handleBossLockEdgeBrake()
    {
        // A boss slow-down already controls the stop (and stops before the boss or at the edge)
        if( mBossBrake )
            return;

        const float shipEase = mEasingX.getValue();
        if( shipEase == 0 )
            return;

        const CSize halfSize = Settings.getDeviceSizeHalf();
        const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;
        const float limitX = halfSize.w - PLAYER_SCREEN_EDGE;

        // Distance left to the limit on the side the ship is moving toward
        const float distLeft = (shipEase > 0) ? (limitX - shipScreenX) : (limitX + shipScreenX);
        const float absEase = abs( shipEase );
        const double timeScale = HighResTimer.getTimeScale();

        // At the limit, or about to pass it this frame: drop the speed, so
        // reversing moves away immediately
        if( distLeft <= (absEase * float(timeScale)) )
        {
            mEasingX.init( 0, 0, 0, NEasing::linear );
            return;
        }

        // Brake when it can't stop in the remaining distance at the normal edge deceleration
        if( distLeft < ((absEase * absEase) / (2 * CAMERA_EASING_BRAKE_ACCEL)) )
        {
            // Linear slowdown to 0 over the time it takes to cover distLeft
            // (speed is px per target frame)
            const double elapsed = HighResTimer.getElapsedTime();
            const double targetFrameTime = elapsed / timeScale;
            const float stopTime = float( (2.0 * distLeft * targetFrameTime) / (absEase * 1000.0) );
            mEasingX.init( shipEase, 0, stopTime, NEasing::linear );
        }
    }

    //
    //  DESC: End the boss screen lock: drop the facing camera easing it ignored,
    //        and slide the ship back like a thrust press does if it's moving
    //
    void endBossScreenLock()
    {
        mBossScreenLock = false;
        mCameraEasingX.clear();

        const float shipScreenX = mShipSprite.getPos().x + mRunCamera.getPos().x;

        if( (mLastMoveDirX == MOVE_LEFT) && (mEasingX.getValue() < 0) && (shipScreenX < NGameDefs::CAMERA_EASING_OFFSET) )
        {
            mMoveDirX = MOVE_LEFT;
            startCameraEasing( MOVE_LEFT );
        }
        else if( (mLastMoveDirX == MOVE_RIGHT) && (mEasingX.getValue() > 0) && (shipScreenX > -NGameDefs::CAMERA_EASING_OFFSET) )
        {
            mMoveDirX = MOVE_RIGHT;
            startCameraEasing( MOVE_RIGHT );
        }
    }

    //
    //  DESC: Wrap a background camera by one wrap distance when it's past the edge
    //
    void wrapCameraIfPast( CCamera @camera, float wrapDist )
    {
        if( camera.getPos().x < -wrapDist )
            camera.incPos( -(wrapDist * 2) );
        else if( camera.getPos().x > wrapDist )
            camera.incPos( wrapDist * 2 );
    }

    //
    //  DESC: Move the two radar cameras to tile the strip, swapping them
    //        when the first goes past the wrap point
    //
    void handleRadarMovement( float easingVal )
    {
        const float radarSpan = NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 * NGameDefs::RADAR_SCALE;

        mRadarCamAry[0].incPos( easingVal * NGameDefs::RADAR_SCALE );

        if( mRadarCamAry[0].getPos().x > -68 )
            mRadarCamAry[1].setPos( -(mRadarCamAry[0].getPos().x - radarSpan) );
        else
            mRadarCamAry[1].setPos( -(mRadarCamAry[0].getPos().x + radarSpan) );

        // This has to be last, or the radar gets out of sync with the run
        if( mRadarCamAry[1].getPos().x > -68 )
        {
            CCamera @swap = mRadarCamAry[0];
            @mRadarCamAry[0] = mRadarCamAry[1];
            @mRadarCamAry[1] = swap;
        }
    }

    //
    //  DESC: Move the clouds across the screen and respawn them at the left
    //
    void handleCloudMovement()
    {
        const float elapsed = HighResTimer.getElapsedTime();
        const float screenHalfW = Settings.getDeviceSizeHalf().w;

        for( int i = 0; i < NGameDefs::MAX_CLOUDS; ++i )
        {
            CSprite @cloud = mClouds[i];
            cloud.incPos( elapsed * mCloudSpeed[i], 0 );

            const float halfW = cloud.getSize().w / 2;
            if( cloud.getPos().x - halfW > screenHalfW )
            {
                cloud.setScale( float(randomInt( 2, 4 )), float(randomInt( 2, 4 )) );
                mCloudSpeed[i] = RandomArbitrary( 0.001, 0.02 );
                cloud.setPos( -((cloud.getSize().w / 2) + screenHalfW),
                    float(randomInt( NGameDefs::CLOUD_MIN_Y, NGameDefs::CLOUD_MAX_Y )) );

                cloud.setRot( 0, 0 );
                if( randomInt( 0, 1 ) != 0 )
                    cloud.setRot( 0, 180 );
            }
        }
    }

    //
    //  DESC: Spawn the train when its timer is up, and move it off screen
    //
    void handleTrainSpawn( float easingVal )
    {
        const float halfWidth = Settings.getDeviceSizeHalf().w;

        if( mTrainSprite !is null )
        {
            mTrainSprite.incPos( (mTrainDir * HighResTimer.getElapsedTime()) + -easingVal );

            if( ((mTrainDir == 1) && ((mTrainSprite.getTransPos().x - mTrainNode.getRadius()) > halfWidth)) ||
                ((mTrainDir == -1) && ((mTrainSprite.getTransPos().x + mTrainNode.getRadius()) < -halfWidth)) )
            {
                StrategyMgr.deactivateStrategy( "_train_" );
                @mTrainStrategy = null;
                @mTrainSprite = null;
                @mTrainNode = null;
                mTrainTimer.reset( randomInt( 10000, 25000 ) );
            }
        }
        else if( mTrainTimer.expired(false, true) )
        {
            CStrategy @train = StrategyMgr.activateStrategy( "_train_" );
            @mTrainStrategy = train;
            @mTrainNode = train.getNode( "train" );
            @mTrainSprite = mTrainNode.getSprite();

            if( randomInt( 0, 1 ) == 0 )
            {
                mTrainDir = -1;
                mTrainSprite.setPos( halfWidth + mTrainNode.getRadius(), -298 );
            }
            else
            {
                mTrainDir = 1;
                mTrainSprite.setPos( -(halfWidth + mTrainNode.getRadius()), -298 );
            }
        }
    }

    //
    //  DESC: Update the run progress and text. The score value is integral,
    //        as all the scoring constants are ints.
    //
    void updateHudProgress( int value )
    {
        if( isBarMax( mHudProgressBar ) )
        {
            mHudProgressBar.setProgressBarValue( 0 );
            mHudProgressBar.setProgressBarMaxValue( mHudProgressBar.getProgressBarMaxValue() + 1 );

            mPlayerRun += value;
            mHudRunFont.createFontString( "Run " + formatInt( mPlayerRun ) );
            SoundMgr.play( "(run)", "run_up" );

            // Enable mini-boss spawns when the earliest run threshold is reached
            if( (mPlayerRun >= NGameDefs::MINI_BOSS_01_RUN_THRESHOLD) && !mAllowMiniBoss )
            {
                mMiniBossSpawnTimer.reset();
                mAllowMiniBoss = true;
            }

            // Enable Pest spawns at their threshold
            if( (mPlayerRun >= NGameDefs::PEST_RUN_THRESHOLD) && mPestSpawnTimer.isDisabled() )
            {
                mPestSpawnTimer.reset();
            }

            // Enable the health character at run 3
            if( (mPlayerRun == NGameDefs::HEALTH_CHAR_THRESHOLD) && mHealthSpawnTimer.isDisabled() )
            {
                mHealthSpawnTimer.reset();
            }

            // Spawn the wrecks faster as the run rises
            if( (mPlayerRun == 5) && (mWreck00SpawnTimer.getInterval() > 2300) )
                mWreck00SpawnTimer.reset( 2250 );
            else if( (mPlayerRun == 10) && (mWreck00SpawnTimer.getInterval() > 2100) )
                mWreck00SpawnTimer.reset( 2000 );
            else if( (mPlayerRun == 20) && (mWreck00SpawnTimer.getInterval() > 1800) )
                mWreck00SpawnTimer.reset( 1750 );
            else if( (mPlayerRun == 40) && (mWreck00SpawnTimer.getInterval() > 1600) )
                mWreck00SpawnTimer.reset( 1500 );
        }

        mHudProgressBar.incProgressBarValue( value );
    }

    //
    //  DESC: Damage the player ship unless the shield took the hit
    //
    void damagePlayer( float amount, bool shieldHit )
    {
        // The player takes no damage in god mode
        if( !mGodMode && !shieldHit )
        {
            mHealthBar.incProgressBarValue( -amount );
            mHealthBar.setVisible( true );
        }
    }

    //
    //  DESC: Show the hit effect, or only the impact sound on the shield
    //
    void playerHitEffect( CSprite @sprite, const string &in soundId, bool shieldHit )
    {
        if( shieldHit )
            SoundMgr.play( "(run)", "player_impact" );
        else
        {
            mShipSprite.prepare( "hit", sprite );
            SoundMgr.play( "(run)", soundId );
        }
    }

    //
    //  DESC: Number of living Pests (not counting one that's dying)
    //
    int countPests()
    {
        int count = 0;

        for( uint i = 0; i < mEnemyStrategy.getActiveCount(); ++i )
        {
            CNode @node = mEnemyStrategy.getActiveNode( i );
            const int id = node.getId();

            if( ((id == NGameDefs::PEST00_SHIP_ID) || (id == NGameDefs::PEST01_SHIP_ID)) && node.getSprite().isCollisionEnabled() )
                count++;
        }

        return count;
    }

    //
    //  DESC: Number of living pest01 swarm members
    //
    int countPest01()
    {
        int count = 0;

        for( uint i = 0; i < mEnemyStrategy.getActiveCount(); ++i )
        {
            CNode @node = mEnemyStrategy.getActiveNode( i );

            if( (node.getId() == NGameDefs::PEST01_SHIP_ID) && node.getSprite().isCollisionEnabled() )
                count++;
        }

        return count;
    }

    //
    //  DESC: Is a mini-boss out?
    //
    bool isMiniBossActive()
    {
        for( uint i = 0; i < mEnemyStrategy.getActiveCount(); ++i )
        {
            const int id = mEnemyStrategy.getActiveNode( i ).getId();

            if( (id == NGameDefs::MINI_BOSS_00_SHIP_ID) || (id == NGameDefs::MINI_BOSS_01_SHIP_ID) )
                return true;
        }

        return false;
    }

    //
    //  DESC: Spawn a mini-boss above the view, one at a time. The type
    //        alternates after a streak, as the JavaScript game does.
    //
    void spawnMiniBoss()
    {
        // Once both mini-bosses have been fought, the boss battle takes the
        // next mini-boss's turn
        if( mFoughtMiniBoss00 && mFoughtMiniBoss01 )
        {
            spawnBoss();
            return;
        }

        string miniBossType = "mini_boss_00_ship";
        if( mPlayerRun >= NGameDefs::MINI_BOSS_00_RUN_THRESHOLD )
        {
            miniBossType = (randomInt( 0, 9 ) < 6) ? "mini_boss_01_ship" : "mini_boss_00_ship";

            if( (miniBossType == mLastMiniBossType) && (mMiniBossStreakCount >= NGameDefs::MAX_MINI_BOSS_STREAK) )
                miniBossType = (miniBossType == "mini_boss_01_ship") ? "mini_boss_00_ship" : "mini_boss_01_ship";
        }

        // Track which ones have been fought since the last boss battle
        if( miniBossType == "mini_boss_00_ship" )
            mFoughtMiniBoss00 = true;
        else
            mFoughtMiniBoss01 = true;

        if( miniBossType == mLastMiniBossType )
            mMiniBossStreakCount++;
        else
        {
            mLastMiniBossType = miniBossType;
            mMiniBossStreakCount = 1;
        }

        float spawnX = mShipSprite.getPos().x + NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST;
        if( spawnX > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
            spawnX -= NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2;

        CNode @node = mEnemyStrategy.create( miniBossType );
        if( node !is null )
        {
            node.getSprite().setPos( spawnX, Settings.getDeviceSize().h + (node.getRadius() / 2) );
            node.getSprite().setRot();

            if( randomInt( 0, 1 ) == 0 )
                node.getSprite().setRot( 0, 180 );
        }
    }

    //
    //  DESC: Spawn the boss above the screen (its AI moves it over a building
    //        far from the player and descends) and start the boss music
    //
    void spawnBoss()
    {
        CNode @node = mEnemyStrategy.create( "boss00_ship" );
        if( node !is null )
        {
            @mBossSprite = node.getSprite();
            mBossSprite.setPos( 0, Settings.getDeviceSize().h );
        }

        startBossMusic();
    }

    //
    //  DESC: Boss battle started: sound the alarm and crossfade to the boss
    //        music
    //
    void startBossMusic()
    {
        if( mBossBattleActive )
            return;

        mBossBattleActive = true;
        SoundMgr.play( "(run)", "boss_battle_start" );
    }

    //
    //  DESC: The boss is defeated: back to the game music and rotation
    //
    void endBossMusic()
    {
        if( mBossBattleActive )
        {
            mBossBattleActive = false;
            SoundMgr.play( "(run)", "boss_battle_end" );

            // Restart the 5 minute rotation so it doesn't swap right after
            mMusicTimer.reset();
        }
    }

    //
    //  DESC: A wreck00 killed while attacking a building saved it: heal the
    //        player and return the bonus points
    //
    int buildingSaveBonus( CSprite @sprite )
    {
        if( !ScriptMgr.callBool( "(run)", "Wreck00_IsShaking", int(sprite.getNode().getUniqueId()) ) )
            return 0;

        if( !isBarMax( mHealthBar ) )
        {
            mHealthBar.incProgressBarValue( NGameDefs::BUILDING_SAVE_HEAL );

            if( isBarMax( mHealthBar ) )
                mHealthBar.setVisible( false );
        }

        return NGameDefs::BUILDING_SAVE_BONUS;
    }

    //
    //  DESC: wreck00 was hit by a player shot or rammed by the player ship
    //
    void wreck00Hit( CSprite @sprite, CSprite @hitBySprite )
    {
        // Execute the scripts that handle being hit
        sprite.prepare( "hit", hitBySprite );

        // Count the hit on the wreck00's data (JS sprite.hitCount) and
        // execute the die script's prepare-time side effects now, as JS does
        const int id = int( sprite.getNode().getUniqueId() );
        const bool hitKills = ScriptMgr.callBool( "(run)", "Wreck00_ApplyHit", id );

        // In passive mode (frame 0), one hit kills
        if( sprite.getCurrentFrame() == 0 )
        {
            sprite.setCollisionEnable( false );
            ScriptMgr.callBool( "(run)", "Wreck00_PrepareDie", id );
            sprite.prepare( "die", hitBySprite );
            updateHudProgress( NGameDefs::WRECK00_SHIP_HIT_VALUE );
        }
        // In aggressive mode (frame 1), takes multiple hits to kill
        else if( hitKills )
        {
            const int saveBonus = buildingSaveBonus( sprite ); // before the die script lets go of the building
            sprite.setCollisionEnable( false );
            ScriptMgr.callBool( "(run)", "Wreck00_PrepareDie", id );
            sprite.prepare( "die", hitBySprite );
            updateHudProgress( (NGameDefs::WRECK00_SHIP_HIT_VALUE * 2) + saveBonus );
        }
    }

    //
    //  DESC: A pest01 swarm member was killed (by a shot or a ram)
    //
    void pest01Killed( CSprite @sprite, CSprite @killerSprite )
    {
        sprite.setCollisionEnable( false );

        // Disturb the swarm and execute the die script's prepare-time side
        // effects now (JS prepareScript die constructor/recycle)
        ScriptMgr.callBool( "(run)", "Pest01_Killed", int(sprite.getNode().getUniqueId()) );

        sprite.prepare( "die", killerSprite );

        updateHudProgress( NGameDefs::PEST01_SHIP_HIT_VALUE +
            ((countPest01() == 0) ? NGameDefs::PEST01_SWARM_BONUS : 0) );
    }

    //
    //  DESC: A collision signal from a shot or an enemy
    //
    void collisionCallBack( CSprite &spriteA, CSprite &spriteB )
    {
        // The shield was hit: handled like a hit on the player ship, except
        // the ship takes no damage and there's no explosion, just the impact
        // sound (the shield is a child of the ship node)
        const bool shieldHit = (spriteB is mShieldSprite);
        CSprite @hitShip = shieldHit ? mShipSprite : spriteB;

        // Player ship was involved in a collision
        if( hitShip.getNode().getId() == NGameDefs::PLAYER_SHIP_ID )
        {
            spriteA.setCollisionEnable( false );

            // A wreck00 projectile hit the ship
            if( spriteA.getNode().getId() == NGameDefs::WRECK00_SHOT_ID )
            {
                // Was the ship hit by an aggressive shot? That takes more damage
                damagePlayer( (spriteA.getCurrentFrame() == 1) ?
                    NGameDefs::WRECK00_AGGRESSIVE_SHOT_DAMAGE : NGameDefs::WRECK00_SHOT_DAMAGE, shieldHit );

                playerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script hides it; its shoot script frees it
                spriteA.prepare( "hit" );
            }
            // A boss00 missile hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::BOSS00_SHOT_ID )
            {
                damagePlayer( NGameDefs::BOSS00_MISSILE_DAMAGE, shieldHit );
                playerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script frees it
                spriteA.prepare( "hit" );
            }
            // The ship collided with a wreck00
            else if( spriteA.getNode().getId() == NGameDefs::WRECK00_SHIP_ID )
            {
                // Re-enable collision for a wreck00 for the aggressive type
                spriteA.setCollisionEnable( true );

                // Each wreck00 has its own short ram cooldown (sprite.ramTime
                // in JS), so one ram counts once without blocking other enemies
                if( ScriptMgr.callBool( "(run)", "Wreck00_TryRam", int(spriteA.getNode().getUniqueId()) ) )
                {
                    damagePlayer( NGameDefs::WRECK00_RAM_DAMAGE, shieldHit );
                    wreck00Hit( spriteA, hitShip );
                    playerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // A mine dropped by mini_boss_00 hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::MINI_BOSS_00_MINE_ID )
            {
                damagePlayer( NGameDefs::MINI_BOSS_00_MINE_DAMAGE, shieldHit );
                playerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script hides it; its drop script frees it
                spriteA.prepare( "hit" );
            }
            // A pest00 missile hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::PEST00_SHOT_ID )
            {
                damagePlayer( NGameDefs::PEST00_MISSILE_DAMAGE, shieldHit );
                playerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script hides it; its flight script frees it
                spriteA.prepare( "hit" );
            }
            // The ship collided with a pest00
            else if( spriteA.getNode().getId() == NGameDefs::PEST00_SHIP_ID )
            {
                // Keep pest00 collidable (the top of this branch disabled it)
                spriteA.setCollisionEnable( true );

                // Its own short ram cooldown, like wreck00, so one ram counts once
                if( ScriptMgr.callBool( "(run)", "Pest00_TryRam", int(spriteA.getNode().getUniqueId()) ) )
                {
                    // A ram only damages the player ship, never pest00
                    damagePlayer( NGameDefs::PEST00_RAM_DAMAGE, shieldHit );
                    playerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // A pest01 bolt hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::PEST01_SHOT_ID )
            {
                damagePlayer( NGameDefs::PEST01_SHOT_DAMAGE, shieldHit );
                playerHitEffect( spriteA, "player_hit", shieldHit );

                spriteA.prepare( "hit" );
            }
            // The ship collided with a pest01 swarm member: it disturbs the
            // swarm and the member dies
            else if( spriteA.getNode().getId() == NGameDefs::PEST01_SHIP_ID )
            {
                damagePlayer( NGameDefs::PEST01_RAM_DAMAGE, shieldHit );
                playerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );

                pest01Killed( spriteA, hitShip );
            }
            // The ship collided with mini_boss_00 or mini_boss_01
            else if( (spriteA.getNode().getId() == NGameDefs::MINI_BOSS_00_SHIP_ID) ||
                     (spriteA.getNode().getId() == NGameDefs::MINI_BOSS_01_SHIP_ID) )
            {
                spriteA.setCollisionEnable( true );

                if( mCollisionTimer.expired(true) )
                {
                    damagePlayer( NGameDefs::MINI_BOSS_RAM_DAMAGE, shieldHit );
                    playerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // The ship collided with the boss
            else if( spriteA.getNode().getId() == NGameDefs::BOSS00_SHIP_ID )
            {
                // Keep the boss collidable (the top of this branch disabled it)
                spriteA.setCollisionEnable( true );

                if( mCollisionTimer.expired(true) )
                {
                    damagePlayer( NGameDefs::BOSS00_RAM_DAMAGE, shieldHit );
                    playerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // The player picked up the health character
            else if( spriteA.getNode().getId() == NGameDefs::HEALTH_CHARACTER )
            {
                // Recycle this character and its own help marker, release
                // its building lock (JS's specific recycle)
                ScriptMgr.callBool( "(run)", "HealthCharacter_Pickup",
                    int( spriteA.getNode().getUniqueId() ) );
                SoundMgr.play( "(run)", "exclamation_male_b" );

                mHealthSpawnTimer.reset();

                if( !isBarMax( mHealthBar ) )
                {
                    mHealthBar.incProgressBarValue( NGameDefs::HEALTH_CHARACTER_HEAL );

                    if( isBarMax( mHealthBar ) )
                        mHealthBar.setVisible( false );
                }
            }

            // The player dies from the above hit or collision
            if( isBarMin( mHealthBar ) && mShipSprite.isCollisionEnabled() )
            {
                mShipSprite.setCollisionEnable( false );
                mHealthBar.setVisible( false );
                mBoostBar.setVisible( false );
                mShieldBar.setVisible( false );
                mFireTailSprite.setVisible( false );
                SoundMgr.pause( "(run)", "player_thrust" );
                mShipSprite.prepare( "die" );
            }
        }
        // A player shot hit a wreck00
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::WRECK00_SHIP_ID) )
        {
            // Stop any more collision detection for the shot
            spriteA.setCollisionEnable( false );

            // Re-enable collision for a wreck00 for the aggressive type
            spriteB.setCollisionEnable( true );

            wreck00Hit( spriteB, spriteA );

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit a pest00
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::PEST00_SHIP_ID) )
        {
            // Stop any more collision detection for the shot
            spriteA.setCollisionEnable( false );

            // Execute the script that handles being hit (the explosion)
            spriteB.prepare( "hit", spriteA );

            // While spinning the hit slows the spin; enough stop it, one hit
            // from death. Otherwise count hits until it dies.
            if( ScriptMgr.callBool( "(run)", "Pest00_ApplyShotHit", int(spriteB.getNode().getUniqueId()) ) )
            {
                const int id = int( spriteB.getNode().getUniqueId() );
                spriteB.setCollisionEnable( false );
                ScriptMgr.callBool( "(run)", "Pest00_PrepareDie", id );
                spriteB.prepare( "die", spriteA );
                updateHudProgress( NGameDefs::PEST00_SHIP_HIT_VALUE );

                // The spawn timer for the next pest00 starts when this one dies
                mPestSpawnTimer.reset( randomInt( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX ) );
            }

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit a pest01 swarm member
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::PEST01_SHIP_ID) )
        {
            // Stop any more collision detection for the shot
            spriteA.setCollisionEnable( false );

            // Execute the script that handles being hit (the explosion)
            spriteB.prepare( "hit", spriteA );

            pest01Killed( spriteB, spriteA );

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit mini_boss_00
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::MINI_BOSS_00_SHIP_ID) )
        {
            spriteA.setCollisionEnable( false );

            spriteB.prepare( "hit", spriteA );

            if( ScriptMgr.callBool( "(run)", "MiniBoss00_ApplyShotHit", int(spriteB.getNode().getUniqueId()) ) )
            {
                spriteB.setCollisionEnable( false );
                spriteB.prepare( "die" );

                updateHudProgress( NGameDefs::MINI_BOSS_00_SHIP_HIT_VALUE );
                SoundMgr.play( "(run)", "mini_boss_00_descend_to_crash" );
                SoundMgr.fadeTo( "(run)", "mini_boss_00_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

                mMiniBossSpawnTimer.reset();
            }

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit mini_boss_01
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::MINI_BOSS_01_SHIP_ID) )
        {
            spriteA.setCollisionEnable( false );

            spriteB.prepare( "hit", spriteA );

            if( ScriptMgr.callBool( "(run)", "MiniBoss01_ApplyShotHit", int(spriteB.getNode().getUniqueId()) ) )
            {
                const int id = int( spriteB.getNode().getUniqueId() );
                spriteB.setCollisionEnable( false );
                ScriptMgr.callBool( "(run)", "MiniBoss01_PrepareDie", id );
                spriteB.prepare( "die" );

                updateHudProgress( NGameDefs::MINI_BOSS_01_SHIP_HIT_VALUE );
                SoundMgr.fadeTo( "(run)", "mini_boss_01_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

                mMiniBossSpawnTimer.reset();
            }

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit the boss
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::BOSS00_SHIP_ID) )
        {
            // Stop any more collision detection for the shot
            spriteA.setCollisionEnable( false );

            // The boss only takes damage while attacking a building (hit bar active)
            if( ScriptMgr.callBool( "(run)", "Boss00_IsVulnerable", int(spriteB.getNode().getUniqueId()) ) )
            {
                // Explosion + hide the player shot
                spriteB.prepare( "hit", spriteA );
                SoundMgr.play( "(run)", "enemy_explosion" );

                // Drain the hit bar; depleted interrupts the attack and costs
                // a health point (returns true when health is depleted)
                if( ScriptMgr.callBool( "(run)", "Boss00_ApplyShotHit", int(spriteB.getNode().getUniqueId()) ) )
                {
                    const int id = int( spriteB.getNode().getUniqueId() );
                    spriteB.setCollisionEnable( false );
                    ScriptMgr.callBool( "(run)", "Boss00_PrepareDie", id );
                    spriteB.prepare( "die" );
                    updateHudProgress( NGameDefs::BOSS00_SHIP_HIT_VALUE );
                }
            }
        }
        // A player shot hit the health character
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::HEALTH_CHARACTER) )
        {
            // Stop any more collision detection for the shot and the health character
            spriteA.setCollisionEnable( false );
            spriteB.setCollisionEnable( false );

            // Release its lock on the building now
            ScriptMgr.callBool( "(run)", "HealthCharacter_ClearTarget",
                int( spriteB.getNode().getUniqueId() ) );

            // PORT: JS HealthCharacter_Hit's constructor/recycle creates the
            // explosion and hides the shot immediately when prepared, while
            // its execute recycles the specific health character and its help
            // marker on the next update. Do the prepare-time part here so the
            // timing matches; the queued hit script does the recycle.
            CNode @explodeNode = mEnemyStrategy.create( "explode" );
            if( explodeNode !is null )
                explodeNode.getSprite().prepare( "explode", spriteA, spriteB );

            if( spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID )
                spriteA.setVisible( false );

            spriteB.prepare( "hit", spriteA );

            SoundMgr.play( "(run)", "scream_male_b" );
            SoundMgr.play( "(run)", "gore_splat" );

            mHealthSpawnTimer.reset();
        }
    }

    //
    //  DESC: Restart the run after the game over menu's Ok: reload the
    //        run's strategies, init them again, apply the menu's picks.
    //        runRestartFade() closes the game over menu, opens the game
    //        start menu, and fades back in after this returns.
    //
    void restartGame()
    {
        // Stop all the run sounds so the pause menu doesn't resume them.
        // Re-prime the thrust loop (the ship movement resumes/pauses it).
        SoundMgr.stopGroup( "(run)" );
        SoundMgr.play( "(run)", "player_thrust", true );
        SoundMgr.pause( "(run)", "player_thrust" );

        // Back to the rotation's track (a game over in a boss battle leaves
        // the boss music current)
        resetMusicChannel();

        // Clear the (run) group's AI state and groups at the JS cleanup point
        scriptCleanupCallback.call();

        // Let go of the handles, then reload the run's five strategies in
        // the JavaScript game's -reloadrun- order
        releaseLevelHandles();
        StrategyMgr.deleteStrategyLst( {"_buildings_", "_enemy_", "_enemy_shot_", "_player_ship_", "_train_"} );

        StrategyLoader.loadGroup( "-reloadrun-" );

        // Reactivate strategies and acquire their handles
        initLevel( true );

        // Move the buildings into the active list so the AI script tree has
        // access to the sprites. PORT: strategy.update() runs the queued
        // activation that JavaScript's addToActiveList() does.
        mBuildingsStrategy.update();

        // Init the player ship
        initPlayerShip();

        // Activate the new ship node now: the game start menu is up during
        // the reload fade, so RunState.update() won't update the player ship
        // strategy until the menu closes (PORT equivalent of addToActiveList)
        mPlayerStrategy.update();

        // Init misc objects and transient state
        resetLevelState();

        StrategyMgr.sort();

        // The cameras go back to their XML positions for the fresh run
        initCameras();

        // Reset movement and easings (resetLevelState() also resets the
        // movement and boost fields; these mirror the JS restart callback)
        mMoveDirX = MOVE_NULL;
        mMoveDirY = MOVE_NULL;
        mLastMoveDirX = MOVE_NULL;
        mLastMoveAction = EAP_IDLE;

        mEasingX.clear();
        mEasingY.clear();
        mCameraEasingX.clear();

        // Reset the HUD text and progress
        initHud();

        // Apply the game over menu's picks to the new run
        setupRewards();

        // Clear the last device used so that the button on the start game menu
        // is active by default
        ActionMgr.resetLastUsedDevice();
    }

    //
    //  DESC: Set the game start menu's default messages and show it
    //
    void displayGameStartMenu()
    {
        uiControl @boldFontMsg = MenuMgr.getMenu( "game_start_menu" ).getControl( "bold_font_msg" );
        uiControl @regFontMsg = MenuMgr.getMenu( "game_start_menu" ).getControl( "reg_font_msg" );

        boldFontMsg.createFontString( NGameDefs::GAME_START_MENU_DEFAULT_MSG );
        regFontMsg.createFontString( NGameDefs::GAME_START_MENU_DEFAULT_MSG );

        MenuMgr.transitionMenu( "game_start_tree" );
    }

    //
    //  DESC: Apply the game over menu's feature pick
    //
    void setupRewards()
    {
        const int featureIndex = MenuMgr.getMenu( "game_over_menu" ).getControl( "feature_btn_lst" ).getActiveIndex();
        const int battleTimeIndex = MenuMgr.getMenu( "game_over_menu" ).getControl( "battle_time_btn_lst" ).getActiveIndex();

        mUnlimitedBoost = mGodMode;
        mRapidFire = false;
        mShieldOverdrive = false;

        // JS sets slowHealTimer = null in initMiscObjects and creates a new
        // Timer only when Heal Over Time is picked; keep it disabled otherwise
        mSlowHealTimer.disable();

        if( featureIndex == NGameDefs::REWARD_FEATURE_UNLIMITED_BOOST )
        {
            mUnlimitedBoost = true;
        }
        else if( featureIndex == NGameDefs::REWARD_FEATURE_DOUBLE_HEALTH )
        {
            mHealthBar.setProgressBarMaxValue( NGameDefs::DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            mHealthBar.setProgressBarValue( NGameDefs::DEFAULT_SHIP_PROGRESS_BAR_VALUE * 2 );
            mHealthBar.setScale( 0.6, 0.5 );
        }
        else if( featureIndex == NGameDefs::REWARD_FEATURE_HEAL_OVER_TIME )
        {
            mSlowHealTimer.reset( 2000 );
            mSlowHealTimer.resume();
        }
        else if( featureIndex == NGameDefs::REWARD_FEATURE_RAPID_FIRE )
        {
            mRapidFire = true;
        }
        else if( featureIndex == NGameDefs::REWARD_FEATURE_SHIELD_OVERDRIVE )
        {
            mShieldOverdrive = true;
            mShieldBar.setProgressBarMaxValue( NGameDefs::DEFAULT_SHIP_SHIELD_BAR_VALUE * NGameDefs::SHIELD_OVERDRIVE_SCALE );
            mShieldBar.setProgressBarValue( NGameDefs::DEFAULT_SHIP_SHIELD_BAR_VALUE * NGameDefs::SHIELD_OVERDRIVE_SCALE );
        }

        setBattleTime( battleTimeIndex );
    }

    //
    //  DESC: Get the HUD background/frame color for a battle time index
    //
    CColor getHudBkColor( int index )
    {
        if( index == 1 )
            return CColor( 114, 114, 216, 1 );
        if( index == 2 )
            return CColor( 255, 190, 163, 1 );
        return CColor( 0, 150, 255, 1 );
    }

    CColor getHudFrameColor( int index )
    {
        if( index == 1 )
            return CColor( 56, 56, 108, 1 );
        if( index == 2 )
            return CColor( 125, 83, 94, 1 );
        return CColor( 48, 97, 153, 1 );
    }

    //
    //  DESC: Set the HUD colors from a background color and a frame/font color
    //
    void setHudColors( CColor &in bkColor, CColor &in frameColor )
    {
        mLowerHudStrategy.getNode( "hud_background" ).getSprite().setColor( bkColor );
        mLowerHudStrategy.getNode( "hud_frame" ).getSprite().setColor( frameColor );
        mUpperHudStrategy.getNode( "hud_screen_frame" ).getSprite().setColor( frameColor );
        mUpperHudStrategy.getNode( "run_background" ).getSprite().setColor( bkColor );
        mUpperHudStrategy.getNode( "run_frame" ).getSprite().setColor( frameColor );
        mHudRunFont.setColor( frameColor );
    }

    //
    //  DESC: Set the battle time (day, night, dawn) immediately: every
    //        environment sprite's frame variant and alpha, and the HUD colors
    //
    void setBattleTime( int index = 0 )
    {
        int colorIndex = index;
        if( (colorIndex < 0) || (colorIndex >= 3) )
            colorIndex = 0;

        mBattleTimeIndex = colorIndex;
        setEnvironmentFrameAndAlpha( colorIndex, 1 );

        CColor bkColor = getHudBkColor( colorIndex );
        CColor frameColor = getHudFrameColor( colorIndex );
        setHudColors( bkColor, frameColor );
    }

    //
    //  DESC: Set the frame and alpha of every environment sprite (background,
    //        clouds, city layers, foreground and train) for a crossfade pass
    //
    void setEnvironmentFrameAndAlpha( int frameIndex, float alpha )
    {
        setStrategyFrame( StrategyMgr.getStrategy( "_background_" ), frameIndex, alpha );
        setStrategyFrame( StrategyMgr.getStrategy( "_buildingsback_" ), frameIndex, alpha );
        setStrategyFrame( StrategyMgr.getStrategy( "_buildingsfront_" ), frameIndex, alpha );
        setStrategyFrame( StrategyMgr.getStrategy( "_buildings_" ), frameIndex, alpha );
        setStrategyFrame( StrategyMgr.getStrategy( "_forground_" ), frameIndex, alpha );

        // Set the train's frame and alpha directly like the JavaScript game,
        // even while the reloaded train strategy is inactive
        CNode @trainNode = StrategyMgr.getStrategy( "_train_" ).getNode( "train" );
        if( trainNode !is null )
        {
            CSprite @trainSprite = trainNode.getSprite();
            if( trainSprite !is null )
            {
                trainSprite.setFrame( uint(frameIndex) );
                trainSprite.setAlpha( alpha, true );
            }
        }
    }

    //
    //  DESC: Start crossfading to the next battle time (the new theme fades in
    //        over the current one)
    //
    void startBattleTimeTransition( int nextIndex )
    {
        mBattleTimeFromIndex = mBattleTimeIndex;
        mBattleTimeToIndex = nextIndex;
        mBattleTimeFadeElapsed = 0;
        mBattleTimeFadeAlpha = 0;
        mBattleTimeTransitioning = true;
        setBattleTimeHudLerp( 0 );
    }

    //
    //  DESC: Step the battle time crossfade (menus pause it)
    //
    void updateBattleTimeTransition()
    {
        if( !mBattleTimeTransitioning )
            return;

        mBattleTimeFadeElapsed += HighResTimer.getElapsedTime();

        const float t = mBattleTimeFadeElapsed / BATTLE_TIME_CROSSFADE_MS;
        if( t >= 1 )
        {
            mBattleTimeTransitioning = false;
            mBattleTimeFadeElapsed = 0;
            mBattleTimeFadeAlpha = 1;
            setBattleTime( mBattleTimeToIndex );
            return;
        }

        // Smooth ease
        mBattleTimeFadeAlpha = t * t * (3 - 2 * t);
        setBattleTimeHudLerp( mBattleTimeFadeAlpha );
    }

    //
    //  DESC: Interpolate the HUD colors from the old battle time to the new one
    //
    void setBattleTimeHudLerp( float t )
    {
        CColor fromBk = getHudBkColor( mBattleTimeFromIndex );
        CColor toBk = getHudBkColor( mBattleTimeToIndex );
        mHudBkColorLerp = CColor(
            fromBk.r + (toBk.r - fromBk.r) * t,
            fromBk.g + (toBk.g - fromBk.g) * t,
            fromBk.b + (toBk.b - fromBk.b) * t,
            fromBk.a + (toBk.a - fromBk.a) * t );

        CColor fromFrame = getHudFrameColor( mBattleTimeFromIndex );
        CColor toFrame = getHudFrameColor( mBattleTimeToIndex );
        mHudFrameColorLerp = CColor(
            fromFrame.r + (toFrame.r - fromFrame.r) * t,
            fromFrame.g + (toFrame.g - fromFrame.g) * t,
            fromFrame.b + (toFrame.b - fromFrame.b) * t,
            fromFrame.a + (toFrame.a - fromFrame.a) * t );

        setHudColors( mHudBkColorLerp, mHudFrameColorLerp );
    }

    //
    //  DESC: Render the environment layers (background, city layers, foreground
    //        and train), including the wrap-around copies near the wrap point
    //
    void renderEnvironment()
    {
        StrategyMgr.render();

        // The wrap-around camera fills the gap at the world's edge
        const float buildingsX = mBuildingsCamera.getPos().x;

        if( (buildingsX < NGameDefs::BUILDINGS_WRAP_RENDER_MIN) || (buildingsX > NGameDefs::BUILDINGS_WRAP_RENDER_MAX) )
        {
            mBuildingsStrategy.render( mWrapAroundCamera );
            mForgroundStrategy.render( mForgroundCamera );

            if( mTrainStrategy !is null )
                mTrainStrategy.render( mTrainCamera );
        }
    }

    //
    //  DESC: Set every sprite of a strategy to a frame variant and alpha
    //
    void setStrategyFrame( CStrategy @strategy, int frame, float alpha )
    {
        // As in JS, set the variant on every active node unconditionally. All
        // the world-strategy sprites have the three frame variants (day/night/
        // dawn), so the engine's unchecked texture index is always in range.
        for( uint i = 0; i < strategy.getActiveCount(); ++i )
        {
            CSprite @sprite = strategy.getActiveNode( i ).getSprite();
            if( sprite !is null )
            {
                sprite.setFrame( uint(frame) );
                sprite.setAlpha( alpha, true );
            }
        }
    }

    //
    //  DESC: Transform the menus, cameras, then the strategies
    //
    void transform() override
    {
        MenuMgr.transform();
        CameraMgr.transform();

        StrategyMgr.transform();
        mUpperHudStrategy.transform();
        mLowerHudStrategy.transform();
        mEnemyStrategy.transform();
        mEnemyShotStrategy.transform();
        mPlayerStrategy.transform();
    }

    //
    //  DESC: Draw the world, the extra wrap passes, the player, the radar
    //        strip, the upper HUD, and the menus
    //
    void render() override
    {
        if( mBattleTimeTransitioning )
        {
            // Crossfade: draw the old environment theme, then the new one fading in over it
            setEnvironmentFrameAndAlpha( mBattleTimeFromIndex, 1 );
            renderEnvironment();
            setEnvironmentFrameAndAlpha( mBattleTimeToIndex, mBattleTimeFadeAlpha );
            renderEnvironment();
            setEnvironmentFrameAndAlpha( mBattleTimeFromIndex, 1 );
        }
        else
        {
            renderEnvironment();
        }

        // The enemies across the wrap point, in a wider band than the buildings
        const float buildingsX = mBuildingsCamera.getPos().x;
        if( (buildingsX < -NGameDefs::ENEMY_WRAP_RENDER_DIST) || (buildingsX > NGameDefs::ENEMY_WRAP_RENDER_DIST) )
        {
            mEnemyStrategy.render( mWrapAroundCamera );
            mEnemyShotStrategy.render( mWrapAroundCamera );
        }

        mEnemyStrategy.render();
        mEnemyShotStrategy.render();
        mPlayerStrategy.render();
        mLowerHudStrategy.render();

        // The radar strip: the top of the screen, in design space. It starts
        // 3 pixels above the top so the radar scene clears the strip's line.
        // PORT: JS sets a backing-buffer pixel viewport of viewH*0.09 high
        // by viewH*RADAR_SCALE; the Vulkan engine takes a design-space rect,
        // matching the radar cameras' 1280x66 projection in camera.lst.
        Device.setViewport( 0, 0, 1280, 66 );
        if( mBattleTimeTransitioning )
        {
            // Crossfade the radar's buildings with the main scene
            setStrategyFrame( mBuildingsStrategy, mBattleTimeFromIndex, 1 );
            mBuildingsStrategy.render( mRadarCamera1 );
            mBuildingsStrategy.render( mRadarCamera2 );
            setStrategyFrame( mBuildingsStrategy, mBattleTimeToIndex, mBattleTimeFadeAlpha );
            mBuildingsStrategy.render( mRadarCamera1 );
            mBuildingsStrategy.render( mRadarCamera2 );
            setStrategyFrame( mBuildingsStrategy, mBattleTimeFromIndex, 1 );
        }
        else
        {
            mBuildingsStrategy.render( mRadarCamera1 );
            mBuildingsStrategy.render( mRadarCamera2 );
        }

        mEnemyStrategy.render( mRadarCamera1 );
        mEnemyShotStrategy.render( mRadarCamera1 );
        mPlayerStrategy.render( mRadarCamera1 );
        mEnemyStrategy.render( mRadarCamera2 );
        mEnemyShotStrategy.render( mRadarCamera2 );
        mPlayerStrategy.render( mRadarCamera2 );
        Device.clearViewport();

        mUpperHudStrategy.render();

        MenuMgr.render();
    }
};

//
//  DESC: The engine's collision signal: route it to the run state
//
void runCollisionCallback( CSprite &spriteA, CSprite &spriteB )
{
    if( gRunState !is null )
        gRunState.collisionCallBack( spriteA, spriteB );
}

//
//  DESC: Fade out after a restart is picked, reset the run, and fade in
//
void runRestartFade()
{
    ScreenFade( 1, 0, 500, NStateDefs::ESE_GAME_RELOAD );

    // Fade out complete. PORT: the coroutine runs the synchronous reload
    // inline rather than waiting on the ESE_FADE_OUT_COMPLETE event handled
    // by the JavaScript game; the event still carries ESE_GAME_RELOAD.
    if( gRunState !is null )
        gRunState.restartGame();

    // Close the game over menu (left up during the reload) and open the
    // game start menu for the new run
    MenuMgr.transitionMenu( "game_over_tree" );

    if( gRunState !is null )
        gRunState.displayGameStartMenu();

    ScreenFade( 0, 1, 500, NStateDefs::ESE_GAME_RELOAD );
}

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void loadRunAssets()
{
    // Load all of the textures and meshes in these groups
    ObjectDataMgr.loadGroupLst( {"(run)", "(menu)"} );

    // Create the run's strategies and their nodes
    StrategyLoader.loadGroup( "-run-" );
}
