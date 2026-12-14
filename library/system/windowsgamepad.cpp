//
//  FILE:  windowsgamepad.cpp
//  DESC:  Windows gamepads. Xbox pads (and pads in Xbox mode) are read
//         through XInput, which has four user slots; an empty slot is
//         checked for a newly plugged in pad once a second, because asking
//         an empty slot is slow. Other pads are read through Raw Input as
//         HID joysticks, numbered the way DirectInput numbers them, and
//         mapped through the platform:Windows lines of SDL's
//         gamecontrollerdb, as SDL's DirectInput driver does. A Raw Input
//         pad the database doesn't list is ignored.
//

// Physical component dependency
#include <system/gamepadmanager.h>

// Game lib dependencies
#include <system/gamepadmapping.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <chrono>
#include <algorithm>
#include <string>

// Windows dependencies
#include <windows.h>
#include <xinput.h>
#include <hidsdi.h>
#include <hidpi.h>

namespace
{
    // How often empty XInput slots are checked
    const std::chrono::seconds EMPTY_SLOT_CHECK(1);

    // XInput buttons in EGamepadButton order, up to the triggers
    const WORD XINPUT_BUTTON[] = {
        XINPUT_GAMEPAD_A,
        XINPUT_GAMEPAD_B,
        XINPUT_GAMEPAD_X,
        XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_BACK,
        0,          // Guide, which XInputGetState doesn't report
        XINPUT_GAMEPAD_START,
        XINPUT_GAMEPAD_LEFT_THUMB,
        XINPUT_GAMEPAD_RIGHT_THUMB,
        XINPUT_GAMEPAD_LEFT_SHOULDER,
        XINPUT_GAMEPAD_RIGHT_SHOULDER,
        XINPUT_GAMEPAD_DPAD_UP,
        XINPUT_GAMEPAD_DPAD_DOWN,
        XINPUT_GAMEPAD_DPAD_LEFT,
        XINPUT_GAMEPAD_DPAD_RIGHT };

    // HID usages
    const USAGE USAGE_PAGE_GENERIC = 0x01;
    const USAGE USAGE_PAGE_BUTTON = 0x09;
    const USAGE USAGE_JOYSTICK = 0x04;
    const USAGE USAGE_GAMEPAD = 0x05;
    const USAGE USAGE_X = 0x30;
    const USAGE USAGE_DIAL = 0x37;
    const USAGE USAGE_HAT = 0x39;

    // SDL GUID buses
    const uint16_t BUS_USB = 0x03;
    const uint16_t BUS_BLUETOOTH = 0x05;

    // A HID value: an axis or a hat
    struct SValue
    {
        USAGE usage = 0;
        USHORT linkCollection = 0;
        LONG min = 0;
        LONG max = 0;
        ULONG bitSize = 0;
        bool hat = false;
        int index = 0;
    };

    // An open pad, in the same order as the manager's pads
    struct SDevice
    {
        // XInput slot, or -1 for a Raw Input pad
        int userIndex = -1;

        // Raw Input pad
        HANDLE hRaw = nullptr;
        std::vector<uint8_t> preparsed;
        std::vector<USAGE> buttonUsage;     // Sorted; the index is the joystick button
        std::vector<SValue> valueVec;
        std::vector<USAGE> usageBuf;
        NGamepadMapping::SJoystick joystick;
    };

    // Scale an XInput stick to -32767 to 32767. XInput sticks are already +y up.
    int Stick( SHORT value )
    {
        return std::max<int>( value, -32767 );
    }

    // Scale an XInput trigger from 0 to 255 to 0 to 32767
    int Trigger( BYTE value )
    {
        return (value * 32767) / 255;
    }
}

struct CGamepadMgr::SPlatform
{
    std::vector<SDevice> deviceVec;
    std::chrono::steady_clock::time_point lastSlotCheck;
    std::vector<NGamepadMapping::SDbEntry> dbVec;

    // Message-only window that receives the Raw Input messages
    HWND hWnd = nullptr;

    // Raw Input pads plugged in or removed since the last poll
    std::vector<HANDLE> arrivedVec;
    std::vector<HANDLE> removedVec;
};

namespace
{
    const wchar_t * WINDOW_CLASS = L"CGamepadMgrRawInput";

