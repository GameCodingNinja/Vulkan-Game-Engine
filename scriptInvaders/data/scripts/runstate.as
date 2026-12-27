
//
//  FILE:  runstate.as
//  DESC:  CRunState class. Runs the level: the scrolling world, the
//         player ship, the HUD, and the radar strip.
//

// Movement directions, as the JavaScript engine numbers them
const int MOVE_NULL = -1;
const int MOVE_LEFT = 0;
const int MOVE_RIGHT = 1;
const int MOVE_UP = 2;
const int MOVE_DOWN = 3;

const float CAMERA_EASING_SPEED = 10;
// Camera easing brake, as the JavaScript game: px from the screen center
const float CAMERA_EASING_SOFT_LIMIT = 400;
const float CAMERA_EASING_BRAKE_DIST = 120;
const float CAMERA_EASING_BRAKE_ACCEL = (CAMERA_EASING_SPEED * CAMERA_EASING_SPEED) / (2 * CAMERA_EASING_BRAKE_DIST);
const float PLAYER_SCREEN_EDGE = 90;

// The game's collision signal callback needs the state
CRunState @gRunState = null;

final class CRunState : iGameState
{
    // World: clouds, their speeds, and the scroll of the background cameras
    array<CSprite @> mClouds;
    array<float> mCloudSpeed;

    // The strategies the manager runs, and the ones the state runs itself
    CStrategy @mPlayerStrategy;
    CStrategy @mEnemyStrategy;
    CStrategy @mEnemyShotStrategy;
    CStrategy @mUpperHudStrategy;
    CStrategy @mLowerHudStrategy;
    CStrategy @mBuildingsStrategy;
    CStrategy @mBuildingsbackStrategy;
    CStrategy @mBuildingsfrontStrategy;
    CStrategy @mForgroundStrategy;
    array<CCamera @> mRadarCamAry;

    // The player ship's nodes and controls
    CSprite @mShipSprite;
    CObject @mShipObject;
    CSprite @mFireTailSprite;
    CSprite @mShieldSprite;
    uiControl @mHealthBar;
    uiControl @mBoostBar;
    uiControl @mShieldBar;
    uiControl @mHudProgressBar;
    CSprite @mHudLevelFont;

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
    bool mBoostButtonDown = false;
    bool mShieldButtonDown = false;
    bool mWaitForFullBoost = false;
    bool mWaitForFullShield = false;
    bool mShieldOn = false;

    // The fire tail animation
    int mFireTailFrame = 0;
    float mFireTailTime = 0;
    bool mFireTailPaused = true;

    // The train
    float mTrainTimer = 0;
    int mTrainDir = 0;
    CSprite @mTrainSprite;
    CNode @mTrainNode;

    // The level's progress
    int mPlayerLevel = 1;

    // Wreck00 respawn: its countdown and interval, and how many may be out
    float mWreck00SpawnTimer = 2500;
    float mWreck00SpawnInterval = 2500;
    int mWreck00Max = NGameDefs::MIN_WRECK00;
    float mWreck00MaxTimer = 20000;
    bool mPlayerDead = false;

    // Each wreck's last ram time, by unique node id (the JavaScript game
    // keeps ramTime on the sprite)
    array<uint> mRamIds;
    array<float> mRamTimes;
    float mRamClock = 0;

    // Mini-bosses: their spawn timer, the type rotation, and the hits each
    // one takes (which grows per kill)
    float mMiniBossSpawnTimer = 0;
    float mMiniBossSpawnInterval = 0;
    bool mMiniBossSpawnTimerEnabled = false;
    bool mAllowMiniBoss = false;
    string mLastMiniBossType;
    int mMiniBossStreakCount = 0;
    bool mFoughtMiniBoss00 = false;
    bool mFoughtMiniBoss01 = false;
    int mMiniBoss00ShipHitCount = NGameDefs::MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT;
    int mMiniBoss01ShipHitCount = NGameDefs::MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT;

    // The shared mini-boss/boss ram cooldown
    float mBossRamTimer = 0;

    // Hits on each mini-boss, by unique node id
    array<uint> mMiniBossHitIds;
    array<int> mMiniBossHitCounts;

    // Pests: one shared spawn timer, the type rotation, and the swarm state
    float mPestSpawnTimer = 0;
    bool mPestSpawnTimerEnabled = false;
    string mLastPestType;
    int mPestStreakCount = 0;
    bool mSwarmActive = false;

    // Boss battle: the boss out, its mirrored vulnerable state (it's set in
    // the (run) scripts), the screen lock and brake. Its ram cooldown is the
    // shared mBossRamTimer above.
    CSprite @mBossSprite = null;
    bool mBossBattleActive = false;
    bool mBossVulnerable = false;
    bool mBossScreenLock = false;
    bool mBossBrake = false;
    bool mBossBrakeDone = false;
    int mWreck00BossSpawnTick = 0;

    // The health character's spawn timer (enabled from level 3)
    float mHealthSpawnTimer = 0;
    bool mHealthSpawnTimerEnabled = false;

    // The music rotation: its tracks, the current one, and its change timer
    array<string> mMusicAry;
    int mMusicCounter = 0;
    float mMusicTimer = 0;

    // Cached action ids
    int mLeftId = 0;
    int mRightId = 0;
    int mUpId = 0;
    int mDownId = 0;
    int mShootId = 0;
    int mBoostId = 0;
    int mShieldId = 0;

    // Was a menu up last frame (to pause and resume the looping sounds)
    bool mMenuWasActive = false;

    // The game over menu's picks: rewards and battle time
    // Developer switch: the player takes no damage and has unlimited boost
    bool mGodMode = false;
    bool mUnlimitedBoost = mGodMode;
    bool mRapidFire = false;
    bool mShieldOverdrive = false;
    bool mShootHeld = false;
    float mRapidFireTime = 0;
    float mSlowHealTimer = 0;

    //
    //  DESC: Set up the level and open the game start menu over it
    //
    void init() override
    {
        @gRunState = this;

        InitLevel();
        InitMusic();
        ResetLevelState();

        // Register the AI scripts and load the enemy AI trees (on the main
        // thread, in the (run) script group where the AI classes live)
        Spawn( "Run_RegisterAndLoadAI", "(run)" );

        // The collision signal routes hits to the state
        SetCollisionSignal( @Run_CollisionCallback );

        // Cache the action ids once
        mLeftId = ActionMgr.getActionId( "left" );
        mRightId = ActionMgr.getActionId( "right" );
        mUpId = ActionMgr.getActionId( "up" );
        mDownId = ActionMgr.getActionId( "down" );
        mShootId = ActionMgr.getActionId( "shoot" );
        mBoostId = ActionMgr.getActionId( "boost" );
        mShieldId = ActionMgr.getActionId( "shield" );

        // One update moves the new nodes into the active lists, so they show
        // behind the pause menu while the strategy updates are paused
        StrategyMgr.update();
        mPlayerStrategy.update();
        mUpperHudStrategy.update();
        mLowerHudStrategy.update();
        mEnemyStrategy.update();

        // The modal trees are ready; the level starts behind the game start menu
        MenuMgr.activateTree( "pause_tree" );
        MenuMgr.activateTree( "game_start_tree" );
        MenuMgr.activateTree( "game_over_tree" );
        MenuMgr.transitionMenu( "game_start_tree" );
        MenuMgr.allow();

        // Fade in from the startup screen's black
        Spawn( "State_FadeIn" );
    }

    //
    //  DESC: Set up the level's cameras, strategies, player, HUD, and
    //        clouds from the loaded (run) group
    //  PARAM: bool reload - the world strategies are still active (a restart),
    //         so only the reloaded buildings need activating
    //
    void InitLevel( bool reload = false )
    {
        // The cameras go back to their XML positions for a fresh start
        CameraMgr.reset();
        CameraMgr.clearTransList();
        CameraMgr.addToTransList( "levelCamera" );
        CameraMgr.addToTransList( "buildingsCamera" );
        CameraMgr.addToTransList( "buildingsbackCamera" );
        CameraMgr.addToTransList( "buildingsfrontCamera" );
        CameraMgr.addToTransList( "forgroundCamera" );
        CameraMgr.addToTransList( "wrapAroundCamera" );
        CameraMgr.addToTransList( "radarCamera1" );
        CameraMgr.addToTransList( "radarCamera2" );
        CameraMgr.addToTransList( "trainCamera" );

        if( reload )
            StrategyMgr.activateStrategy( "_buildings_" );
        else
            StrategyMgr.activateStrategyLst( {"_background_", "_buildingsback_", "_buildingsfront_", "_buildings_", "_forground_"} );

        @mPlayerStrategy = StrategyMgr.getStrategy( "_player_ship_" );
        @mEnemyStrategy = StrategyMgr.getStrategy( "_enemy_" );
        @mEnemyShotStrategy = StrategyMgr.getStrategy( "_enemy_shot_" );
        @mUpperHudStrategy = StrategyMgr.getStrategy( "_upper_hud_" );
        @mLowerHudStrategy = StrategyMgr.getStrategy( "_lower_hud_" );
        @mBuildingsStrategy = StrategyMgr.getStrategy( "_buildings_" );
        @mBuildingsbackStrategy = StrategyMgr.getStrategy( "_buildingsback_" );
        @mBuildingsfrontStrategy = StrategyMgr.getStrategy( "_buildingsfront_" );
        @mForgroundStrategy = StrategyMgr.getStrategy( "_forground_" );

        mRadarCamAry.insertLast( CameraMgr.get( "radarCamera1" ) );
        mRadarCamAry.insertLast( CameraMgr.get( "radarCamera2" ) );

        InitClouds();
        InitPlayerShip();
        InitHud();
    }

