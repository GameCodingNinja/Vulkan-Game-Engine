//
//  FILE:  linuxgamepad.cpp
//  DESC:  Linux gamepads, read from their evdev nodes in /dev/input.
//         inotify finds pads plugged in later. As in SDL, a node's keys,
//         axes, and digital hats are numbered like an SDL joystick, and a
//         binding list turns them into gamepad buttons and axes. The list
//         comes from SDL's gamecontrollerdb when the pad's GUID is in it,
//         otherwise from SDL's guessed Linux gamepad mapping
//         (LINUX_JoystickGetGamepadMapping).
//

// Physical component dependency
#include <system/gamepadmanager.h>

// Game lib dependencies
#include <system/gamepadmapping.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <string>
#include <algorithm>
#include <filesystem>
#include <climits>
#include <strings.h>
#include <cstdlib>
#include <fstream>
#include <sstream>

// Linux dependencies
#include <linux/input.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>

namespace
{
    const char * INPUT_DIR = "/dev/input";

    const int USB_VENDOR_SONY = 0x054c;

    // The pad Steam Input creates for the pads it handles
    const int USB_VENDOR_VALVE = 0x28de;
    const int USB_PRODUCT_STEAM_VIRTUAL_GAMEPAD = 0x11ff;

    // Hats, as pairs of absolute axes from ABS_HAT0X
    const int HAT_COUNT = 4;

    // Bit arrays filled by EVIOCGBIT and EVIOCGKEY
    const size_t BITS_PER_LONG = sizeof(unsigned long) * CHAR_BIT;
    constexpr size_t NBits( size_t count ) { return (count + BITS_PER_LONG - 1) / BITS_PER_LONG; }

    bool TestBit( const unsigned long * pBits, int bit )
    {
        return ((pBits[bit / BITS_PER_LONG] >> (bit % BITS_PER_LONG)) & 1) != 0;
    }

    // Is this file name an event node, such as "event9"
    bool IsEventNode( const std::string & name )
    {
        return name.starts_with( "event" );
    }

    // An open gamepad node, in the same order as the manager's pads
    struct SDevice
    {
        int fd = -1;
        std::string path;

        // Joystick numbering of the node's keys, axes, and hats. -1 if unused.
        std::vector<int16_t> keyButton = std::vector<int16_t>( KEY_CNT, -1 );
        std::array<int8_t, ABS_CNT> absAxis;
        std::array<int8_t, HAT_COUNT> hatIndex;
        std::array<int, ABS_CNT> absMin = {};
        std::array<int, ABS_CNT> absMax = {};

        // Each digital hat's x and y: -1, 0, or 1
        std::vector<std::array<int, 2>> hatXY;

        // The kernel dropped events; skip to the end of the packet, then reread the state
        bool recovering = false;

        NGamepadMapping::SJoystick joystick;

        SDevice()
        {
            absAxis.fill( -1 );
            hatIndex.fill( -1 );
        }
    };
}

struct CGamepadMgr::SPlatform
{
    int inotifyFd = -1;
    std::vector<SDevice> deviceVec;
    std::vector<NGamepadMapping::SDbEntry> dbVec;

    // The SDL device filters Steam sets for the games it launches
    bool allowSteamVirtual = false;
    std::vector<uint32_t> ignoreVec;
    std::vector<uint32_t> exceptVec;
};

namespace
{
    //
    //  DESC: Read an SDL boolean environment variable, as SDL_GetHintBoolean() does
    //
    bool EnvBool( const char * pName )
    {
        const char * pValue = std::getenv( pName );
        return (pValue != nullptr) && (*pValue != '\0') && (*pValue != '0') && (strcasecmp( pValue, "false" ) != 0);
    }


