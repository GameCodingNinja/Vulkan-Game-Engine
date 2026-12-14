//
//  FILE:  gamepadmapping.h
//  DESC:  SDL's gamecontrollerdb mappings, shared by the platform gamepad
//         readers. A pad is read as an SDL joystick (numbered buttons,
//         axes, and hats), and a binding list turns that into gamepad
//         buttons and axes.
//

#ifndef __gamepad_mapping_h__
#define __gamepad_mapping_h__

// Game lib dependencies
#include <system/gamepadmanager.h>

// Standard lib dependencies
#include <array>
#include <vector>
#include <string>
#include <string_view>
#include <cstdint>

namespace NGamepadMapping
{
    // SDL joystick axis range
    const int AXIS_MIN = -32768;
    const int AXIS_MAX = 32767;

    // Hat masks, as in SDL
    const uint8_t HAT_UP = 1;
    const uint8_t HAT_RIGHT = 2;
    const uint8_t HAT_DOWN = 4;
    const uint8_t HAT_LEFT = 8;

    // An SDL joystick GUID
    using TGuid = std::array<uint8_t, 16>;

    // A line of the mapping database
    struct SDbEntry
    {
        TGuid guid = {};
        int crc = -1;           // -1 when the line has no crc field
        std::string name;
        std::string bindings;   // The fields after the name
    };

    // What a binding reads
    enum EInput : uint8_t
    {
        INPUT_BUTTON,
        INPUT_AXIS,
        INPUT_HAT
    };

    // A binding from a joystick button, axis, or hat to a gamepad button or axis.
    // Axis ranges follow SDL: a half axis binding acts only inside its half.
    struct SBind
    {
        EInput input = INPUT_BUTTON;
        int index = 0;
        int hatMask = 0;
        int inMin = AXIS_MIN;
        int inMax = AXIS_MAX;

        bool toAxis = false;
        EGamepadAxis axis = GAMEPAD_AXIS_MAX;
        EGamepadButton button = GAMEPAD_BUTTON_MAX;
        int outMin = AXIS_MIN;
        int outMax = AXIS_MAX;
    };

    // A pad read as an SDL joystick, and its bindings
    struct SJoystick
    {
        std::vector<bool> buttonDown;
        std::vector<int> axisValue;     // AXIS_MIN to AXIS_MAX
        std::vector<uint8_t> hatMask;   // HAT_UP, ...
        std::vector<SBind> bindVec;
    };

    // Load the lines of the mapping database for a platform, such as "Linux"
    std::vector<SDbEntry> LoadDb( const std::string & filePath, std::string_view platform );

    // Build a GUID as SDL_CreateJoystickGUID() does, with the name CRC left out
    TGuid MakeGuid( uint16_t bus, uint16_t vendor, uint16_t product, uint16_t version, const std::string & name );

    // SDL's CRC16 (SDL_crc16), used for the name in a GUID
    uint16_t Crc16( const std::string & str );

    // Find a pad's line as SDL does. Null if there's none.
    const SDbEntry * FindMapping( const std::vector<SDbEntry> & dbVec, const TGuid & guid, int crc, bool tryWithoutVersion );

    // Add the bindings of a mapping string, such as "a:b0,leftx:a0"
    void AddBindings( SJoystick & joystick, std::string_view bindings );

    // Scale a raw axis value to AXIS_MIN to AXIS_MAX
    int ScaleAxis( int64_t value, int64_t min, int64_t max );

    // Turn the joystick into gamepad buttons and axes through its bindings
    void BuildState( const SJoystick & joystick, CGamepadMgr::SState & state );
}

#endif