    //
    //  DESC: Convert a wide string to UTF-8
    //
    std::string ToUtf8( const std::wstring & wide )
    {
        std::string str;
        const int size = WideCharToMultiByte( CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr );
        if( size > 0 )
        {
            str.resize( size );
            WideCharToMultiByte( CP_UTF8, 0, wide.c_str(), (int)wide.size(), str.data(), size, nullptr, nullptr );
        }

        return str;
    }


    //
    //  DESC: Read a value's state from a report. A hat outside its range is centered.
    //        Hats with 8 positions start at up and turn clockwise; 4 position hats
    //        skip the diagonals.
    //
    void ReadValue( SDevice & device, const SValue & value, PCHAR pReport, ULONG reportSize )
    {
        using namespace NGamepadMapping;

        ULONG raw = 0;
        if( HidP_GetUsageValue( HidP_Input, USAGE_PAGE_GENERIC, value.linkCollection, value.usage, &raw,
                                reinterpret_cast<PHIDP_PREPARSED_DATA>(device.preparsed.data()), pReport, reportSize ) == HIDP_STATUS_SUCCESS )
        {
            int64_t signedValue = raw;
            if( (value.min < 0) && (value.bitSize > 0) && (value.bitSize < 32) && ((raw >> (value.bitSize - 1)) & 1) )
                signedValue = (int64_t)raw - ((int64_t)1 << value.bitSize);

            if( value.hat )
            {
                static const uint8_t HAT8[] = { HAT_UP, HAT_UP | HAT_RIGHT, HAT_RIGHT, HAT_RIGHT | HAT_DOWN,
                                                HAT_DOWN, HAT_DOWN | HAT_LEFT, HAT_LEFT, HAT_LEFT | HAT_UP };
                static const uint8_t HAT4[] = { HAT_UP, HAT_RIGHT, HAT_DOWN, HAT_LEFT };

                const int64_t position = signedValue - value.min;
                const int64_t count = (int64_t)value.max - value.min + 1;
                uint8_t mask = 0;

                if( (count == 8) && (position >= 0) && (position < 8) )
                    mask = HAT8[position];
                else if( (count == 4) && (position >= 0) && (position < 4) )
                    mask = HAT4[position];

                device.joystick.hatMask[value.index] = mask;
            }
            else
            {
                device.joystick.axisValue[value.index] = ScaleAxis( signedValue, value.min, value.max );
            }
        }
    }


    //
    //  DESC: Read a Raw Input pad's report into its joystick state. A report
    //        with another report ID leaves the buttons it doesn't carry alone.
    //
    void ReadReport( SDevice & device, PCHAR pReport, ULONG reportSize )
    {
        PHIDP_PREPARSED_DATA pPreparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(device.preparsed.data());

        ULONG count = (ULONG)device.usageBuf.size();
        if( (count > 0) &&
            (HidP_GetUsages( HidP_Input, USAGE_PAGE_BUTTON, 0, device.usageBuf.data(), &count, pPreparsed, pReport, reportSize ) == HIDP_STATUS_SUCCESS) )
        {
            std::fill( device.joystick.buttonDown.begin(), device.joystick.buttonDown.end(), false );

            for( ULONG i = 0; i < count; ++i )
            {
                auto iter = std::lower_bound( device.buttonUsage.begin(), device.buttonUsage.end(), device.usageBuf[i] );
                if( (iter != device.buttonUsage.end()) && (*iter == device.usageBuf[i]) )
                    device.joystick.buttonDown[iter - device.buttonUsage.begin()] = true;
            }
        }

        for( const auto & value : device.valueVec )
            ReadValue( device, value, pReport, reportSize );
    }