    //
    //  DESC: Read a VID/PID list from an SDL environment variable, as
    //        SDL_LoadVIDPIDListFromHint() does: "0xAAAA/0xBBBB,0xCCCC/0xDDDD",
    //        or "@file" to read the list from a file
    //
    std::vector<uint32_t> EnvVidPidList( const char * pName )
    {
        std::vector<uint32_t> list;
        std::string text = (std::getenv( pName ) != nullptr) ? std::getenv( pName ) : "";

        if( text.starts_with( '@' ) )
        {
            std::ifstream file( text.substr( 1 ) );
            std::stringstream stream;
            stream << file.rdbuf();
            text = stream.str();
        }

        size_t spot = 0;
        while( (spot = text.find( "0x", spot )) != std::string::npos )
        {
            char * pEnd = nullptr;
            const uint32_t vendor = (uint16_t)std::strtol( text.c_str() + spot, &pEnd, 0 );
            spot = text.find( "0x", pEnd - text.c_str() );

            if( spot != std::string::npos )
            {
                const uint32_t product = (uint16_t)std::strtol( text.c_str() + spot, &pEnd, 0 );
                spot = pEnd - text.c_str();
                list.push_back( (vendor << 16) | product );
            }
        }

        return list;
    }


    //
    //  DESC: Should this pad be skipped, as SDL_ShouldIgnoreGamepad() decides.
    //        Steam's virtual pad is skipped unless Steam launched the game
    //        with Steam Input, which allows it and lists the real pads it
    //        stands for in SDL_GAMECONTROLLER_IGNORE_DEVICES, so each pad
    //        is read once.
    //
    bool IgnorePad( const input_id & inputId, bool allowSteamVirtual,
                    const std::vector<uint32_t> & ignoreVec, const std::vector<uint32_t> & exceptVec )
    {
        bool ignore = false;
        const uint32_t vidPid = ((uint32_t)inputId.vendor << 16) | inputId.product;
        auto inList = [vidPid]( const std::vector<uint32_t> & list )
            { return std::find( list.begin(), list.end(), vidPid ) != list.end(); };

        if( (inputId.vendor == USB_VENDOR_VALVE) && (inputId.product == USB_PRODUCT_STEAM_VIRTUAL_GAMEPAD) )
            ignore = !allowSteamVirtual;

        else if( !exceptVec.empty() )
            ignore = !inList( exceptVec );

        else
            ignore = inList( ignoreVec );

        return ignore;
    }


    //
    //  DESC: Build SDL's guessed mapping for a node that follows the Linux
    //        gamepad spec. Triggers can be ABS_HAT2Y/X (the spec),
    //        ABS_BRAKE/GAS (Android), or ABS_Z/RZ (older Xbox and
    //        PlayStation pads); pads without ABS_RX/RY use ABS_Z/RZ for the
    //        right stick. Xbox pads use BTN_X and BTN_Y; Sony pads use
    //        BTN_WEST and BTN_NORTH, which have the same codes the other way round.
    //
    std::string GuessBindings( const SDevice & device, bool sony )
    {
        std::string bindings;
        auto key = [&]( const char * pTarget, int code )
        {
            bool found = (device.keyButton[code] >= 0);
            if( found )
                bindings += NGenFunc::FormatString( "%s:b%d,", pTarget, device.keyButton[code] );
            return found;
        };
        auto abs = [&]( const char * pTarget, int code, const char * pHalf = "" )
        {
            bool found = (device.absAxis[code] >= 0);
            if( found )
                bindings += NGenFunc::FormatString( "%s:%sa%d,", pTarget, pHalf, device.absAxis[code] );
            return found;
        };

        key( "a", BTN_A );
        key( "b", BTN_B );
        key( "x", sony ? BTN_WEST : BTN_X );
        key( "y", sony ? BTN_NORTH : BTN_Y );
        key( "back", BTN_SELECT );
        key( "start", BTN_START );
        key( "guide", BTN_MODE );
        key( "leftstick", BTN_THUMBL );
        key( "rightstick", BTN_THUMBR );
        key( "leftshoulder", BTN_TL );
        key( "rightshoulder", BTN_TR );

        // Prefer the dpad buttons, then a digital hat, then hat axes
        if( !key( "dpup", BTN_DPAD_UP ) )
        {
            if( device.hatIndex[0] >= 0 )
                bindings += NGenFunc::FormatString( "dpup:h%d.1,dpright:h%d.2,dpdown:h%d.4,dpleft:h%d.8,",
                    device.hatIndex[0], device.hatIndex[0], device.hatIndex[0], device.hatIndex[0] );
            else
            {
                abs( "dpup", ABS_HAT0Y, "-" );
                abs( "dpdown", ABS_HAT0Y, "+" );
                abs( "dpleft", ABS_HAT0X, "-" );
                abs( "dpright", ABS_HAT0X, "+" );
            }
        }
        else
        {
            key( "dpdown", BTN_DPAD_DOWN );
            key( "dpleft", BTN_DPAD_LEFT );
            key( "dpright", BTN_DPAD_RIGHT );
        }

        const bool rightStickZ = (device.absAxis[ABS_RX] < 0) && (device.absAxis[ABS_Z] >= 0) && (device.absAxis[ABS_RZ] >= 0);

        abs( "leftx", ABS_X );
        abs( "lefty", ABS_Y );
        abs( "rightx", rightStickZ ? ABS_Z : ABS_RX );
        abs( "righty", rightStickZ ? ABS_RZ : ABS_RY );

        if( !abs( "lefttrigger", ABS_HAT2Y ) && !abs( "lefttrigger", ABS_BRAKE ) &&
            (rightStickZ || !abs( "lefttrigger", ABS_Z )) )
            key( "lefttrigger", BTN_TL2 );

        if( !abs( "righttrigger", ABS_HAT2X ) && !abs( "righttrigger", ABS_GAS ) &&
            (rightStickZ || !abs( "righttrigger", ABS_RZ )) )
            key( "righttrigger", BTN_TR2 );

        return bindings;
    }


