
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

class CRunState : public iGameState
{
public:

    // Load the run state assets. Called from the startup state's load thread.
    static void Load();

    // Constructor
    CRunState();

    // Destructor
    virtual ~CRunState(){};

    // Activate the strategies and open the pause menu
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

    // Runs the fade in script
    CScriptComponent m_scriptComponent;
};

#endif  // __run_state_h__