    //
    //  DESC: Handle the Raw Input messages: input from a pad, and pads
    //        plugged in or removed, which poll() opens and closes.
    //
    LRESULT CALLBACK WindowProc( HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam )
    {
        auto * pPlatform = reinterpret_cast<CGamepadMgr::SPlatform *>( GetWindowLongPtrW( hWnd, GWLP_USERDATA ) );
        LRESULT result = 0;

        if( (msg == WM_INPUT) && (pPlatform != nullptr) )
        {
            UINT size = 0;
            GetRawInputData( (HRAWINPUT)lParam, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER) );

            std::vector<uint8_t> buf( size );
            if( (size > 0) && (GetRawInputData( (HRAWINPUT)lParam, RID_INPUT, buf.data(), &size, sizeof(RAWINPUTHEADER) ) == size) )
            {
                const RAWINPUT * pInput = reinterpret_cast<const RAWINPUT *>( buf.data() );

                for( auto & device : pPlatform->deviceVec )
                {
                    if( (pInput->header.dwType == RIM_TYPEHID) && (device.hRaw == pInput->header.hDevice) )
                    {
                        for( DWORD i = 0; i < pInput->data.hid.dwCount; ++i )
                            ReadReport( device, (PCHAR)pInput->data.hid.bRawData + (i * pInput->data.hid.dwSizeHid), pInput->data.hid.dwSizeHid );
                    }
                }
            }

            result = DefWindowProcW( hWnd, msg, wParam, lParam );
        }
        else if( (msg == WM_INPUT_DEVICE_CHANGE) && (pPlatform != nullptr) )
        {
            if( wParam == GIDC_ARRIVAL )
                pPlatform->arrivedVec.push_back( (HANDLE)lParam );
            else if( wParam == GIDC_REMOVAL )
                pPlatform->removedVec.push_back( (HANDLE)lParam );
        }
        else
        {
            result = DefWindowProcW( hWnd, msg, wParam, lParam );
        }