    //
    //  DESC: Number the node's keys, axes, and digital hats as SDL does
    //        (ConfigJoystick): keys from BTN_JOYSTICK up, then the ones
    //        below it; hats whose axes run -1 to 1 or have no fuzz, flat,
    //        or resolution; then the other absolute axes.
    //
    void NumberInputs( SDevice & device, const unsigned long * pKeyBits, const unsigned long * pAbsBits )
    {
        int buttonCount = 0;
        for( int code = BTN_JOYSTICK; code < KEY_MAX; ++code )
        {
            if( TestBit( pKeyBits, code ) )
                device.keyButton[code] = buttonCount++;
        }

        for( int code = 0; code < BTN_JOYSTICK; ++code )
        {
            if( TestBit( pKeyBits, code ) )
                device.keyButton[code] = buttonCount++;
        }

        std::array<input_absinfo, ABS_CNT> absInfo = {};
        std::array<bool, ABS_CNT> hasAbs = {};
        for( int code = 0; code < ABS_MAX; ++code )
        {
            hasAbs[code] = TestBit( pAbsBits, code ) && (ioctl( device.fd, EVIOCGABS(code), &absInfo[code] ) >= 0);
            device.absMin[code] = absInfo[code].minimum;
            device.absMax[code] = absInfo[code].maximum;
        }

        int hatCount = 0;
        for( int hat = 0; hat < HAT_COUNT; ++hat )
        {
            const int x = ABS_HAT0X + (hat * 2);
            bool any = false;
            bool unitRange = true;
            bool noFilter = true;

            for( int code = x; code <= x + 1; ++code )
            {
                if( hasAbs[code] )
                {
                    any = true;
                    unitRange = unitRange && (absInfo[code].minimum == -1) && (absInfo[code].maximum == 1);
                    noFilter = noFilter && (absInfo[code].fuzz == 0) && (absInfo[code].flat == 0) && (absInfo[code].resolution == 0);
                }
            }

            if( any && (unitRange || noFilter) )
                device.hatIndex[hat] = hatCount++;
        }

        int axisCount = 0;
        for( int code = 0; code < ABS_MAX; ++code )
        {
            const bool digitalHat = (code >= ABS_HAT0X) && (code <= ABS_HAT3Y) && (device.hatIndex[(code - ABS_HAT0X) / 2] >= 0);

            if( hasAbs[code] && !digitalHat )
                device.absAxis[code] = axisCount++;
        }

        device.joystick.buttonDown.assign( buttonCount, false );
        device.joystick.axisValue.assign( axisCount, 0 );
        device.joystick.hatMask.assign( hatCount, 0 );
        device.hatXY.assign( hatCount, { 0, 0 } );
    }


