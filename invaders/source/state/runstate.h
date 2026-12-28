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
#include <common/defs.h>

// Forward declaration(s)
class CStrategy;
class CUIProgressBar;

class CRunState : public iGameState
{
public:

    // Load the run state assets. Called from the startup state's load thread.
    static void Load();

    // Constructor
    CRunState();

    // Destructor
    virtual ~CRunState(){};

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

    // Pause the music change and spawn timers (a menu is up)
    void pauseGameTimers();

    // Resume the music change and spawn timers (the menus closed)
    void resumeGameTimers();

    // Raise or drop the player ship shield
    void setShield( bool on );

    // Apply the game over menu's feature pick
    void setupRewards();

    // Set the battle time (day, night, dawn): every world sprite's
    // frame variant, and the HUD colors
    void setBattleTime( int index = 0 );

    // Set the game start menu's default messages and show it
    void displayGameStartMenu();

    // Restart the run after the game over menu's Ok
    void restartGame();

    // Set every active sprite of a strategy to a frame variant
    void setStrategyFrame( CStrategy & rStrategy, int frame );

private:

    // Runs the fade scripts
    CScriptComponent m_scriptComponent;

    // The timers paused while a menu is up
    CTimer m_musicTimer;
    CTimer m_wreck00SpawnTimer;
    CTimer m_miniBossSpawnTimer;
    CTimer m_trainTimer;
    CTimer m_healthSpawnTimer;
    CTimer m_wreck00MaxTimer;
    CTimer m_pestSpawnTimer;

    // The game start menu is up (menu transitions pause/resume the run)
    bool m_gameStartStopToggle;

    // A restart was picked on the game over menu (ignores another pick during its fade)
    bool m_restartPicked;

    // Gameplay input state, reset when a menu opens
    bool m_shootHeld;
    NDefs::EActionPress m_shieldButtonPress;
    bool m_shieldOn;

    // The game over menu's picks: rewards and battle time
    // Developer switch: the player takes no damage and has unlimited boost
    bool m_unlimitedBoost;
    bool m_rapidFire;
    bool m_shieldOverdrive;
    float m_rapidFireTime;
    CTimer m_slowHealTimer;

    // The player ship's bars, set when the run world is loaded
    CUIProgressBar * m_healthBar;
    CUIProgressBar * m_shieldBar;

    // World and HUD strategies used by setBattleTime, set when the run world is loaded
    CStrategy * m_bkgStrategy;
    CStrategy * m_buildingsBackStrategy;
    CStrategy * m_buildingsFrontStrategy;
    CStrategy * m_buildingsStrategy;
    CStrategy * m_forgroundStrategy;
    CStrategy * m_lowerHudStrategy;
    CStrategy * m_upperHudStrategy;
};

#endif  // __run_state_h__
