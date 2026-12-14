//
//  FILE:  gamepadmapping.cpp
//  DESC:  SDL's gamecontrollerdb mappings, shared by the platform gamepad
//         readers. Parsing and matching follow SDL_gamepad.c.
//

// Physical component dependency
#include <system/gamepadmapping.h>

// Game lib dependencies
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <algorithm>
#include <memory>
#include <cstring>
#include <cstdlib>
#include <cctype>

namespace NGamepadMapping
{
    namespace
    {
        // Gamepad button and axis names in the mapping database
        struct STargetName
        {
            const char * pName;
            bool axis;
            int target;
        };

        const STargetName TARGET_NAME[] = {
            { "a", false, GAMEPAD_BUTTON_A },
            { "b", false, GAMEPAD_BUTTON_B },
            { "x", false, GAMEPAD_BUTTON_X },
            { "y", false, GAMEPAD_BUTTON_Y },
            { "back", false, GAMEPAD_BUTTON_BACK },
            { "guide", false, GAMEPAD_BUTTON_GUIDE },
            { "start", false, GAMEPAD_BUTTON_START },
            { "leftstick", false, GAMEPAD_BUTTON_LEFT_STICK },
            { "rightstick", false, GAMEPAD_BUTTON_RIGHT_STICK },
            { "leftshoulder", false, GAMEPAD_BUTTON_LEFT_SHOULDER },
            { "rightshoulder", false, GAMEPAD_BUTTON_RIGHT_SHOULDER },
            { "dpup", false, GAMEPAD_BUTTON_DPAD_UP },
            { "dpdown", false, GAMEPAD_BUTTON_DPAD_DOWN },
            { "dpleft", false, GAMEPAD_BUTTON_DPAD_LEFT },
            { "dpright", false, GAMEPAD_BUTTON_DPAD_RIGHT },
            { "leftx", true, GAMEPAD_AXIS_LEFTX },
            { "lefty", true, GAMEPAD_AXIS_LEFTY },
            { "rightx", true, GAMEPAD_AXIS_RIGHTX },
            { "righty", true, GAMEPAD_AXIS_RIGHTY },
            { "lefttrigger", true, GAMEPAD_AXIS_LEFT_TRIGGER },
            { "righttrigger", true, GAMEPAD_AXIS_RIGHT_TRIGGER } };


        //
        //  DESC: Read a GUID from 32 hex digits. Returns false if it isn't one.
        //
        bool ParseGuid( std::string_view str, TGuid & guid )
        {
            bool valid = (str.size() == guid.size() * 2);

            for( size_t i = 0; valid && (i < str.size()); ++i )
            {
                const char c = str[i];
                const int digit = std::isdigit( (unsigned char)c ) ? (c - '0') :
                                  ((c >= 'a') && (c <= 'f')) ? (c - 'a' + 10) :
                                  ((c >= 'A') && (c <= 'F')) ? (c - 'A' + 10) : -1;

                valid = (digit >= 0);
                guid[i / 2] = (i % 2 == 0) ? (digit << 4) : (guid[i / 2] | digit);
            }

            return valid;
        }


        //
        //  DESC: Set a binding's gamepad target from its name, with an optional
        //        + or - for half of an axis. Returns false for names this
        //        engine doesn't use, such as misc1 or paddle1.
        //
        bool ParseTarget( std::string_view name, SBind & bind )
        {
            char half = 0;
            if( name.starts_with( '+' ) || name.starts_with( '-' ) )
            {
                half = name[0];
                name.remove_prefix( 1 );
            }

            const STargetName * pTarget = nullptr;
            for( const auto & target : TARGET_NAME )
            {
                if( name == target.pName )
                    pTarget = &target;
            }

            if( pTarget != nullptr )
            {
                bind.toAxis = pTarget->axis;

                if( pTarget->axis )
                {
                    bind.axis = EGamepadAxis(pTarget->target);
                    bind.outMin = 0;
                    bind.outMax = AXIS_MAX;

                    if( (bind.axis != GAMEPAD_AXIS_LEFT_TRIGGER) && (bind.axis != GAMEPAD_AXIS_RIGHT_TRIGGER) )
                    {
                        if( half == '-' )
                            bind.outMax = AXIS_MIN;
                        else if( half != '+' )
                            bind.outMin = AXIS_MIN;
                    }
                }
                else
                {
                    bind.button = EGamepadButton(pTarget->target);
                }
            }

            return (pTarget != nullptr);
        }