    //
    //  DESC: Set the joystick state from an evdev key or absolute axis
    //
    void SetKey( SDevice & device, int code, bool down )
    {
        if( (code >= 0) && (code < KEY_CNT) && (device.keyButton[code] >= 0) )
            device.joystick.buttonDown[device.keyButton[code]] = down;
    }

    void SetAbs( SDevice & device, int code, int value )
    {
        if( (code >= 0) && (code < ABS_CNT) )
        {
            const int min = device.absMin[code];
            const int max = device.absMax[code];
            const int hat = (code - ABS_HAT0X) / 2;

            if( (code >= ABS_HAT0X) && (code <= ABS_HAT3Y) && (device.hatIndex[hat] >= 0) )
            {
                using namespace NGamepadMapping;

                const int center = (min + max) / 2;
                auto & xy = device.hatXY[device.hatIndex[hat]];
                xy[(code - ABS_HAT0X) % 2] = (value < center) ? -1 : ((value > center) ? 1 : 0);

                device.joystick.hatMask[device.hatIndex[hat]] =
                    ((xy[1] < 0) ? HAT_UP : 0) | ((xy[0] > 0) ? HAT_RIGHT : 0) |
                    ((xy[1] > 0) ? HAT_DOWN : 0) | ((xy[0] < 0) ? HAT_LEFT : 0);
            }
            else if( device.absAxis[code] >= 0 )
            {
                device.joystick.axisValue[device.absAxis[code]] = NGamepadMapping::ScaleAxis( value, min, max );
            }
        }
    }


    //
    //  DESC: Read the node's current keys and axes, as when it opens or after
    //        the kernel dropped events (SYN_DROPPED)
    //
    void ReadCurrentState( SDevice & device )
    {
        unsigned long keyState[NBits(KEY_CNT)] = {};
        ioctl( device.fd, EVIOCGKEY(sizeof(keyState)), keyState );
        for( int code = 0; code < KEY_CNT; ++code )
            SetKey( device, code, TestBit( keyState, code ) );

        for( int code = 0; code < ABS_CNT; ++code )
        {
            const bool hat = (code >= ABS_HAT0X) && (code <= ABS_HAT3Y) && (device.hatIndex[(code - ABS_HAT0X) / 2] >= 0);

            input_absinfo absInfo = {};
            if( (hat || (device.absAxis[code] >= 0)) && (ioctl( device.fd, EVIOCGABS(code), &absInfo ) >= 0) )
                SetAbs( device, code, absInfo.value );
        }
    }
}


//
//  DESC: Constructor
//
CGamepadMgr::CGamepadMgr()
    : m_focus(true)
{
}


//
//  DESC: Load the mapping database, open the gamepads plugged in now, and
//        start watching for more
//
void CGamepadMgr::init( const std::string & mappingFile )
{
    m_spPlatform = std::make_unique<SPlatform>();
    m_spPlatform->dbVec = NGamepadMapping::LoadDb( mappingFile, "Linux" );
    m_spPlatform->allowSteamVirtual = EnvBool( "SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD" );
    m_spPlatform->ignoreVec = EnvVidPidList( "SDL_GAMECONTROLLER_IGNORE_DEVICES" );
    m_spPlatform->exceptVec = EnvVidPidList( "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT" );

    // Without inotify, pads plugged in later aren't found
    m_spPlatform->inotifyFd = inotify_init1( IN_NONBLOCK | IN_CLOEXEC );
    if( (m_spPlatform->inotifyFd >= 0) &&
        (inotify_add_watch( m_spPlatform->inotifyFd, INPUT_DIR, IN_CREATE | IN_ATTRIB | IN_MOVED_TO | IN_DELETE | IN_MOVED_FROM ) < 0) )
    {
        close( m_spPlatform->inotifyFd );
        m_spPlatform->inotifyFd = -1;
    }

    if( m_spPlatform->inotifyFd < 0 )
        NGenFunc::PostDebugMsg( "Gamepads plugged in later won't be found (no inotify)" );

    // Open in node order so IDs stay the same between runs
    std::vector<std::string> pathVec;
    std::error_code error;
    for( const auto & entry : std::filesystem::directory_iterator( INPUT_DIR, error ) )
    {
        if( IsEventNode( entry.path().filename().string() ) )
            pathVec.push_back( entry.path().string() );
    }

    std::sort( pathVec.begin(), pathVec.end(), []( const std::string & a, const std::string & b )
        { return (a.size() != b.size()) ? (a.size() < b.size()) : (a < b); } );

    for( const auto & path : pathVec )
        openDevice( path );
}