        return result;
    }


    //
    //  DESC: Number a HID pad's buttons, axes, and hats the way DirectInput
    //        does: buttons in usage order; axes in DirectInput's offset order
    //        (X, Y, Z, Rx, Ry, Rz, then sliders and dials); hats in order.
    //        Returns false if it has no buttons or values.
    //
    bool NumberInputs( SDevice & device )
    {
        PHIDP_PREPARSED_DATA pPreparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(device.preparsed.data());
        HIDP_CAPS caps = {};
        bool valid = (HidP_GetCaps( pPreparsed, &caps ) == HIDP_STATUS_SUCCESS);

        if( valid )
        {
            std::vector<HIDP_BUTTON_CAPS> buttonCaps( caps.NumberInputButtonCaps );
            USHORT buttonCapCount = caps.NumberInputButtonCaps;
            if( (buttonCapCount > 0) && (HidP_GetButtonCaps( HidP_Input, buttonCaps.data(), &buttonCapCount, pPreparsed ) == HIDP_STATUS_SUCCESS) )
            {
                for( USHORT i = 0; i < buttonCapCount; ++i )
                {
                    const HIDP_BUTTON_CAPS & cap = buttonCaps[i];
                    if( cap.UsagePage == USAGE_PAGE_BUTTON )
                    {
                        const USAGE first = cap.IsRange ? cap.Range.UsageMin : cap.NotRange.Usage;
                        const USAGE last = cap.IsRange ? cap.Range.UsageMax : cap.NotRange.Usage;
                        for( int usage = first; usage <= last; ++usage )
                            device.buttonUsage.push_back( (USAGE)usage );
                    }
                }
            }

            std::sort( device.buttonUsage.begin(), device.buttonUsage.end() );
            device.buttonUsage.erase( std::unique( device.buttonUsage.begin(), device.buttonUsage.end() ), device.buttonUsage.end() );

            std::vector<HIDP_VALUE_CAPS> valueCaps( caps.NumberInputValueCaps );
            USHORT valueCapCount = caps.NumberInputValueCaps;
            if( (valueCapCount > 0) && (HidP_GetValueCaps( HidP_Input, valueCaps.data(), &valueCapCount, pPreparsed ) == HIDP_STATUS_SUCCESS) )
            {
                for( USHORT i = 0; i < valueCapCount; ++i )
                {
                    // A cap can name a range of usages, such as X through Rz
                    const HIDP_VALUE_CAPS & cap = valueCaps[i];
                    const USAGE first = cap.IsRange ? cap.Range.UsageMin : cap.NotRange.Usage;
                    const USAGE last = cap.IsRange ? cap.Range.UsageMax : cap.NotRange.Usage;

                    for( int usage = first; (cap.UsagePage == USAGE_PAGE_GENERIC) && (usage <= last); ++usage )
                    {
                        if( ((usage >= USAGE_X) && (usage <= USAGE_DIAL)) || (usage == USAGE_HAT) )
                        {
                            SValue value;
                            value.usage = (USAGE)usage;
                            value.linkCollection = cap.LinkCollection;
                            value.min = cap.LogicalMin;
                            value.max = cap.LogicalMax;
                            value.bitSize = cap.BitSize;
                            value.hat = (usage == USAGE_HAT);

                            // Some descriptors give an unsigned range as a negative max
                            if( (value.max <= value.min) && (value.bitSize > 0) && (value.bitSize < 32) )
                            {
                                value.min = 0;
                                value.max = (LONG)((1u << value.bitSize) - 1);
                            }

                            device.valueVec.push_back( value );
                        }
                    }
                }
            }

            // DirectInput's order: the axes by usage, then the hats
            std::stable_sort( device.valueVec.begin(), device.valueVec.end(), []( const SValue & a, const SValue & b )
                { return (a.hat != b.hat) ? b.hat : (!a.hat && (a.usage < b.usage)); } );

            int axisCount = 0;
            int hatCount = 0;
            for( auto & value : device.valueVec )
                value.index = value.hat ? hatCount++ : axisCount++;

            device.joystick.buttonDown.assign( device.buttonUsage.size(), false );
            device.joystick.axisValue.assign( axisCount, 0 );
            device.joystick.hatMask.assign( hatCount, 0 );
            device.usageBuf.resize( HidP_MaxUsageListLength( HidP_Input, USAGE_PAGE_BUTTON, pPreparsed ) );

            valid = !device.buttonUsage.empty() || !device.valueVec.empty();
        }

        return valid;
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
//  DESC: Load the mapping database for Raw Input pads, open the pads
//        plugged in now, and start watching for more
//
void CGamepadMgr::init( const std::string & mappingFile )
{
    m_spPlatform = std::make_unique<SPlatform>();
    m_spPlatform->lastSlotCheck = std::chrono::steady_clock::now();
    m_spPlatform->dbVec = NGamepadMapping::LoadDb( mappingFile, "Windows" );

    for( int i = 0; i < XUSER_MAX_COUNT; ++i )
        openDevice( i );

    // Raw Input pads, including ones plugged in later, are sent to a
    // message-only window. Without it, only XInput pads are read.
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = GetModuleHandleW( nullptr );
    windowClass.lpszClassName = WINDOW_CLASS;
    RegisterClassExW( &windowClass );

    m_spPlatform->hWnd = CreateWindowExW( 0, WINDOW_CLASS, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, windowClass.hInstance, nullptr );
    if( m_spPlatform->hWnd != nullptr )
    {
        SetWindowLongPtrW( m_spPlatform->hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( m_spPlatform.get() ) );

        RAWINPUTDEVICE rawDevice[2] = {};
        for( int i = 0; i < 2; ++i )
        {
            rawDevice[i].usUsagePage = USAGE_PAGE_GENERIC;
            rawDevice[i].usUsage = (i == 0) ? USAGE_JOYSTICK : USAGE_GAMEPAD;
            rawDevice[i].dwFlags = RIDEV_INPUTSINK | RIDEV_DEVNOTIFY;
            rawDevice[i].hwndTarget = m_spPlatform->hWnd;
        }

        if( !RegisterRawInputDevices( rawDevice, 2, sizeof(RAWINPUTDEVICE) ) )
            NGenFunc::PostDebugMsg( "Only XInput gamepads will be read (Raw Input registration failed)" );

        UINT count = 0;
        GetRawInputDeviceList( nullptr, &count, sizeof(RAWINPUTDEVICELIST) );
        std::vector<RAWINPUTDEVICELIST> list( count );
        if( (count > 0) && (GetRawInputDeviceList( list.data(), &count, sizeof(RAWINPUTDEVICELIST) ) != (UINT)-1) )
        {
            for( UINT i = 0; i < count; ++i )
            {
                if( list[i].dwType == RIM_TYPEHID )
                    openRawDevice( list[i].hDevice );
            }
        }
    }
}


//
//  DESC: Open an XInput slot if a pad is plugged into it and it isn't open yet
//
void CGamepadMgr::openDevice( int userIndex )
{
    auto & deviceVec = m_spPlatform->deviceVec;
    const bool isOpen = std::any_of( deviceVec.begin(), deviceVec.end(), [userIndex]( const SDevice & device ){ return device.userIndex == userIndex; } );

    XINPUT_STATE state = {};
    if( !isOpen && (XInputGetState( userIndex, &state ) == ERROR_SUCCESS) )
    {
        SDevice device;
        device.userIndex = userIndex;
        deviceVec.push_back( device );

        const SPad & pad = addPad();

        NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Gamepad added: %d - XInput user %d", pad.id, userIndex ) );
    }
}


//
//  DESC: Open a Raw Input joystick or gamepad if it isn't open yet, XInput
//        doesn't read it (its path has no "IG_"), and the mapping database
//        has it. GUIDs are matched in SDL's form and in the older PIDVID form.
//
void CGamepadMgr::openRawDevice( void * hDevice )
{
    auto & deviceVec = m_spPlatform->deviceVec;
    const bool isOpen = std::any_of( deviceVec.begin(), deviceVec.end(), [hDevice]( const SDevice & device ){ return device.hRaw == hDevice; } );

    RID_DEVICE_INFO info = {};
    info.cbSize = sizeof(info);
    UINT size = sizeof(info);

    UINT pathSize = 0;
    GetRawInputDeviceInfoW( hDevice, RIDI_DEVICENAME, nullptr, &pathSize );
    std::wstring path( pathSize, L'\0' );

    if( !isOpen &&
        (GetRawInputDeviceInfoW( hDevice, RIDI_DEVICEINFO, &info, &size ) != (UINT)-1) &&
        (info.dwType == RIM_TYPEHID) && (info.hid.usUsagePage == USAGE_PAGE_GENERIC) &&
        ((info.hid.usUsage == USAGE_JOYSTICK) || (info.hid.usUsage == USAGE_GAMEPAD)) &&
        (pathSize > 0) && (GetRawInputDeviceInfoW( hDevice, RIDI_DEVICENAME, path.data(), &pathSize ) != (UINT)-1) &&
        (path.find( L"IG_" ) == std::wstring::npos) )
    {
        path.resize( wcslen( path.c_str() ) );

        // The product name, for the GUID's CRC and the log
        std::string name;
        HANDLE hFile = CreateFileW( path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr );
        if( hFile != INVALID_HANDLE_VALUE )
        {
            wchar_t product[128] = {};
            if( HidD_GetProductString( hFile, product, sizeof(product) ) )
                name = ToUtf8( product );

            CloseHandle( hFile );
        }

        std::wstring upperPath = path;
        std::transform( upperPath.begin(), upperPath.end(), upperPath.begin(), ::towupper );
        const bool bluetooth = (upperPath.find( L"00001124-0000-1000-8000-00805F9B34FB" ) != std::wstring::npos) ||
                               (upperPath.find( L"00001812-0000-1000-8000-00805F9B34FB" ) != std::wstring::npos);

        const uint16_t vendor = (uint16_t)info.hid.dwVendorId;
        const uint16_t product = (uint16_t)info.hid.dwProductId;
        const uint16_t version = (uint16_t)info.hid.dwVersionNumber;

        const NGamepadMapping::SDbEntry * pEntry = NGamepadMapping::FindMapping( m_spPlatform->dbVec,
            NGamepadMapping::MakeGuid( bluetooth ? BUS_BLUETOOTH : BUS_USB, vendor, product, version, name ),
            NGamepadMapping::Crc16( name ), true );

        // Older lines: vendor and product, then "PIDVID"
        if( pEntry == nullptr )
        {
            NGamepadMapping::TGuid pidVid = { (uint8_t)vendor, (uint8_t)(vendor >> 8), (uint8_t)product, (uint8_t)(product >> 8),
                                              0, 0, 0, 0, 0, 0, 'P', 'I', 'D', 'V', 'I', 'D' };
            pEntry = NGamepadMapping::FindMapping( m_spPlatform->dbVec, pidVid, NGamepadMapping::Crc16( name ), false );
        }

        UINT preparsedSize = 0;
        GetRawInputDeviceInfoW( hDevice, RIDI_PREPARSEDDATA, nullptr, &preparsedSize );

        SDevice device;
        device.hRaw = hDevice;
        device.preparsed.resize( preparsedSize );

        if( pEntry == nullptr )
        {
            NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Gamepad ignored: %s (%04x/%04x, not in the mapping database)", name.c_str(), vendor, product ) );
        }
        else if( (preparsedSize > 0) &&
                 (GetRawInputDeviceInfoW( hDevice, RIDI_PREPARSEDDATA, device.preparsed.data(), &preparsedSize ) != (UINT)-1) &&
                 NumberInputs( device ) )
        {
            NGamepadMapping::AddBindings( device.joystick, pEntry->bindings );
            deviceVec.push_back( std::move( device ) );

            const SPad & pad = addPad();

            NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Gamepad added: %d - %s (Raw Input, mapping \"%s\")", pad.id, name.c_str(), pEntry->name.c_str() ) );
        }
    }
}