        //
        //  DESC: Set a binding's joystick input: bN, hN.M, or aN with an
        //        optional + or - for half the axis and ~ to invert it.
        //        Returns false if it isn't one or the pad doesn't have it.
        //
        bool ParseInput( std::string_view str, const SJoystick & joystick, SBind & bind )
        {
            char half = 0;
            if( str.starts_with( '+' ) || str.starts_with( '-' ) )
            {
                half = str[0];
                str.remove_prefix( 1 );
            }

            const bool invert = str.ends_with( '~' );
            if( invert )
                str.remove_suffix( 1 );

            bool valid = (str.size() >= 2) && std::isdigit( (unsigned char)str[1] );
            if( valid )
            {
                bind.index = std::atoi( std::string( str.substr( 1 ) ).c_str() );

                if( str[0] == 'b' )
                {
                    bind.input = INPUT_BUTTON;
                    valid = ((size_t)bind.index < joystick.buttonDown.size());
                }
                else if( str[0] == 'a' )
                {
                    bind.input = INPUT_AXIS;
                    bind.inMin = (half == 0) ? AXIS_MIN : 0;
                    bind.inMax = (half == '-') ? AXIS_MIN : AXIS_MAX;
                    if( invert )
                        std::swap( bind.inMin, bind.inMax );

                    valid = ((size_t)bind.index < joystick.axisValue.size());
                }
                else if( (str[0] == 'h') && (str.find( '.' ) != std::string_view::npos) )
                {
                    bind.input = INPUT_HAT;
                    bind.hatMask = std::atoi( std::string( str.substr( str.find( '.' ) + 1 ) ).c_str() );
                    valid = ((size_t)bind.index < joystick.hatMask.size());
                }
                else
                {
                    valid = false;
                }
            }

            return valid;
        }
    }


    //
    //  DESC: Load the lines of the mapping database for a platform. Lines
    //        for other platforms and lines that don't parse are skipped, as
    //        in SDL. A line with no platform is for every platform.
    //
    std::vector<SDbEntry> LoadDb( const std::string & filePath, std::string_view platformName )
    {
        std::vector<SDbEntry> dbVec;

        size_t size = 0;
        const std::shared_ptr<char[]> spBuf = NGenFunc::FileToBuf( filePath, size );
        std::string_view text( spBuf.get() );

        while( !text.empty() )
        {
            const size_t lineEnd = std::min( text.find_first_of( "\r\n" ), text.size() );
            const std::string_view line = text.substr( 0, lineEnd );
            text.remove_prefix( std::min( lineEnd + 1, text.size() ) );

            const size_t guidEnd = line.find( ',' );
            const size_t nameEnd = (guidEnd == std::string_view::npos) ? guidEnd : line.find( ',', guidEnd + 1 );

            SDbEntry entry;
            if( !line.starts_with( '#' ) && (nameEnd != std::string_view::npos) && ParseGuid( line.substr( 0, guidEnd ), entry.guid ) )
            {
                entry.name = line.substr( guidEnd + 1, nameEnd - guidEnd - 1 );
                entry.bindings = line.substr( nameEnd + 1 );

                const size_t crc = entry.bindings.find( "crc:" );
                if( crc != std::string::npos )
                    entry.crc = (int)std::strtol( entry.bindings.c_str() + crc + 4, nullptr, 16 );

                std::string_view platform;
                const size_t platformStart = entry.bindings.find( "platform:" );
                if( platformStart != std::string::npos )
                {
                    platform = std::string_view( entry.bindings ).substr( platformStart + 9 );
                    platform = platform.substr( 0, platform.find( ',' ) );
                }

                if( platform.empty() || (platform == platformName) )
                    dbVec.push_back( entry );
            }
        }

        return dbVec;
    }


    //
    //  DESC: Build a GUID as SDL_CreateJoystickGUID() does, with the name
    //        CRC left out, as SDL does when it matches mappings
    //
    TGuid MakeGuid( uint16_t bus, uint16_t vendor, uint16_t product, uint16_t version, const std::string & name )
    {
        TGuid guid = {};
        auto put16 = [&guid]( int index, uint16_t value )
            { guid[index] = value & 0xff; guid[index + 1] = value >> 8; };

        put16( 0, bus );

        if( vendor != 0 )
        {
            put16( 4, vendor );
            put16( 8, product );
            put16( 12, version );
        }
        else
        {
            std::memcpy( &guid[4], name.c_str(), std::min<size_t>( name.size(), guid.size() - 5 ) );
        }

        return guid;
    }


    //
    //  DESC: SDL's CRC16 (SDL_crc16), used for the name in a GUID
    //
    uint16_t Crc16( const std::string & str )
    {
        uint16_t crc = 0;

        for( unsigned char c : str )
        {
            uint8_t r = (uint8_t)crc ^ c;
            uint16_t byteCrc = 0;
            for( int i = 0; i < 8; ++i )
            {
                byteCrc = (((byteCrc ^ r) & 1) ? 0xA001 : 0) ^ (byteCrc >> 1);
                r >>= 1;
            }

            crc = byteCrc ^ (crc >> 8);
        }

        return crc;
    }