//
//  DESC: Open an event node if it's a gamepad that isn't open yet: one in
//        the mapping database, or one that follows the Linux gamepad spec.
//        Nodes that can't be opened, such as ones udev hasn't given
//        permissions to yet, are tried again on their next inotify
//        attribute change.
//
void CGamepadMgr::openDevice( const std::string & path )
{
    auto & deviceVec = m_spPlatform->deviceVec;
    const bool isOpen = std::any_of( deviceVec.begin(), deviceVec.end(), [&path]( const SDevice & device ){ return device.path == path; } );

    const int fd = isOpen ? -1 : open( path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC );
    if( fd >= 0 )
    {
        unsigned long keyBits[NBits(KEY_CNT)] = {};
        unsigned long absBits[NBits(ABS_CNT)] = {};
        input_id inputId = {};
        char name[128] = {};

        ioctl( fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits );
        ioctl( fd, EVIOCGBIT(EV_ABS, sizeof(absBits)), absBits );
        ioctl( fd, EVIOCGID, &inputId );
        ioctl( fd, EVIOCGNAME(sizeof(name) - 1), name );

        // Pads such as the DualShock 4 add motion sensor and touchpad nodes
        // with the pad's IDs. Skip them as SDL does (SDL_EVDEV_GuessDeviceClass),
        // along with pads Steam's filters exclude.
        unsigned long propBits[NBits(INPUT_PROP_CNT)] = {};
        ioctl( fd, EVIOCGPROP(sizeof(propBits)), propBits );

        const bool notPad =
            TestBit( propBits, INPUT_PROP_ACCELEROMETER ) || TestBit( propBits, INPUT_PROP_POINTING_STICK ) ||
            TestBit( propBits, INPUT_PROP_BUTTONPAD ) || TestBit( propBits, INPUT_PROP_TOPBUTTONPAD ) ||
            TestBit( propBits, INPUT_PROP_SEMI_MT ) || TestBit( keyBits, BTN_TOOL_FINGER ) ||
            TestBit( keyBits, BTN_TOUCH ) || TestBit( keyBits, BTN_MOUSE ) ||
            std::all_of( std::begin(keyBits), std::end(keyBits), []( unsigned long bits ){ return bits == 0; } ) ||
            IgnorePad( inputId, m_spPlatform->allowSteamVirtual, m_spPlatform->ignoreVec, m_spPlatform->exceptVec );

        const NGamepadMapping::SDbEntry * pEntry = notPad ? nullptr :
            NGamepadMapping::FindMapping( m_spPlatform->dbVec,
                NGamepadMapping::MakeGuid( inputId.bustype, inputId.vendor, inputId.product, inputId.version, name ),
                NGamepadMapping::Crc16( name ), (inputId.vendor != 0) && (inputId.product != 0) );

        if( notPad || ((pEntry == nullptr) && !TestBit( keyBits, BTN_GAMEPAD )) )
        {
            close( fd );
        }
        else
        {
            SDevice device;
            device.fd = fd;
            device.path = path;
            NumberInputs( device, keyBits, absBits );

            if( pEntry != nullptr )
                NGamepadMapping::AddBindings( device.joystick, pEntry->bindings );
            else
                NGamepadMapping::AddBindings( device.joystick, GuessBindings( device, inputId.vendor == USB_VENDOR_SONY ) );

            // Start from the pad's current state
            ReadCurrentState( device );

            SPad & pad = addPad();
            NGamepadMapping::BuildState( device.joystick, pad.rawState );
            updatePad( pad );

            NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Gamepad added: %d - %s (%s, %s)", pad.id, name, path.c_str(),
                (pEntry != nullptr) ? ("mapping \"" + pEntry->name + "\"").c_str() : "guessed mapping" ) );

            deviceVec.push_back( std::move( device ) );
        }
    }
}


