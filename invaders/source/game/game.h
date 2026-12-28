
//
//  FILE:  game.h
//  DESC:  CGame class
//

#ifndef __game_h__
#define __game_h__

// Game lib dependencies
#include <system/event.h>
#include <common/size.h>

// Standard lib dependencies
#include <string>
#include <memory>
#include <optional>

// Forward declaration(s)
class IWindow;
class iGameState;

class CGame
{
public:

    // Constructor
    CGame();

    // Destructor
    ~CGame();

    // Load the settings and cameras, start the systems, and create the window
    void Create();

    // Main game loop
    bool GameLoop();

    // Display error massage
    void DisplayErrorMsg( const std::string & title, const std::string & msg );

    // Is the game running?
    bool IsGameRunning() const;

private:

    // Game start init
    void Init();

    // Handle events
    bool HandleEvent( const CEvent & rEvent );

    // Handle the state change
    bool DoStateChange();

    // Update animations, Move sprites, Check for collision
    void Update();

    // Transform game objects
    void Transform();

    // Start the game
    void StartGame();

    // Stop the game
    void StopGame();

    // Do the rendering
    void render();

    // Poll for game events
    void PollEvents();

private:

    // The window we'll be rendering to
    IWindow * m_pWindow;

    // flag to indicate the game is running
    bool m_gameRunning;

    // Restart the frame timer on the next frame (first frame or state change)
    bool m_restartTimer;

    // The newest window size the frame's events sent, if any
    std::optional<CSize<int>> m_pendingResize;

    // scoped pointer Game State
    std::unique_ptr<iGameState> spGameState;

};

#endif  // __game_h__