    //
    //  DESC: Reset the level's timers and transient state for a new run
    //
    void ResetLevelState()
    {
        mTrainTimer = RandomArbitrary( 10000, 25000 );
        mWreck00SpawnTimer = 2500;
        mWreck00SpawnInterval = 2500;
        mWreck00Max = NGameDefs::MIN_WRECK00;
        mWreck00MaxTimer = 20000;

        mRamIds.resize( 0 );
        mRamTimes.resize( 0 );
        mRamClock = 0;

        mMiniBossSpawnInterval = RandomArbitrary( 30000, 130000 );
        mMiniBossSpawnTimer = mMiniBossSpawnInterval;
        mMiniBossSpawnTimerEnabled = false;
        mAllowMiniBoss = false;
        mLastMiniBossType = "";
        mMiniBossStreakCount = 0;
        mFoughtMiniBoss00 = false;
        mFoughtMiniBoss01 = false;
        mMiniBoss00ShipHitCount = NGameDefs::MINI_BOSS_00_INITIAL_SHIP_HIT_COUNT;
        mMiniBoss01ShipHitCount = NGameDefs::MINI_BOSS_01_INITIAL_SHIP_HIT_COUNT;
        mBossRamTimer = 0;
        mMiniBossHitIds.resize( 0 );
        mMiniBossHitCounts.resize( 0 );

        mPestSpawnTimer = RandomArbitrary( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX );
        mPestSpawnTimerEnabled = false;
        mLastPestType = "";
        mPestStreakCount = 0;
        mSwarmActive = false;

        @mBossSprite = null;
        mBossBattleActive = false;
        mBossVulnerable = false;
        mBossScreenLock = false;
        mBossBrake = false;
        mBossBrakeDone = false;
        mBossRamTimer = 0;
        mWreck00BossSpawnTick = 0;

        mHealthSpawnTimer = 0;
        mHealthSpawnTimerEnabled = false;

        mMusicTimer = 300000;

        mPlayerDead = false;
        mShootHeld = false;
        mRapidFireTime = 0;
        mSlowHealTimer = 0;
        mFireTailFrame = 0;
        mFireTailTime = 0;
        mFireTailPaused = true;

        mMoveDirX = MOVE_NULL;
        mMoveDirY = MOVE_NULL;
        mLastMoveDirX = MOVE_NULL;
        mLastMoveAction = EAP_IDLE;

        mBoostSpeed = 0;
        mBoostButtonDown = false;
        mShieldButtonDown = false;
        mWaitForFullBoost = false;
        mWaitForFullShield = false;

        // The game start menu is up, so the first update doesn't crossfade
        mMenuWasActive = true;
    }

    //
    //  DESC: Let go of every handle into the level's strategies, before
    //        they are deleted or the managers go
    //
    void ReleaseLevelHandles()
    {
        mClouds.resize( 0 );
        mCloudSpeed.resize( 0 );
        mRadarCamAry.resize( 0 );

        @mPlayerStrategy = null;
        @mEnemyStrategy = null;
        @mEnemyShotStrategy = null;
        @mUpperHudStrategy = null;
        @mLowerHudStrategy = null;
        @mBuildingsStrategy = null;
        @mBuildingsbackStrategy = null;
        @mBuildingsfrontStrategy = null;
        @mForgroundStrategy = null;

        @mShipSprite = null;
        @mShipObject = null;
        @mFireTailSprite = null;
        @mShieldSprite = null;
        @mHealthBar = null;
        @mBoostBar = null;
        @mShieldBar = null;
        @mHudProgressBar = null;
        @mHudLevelFont = null;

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

        ReleaseLevelHandles();
    }

    //
    //  DESC: Place the clouds at random, as the JavaScript level does
    //
    void InitClouds()
    {
        CStrategy @background = StrategyMgr.getStrategy( "_background_" );

        for( int i = 0; i < 8; ++i )
        {
            CSprite @sprite = background.getNode( "cloud_" + i ).getSprite();

            sprite.setPos( RandomArbitrary( -640, 640 ), RandomArbitrary( -150, 300 ) );
            sprite.setScale( RandomArbitrary( 2, 4 ), RandomArbitrary( 2, 4 ) );
            if( RandomArbitrary( 0, 2 ) >= 1 )
                sprite.setRot( 0, 180 );

            mClouds.insertLast( sprite );
            mCloudSpeed.insertLast( RandomArbitrary( 0.001, 0.02 ) );
        }
    }

    //
    //  DESC: Get the player ship's nodes and set its bars up
    //
    void InitPlayerShip()
    {
        CNode @shipNode = mPlayerStrategy.getNode( "player_ship" );
        @mShipSprite = shipNode.getSprite();
        @mShipObject = shipNode.findChild( "playerShip_object" ).getObject();
        @mFireTailSprite = shipNode.findChild( "player_fire_tail" ).getSprite();
        @mShieldSprite = shipNode.findChild( "player_shield" ).getSprite();
        @mHealthBar = shipNode.findChild( "UIProgressBar" ).getControl();
        @mBoostBar = shipNode.findChild( "UIBoostBar" ).getControl();
        @mShieldBar = shipNode.findChild( "UIShieldBar" ).getControl();

        mHealthBar.setProgressBarMaxValue( NGameDefs::PLAYER_HEALTH_MAX );
        mHealthBar.setProgressBarValue( NGameDefs::PLAYER_HEALTH_MAX );

        mBoostBar.setProgressBarMaxValue( NGameDefs::PLAYER_BOOST_MAX );
        mBoostBar.setProgressBarValue( NGameDefs::PLAYER_BOOST_MAX );

        mShieldBar.setProgressBarMaxValue( NGameDefs::PLAYER_SHIELD_MAX );
        mShieldBar.setProgressBarValue( NGameDefs::PLAYER_SHIELD_MAX );

        mShipObject.setRot();
        mShipSprite.setPos();
        mShipSprite.setRot();
        mShipSprite.setCollisionEnable( true );

        mHealthBar.setVisible( false );
        mBoostBar.setVisible( false );
        SetShield( false );
        mShieldBar.setVisible( false );
        mFireTailSprite.setVisible( false );

        mEasingX.init( 0, 0, 0.25, NEasing::linear );
        mEasingY.init( 0, 0, 0.25, NEasing::linear );
        mCameraEasingX.init( 0, 0, 0.25, NEasing::linear );
    }

    //
    //  DESC: Set up the level text and progress bar
    //
    void InitHud()
    {
        @mHudProgressBar = mUpperHudStrategy.getNode( "level_progress_bar" ).getControl();
        @mHudLevelFont = mUpperHudStrategy.getNode( "level_font" ).getSprite();

        mHudProgressBar.setProgressBarMaxValue( 10 );
        mHudProgressBar.setProgressBarValue( 0 );

        mPlayerLevel = 1;
        mHudLevelFont.createFontString( "Level 1" );

    }

    //
    //  DESC: Shuffle the music rotation and make its first track the
    //        music channel's (it plays when the game start menu closes)
    //
    void InitMusic()
    {
        array<int> order = { 0, 1, 2 };
        ShuffleIntArray( order );

        mMusicAry.resize( 0 );
        for( uint i = 0; i < order.length(); ++i )
            mMusicAry.insertLast( "LOOP_Techno_in_Space_" + formatInt( order[i] ) );

        mMusicCounter = 0;

        ResetMusicChannel();
    }

    //
    //  DESC: Point the music channel at the rotation's current track
    //        without playing it (it starts when the game start menu closes)
    //
    void ResetMusicChannel()
    {
        mMusicTimer = 300000;

        SoundMgr.setChannelSound( "music", SoundMgr.getSound( "(music)", GetRotationMusic() ) );
        SoundMgr.clearChannelMemory( "music" );
    }

    //
    //  DESC: The rotation's current track
    //
    string GetRotationMusic()
    {
        return mMusicAry[mMusicCounter];
    }

    //
    //  DESC: Change the music every 5 minutes (not during the boss battle)
    //
    void HandleMusicChange()
    {
        mMusicTimer -= HighResTimer.getElapsedTime();
        if( (mMusicTimer <= 0) && !mBossBattleActive )
        {
            mMusicTimer = 300000;
            mMusicCounter = (mMusicCounter + 1) % int(mMusicAry.length());
            SoundMgr.playOnChannel( "music", SoundMgr.getSound( "(music)", GetRotationMusic() ), 500, NDefs::ESND_FADE_STOP );
        }
    }

