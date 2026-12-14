//
//  FILE:  gamepadmanager.h
//  DESC:  Finds gamepads, including ones plugged in while the game runs,
//         and pushes their buttons and axes onto the event queue
//

#ifndef __gamepad_manager_h__
#define __gamepad_manager_h__

// Game lib dependencies
#include <system/event.h>

// Standard lib dependencies
#include <array>
#include <vector>
#include <memory>
#include <string>
#include <cstdint>

class CGamepadMgr
{
public:

    // A gamepad's buttons, one bit per EGamepadButton, and its axes
    struct SState
    {
        uint32_t buttons = 0;
        std::array<int, GAMEPAD_AXIS_MAX> axis = {};
    };

    // Get the instance of the singleton class
    static CGamepadMgr & Instance()
    {
        static CGamepadMgr gamepadMgr;
        return gamepadMgr;
    }

    // Open the gamepads plugged in now and start watching for more. Pads
    // are mapped through SDL's gamecontrollerdb file, except XInput pads on
    // Windows, which need no mapping.
    void init( const std::string & mappingFile );

    // Read the gamepads and push their events. Call once per frame, before the event queue is read.
    void poll();

    // Close the gamepads
    void cleanup();

    // While the window doesn't have focus, the gamepads read as idle
    void setFocus( bool focus );

    // Number of gamepads plugged in
    size_t getCount() const;

    // Platform data, defined by linuxgamepad.cpp or windowsgamepad.cpp.
    // Public only so the Windows message handler can reach it.
    struct SPlatform;

private:

    CGamepadMgr();
    ~CGamepadMgr();

    // A gamepad plugged in
    struct SPad
    {
        int id = 0;
        SState rawState;
        SState state;
    };

    // Add a gamepad with the lowest free ID and push its added event
    SPad & addPad();

    // Push the pad's release events, then its removal, and remove it
    void removePad( size_t index );

    // Push the events between the pad's last state and its raw state
    void updatePad( SPad & pad );

    // Open a device if it's a gamepad that isn't open yet, and close one
    #if defined(__linux__)
    void openDevice( const std::string & path );
    #elif defined(_WIN32)
    void openDevice( int userIndex );
    void openRawDevice( void * hDevice );
    #endif
    void closeDevice( size_t index );

private:

    // Platform data
    std::unique_ptr<SPlatform> m_spPlatform;

    // Gamepads plugged in, in the platform data's order
    std::vector<SPad> m_padVec;

    // Window focus
    bool m_focus;
};

#endif
