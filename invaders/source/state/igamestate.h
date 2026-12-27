
//
//  FILE:  igamestate.h
//  DESC:  gamestate interface Class
//

#ifndef __i_game_state_h__
#define __i_game_state_h__

// Game lib dependencies
#include <system/event.h>

class iGameState
{
public:

    iGameState(const iGameState&) = delete;
    iGameState& operator=(const iGameState&) = delete;

    // Constructor
    iGameState(){};

    // Destructor
    virtual ~iGameState(){};

    // Load and set up the state. CGame calls it once after construction.
    virtual void Init(){};

    // Handle events
    virtual void HandleEvent( const CEvent & rEvent ){};

    // Act upon what the user is doing
    virtual void GetUserInput( bool hasFocus ){};

    // Check for collision and react to it
    virtual void ReactToCollision(){};

    // Update objects that require them
    virtual void Update(){};

    // Transform the game objects
    virtual void Transform(){};

    // 2D/3D Render of game content
    virtual void render(){};

    // Is the state done. Only the startup state changes state.
    virtual bool DoStateChange()
    { return false; };

};

#endif  // __i_game_state_h__