    //
    //  DESC: Is a progress bar at its min or max
    //
    bool IsBarMin( uiControl @bar )
    {
        return bar.getProgressBarValue() <= bar.getProgressBarMinValue();
    }

    bool IsBarMax( uiControl @bar )
    {
        return bar.getProgressBarValue() >= bar.getProgressBarMaxValue();
    }

    //
    //  DESC: Turn the shield on or off. The ship can't be hit while it's
    //        up, so its collision mask is cleared and only the shield's
    //        (which has the same mask) collides.
    //
    void SetShield( bool on )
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

        if( event.type == NGameDefs::EGE_ENEMY_KILLED )
        {
            UpdateHudProgress( (event.getCode() > 0) ? event.getCode() : 1 );
        }
        else if( event.type == NGameDefs::EGE_BUILDING_SAVED )
        {
            // A wreck00 killed while attacking a building saved it
            if( !IsBarMax( mHealthBar ) )
            {
                mHealthBar.incProgressBarValue( NGameDefs::BUILDING_SAVE_HEAL );

                if( IsBarMax( mHealthBar ) )
                    mHealthBar.setVisible( false );
                else
                    mHealthBar.setVisible( true );
            }

            UpdateHudProgress( NGameDefs::BUILDING_SAVE_BONUS );
        }
        else if( event.type == NGameDefs::EGE_BUILDING_DESTROYED )
        {
            // The last building fell: the same path as the player's death
            if( event.getCode() == 0 )
                DispatchEvent( NStateDefs::ESE_SHOW_GAME_OVER_MENU );
        }
        else if( event.type == NGameDefs::EGE_HEALTH_SPAWNED )
        {
            mHealthSpawnTimerEnabled = false;
        }
        else if( event.type == NGameDefs::EGE_PEST_KILLED )
        {
            UpdateHudProgress( (event.getCode() > 0) ? event.getCode() : 1 );

            // The next Pest's spawn timer starts when a pest00 or the last pest01 in a swarm dies
            mPestSpawnTimer = RandomArbitrary( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX );
        }
        else if( event.type == NGameDefs::EGE_BOSS_DEFEATED )
        {
            EndBossMusic();
            @mBossSprite = null;

            // Mini-boss spawns come back; both have to be fought again
            mMiniBossSpawnTimer = mMiniBossSpawnInterval;
            mMiniBossSpawnTimerEnabled = true;
            mFoughtMiniBoss00 = false;
            mFoughtMiniBoss01 = false;
        }
        else if( event.type == NGameDefs::EGE_BOSS_VULNERABLE )
        {
            // The boss scripts set it; the screen lock reads it
            mBossVulnerable = (event.getCode() != 0);
        }
        else if( event.type == NStateDefs::ESE_SHOW_GAME_OVER_MENU )
        {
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
        else if( event.type == NGameDefs::EGE_RESTART )
        {
            // The game over menu's Ok was picked
            Spawn( "Run_RestartFade" );
        }
        // Gameplay input. Releases are checked even while a menu is up so
        // the ship doesn't keep moving after it closes.
        else if( !mPlayerDead )
        {
            if( ActionMgr.wasAction( event, mShootId, EAP_UP ) )
                mShootHeld = false;

            if( ActionMgr.wasAction( event, mShootId, EAP_DOWN ) && !MenuMgr.isActive() )
            {
                FirePlayerShot();

                // Rapid fire keeps firing while the button is held (see update())
                mShootHeld = true;
                mRapidFireTime = NGameDefs::RAPID_FIRE_INTERVAL;
            }

            if( ActionMgr.wasAction( event, mBoostId, EAP_UP ) )
                HandleBoostRelease();

            if( ActionMgr.wasAction( event, mShieldId, EAP_UP ) )
            {
                mShieldButtonDown = false;
                SetShield( false );
            }

            HandleShipMovement( event );

            if( ActionMgr.wasAction( event, mBoostId, EAP_DOWN ) && !MenuMgr.isActive() && !mBossBrake )
            {
                mBoostButtonDown = true;
                HandleBoostActivation();
            }

            if( ActionMgr.wasAction( event, mShieldId, EAP_DOWN ) && !MenuMgr.isActive() )
            {
                mShieldButtonDown = true;

                // Needs some charge, so an empty bar doesn't flash the shield
                if( !IsBarMin( mShieldBar ) && (!mWaitForFullShield || IsBarMax( mShieldBar )) )
                {
                    mWaitForFullShield = false;
                    SetShield( true );
                }
            }
        }
    }