//
//  DESC: Close a device and remove its pad
//
void CGamepadMgr::closeDevice( size_t index )
{
    close( m_spPlatform->deviceVec[index].fd );
    m_spPlatform->deviceVec.erase( m_spPlatform->deviceVec.begin() + index );
    removePad( index );
}


//
//  DESC: Read the gamepads and push their events
//
void CGamepadMgr::poll()
{
    if( m_spPlatform != nullptr )
    {
        auto & deviceVec = m_spPlatform->deviceVec;

        // Nodes added or removed
        if( m_spPlatform->inotifyFd >= 0 )
        {
            alignas(inotify_event) char buf[4096];
            ssize_t size;
            while( (size = read( m_spPlatform->inotifyFd, buf, sizeof(buf) )) > 0 )
            {
                for( ssize_t offset = 0; offset < size; )
                {
                    const inotify_event * pEvent = reinterpret_cast<const inotify_event *>(buf + offset);

                    if( (pEvent->len > 0) && IsEventNode( pEvent->name ) )
                    {
                        const std::string path = std::string(INPUT_DIR) + "/" + pEvent->name;

                        if( (pEvent->mask & (IN_CREATE | IN_ATTRIB | IN_MOVED_TO)) != 0 )
                        {
                            openDevice( path );
                        }
                        else
                        {
                            for( size_t i = deviceVec.size(); i-- > 0; )
                            {
                                if( deviceVec[i].path == path )
                                    closeDevice( i );
                            }
                        }
                    }

                    offset += sizeof(inotify_event) + pEvent->len;
                }
            }
        }

        // Input. A read error other than "nothing to read" means the pad is gone.
        for( size_t i = deviceVec.size(); i-- > 0; )
        {
            SDevice & device = deviceVec[i];

            input_event eventAry[64];
            ssize_t size;
            while( (size = read( device.fd, eventAry, sizeof(eventAry) )) > 0 )
            {
                const size_t count = size / sizeof(input_event);
                for( size_t j = 0; j < count; ++j )
                {
                    const input_event & event = eventAry[j];

                    if( (event.type == EV_SYN) && (event.code == SYN_DROPPED) )
                    {
                        device.recovering = true;
                    }
                    else if( (event.type == EV_SYN) && (event.code == SYN_REPORT) && device.recovering )
                    {
                        device.recovering = false;
                        ReadCurrentState( device );
                    }
                    else if( !device.recovering && (event.type == EV_KEY) )
                    {
                        SetKey( device, event.code, event.value != 0 );
                    }
                    else if( !device.recovering && (event.type == EV_ABS) )
                    {
                        SetAbs( device, event.code, event.value );
                    }
                }
            }

            if( (size < 0) && (errno != EAGAIN) && (errno != EINTR) )
            {
                closeDevice( i );
            }
            else
            {
                NGamepadMapping::BuildState( device.joystick, m_padVec[i].rawState );
                updatePad( m_padVec[i] );
            }
        }
    }
}


//
//  DESC: Close the gamepads
//
void CGamepadMgr::cleanup()
{
    if( m_spPlatform != nullptr )
    {
        for( auto & device : m_spPlatform->deviceVec )
            close( device.fd );

        if( m_spPlatform->inotifyFd >= 0 )
            close( m_spPlatform->inotifyFd );

        m_spPlatform.reset();
    }

    m_padVec.clear();
}


//
//  DESC: Destructor
//
CGamepadMgr::~CGamepadMgr()
{
    cleanup();
}
