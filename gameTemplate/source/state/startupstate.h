
//
//  FILE:  startupstate.h
//  DESC:  CStartUp Class State. Shows the startup screen
//         while the rest of the assets load on a thread.
//

#ifndef __start_up_state_h__
#define __start_up_state_h__

// Physical component dependency
#include "igamestate.h"

// Game lib dependencies
#include <script/scriptcomponent.h>

// Standard lib dependencies
#include <string>
#include <thread>

// Forward declaration(s)
class CUIProgressBar;

class CStartUpState : public iGameState
{
public:

    // Constructor
    CStartUpState();

    // Destructor
    virtual ~CStartUpState();

    // Load and show the startup screen, then start the load thread
    void Init() override;

    // Handle events
    void HandleEvent( const CEvent & rEvent ) override;

    // Set the loading bar from the files loaded so far and update the strategies
    void Update() override;

    // Transform the game objects
    void Transform() override;

    // 2D/3D Render of game content
    void render() override;

    // Is the state done
    bool DoStateChange() override;

private:

    // Load the assets on the load thread
    void AssetLoad();

private:

    // The loading bar node's control in the _startup_ strategy. Not owned.
    CUIProgressBar * m_pLoadBar;

    // The library's file load count when the load started
    int m_loadCountStart;

    // Error messages caught on the load thread, rethrown on the main thread
    std::string m_errorTitle;
    std::string m_errorMsg;

    // Runs the fade in and fade out scripts
    CScriptComponent m_scriptComponent;

    // Asset load start time and minimum-logo display timing (ms)
    double m_loadStartTime;
    double m_fadeOutReadyTime;
    bool m_fadeOutPending;
    bool m_fadeOutStarted;

    // Flag to indicate the state is done
    bool m_changeState;

    // Is the (startup) object data group loaded?
    bool m_startupLoaded;

    // Load thread. Declared last so it's joined before the other members are destroyed.
    std::jthread m_loadThread;
};

#endif  // __start_up_state_h__