    //
    //  DESC: The press state of an action in an event, as the JavaScript
    //        engine's wasAction() returns it
    //
    EActionPress GetActionPress( const CEvent &in event, int actionId )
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
    void HandleShipMovement( const CEvent &in event )
    {
        const int dir = int(-mPlayerStrategy.getCamera().getPos().x - mShipSprite.getPos().x);

        for( int i = 0; i < 4; ++i )
        {
            const int actionId = (i == MOVE_LEFT) ? mLeftId : (i == MOVE_RIGHT) ? mRightId : (i == MOVE_UP) ? mUpId : mDownId;
            const EActionPress actionResult = GetActionPress( event, actionId );

            // While a menu is up only the releases are handled
            if( actionResult == EAP_DOWN && MenuMgr.isActive() )
                continue;

            if( actionResult != EAP_IDLE )
            {
                if( i < 2 )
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
                        mFireTailPaused = false;
                        SoundMgr.resume( "(run)", "player_thrust" );

                        // Ignored during the boss slow-down (applied when it ends)
                        if( !mBossBrake )
                        {
                            EaseToCruiseSpeed();

                            // Don't ease the camera any more in this direction past a point
                            if( (i == MOVE_LEFT) ? (dir > -NGameDefs::CAMERA_EASING_OFFSET) : (dir < NGameDefs::CAMERA_EASING_OFFSET) )
                                StartCameraEasing( i );
                        }
                    }
                    else
                    {
                        mFireTailSprite.setVisible( false );
                        mFireTailPaused = true;
                        SoundMgr.pause( "(run)", "player_thrust" );

                        // Ignored during the boss slow-down (applied when it ends)
                        if( !mBossBrake )
                        {
                            mEasingX.init( mEasingX.getValue(), 0, 3, NEasing::linear );
                            mCameraEasingX.init( mCameraEasingX.getValue(), 0, 1, NEasing::linear );
                            mBoostSpeed = 0;
                        }
                    }

                    if( mBoostButtonDown && !mBossBrake )
                        HandleBoostActivation();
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
    void EaseToCruiseSpeed()
    {
        mEasingX.init( mEasingX.getValue(),
            ((mLastMoveDirX == MOVE_LEFT) ? -1 : 1) * (NGameDefs::PLAYER_SHIP_SPEED + mBoostSpeed),
            2, NEasing::linear );
    }

    //
    //  DESC: Start moving the camera along with the ship
    //
    void StartCameraEasing( int moveDir )
    {
        bool fastCameraEasing = false;

        // During the boss battle, ease faster toward the boss so the ship is
        // at its normal position by the time the boss is in view
        if( mBossBattleActive && (mBossSprite !is null) )
        {
            CCamera @buildingsCamera = CameraMgr.get( "buildingsCamera" );
            CCamera @levelCamera = CameraMgr.get( "levelCamera" );

            float bossDeltaX = (mBossSprite.getPos().x + buildingsCamera.getPos().x) -
                (mShipSprite.getPos().x + levelCamera.getPos().x);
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
    void FirePlayerShot()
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
    void HandleBoostActivation()
    {
        if( mLastMoveAction == EAP_DOWN )
        {
            if( !mWaitForFullBoost || IsBarMax( mBoostBar ) )
            {
                mWaitForFullBoost = false;
                mBoostSpeed = NGameDefs::PLAYER_SHIP_BOOST_SPEED;
                mBoostBar.setVisible( true );
                EaseToCruiseSpeed();
            }
        }
    }

    //
    //  DESC: Boost released
    //
    void HandleBoostRelease()
    {
        mBoostSpeed = 0;
        mBoostButtonDown = false;

        // During the boss slow-down the brake owns the ship's easing
        if( (mLastMoveAction == EAP_DOWN) && !mBossBrake )
            EaseToCruiseSpeed();
    }

    //
    //  DESC: Update the menus, and the world while no menu is up
    //
    void update() override
    {
        MenuMgr.update();

        // Pause the level's looping sounds behind a menu, as the JavaScript game does
        const bool menuActive = MenuMgr.isActive();
        if( menuActive != mMenuWasActive )
        {
            if( menuActive )
            {
                SoundMgr.pauseLoopingSounds( "(run)" );

                // Crossfade from the game music to the ambient music
                if( Settings.getSoundEnabled() && Settings.getSoundMusicEnabled() )
                    SoundMgr.crossfade( SoundMgr.getChannelSound( "music" ),
                        SoundMgr.getSound( "(music)", "LOOP_Synthetic_Humanity" ), 500, NDefs::ESND_FADE_PAUSE );
            }
            else
            {
                SoundMgr.resumeLoopingSounds( "(run)" );

                // Crossfade from the ambient music to the game music
                if( Settings.getSoundEnabled() && Settings.getSoundMusicEnabled() )
                    SoundMgr.crossfade( SoundMgr.getSound( "(music)", "LOOP_Synthetic_Humanity" ),
                        SoundMgr.getChannelSound( "music" ), 500, NDefs::ESND_FADE_PAUSE );
            }

            mMenuWasActive = menuActive;
        }

        if( !menuActive )
        {
            // Spawn enemies before the player and cameras move, as the
            // JavaScript game's update() does
            HandleEnemySpawn();

            const float easingVal = UpdatePlayer();

            StrategyMgr.update();
            mUpperHudStrategy.update();
            mLowerHudStrategy.update();
            mEnemyStrategy.update();
            mEnemyShotStrategy.update();
            mPlayerStrategy.update();

            MoveClouds();
            HandleTrain( easingVal );

            mRamClock += HighResTimer.getElapsedTime();
            mBossRamTimer -= HighResTimer.getElapsedTime();

            HandleMusicChange();

            // Rapid Fire: keep firing while the button is held
            if( mRapidFire && mShootHeld && mShipSprite.isCollisionEnabled() )
            {
                mRapidFireTime -= HighResTimer.getElapsedTime();
                if( mRapidFireTime <= 0 )
                {
                    mRapidFireTime = NGameDefs::RAPID_FIRE_INTERVAL;
                    FirePlayerShot();
                }
            }

            // Slow Heal Over Time: a small heal every 2 seconds. At full
            // health the bar goes, as the JavaScript game hides it.
            if( mSlowHealTimer > 0 )
            {
                mSlowHealTimer -= HighResTimer.getElapsedTime();
                if( mSlowHealTimer <= 0 )
                {
                    mSlowHealTimer = 2000;

                    if( mHealthBar.isVisible() )
                    {
                        if( IsBarMax( mHealthBar ) )
                            mHealthBar.setVisible( false );
                        else
                            mHealthBar.incProgressBarValue( 1.5 );
                    }
                }
            }
        }
    }

    //
    //  DESC: The player's movement, cameras, boost and shield bars, and
    //        wrap. Returns the final world/camera scroll delta.
    //
    float UpdatePlayer()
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
            const float shipScreenX = mShipSprite.getPos().x + CameraMgr.get( "levelCamera" ).getPos().x;
            const float distLeft = (camEase > 0) ? (CAMERA_EASING_SOFT_LIMIT + shipScreenX) : (CAMERA_EASING_SOFT_LIMIT - shipScreenX);
            const float absEase = abs( camEase );

            if( distLeft < (absEase * absEase) / (2 * CAMERA_EASING_BRAKE_ACCEL) )
            {
                const float brakeEase = sqrt( 2 * CAMERA_EASING_BRAKE_ACCEL * ((distLeft > 0) ? distLeft : 0) );
                easingVal += (((camEase > 0) ? brakeEase : -brakeEase) - camEase) * HighResTimer.getTimeScale();
            }
        }

        // Boost bar: drain while boosting, recharge while the button is up.
        // Stop at full, as the JavaScript game's EAP_IDLE press state does.
        if( !mUnlimitedBoost && (mBoostSpeed == NGameDefs::PLAYER_SHIP_BOOST_SPEED) && !IsBarMin( mBoostBar ) )
        {
            mBoostBar.incProgressBarValue( -elapsed );

            if( IsBarMin( mBoostBar ) )
            {
                mWaitForFullBoost = true;
                mBoostSpeed = 0;
                EaseToCruiseSpeed();
            }
        }
        else if( !mBoostButtonDown && !IsBarMax( mBoostBar ) )
        {
            mBoostBar.incProgressBarValue( elapsed * 1.5 );

            if( IsBarMax( mBoostBar ) )
                mBoostBar.setVisible( false );
        }
        // Unlimited boost: the bar stays full, so hide it once released
        else if( mUnlimitedBoost && !mBoostButtonDown && mBoostBar.isVisible() )
        {
            mBoostBar.setVisible( false );
        }

        // Shield bar: drain while the shield is up, recharge while the button is up
        if( mShieldOn )
        {
            mShieldBar.incProgressBarValue( -elapsed );

            if( IsBarMin( mShieldBar ) )
            {
                mWaitForFullShield = !mShieldOverdrive;
                SetShield( false );
            }
        }
        else if( !mShieldButtonDown && !IsBarMax( mShieldBar ) )
        {
            mShieldBar.incProgressBarValue( elapsed * NGameDefs::SHIELD_RECHARGE_SPEED * (mShieldOverdrive ? NGameDefs::SHIELD_OVERDRIVE_SCALE : 1) );

            if( IsBarMax( mShieldBar ) )
                mShieldBar.setVisible( false );
        }

        // The fire tail cycles while the ship thrusts
        if( !mFireTailPaused )
        {
            mFireTailTime -= elapsed;
            if( mFireTailTime < 0 )
            {
                mFireTailTime = 1000.0 / 24;
                mFireTailFrame = (mFireTailFrame + 1) % int(mFireTailSprite.getFrameCount());
                mFireTailSprite.setFrame( uint(mFireTailFrame) );
            }
        }

        // Boss battle: lock the screen while the boss is in view (only the
        // player ship moves)
        if( HandleBossScreenLock() )
            easingVal = 0;

        // Move the cameras with the ship
        CCamera @levelCamera = CameraMgr.get( "levelCamera" );
        CCamera @buildingsCamera = CameraMgr.get( "buildingsCamera" );
        CCamera @buildingsbackCamera = CameraMgr.get( "buildingsbackCamera" );
        CCamera @buildingsfrontCamera = CameraMgr.get( "buildingsfrontCamera" );
        CCamera @forgroundCamera = CameraMgr.get( "forgroundCamera" );
        CCamera @wrapAroundCamera = CameraMgr.get( "wrapAroundCamera" );

        levelCamera.incPos( easingVal );
        forgroundCamera.incPos( easingVal );
        buildingsCamera.incPos( easingVal );
        buildingsbackCamera.incPos( easingVal * 0.25 );
        buildingsfrontCamera.incPos( easingVal * 0.5 );

        // Loop the static backgrounds
        WrapCameraIfPast( buildingsbackCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );
        WrapCameraIfPast( buildingsfrontCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );
        WrapCameraIfPast( forgroundCamera, NGameDefs::LOOPING_BKG_WRAP_DIST );

        // Reset the buildings camera once the wrap-around camera fills the gap
        if( buildingsCamera.getPos().x < -6200 )
            buildingsCamera.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
        else if( buildingsCamera.getPos().x > 6300 )
            buildingsCamera.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

        // Near the wrap point, put the wrap-around camera on the other side's view
        if( buildingsCamera.getPos().x < -4500 )
            wrapAroundCamera.setPos( -(buildingsCamera.getPos().x + (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2)) );
        else if( buildingsCamera.getPos().x > 4500 )
            wrapAroundCamera.setPos( -(buildingsCamera.getPos().x - (NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2)) );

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
            const float shipScreenX = mShipSprite.getPos().x + levelCamera.getPos().x;
            const float shipLimitX = halfSize.w - (mBossScreenLock ? float(NGameDefs::BOSS00_SCREEN_LOCK_EDGE) : PLAYER_SCREEN_EDGE);

            if( shipScreenX > shipLimitX )
                mShipSprite.incPos( shipLimitX - shipScreenX );
            else if( shipScreenX < -shipLimitX )
                mShipSprite.incPos( -shipLimitX - shipScreenX );
        }

        // Loop the player strategy and the level camera
        if( mShipSprite.getPos().x < -NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
        {
            for( uint i = 0; i < mPlayerStrategy.getActiveCount(); ++i )
                mPlayerStrategy.getActiveNode( i ).getObject().incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            levelCamera.incPos( NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );
        }
        else if( mShipSprite.getPos().x > NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST )
        {
            for( uint i = 0; i < mPlayerStrategy.getActiveCount(); ++i )
                mPlayerStrategy.getActiveNode( i ).getObject().incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );

            levelCamera.incPos( -(NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2) );
        }

        // The radar strip follows the level camera, at RADAR_SCALE
        HandleRadar( easingVal );

        return easingVal;
    }

    //
    //  DESC: Run the enemy spawn timers, as the JavaScript game's
    //        handleEnemySpawn() does: the swarm-gone Pest timer reset and
    //        Pest spawn timer, then one of wreck00, mini-boss, or health
    //        character. Called near the top of each gameplay frame, before the
    //        player and cameras move.
    //
    void HandleEnemySpawn()
    {
        const float elapsed = HighResTimer.getElapsedTime();

        // The swarm is gone (all killed): the Pest spawn timer starts over
        if( mSwarmActive && (CountPest01() == 0) )
        {
            mSwarmActive = false;
            mPestSpawnTimer = RandomArbitrary( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX );
        }

        // Pests, one at a time (enabled from level 2)
        if( mPestSpawnTimerEnabled )
        {
            mPestSpawnTimer -= elapsed;
            if( mPestSpawnTimer <= 0 )
            {
                mPestSpawnTimer = RandomArbitrary( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX );

                // None while a mini-boss or the boss is out, until the level
                // reaches the battle spawn level
                if( ((mPlayerLevel >= NGameDefs::PEST_BATTLE_SPAWN_LEVEL) || (!mBossBattleActive && !IsMiniBossActive())) &&
                    (CountPests() == 0) )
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
                        mSwarmActive = true;
                        Spawn( "Run_SpawnPest01Swarm", "(run)" );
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
        }

        // The spawn timers count down every frame, as the JavaScript game's
        // Timer objects keep wall time while they aren't checked
        mWreck00SpawnTimer -= elapsed;
        mWreck00MaxTimer -= elapsed;
        if( mMiniBossSpawnTimerEnabled )
            mMiniBossSpawnTimer -= elapsed;
        if( mHealthSpawnTimerEnabled )
            mHealthSpawnTimer -= elapsed;

        // Spawn the wreck00 enemies, above the view: the AI moves them in
        // its first update, after this frame's transform, so the collision
        // check must not see them at 0,0 (the JavaScript game does the same)
        if( mWreck00SpawnTimer <= 0 )
        {
            mWreck00SpawnTimer = mWreck00SpawnInterval;

            if( ((int(mEnemyStrategy.getActiveCount()) - CountPests()) < mWreck00Max) &&
                (!mBossBattleActive || ((++mWreck00BossSpawnTick % int(NGameDefs::BOSS00_WRECK00_SPAWN_SLOWDOWN)) == 0)) )
            {
                CNode @wreckNode = mEnemyStrategy.create( "wreck00_ship" );
                if( wreckNode !is null )
                    wreckNode.getSprite().setPos( 0, Settings.getDeviceSize().h );
            }

            // More wrecks allowed over time, up to the cap. The timer runs
            // every frame like the JavaScript game's; it's only checked and
            // reset here, on a spawn tick.
            if( mWreck00MaxTimer <= 0 )
            {
                mWreck00MaxTimer = 20000;

                if( mWreck00Max < NGameDefs::MAX_WRECK00 )
                    mWreck00Max++;
            }
        }
        // Mini-bosses, one at a time (enabled from level 3). The timer is
        // disabled until its death resets it.
        else if( mMiniBossSpawnTimerEnabled && (mMiniBossSpawnTimer <= 0) )
        {
            SpawnMiniBoss();
        }
        // The health character spawns from level 3. Like the JavaScript
        // game's timer, it stays expired until a spawn succeeds.
        else if( mHealthSpawnTimerEnabled && (mHealthSpawnTimer <= 0) )
        {
            Spawn( "Run_TrySpawnHealthCharacter", "(run)" );
        }
    }

    //
    //  DESC: Boss battle screen lock. Once the boss is in view while it attacks
    //        a building, the screen stops scrolling and only the player ship
    //        moves, until the boss stops attacking or flies off. Returns true
    //        while the screen is locked.
    //
    bool HandleBossScreenLock()
    {
        CCamera @buildingsCamera = CameraMgr.get( "buildingsCamera" );
        CCamera @levelCamera = CameraMgr.get( "levelCamera" );
        const CSize halfSize = Settings.getDeviceSizeHalf();

        if( mBossBattleActive && (mBossSprite !is null) )
        {
            // Boss X on the screen (camera pos is the negated world position)
            float bossScreenX = mBossSprite.getPos().x + buildingsCamera.getPos().x;
            bossScreenX = WrapDelta( bossScreenX, NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 );

            // Coming into view: slow the ship down once, before the lock
            if( !mBossBrakeDone )
            {
                if( mBossVulnerable &&
                    (abs( bossScreenX ) < NGameDefs::BOSS00_BRAKE_START_DIST) &&
                    buildingsCamera.inViewY( mBossSprite.getTransPos(), mBossSprite.getNode().getRadius() ) )
                {
                    mBossBrakeDone = true;
                    StartBossBrake( bossScreenX );
                }
            }
            else if( abs( bossScreenX ) > (halfSize.w + NGameDefs::BOSS00_SCREEN_LOCK_INSET) )
            {
                mBossBrakeDone = false;
            }

            // Lock while it's over its building attacking, unlock when it stops
            if( !mBossScreenLock )
            {
                mBossScreenLock = mBossVulnerable &&
                    (abs( bossScreenX ) < (halfSize.w - NGameDefs::BOSS00_SCREEN_LOCK_INSET)) &&
                    buildingsCamera.inViewY( mBossSprite.getTransPos(), mBossSprite.getNode().getRadius() );
            }
            else if( !mBossVulnerable ||
                (abs( bossScreenX ) > (halfSize.w + NGameDefs::BOSS00_SCREEN_LOCK_INSET)) )
            {
                EndBossScreenLock();
            }
        }
        else
        {
            mBossBrakeDone = false;

            if( mBossScreenLock )
                EndBossScreenLock();
        }

        // The slow-down finished: give the control back
        if( mBossBrake && mEasingX.isFinished() )
        {
            mBossBrake = false;

            if( mLastMoveAction == EAP_DOWN )
            {
                EaseToCruiseSpeed();

                const float dir = -levelCamera.getPos().x - mShipSprite.getPos().x;
                if( (mLastMoveDirX == MOVE_LEFT) ? (dir > -NGameDefs::CAMERA_EASING_OFFSET) : (dir < NGameDefs::CAMERA_EASING_OFFSET) )
                    StartCameraEasing( mLastMoveDirX );
            }
            else
            {
                mCameraEasingX.init( mCameraEasingX.getValue(), 0, 1, NEasing::linear );
            }
        }

        return mBossScreenLock;
    }

    //
    //  DESC: The boss is coming into view: slow the ship down fast (once) if
    //        it flies toward the boss
    //
    void StartBossBrake( float bossScreenX )
    {
        const float shipScreenX = mShipSprite.getPos().x + CameraMgr.get( "levelCamera" ).getPos().x;

        if( (mEasingX.getValue() != 0) && ((mEasingX.getValue() > 0) == (bossScreenX > shipScreenX)) )
        {
            mBoostSpeed = 0;
            mEasingX.init( mEasingX.getValue(), 0, NGameDefs::BOSS00_LOCK_BRAKE_SEC, NEasing::linear );
            mBossBrake = true;
        }
    }

    //
    //  DESC: End the boss screen lock: drop the facing camera easing it ignored,
    //        and slide the ship back like a thrust press does if it's moving
    //
    void EndBossScreenLock()
    {
        mBossScreenLock = false;
        mCameraEasingX.clear();

        const float shipScreenX = mShipSprite.getPos().x + CameraMgr.get( "levelCamera" ).getPos().x;

        if( (mLastMoveDirX == MOVE_LEFT) && (mEasingX.getValue() < 0) && (shipScreenX < NGameDefs::CAMERA_EASING_OFFSET) )
        {
            mMoveDirX = MOVE_LEFT;
            StartCameraEasing( MOVE_LEFT );
        }
        else if( (mLastMoveDirX == MOVE_RIGHT) && (mEasingX.getValue() > 0) && (shipScreenX > -NGameDefs::CAMERA_EASING_OFFSET) )
        {
            mMoveDirX = MOVE_RIGHT;
            StartCameraEasing( MOVE_RIGHT );
        }
    }

    //
    //  DESC: Wrap a background camera by one wrap distance when it's past the edge
    //
    void WrapCameraIfPast( CCamera @camera, float wrapDist )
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
    void HandleRadar( float easingVal )
    {
        const float radarSpan = NGameDefs::GAMEPLAY_LOOPING_WRAP_DIST * 2 * 0.1;

        mRadarCamAry[0].incPos( easingVal * 0.1 );

        if( mRadarCamAry[0].getPos().x > -68 )
            mRadarCamAry[1].setPos( -(mRadarCamAry[0].getPos().x - radarSpan) );
        else
            mRadarCamAry[1].setPos( -(mRadarCamAry[0].getPos().x + radarSpan) );

        // This has to be last, or the radar gets out of sync with the level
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
    void MoveClouds()
    {
        const float elapsed = HighResTimer.getElapsedTime();

        for( uint i = 0; i < mClouds.length(); ++i )
        {
            CSprite @cloud = mClouds[i];
            cloud.incPos( elapsed * mCloudSpeed[i], 0 );

            const float halfW = cloud.getSize().w / 2;
            if( cloud.getPos().x - halfW > 640 )
            {
                cloud.setScale( RandomArbitrary( 2, 4 ), RandomArbitrary( 2, 4 ) );
                mCloudSpeed[i] = RandomArbitrary( 0.001, 0.02 );
                cloud.setPos( -(halfW + 640), RandomArbitrary( -150, 300 ) );

                cloud.setRot( 0, 0 );
                if( RandomArbitrary( 0, 2 ) >= 1 )
                    cloud.setRot( 0, 180 );
            }
        }
    }

    //
    //  DESC: Spawn the train when its timer is up, and move it off screen
    //
    void HandleTrain( float easingVal )
    {
        if( mTrainSprite !is null )
        {
            mTrainSprite.incPos( (mTrainDir * HighResTimer.getElapsedTime()) + -easingVal );

            if( ((mTrainDir == 1) && ((mTrainSprite.getTransPos().x - mTrainNode.getRadius()) > 640)) ||
                ((mTrainDir == -1) && ((mTrainSprite.getTransPos().x + mTrainNode.getRadius()) < -640)) )
            {
                StrategyMgr.deactivateStrategy( "_train_" );
                @mTrainSprite = null;
                @mTrainNode = null;
                mTrainTimer = RandomArbitrary( 10000, 25000 );
            }
        }
        else
        {
            mTrainTimer -= HighResTimer.getElapsedTime();

            if( mTrainTimer <= 0 )
            {
                CStrategy @train = StrategyMgr.activateStrategy( "_train_" );
                @mTrainNode = train.getNode( "train" );
                @mTrainSprite = mTrainNode.getSprite();

                if( RandomArbitrary( 0, 2 ) < 1 )
                {
                    mTrainDir = -1;
                    mTrainSprite.setPos( 640 + mTrainNode.getRadius(), -298 );
                }
                else
                {
                    mTrainDir = 1;
                    mTrainSprite.setPos( -(640 + mTrainNode.getRadius()), -298 );
                }
            }
        }
    }

    //
    //  DESC: Update the level progress and text
    //
    void UpdateHudProgress( float value )
    {
        if( IsBarMax( mHudProgressBar ) )
        {
            mHudProgressBar.setProgressBarValue( 0 );
            mHudProgressBar.setProgressBarMaxValue( mHudProgressBar.getProgressBarMaxValue() + 1 );

            mPlayerLevel += int(value);
            mHudLevelFont.createFontString( "Level " + formatInt( mPlayerLevel ) );
            SoundMgr.play( "(run)", "level_up" );

            // Enable the health character at level 3, as the JavaScript game does
            if( (mPlayerLevel == NGameDefs::HEALTH_CHAR_THRESHOLD) && !mHealthSpawnTimerEnabled )
            {
                mHealthSpawnTimer = RandomArbitrary( 20000, 60000 );
                mHealthSpawnTimerEnabled = true;
            }

            // Enable the Pest spawns at their threshold
            if( (mPlayerLevel >= NGameDefs::PEST_LEVEL_THRESHOLD) && !mPestSpawnTimerEnabled )
            {
                mPestSpawnTimer = RandomArbitrary( NGameDefs::PEST_SPAWN_TIME_MIN, NGameDefs::PEST_SPAWN_TIME_MAX );
                mPestSpawnTimerEnabled = true;
            }

            // Enable mini-boss spawns at the first threshold
            if( (mPlayerLevel >= NGameDefs::MINI_BOSS_01_LEVEL_THRESHOLD) && !mAllowMiniBoss )
            {
                mAllowMiniBoss = true;
                mMiniBossSpawnTimer = mMiniBossSpawnInterval;
                mMiniBossSpawnTimerEnabled = true;
            }

            // Spawn the wrecks faster as the level rises
            if( (mPlayerLevel == 5) && (mWreck00SpawnInterval > 2300) )
                mWreck00SpawnInterval = 2250;
            else if( (mPlayerLevel == 10) && (mWreck00SpawnInterval > 2100) )
                mWreck00SpawnInterval = 2000;
            else if( (mPlayerLevel == 20) && (mWreck00SpawnInterval > 1800) )
                mWreck00SpawnInterval = 1750;
            else if( (mPlayerLevel == 40) && (mWreck00SpawnInterval > 1600) )
                mWreck00SpawnInterval = 1500;

            mWreck00SpawnTimer = mWreck00SpawnInterval;
        }

        mHudProgressBar.incProgressBarValue( value );
    }

    //
    //  DESC: Damage the player ship unless the shield took the hit
    //
    void DamagePlayer( float amount, bool shieldHit )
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
    void PlayerHitEffect( CSprite @sprite, const string &in soundId, bool shieldHit )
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
    //  DESC: Can this enemy collide with the ship again? Each enemy has its
    //        own short cooldown, as the JavaScript game's ramTime on the
    //        sprite, so one ram counts once without blocking hits on other
    //        enemies.
    //  PARAM: CNode @node - the enemy
    //         float cooldown - its ram cooldown (ms)
    //
    bool CanCollide( CNode @node, float cooldown )
    {
        const uint id = node.getUniqueId();

        for( uint i = 0; i < mRamIds.length(); ++i )
        {
            if( mRamIds[i] == id )
            {
                if( (mRamClock - mRamTimes[i]) < cooldown )
                    return false;

                mRamTimes[i] = mRamClock;
                return true;
            }
        }

        mRamIds.insertLast( id );
        mRamTimes.insertLast( mRamClock );

        return true;
    }

    //
    //  DESC: Number of living Pests (not counting one that's dying)
    //
    int CountPests()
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
    int CountPest01()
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
    bool IsMiniBossActive()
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
    void SpawnMiniBoss()
    {
        // Disabled until it dies (its death resets it)
        mMiniBossSpawnTimerEnabled = false;

        // Once both mini-bosses have been fought, the boss battle takes the
        // next mini-boss's turn
        if( mFoughtMiniBoss00 && mFoughtMiniBoss01 )
        {
            SpawnBoss();
            return;
        }

        string miniBossType = "mini_boss_00_ship";
        if( mPlayerLevel >= NGameDefs::MINI_BOSS_00_LEVEL_THRESHOLD )
        {
            miniBossType = (RandInt( 0, 9 ) < 6) ? "mini_boss_01_ship" : "mini_boss_00_ship";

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

            if( RandInt( 0, 1 ) == 0 )
                node.getSprite().setRot( 0, 180 );
        }
    }

    //
    //  DESC: Spawn the boss above the screen (its AI moves it over a building
    //        far from the player and descends) and start the boss music
    //
    void SpawnBoss()
    {
        CNode @node = mEnemyStrategy.create( "boss00_ship" );
        if( node !is null )
        {
            @mBossSprite = node.getSprite();
            mBossSprite.setPos( 0, Settings.getDeviceSize().h );
        }

        mBossBattleActive = true;
        SoundMgr.play( "(run)", "boss_battle_start" );
    }

    //
    //  DESC: The boss is defeated: back to the game music and rotation
    //
    void EndBossMusic()
    {
        if( mBossBattleActive )
        {
            mBossBattleActive = false;
            SoundMgr.play( "(run)", "boss_battle_end" );

            // Restart the 5 minute rotation so it doesn't swap right after
            mMusicTimer = 300000;
        }
    }

    //
    //  DESC: Count a hit on a mini-boss, by node id
    //
    int IncMiniBossHit( CNode @node )
    {
        const uint id = node.getUniqueId();

        for( uint i = 0; i < mMiniBossHitIds.length(); ++i )
        {
            if( mMiniBossHitIds[i] == id )
                return ++mMiniBossHitCounts[i];
        }

        mMiniBossHitIds.insertLast( id );
        mMiniBossHitCounts.insertLast( 1 );

        return 1;
    }

    //
    //  DESC: A collision signal from a shot or an enemy
    //
    void HandleCollision( CSprite &spriteA, CSprite &spriteB )
    {
        // The shield is a child of the ship: a hit on it is a hit on the ship
        const bool shieldHit = (spriteB is mShieldSprite);
        CSprite @hitShip = shieldHit ? mShipSprite : spriteB;

        if( hitShip.getNode().getId() == NGameDefs::PLAYER_SHIP_ID )
        {
            // A wreck00 projectile hit the ship
            if( spriteA.getNode().getId() == NGameDefs::WRECK00_SHOT_ID )
            {
                spriteA.setCollisionEnable( false );

                DamagePlayer( (spriteA.getCurrentFrame() == 1) ?
                    NGameDefs::WRECK00_AGGRESSIVE_SHOT_DAMAGE : NGameDefs::WRECK00_SHOT_DAMAGE, shieldHit );

                PlayerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script frees the shot
                spriteA.prepare( "hit" );
            }
            // A wreck00 rammed the ship: damage both, and the wreck may die
            else if( spriteA.getNode().getId() == NGameDefs::WRECK00_SHIP_ID )
            {
                if( CanCollide( spriteA.getNode(), NGameDefs::WRECK00_RAM_COOLDOWN ) )
                {
                    DamagePlayer( NGameDefs::WRECK00_RAM_DAMAGE, shieldHit );
                    PlayerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );

                    // Counts the hit on the wreck, which can destroy it
                    spriteA.prepare( "hit", hitShip );
                }
            }
            // A mine dropped by mini_boss_00 hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::MINI_BOSS_00_MINE_ID )
            {
                spriteA.setCollisionEnable( false );

                DamagePlayer( NGameDefs::MINI_BOSS_00_MINE_DAMAGE, shieldHit );
                PlayerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script hides it; its drop script frees it
                spriteA.prepare( "hit" );
            }
            // A mini-boss rammed the ship
            else if( (spriteA.getNode().getId() == NGameDefs::MINI_BOSS_00_SHIP_ID) ||
                     (spriteA.getNode().getId() == NGameDefs::MINI_BOSS_01_SHIP_ID) )
            {
                if( mBossRamTimer <= 0 )
                {
                    mBossRamTimer = NGameDefs::MINI_BOSS_RAM_COOLDOWN;

                    DamagePlayer( NGameDefs::MINI_BOSS_RAM_DAMAGE, shieldHit );
                    PlayerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // A pest projectile hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::PEST00_SHOT_ID )
            {
                spriteA.setCollisionEnable( false );

                DamagePlayer( NGameDefs::PEST00_MISSILE_DAMAGE, shieldHit );
                PlayerHitEffect( spriteA, "player_hit", shieldHit );

                // Its hit script hides it; its flight script frees it
                spriteA.prepare( "hit" );
            }
            else if( spriteA.getNode().getId() == NGameDefs::PEST01_SHOT_ID )
            {
                spriteA.setCollisionEnable( false );

                DamagePlayer( NGameDefs::PEST01_SHOT_DAMAGE, shieldHit );
                PlayerHitEffect( spriteA, "player_hit", shieldHit );

                spriteA.prepare( "hit" );
            }
            // A pest00 rammed the ship: it only damages the player
            else if( spriteA.getNode().getId() == NGameDefs::PEST00_SHIP_ID )
            {
                if( CanCollide( spriteA.getNode(), NGameDefs::PEST00_RAM_COOLDOWN ) )
                {
                    DamagePlayer( NGameDefs::PEST00_RAM_DAMAGE, shieldHit );
                    PlayerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // A pest01 swarm member rammed the ship: it dies
            else if( spriteA.getNode().getId() == NGameDefs::PEST01_SHIP_ID )
            {
                DamagePlayer( NGameDefs::PEST01_RAM_DAMAGE, shieldHit );
                PlayerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );

                spriteA.setCollisionEnable( false );
                spriteA.prepare( "die", hitShip );
            }
            // A boss missile hit the ship
            else if( spriteA.getNode().getId() == NGameDefs::BOSS00_SHOT_ID )
            {
                spriteA.setCollisionEnable( false );

                DamagePlayer( NGameDefs::BOSS00_MISSILE_DAMAGE, shieldHit );
                PlayerHitEffect( spriteA, "player_hit", shieldHit );

                spriteA.prepare( "hit" );
            }
            // The boss rammed the ship
            else if( spriteA.getNode().getId() == NGameDefs::BOSS00_SHIP_ID )
            {
                if( mBossRamTimer <= 0 )
                {
                    mBossRamTimer = NGameDefs::MINI_BOSS_RAM_COOLDOWN;

                    DamagePlayer( NGameDefs::BOSS00_RAM_DAMAGE, shieldHit );
                    PlayerHitEffect( spriteA, "EXPLOSION_Metllic", shieldHit );
                }
            }
            // The player picked up the health character
            else if( spriteA.getNode().getId() == NGameDefs::HEALTH_CHARACTER )
            {
                DestroyHealthCharacter();
                SoundMgr.play( "(run)", "exclamation_male_b" );

                mHealthSpawnTimer = RandomArbitrary( 20000, 60000 );
                mHealthSpawnTimerEnabled = true;

                if( !IsBarMax( mHealthBar ) )
                {
                    mHealthBar.incProgressBarValue( NGameDefs::HEALTH_CHARACTER_HEAL );

                    if( IsBarMax( mHealthBar ) )
                        mHealthBar.setVisible( false );
                    else
                        mHealthBar.setVisible( true );
                }
            }

            // Dead when the health bar is empty
            if( IsBarMin( mHealthBar ) && mShipSprite.isCollisionEnabled() )
            {
                mPlayerDead = true;

                mShipSprite.setCollisionEnable( false );
                mHealthBar.setVisible( false );
                mBoostBar.setVisible( false );
                mShieldBar.setVisible( false );
                mFireTailSprite.setVisible( false );
                mFireTailPaused = true;
                SoundMgr.pause( "(run)", "player_thrust" );
                mShipSprite.prepare( "die" );
            }
        }
        // A player shot hit a wreck00
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::WRECK00_SHIP_ID) )
        {
            spriteA.setCollisionEnable( false );
            spriteB.setCollisionEnable( true );

            spriteB.prepare( "hit", spriteA );

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit the boss
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::BOSS00_SHIP_ID) )
        {
            spriteA.setCollisionEnable( false );
            spriteB.prepare( "hit", spriteA );
        }
        // A player shot hit the health character
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 (spriteB.getNode().getId() == NGameDefs::HEALTH_CHARACTER) )
        {
            spriteA.setCollisionEnable( false );
            spriteB.setCollisionEnable( false );

            spriteB.prepare( "hit", spriteA );

            SoundMgr.play( "(run)", "scream_male_b" );
            SoundMgr.play( "(run)", "gore_splat" );

            mHealthSpawnTimer = RandomArbitrary( 20000, 60000 );
            mHealthSpawnTimerEnabled = true;
        }
        // A player shot hit a pest
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 ((spriteB.getNode().getId() == NGameDefs::PEST00_SHIP_ID) ||
                  (spriteB.getNode().getId() == NGameDefs::PEST01_SHIP_ID)) )
        {
            spriteA.setCollisionEnable( false );
            spriteB.prepare( "hit", spriteA );

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
        // A player shot hit a mini-boss
        else if( (spriteA.getNode().getId() == NGameDefs::PLAYER_SHOT_ID) &&
                 ((spriteB.getNode().getId() == NGameDefs::MINI_BOSS_00_SHIP_ID) ||
                  (spriteB.getNode().getId() == NGameDefs::MINI_BOSS_01_SHIP_ID)) )
        {
            spriteA.setCollisionEnable( false );

            spriteB.prepare( "hit", spriteA );

            const int hits = IncMiniBossHit( spriteB.getNode() );

            if( spriteB.getNode().getId() == NGameDefs::MINI_BOSS_00_SHIP_ID )
            {
                if( hits >= mMiniBoss00ShipHitCount )
                {
                    spriteB.setCollisionEnable( false );
                    spriteB.prepare( "die" );

                    UpdateHudProgress( NGameDefs::MINI_BOSS_00_SHIP_HIT_VALUE );
                    SoundMgr.play( "(run)", "mini_boss_00_descend_to_crash" );
                    SoundMgr.fadeTo( "(run)", "mini_boss_00_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

                    mMiniBossSpawnTimer = mMiniBossSpawnInterval;
                    mMiniBossSpawnTimerEnabled = true;

                    // Each kill makes the next mini_boss_00 take more hits
                    if( mMiniBoss00ShipHitCount < NGameDefs::MINI_BOSS_00_MAX_SHIP_HIT_COUNT )
                        mMiniBoss00ShipHitCount += NGameDefs::MINI_BOSS_00_SHIP_HIT_INC;
                }
            }
            else
            {
                if( hits >= mMiniBoss01ShipHitCount )
                {
                    spriteB.setCollisionEnable( false );
                    spriteB.prepare( "die" );

                    UpdateHudProgress( NGameDefs::MINI_BOSS_01_SHIP_HIT_VALUE );
                    SoundMgr.fadeTo( "(run)", "mini_boss_01_loop_sound", 0.0, 2000, NDefs::ESND_FADE_STOP );

                    mMiniBossSpawnTimer = mMiniBossSpawnInterval;
                    mMiniBossSpawnTimerEnabled = true;

                    // Each kill makes the next mini_boss_01 take more hits
                    if( mMiniBoss01ShipHitCount < NGameDefs::MINI_BOSS_01_MAX_SHIP_HIT_COUNT )
                        mMiniBoss01ShipHitCount += NGameDefs::MINI_BOSS_01_SHIP_HIT_INC;
                }
            }

            SoundMgr.play( "(run)", "enemy_explosion" );
        }
    }

    //
    //  DESC: Take the health character and its help marker off the level
    //
    void DestroyHealthCharacter()
    {
        for( uint i = 0; i < mEnemyStrategy.getActiveCount(); ++i )
        {
            CNode @node = mEnemyStrategy.getActiveNode( i );
            const int id = node.getId();

            if( (id == NGameDefs::HEALTH_CHARACTER) || (id == NGameDefs::HEALTH_HELP) )
                mEnemyStrategy.destroy( node );
        }
    }

    //
    //  DESC: Restart the level after the game over menu's Ok: reload the
    //        level's strategies, init them again, apply the menu's picks,
    //        and open the game start menu for the new run
    //
    void RestartGame()
    {
        // The level's sounds stop so the pause menu can't resume them.
        // Re-prime the thrust loop (the ship movement resumes/pauses it).
        SoundMgr.stopGroup( "(run)" );
        SoundMgr.play( "(run)", "player_thrust", true );
        SoundMgr.pause( "(run)", "player_thrust" );

        ResetMusicChannel();

        // Let go of the strategies, then reload the level's five, as the
        // JavaScript game's -reloadlevel1- does
        ReleaseLevelHandles();
        StrategyMgr.deleteStrategyLst( {"_buildings_", "_enemy_", "_enemy_shot_", "_player_ship_", "_train_"} );

        StrategyLoader.loadGroup( "-reload-" );

        // A fresh level: cameras, strategies, player, HUD, clouds, timers
        InitLevel( true );
        StrategyMgr.sort();
        ResetLevelState();

        // One update moves the new nodes into the active lists, so they show
        // behind the game start menu while the strategy updates are paused
        StrategyMgr.update();
        mPlayerStrategy.update();
        mUpperHudStrategy.update();
        mLowerHudStrategy.update();
        mEnemyStrategy.update();

        // The game over menu's picks apply to the new run
        ApplyRewards();
        ApplyBattleTime();

        // Close the game over menu and show the game start menu
        MenuMgr.transitionMenu( "game_over_tree" );
        MenuMgr.transitionMenu( "game_start_tree" );
    }

    //
    //  DESC: Apply the game over menu's feature pick
    //
    void ApplyRewards()
    {
        const int featureIndex = MenuMgr.getMenu( "game_over_menu" ).getControl( "feature_btn_lst" ).getActiveIndex();

        mUnlimitedBoost = mGodMode;
        mRapidFire = false;
        mShieldOverdrive = false;

        if( featureIndex == 1 )
        {
            mUnlimitedBoost = true;
        }
        else if( featureIndex == 2 )
        {
            mHealthBar.setProgressBarMaxValue( NGameDefs::PLAYER_HEALTH_MAX * 2 );
            mHealthBar.setProgressBarValue( NGameDefs::PLAYER_HEALTH_MAX * 2 );
            mHealthBar.setScale( 0.6, 0.5 );
        }
        else if( featureIndex == 3 )
        {
            mSlowHealTimer = 2000;
        }
        else if( featureIndex == 4 )
        {
            mRapidFire = true;
        }
        else if( featureIndex == 5 )
        {
            mShieldOverdrive = true;
            mShieldBar.setProgressBarMaxValue( NGameDefs::PLAYER_SHIELD_MAX * NGameDefs::SHIELD_OVERDRIVE_SCALE );
            mShieldBar.setProgressBarValue( NGameDefs::PLAYER_SHIELD_MAX * NGameDefs::SHIELD_OVERDRIVE_SCALE );
        }
    }

    //
    //  DESC: Set the battle time (day, night, dawn): every world sprite's
    //        frame variant, and the HUD colors
    //
    void ApplyBattleTime()
    {
        const int index = MenuMgr.getMenu( "game_over_menu" ).getControl( "battle_time_btn_lst" ).getActiveIndex();

        SetStrategyFrame( StrategyMgr.getStrategy( "_background_" ), index );
        SetStrategyFrame( StrategyMgr.getStrategy( "_buildingsback_" ), index );
        SetStrategyFrame( StrategyMgr.getStrategy( "_buildingsfront_" ), index );
        SetStrategyFrame( StrategyMgr.getStrategy( "_buildings_" ), index );
        SetStrategyFrame( StrategyMgr.getStrategy( "_forground_" ), index );
        SetStrategyFrame( StrategyMgr.getStrategy( "_train_" ), index );

        CColor bkColor( 0, 150, 255, 1 );
        CColor frameColor( 48, 97, 153, 1 );

        if( index == 1 )
        {
            bkColor = CColor( 114, 114, 216, 1 );
            frameColor = CColor( 56, 56, 108, 1 );
        }
        else if( index == 2 )
        {
            bkColor = CColor( 255, 190, 163, 1 );
            frameColor = CColor( 125, 83, 94, 1 );
        }

        mLowerHudStrategy.getNode( "hud_background" ).getSprite().setColor( bkColor );
        mLowerHudStrategy.getNode( "hud_frame" ).getSprite().setColor( frameColor );
        mUpperHudStrategy.getNode( "hud_screen_frame" ).getSprite().setColor( frameColor );
        mUpperHudStrategy.getNode( "level_background" ).getSprite().setColor( bkColor );
        mUpperHudStrategy.getNode( "level_frame" ).getSprite().setColor( frameColor );
        mHudLevelFont.setColor( frameColor );
    }

    //
    //  DESC: Set every sprite of a strategy to a frame variant
    //
    void SetStrategyFrame( CStrategy @strategy, int frame )
    {
        for( uint i = 0; i < strategy.getActiveCount(); ++i )
        {
            CNode @node = strategy.getActiveNode( i );

            if( node.getType() == ENodeType::SPRITE )
            {
                CSprite @sprite = node.getSprite();
                if( frame < int(sprite.getFrameCount()) )
                    sprite.setFrame( uint(frame) );
            }
        }
    }

    //
    //  DESC: Transform the strategies, then the menus
    //
    void transform() override
    {
        CameraMgr.transform();

        StrategyMgr.transform();
        mUpperHudStrategy.transform();
        mLowerHudStrategy.transform();
        mEnemyStrategy.transform();
        mEnemyShotStrategy.transform();
        mPlayerStrategy.transform();

        MenuMgr.transform();
    }

    //
    //  DESC: Draw the world, the extra wrap passes, the player, the radar
    //        strip, the upper HUD, and the menus
    //
    void render() override
    {
        StrategyMgr.render();

        // The wrap-around camera fills the gap at the world's edge
        CCamera @buildingsCamera = CameraMgr.get( "buildingsCamera" );
        CCamera @wrapAroundCamera = CameraMgr.get( "wrapAroundCamera" );
        const float buildingsX = buildingsCamera.getPos().x;

        if( (buildingsX < -4900) || (buildingsX > 5000) )
        {
            mBuildingsStrategy.render( wrapAroundCamera );
            mBuildingsbackStrategy.render( wrapAroundCamera );
            mBuildingsfrontStrategy.render( wrapAroundCamera );
            mForgroundStrategy.render( CameraMgr.get( "forgroundCamera" ) );

            if( mTrainSprite !is null )
                StrategyMgr.getStrategy( "_train_" ).render( CameraMgr.get( "trainCamera" ) );
        }

        // The enemies across the wrap point, in a wider band than the buildings
        if( (buildingsX < -NGameDefs::ENEMY_WRAP_RENDER_DIST) || (buildingsX > NGameDefs::ENEMY_WRAP_RENDER_DIST) )
        {
            mEnemyStrategy.render( wrapAroundCamera );
            mEnemyShotStrategy.render( wrapAroundCamera );
        }

        mEnemyStrategy.render();
        mEnemyShotStrategy.render();
        mPlayerStrategy.render();
        mLowerHudStrategy.render();

        // The radar strip: the top of the screen, in design space. It starts
        // 3 pixels above the top so the radar scene clears the strip's line.
        Device.setViewport( 0, 0, 1280, 66 );
        for( uint i = 0; i < mRadarCamAry.length(); ++i )
        {
            mBuildingsStrategy.render( mRadarCamAry[i] );
            mEnemyStrategy.render( mRadarCamAry[i] );
            mEnemyShotStrategy.render( mRadarCamAry[i] );
            mPlayerStrategy.render( mRadarCamAry[i] );
        }
        Device.clearViewport();

        mUpperHudStrategy.render();

        MenuMgr.render();
    }
};

//
//  DESC: The engine's collision signal: route it to the run state
//
void Run_CollisionCallback( CSprite &spriteA, CSprite &spriteB )
{
    if( gRunState !is null )
        gRunState.HandleCollision( spriteA, spriteB );
}

//
//  DESC: Fade out after a restart is picked, reset the level, and fade in
//
void Run_RestartFade()
{
    CVisual visual;

    CColor black( 0, 0, 0, 1 );
    NVisualUtils::ColorTo( 500, black, visual );

    // Clear the (run) group's AI state before its strategies reload. The
    // function is registered by that group with the C++ callback slot.
    scriptCleanupCallback.call();

    if( gRunState !is null )
        gRunState.RestartGame();

    Hold( 250 );

    CColor white( 1, 1, 1, 1 );
    NVisualUtils::ColorTo( 500, white, visual );
}

//
//  DESC: Load the run state assets. Called from the startup state's
//        load thread after the list tables and the scripts are loaded.
//  NOTE: The strategies load here but only the main thread activates them.
//
void LoadRunAssets()
{
    // Load all of the textures and meshes in these groups
    ObjectDataMgr.loadGroupLst( {"(run)", "(menu)"} );

    // Create the level's strategies and their nodes
    StrategyLoader.loadGroup( "-run-" );
}
