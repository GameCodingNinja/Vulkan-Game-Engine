//
//  FILE:  runstate.h
//  DESC:  CRunState Class State. Runs the game for the
//         rest of the session.
//

#ifndef __run_state_h__
#define __run_state_h__

// Physical component dependency
#include "igamestate.h"

// Game lib dependencies
#include <script/scriptcomponent.h>
#include <utilities/timer.h>
#include <utilities/easing.h>
#include <common/defs.h>
#include <common/color.h>

// Standard lib dependencies
#include <array>
#include <map>
#include <string>
#include <vector>
#include <cstdint>

// Forward declaration(s)
class CStrategy;
class CUIProgressBar;
class CSprite;
class CObject;
class CCompositeNode;
class CNode;
class CCamera;

class CRunState : public iGameState
{
public:

    // Load the run state assets. Called from the startup state's load thread.
    static void Load();

    // Constructor
    CRunState();

    // Destructor
    virtual ~CRunState();

    // Activate the strategies and open the game start menu
    void Init() override;

    // Handle events
    void HandleEvent( const CEvent & rEvent ) override;

    // Transform the game objects
    void Transform() override;

    // Update objects that require them
    void Update() override;

    // 2D/3D Render of game content
    void render() override;

private:

    // The player ship's nodes, bars, and state
    struct SPlayerShip
    {
        CStrategy * strategy = nullptr;
        CCompositeNode * node = nullptr;
        CObject * object = nullptr;
        CSprite * sprite = nullptr;
        CUIProgressBar * progressBar = nullptr;
        CUIProgressBar * boostBar = nullptr;
        CUIProgressBar * shieldBar = nullptr;
        CSprite * shieldSprite = nullptr;
        CSprite * fireTailSprite = nullptr;
        bool fireTailPaused = true;
        float speed = 0;
        float boostSpeed = 0;
        NDefs::EActionPress boostButtonPress = NDefs::EAP_UP;
        bool waitForFullBoostCharge = false;
        NDefs::EActionPress shieldButtonPress = NDefs::EAP_UP;
        bool waitForFullShieldCharge = false;
        bool shieldOn = false;
        CTimer collisionTimer;
    };

    // The train and its timer
    struct STrain
    {
        CStrategy * strategy = nullptr;
        CTimer timer;
        CSprite * sprite = nullptr;
        CCompositeNode * node = nullptr;
        int dir = 0;
        CCamera * camera = nullptr;
    };

    // Set up the clouds, player, and misc state
    void initClouds();
    void initHealthCharYOffsets();
    void initPlayerShip();
    void initMiscObjects();
    void resetMusicChannel();

    // Release the level's strategy pointers before deleting and reloading
    void releaseLevelHandles();

    // Reset the level's cameras to their loaded transforms
    void resetCameras();

    // Pause the music/battle time change and spawn timers (a menu is up)
    void pauseGameTimers();

    // Resume the music/battle time change and spawn timers (the menus closed)
    void resumeGameTimers();

    // Raise or drop the player ship shield
    void setShield( bool on );

    // Apply the game over menu's feature pick
    void setupRewards();

    // Set the battle time (day, night, dawn) immediately: every environment
    // sprite's frame variant and alpha, and the HUD colors
    void setBattleTime( int index = 0 );

    // Set the frame and alpha of every environment sprite for a battle time
    // crossfade pass
    void setEnvironmentFrameAndAlpha( int frameIndex, float alpha );

    // Set the HUD colors from a background color and a frame/font color
    void setHudColors( const CColor<float> & bkColor, const CColor<float> & frameColor );

    // Start and step the live battle time crossfade
    void startBattleTimeTransition( int nextIndex );
    void updateBattleTimeTransition();
    void setBattleTimeHudLerp( float t );
    void setColorLerp( CColor<float> & out, const CColor<float> & from,
        const CColor<float> & to, float t );

    // Render the environment layers (main view plus the wrap-around copies)
    void renderEnvironment();

    // Set the game start menu's default messages and show it
    void displayGameStartMenu();

    // Restart the run after the game over menu's Ok
    void restartGame();

    // Set every active sprite of a strategy to a frame variant and alpha
    void setStrategyFrame( CStrategy & rStrategy, int frame, float alpha = 1.f );

    // Fire a player shot
    void firePlayerShot();

    // Handle the boost button release and activation
    void handleBoostRelease();
    void handleBoostActivation();

    // Handle the ship movement
    void handleShipMovement( const CEvent & rEvent );
    NDefs::EActionPress getActionPress( int actionId ) const;

    // Ease the player ship to its speed (plus the boost)
    void easeToCruiseSpeed();

    // Something hit the player ship
    void playerHitEffect( CSprite & sprite, const std::string & soundId, bool shieldHit );

    // Damage the player ship (not when the shield took the hit or in god mode)
    void damagePlayer( float amount, bool shieldHit );

    // A wreck00 was hit by a player shot or rammed by the player ship
    void wreck00Hit( CSprite & sprite, CSprite & hitBySprite );

    // A wreck00 killed while attacking a building saved it
    int buildingSaveBonus( CSprite & sprite );

    // Update the HUD progress and run text
    void updateHudProgress( float value );

    // Handle changing the music every 5 minutes
    void handleMusicChange();

    // Handle changing the battle time every 3 minutes (also during a boss battle)
    void handleBattleTimeChange();
    const std::string & getRotationMusic() const;

    // Boss battle music
    void startBossMusic();
    void endBossMusic();

    // Spawn the boss and start the boss battle
    void spawnBoss();

    // Handle the enemy spawn (pests are added in their phase)
    void handleEnemySpawn();

    // Is a building free for the health character? Not destroyed and not
    // targeted by an enemy.
    bool isBuildingFree( CNode & rBuilding );