//
//  DESC: Close a device and remove its pad
//
void CGamepadMgr::closeDevice( size_t index )
{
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

        // Raw Input messages. The window's own message loop may have sent some already.
        MSG msg;
        while( (m_spPlatform->hWnd != nullptr) && PeekMessageW( &msg, m_spPlatform->hWnd, 0, 0, PM_REMOVE ) )
        {
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }

        for( HANDLE hDevice : m_spPlatform->removedVec )
        {
            for( size_t i = deviceVec.size(); i-- > 0; )
            {
                if( (deviceVec[i].userIndex < 0) && (deviceVec[i].hRaw == hDevice) )
                    closeDevice( i );
            }
        }

        for( HANDLE hDevice : m_spPlatform->arrivedVec )
            openRawDevice( hDevice );

        m_spPlatform->removedVec.clear();
        m_spPlatform->arrivedVec.clear();

        const auto now = std::chrono::steady_clock::now();
        if( now - m_spPlatform->lastSlotCheck >= EMPTY_SLOT_CHECK )
        {
            m_spPlatform->lastSlotCheck = now;

            for( int i = 0; i < XUSER_MAX_COUNT; ++i )
                openDevice( i );
        }

        for( size_t i = deviceVec.size(); i-- > 0; )
        {
            SState & state = m_padVec[i].rawState;
            XINPUT_STATE xState = {};

            if( deviceVec[i].userIndex < 0 )
            {
                NGamepadMapping::BuildState( deviceVec[i].joystick, state );
                updatePad( m_padVec[i] );
            }
            else if( XInputGetState( deviceVec[i].userIndex, &xState ) != ERROR_SUCCESS )
            {
                closeDevice( i );
            }
            else
            {
                const XINPUT_GAMEPAD & gamepad = xState.Gamepad;

                state.buttons = 0;
                for( size_t j = 0; j < std::size(XINPUT_BUTTON); ++j )
                {
                    if( (gamepad.wButtons & XINPUT_BUTTON[j]) != 0 )
                        state.buttons |= (uint32_t)1 << j;
                }

                state.axis[GAMEPAD_AXIS_LEFTX] = Stick( gamepad.sThumbLX );
                state.axis[GAMEPAD_AXIS_LEFTY] = Stick( gamepad.sThumbLY );
                state.axis[GAMEPAD_AXIS_RIGHTX] = Stick( gamepad.sThumbRX );
                state.axis[GAMEPAD_AXIS_RIGHTY] = Stick( gamepad.sThumbRY );
                state.axis[GAMEPAD_AXIS_LEFT_TRIGGER] = Trigger( gamepad.bLeftTrigger );
                state.axis[GAMEPAD_AXIS_RIGHT_TRIGGER] = Trigger( gamepad.bRightTrigger );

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
        if( m_spPlatform->hWnd != nullptr )
        {
            RAWINPUTDEVICE rawDevice[2] = {};
            for( int i = 0; i < 2; ++i )
            {
                rawDevice[i].usUsagePage = USAGE_PAGE_GENERIC;
                rawDevice[i].usUsage = (i == 0) ? USAGE_JOYSTICK : USAGE_GAMEPAD;
                rawDevice[i].dwFlags = RIDEV_REMOVE;
            }

            RegisterRawInputDevices( rawDevice, 2, sizeof(RAWINPUTDEVICE) );
            DestroyWindow( m_spPlatform->hWnd );
            UnregisterClassW( WINDOW_CLASS, GetModuleHandleW( nullptr ) );
        }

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