    //
    //  DESC: Find a pad's line, as SDL does: a later line wins, a line with
    //        a crc field must match the name's CRC, and if no line matches
    //        the version, one that ignores it is used (for pads with a
    //        vendor and product).
    //
    const SDbEntry * FindMapping( const std::vector<SDbEntry> & dbVec, const TGuid & guid, int crc, bool tryWithoutVersion )
    {
        const SDbEntry * pEntry = nullptr;
        const int passes = tryWithoutVersion ? 2 : 1;

        for( int pass = 0; (pass < passes) && (pEntry == nullptr); ++pass )
        {
            for( size_t i = dbVec.size(); (i-- > 0) && (pEntry == nullptr); )
            {
                TGuid entryGuid = dbVec[i].guid;
                TGuid padGuid = guid;

                // The second pass ignores the version
                if( pass == 1 )
                {
                    entryGuid[12] = entryGuid[13] = 0;
                    padGuid[12] = padGuid[13] = 0;
                }

                if( (entryGuid == padGuid) && ((dbVec[i].crc < 0) || (dbVec[i].crc == crc)) )
                    pEntry = &dbVec[i];
            }
        }

        return pEntry;
    }


    //
    //  DESC: Add the bindings of a mapping string, such as "a:b0,leftx:a0".
    //        Fields this engine doesn't use, such as platform, are skipped.
    //
    void AddBindings( SJoystick & joystick, std::string_view bindings )
    {
        while( !bindings.empty() )
        {
            const size_t fieldEnd = std::min( bindings.find( ',' ), bindings.size() );
            const std::string_view field = bindings.substr( 0, fieldEnd );
            bindings.remove_prefix( std::min( fieldEnd + 1, bindings.size() ) );

            const size_t colon = field.find( ':' );
            SBind bind;
            if( (colon != std::string_view::npos) &&
                ParseTarget( field.substr( 0, colon ), bind ) &&
                ParseInput( field.substr( colon + 1 ), joystick, bind ) )
            {
                joystick.bindVec.push_back( bind );
            }
        }
    }


    //
    //  DESC: Scale a raw axis value to AXIS_MIN to AXIS_MAX
    //
    int ScaleAxis( int64_t value, int64_t min, int64_t max )
    {
        const int64_t range = std::max<int64_t>( max - min, 1 );
        return (int)std::clamp<int64_t>( (value - min) * (AXIS_MAX - AXIS_MIN) / range + AXIS_MIN, AXIS_MIN, AXIS_MAX );
    }


    //
    //  DESC: Turn the joystick into gamepad buttons and axes through its
    //        bindings. When several bindings drive one axis, the furthest
    //        from center wins. Gamepad y axes are +y down in the mapping,
    //        as in SDL, and +y up in this engine.
    //
    void BuildState( const SJoystick & joystick, CGamepadMgr::SState & state )
    {
        state = CGamepadMgr::SState();

        for( const auto & bind : joystick.bindVec )
        {
            bool active = false;
            float position = 1.f;

            if( bind.input == INPUT_BUTTON )
            {
                active = joystick.buttonDown[bind.index];
            }
            else if( bind.input == INPUT_HAT )
            {
                active = ((joystick.hatMask[bind.index] & bind.hatMask) != 0);
            }
            else
            {
                const int value = joystick.axisValue[bind.index];
                active = (value >= std::min( bind.inMin, bind.inMax )) && (value <= std::max( bind.inMin, bind.inMax ));
                position = (float)(value - bind.inMin) / (float)(bind.inMax - bind.inMin);
            }

            if( active && bind.toAxis )
            {
                const int value = bind.outMin + (int)(position * (bind.outMax - bind.outMin));
                if( std::abs( value ) > std::abs( state.axis[bind.axis] ) )
                    state.axis[bind.axis] = value;
            }
            else if( active && (position >= 0.5f) )
            {
                state.buttons |= (uint32_t)1 << bind.button;
            }
        }

        for( int axis = 0; axis < GAMEPAD_AXIS_LEFT_TRIGGER; ++axis )
        {
            state.axis[axis] = std::clamp( state.axis[axis], -AXIS_MAX, AXIS_MAX );
            if( (axis == GAMEPAD_AXIS_LEFTY) || (axis == GAMEPAD_AXIS_RIGHTY) )
                state.axis[axis] = -state.axis[axis];
        }
    }
}
