
//
//  FILE:  game.h
//  DESC:  CGame class. Hosts the script game: starts the engine,
//         registers the script bindings, polls the window, and runs
//         the script's main() once per frame.
//

#ifndef __game_h__
#define __game_h__

// Game lib dependencies
#include <system/event.h>
#include <common/size.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <optional>

// Forward declaration(s)
class IWindow;
class asIScriptContext;
class asIScriptGeneric;

class CGame
{
public:

    // Constructor
    CGame();

    // Destructor
    ~CGame();

    // Load the settings and cameras, start the systems, create the window,
    // and prepare the script's main()
    void Create();

    // Run one frame of the scripts. False once the script's main() returns.
    bool GameLoop();

    // Display error massage
    void DisplayErrorMsg( const std::string & title, const std::string & msg );

private:

    // Register the script bindings
    void RegisterScripts();

    // Poll for game events. Bound for script as PollEvents().
    void PollEvents();

    // PollEvents() script wrapper
    static void PollEventsScript( asIScriptGeneric * pScriptGen );

    // Handle events
    void HandleEvent( const CEvent & rEvent );

private:

    // The window we'll be rendering to
    IWindow * m_pWindow;

    // The newest window size the frame's events sent, if any
    std::optional<CSize<int>> m_pendingResize;

    // The script's main() runs in its own context list, so the loop ends
    // when it returns even while spawned scripts still run
    std::vector<asIScriptContext *> m_pMainContextVec;

};

#endif  // __game_h__