    // Track the health character's target building in the (run) scripts
    void setHealthTarget( CNode & rBuilding );
    void clearHealthTarget();

    // Camera easing and boss screen lock
    void startCameraEasing( int moveDir );
    bool handleBossScreenLock();
    bool startBossBrake( float bossScreenX );
    void stopShipForBoss( float stopDist = -1.f );
    void handleBossLockEdgeBrake();
    void endBossScreenLock();

    // The train, clouds, and radar movement
    void handleTrainSpawn( float easingVal );
    void handleCloudMovement();
    void handleRadarMovement( float easingVal );

    // Handle collisions
    void collisionCallBack( CSprite & spriteA, CSprite & spriteB );
    bool canCollide( CNode & node, double cooldown );
    int incWreckHit( CNode & node );
    int incMiniBossHit( CNode & node );
    void destroyHealthCharacter();
    void spawnSwarm();
    void pest01Killed( CSprite & sprite, CSprite & killerSprite );
    int countPests() const;
    int countPest01() const;
    bool isMiniBossActive() const;

    // Progress bar helpers
    bool isBarMin( const CUIProgressBar & bar ) const;
    bool isBarMax( const CUIProgressBar & bar ) const;

private:

    // Runs the fade scripts
    CScriptComponent m_scriptComponent;

    // The timers paused while a menu is up
    CTimer m_musicTimer;
    CTimer m_battleTimeTimer;
    CTimer m_wreck00SpawnTimer;
    CTimer m_miniBossSpawnTimer;
    CTimer m_healthSpawnTimer;
    CTimer m_wreck00MaxTimer;
    CTimer m_pestSpawnTimer;

    // The game start menu is up (menu transitions pause/resume the run)
    bool m_gameStartStopToggle;

    // A restart was picked on the game over menu (ignores another pick during its fade)
    bool m_restartPicked;

    // Gameplay input state, reset when a menu opens
    bool m_shootHeld;

    // The game over menu's picks: rewards and battle time
    // Developer switch: the player takes no damage and has unlimited boost
    bool m_unlimitedBoost;
    bool m_rapidFire;
    bool m_shieldOverdrive;
    float m_rapidFireTime;
    CTimer m_slowHealTimer;

    // The run's world strategies
    CStrategy * m_bkgStrategy;
    CStrategy * m_buildingsBackStrategy;
    CStrategy * m_buildingsFrontStrategy;
    CStrategy * m_buildingsStrategy;
    CStrategy * m_forgroundStrategy;
    CStrategy * m_lowerHudStrategy;
    CStrategy * m_upperHudStrategy;
    CStrategy * m_enemyStrategy;
    CStrategy * m_enemyShotStrategy;
    CStrategy * m_playerStrategy;

    // The HUD's run font and progress bar
    CSprite * m_hudRunFont;
    CUIProgressBar * m_hudProgressBar;

    // The player ship
    SPlayerShip m_playerShip;

    // The run progress and movement
    int m_playerRun;
    CEasing m_easingX;
    CEasing m_easingY;
    CEasing m_cameraEasingX;
    std::array<int, 4> m_moveActionIds;
    int m_shootId;
    int m_boostId;
    int m_shieldId;
    int m_moveDirX;
    int m_moveDirY;
    int m_lastMoveDirX;
    NDefs::EActionPress m_lastMoveAction;

    // Clouds
    std::vector<CSprite *> m_cloudAry;
    std::vector<float> m_cloudSpeed;

    // HUD colors by battle time
    std::array<CColor<float>, 3> m_hudBkColor;
    std::array<CColor<float>, 3> m_hudFrameColor;

    // Health character Y offsets by building type and by node unique id
    std::array<float, 8> m_healthCharYOffsetAry;
    std::map<uint32_t, float> m_healthCharYOffsets;

    // Cameras
    CCamera * m_buildingsbackCamera;
    CCamera * m_buildingsfrontCamera;
    CCamera * m_buildingsCamera;
    CCamera * m_forgroundCamera;
    CCamera * m_runCamera;
    CCamera * m_radarCamera1;
    CCamera * m_radarCamera2;
    CCamera * m_wrapAroundCamera;
    CCamera * m_trainCamera;
    std::array<CCamera *, 2> m_radarCamAry;

    // The train
    STrain m_train;

    // Wreck00 spawn and hit state
    int m_wreck00Max;
    std::map<uint32_t, double> m_ramTimes;
    std::map<uint32_t, int> m_wreckHitCounts;

    // Mini-boss state
    bool m_allowMiniBoss;
    std::string m_lastMiniBossType;
    int m_miniBossStreakCount;
    bool m_foughtMiniBoss00;
    bool m_foughtMiniBoss01;
    int m_miniBoss00ShipHitCount;
    int m_miniBoss01ShipHitCount;
    std::map<uint32_t, int> m_miniBossHitCounts;

    // Pest state
    std::string m_lastPestType;
    int m_pestStreakCount;
    bool m_swarmActive;

    // Boss battle state
    bool m_bossBattleActive;
    CSprite * m_bossSprite;
    bool m_bossScreenLock;
    bool m_bossBrake;
    bool m_bossBrakeDone;
    int m_wreck00BossSpawnTick;

    // Music rotation
    std::array<std::string, 3> m_musicAry;
    int m_musicCounter;

    // Battle time cycle and live crossfade state
    int m_battleTimeIndex;
    int m_battleTimeFromIndex;
    int m_battleTimeToIndex;
    bool m_battleTimeTransitioning;
    float m_battleTimeFadeElapsed;
    float m_battleTimeFadeAlpha;
    CColor<float> m_hudBkColorLerp;
    CColor<float> m_hudFrameColorLerp;
};

#endif  // __run_state_h__
