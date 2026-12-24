
//
//  FILE:  actionmanager.cpp
//  DESC:  Maps keyboard, mouse, and gamepad input to actions, such as "menu_select",
//         from controllerMapping.cfg
//

// Physical component dependency
#include <managers/actionmanager.h>

// Game lib dependencies
#include <utilities/jsonparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/usersettings.h>
#include <utilities/settings.h>

// Standard lib dependencies
#include <cstring>
#include <algorithm>
#include <cmath>

namespace
{
    // Name of an unbound key or button
    const char * UNBOUND_KEYCODE_STR_ID = "---";

    // An action mask has one bit per action
    const size_t MAX_ACTIONS = 64;

    // The save file node and its device children, indexed by EDeviceId
    const char * SAVE_NODE = "keyBindings";
    const char * SAVE_DEVICE_NODE[] = { "keyboard", "mouse", "gamepad" };

    // Largest stick value
    const float STICK_MAX = 32767.f;
}

//
//  DESC: Constructor. Sets up the key and button names used in the
//        mapping file and shown in the key bindings menu.
//
CActionMgr::CActionMgr()
    : m_actionMask(0),
      m_actionPress(NDefs::EAP_IDLE),
      m_menuActionMask(0),
      m_exclusiveActionMask(0),
      m_lastDeviceUsed(NDefs::DEVICE_NULL),
      m_allowAction(true),
      m_pollIndex(0),
      m_queueEvents(false)
{
    SDevice & keyboard = m_deviceAry[NDefs::KEYBOARD];

    addKeyName( keyboard, "RETURN", KEY_RETURN );
    addKeyName( keyboard, "ESCAPE", KEY_ESCAPE );

    addKeyName( keyboard, "ARROW UP", KEY_UP );
    addKeyName( keyboard, "ARROW DOWN", KEY_DOWN );
    addKeyName( keyboard, "ARROW LEFT", KEY_LEFT );
    addKeyName( keyboard, "ARROW RIGHT", KEY_RIGHT );

    // Letters and numbers are named by themselves
    for( char c = 'A'; c <= 'Z'; ++c )
        addKeyName( keyboard, std::string(1, c), KEY_A + (c - 'A') );

    for( char c = '0'; c <= '9'; ++c )
        addKeyName( keyboard, std::string(1, c), KEY_0 + (c - '0') );

    for( int i = 0; i < 12; ++i )
        addKeyName( keyboard, NGenFunc::FormatString("F%d", i + 1), KEY_F1 + i );

    for( int i = 0; i < 10; ++i )
        addKeyName( keyboard, NGenFunc::FormatString("NUMPAD %d", i), KEY_KP_0 + i );

    addKeyName( keyboard, "NUM LOCK", KEY_NUMLOCK );
    addKeyName( keyboard, "NUMPAD /", KEY_KP_DIVIDE );
    addKeyName( keyboard, "NUMPAD *", KEY_KP_MULTIPLY );
    addKeyName( keyboard, "NUMPAD -", KEY_KP_MINUS );
    addKeyName( keyboard, "NUMPAD +", KEY_KP_PLUS );
    addKeyName( keyboard, "NUMPAD ENTER", KEY_KP_ENTER );
    addKeyName( keyboard, "NUMPAD .", KEY_KP_PERIOD );
    addKeyName( keyboard, "NUMPAD =", KEY_KP_EQUALS );

    addKeyName( keyboard, "LEFT CTRL", KEY_LCTRL );
    addKeyName( keyboard, "RIGHT CTRL", KEY_RCTRL );
    addKeyName( keyboard, "LEFT SHIFT", KEY_LSHIFT );
    addKeyName( keyboard, "RIGHT SHIFT", KEY_RSHIFT );
    addKeyName( keyboard, "LEFT ALT", KEY_LALT );
    addKeyName( keyboard, "RIGHT ALT", KEY_RALT );
    addKeyName( keyboard, "CAPS LOCK", KEY_CAPSLOCK );

    addKeyName( keyboard, "PRINT SCREEN", KEY_PRINTSCREEN );
    addKeyName( keyboard, "SCROLL LOCK", KEY_SCROLLLOCK );
    addKeyName( keyboard, "PAUSE", KEY_PAUSE );

    addKeyName( keyboard, "END", KEY_END );
    addKeyName( keyboard, "INSERT", KEY_INSERT );
    addKeyName( keyboard, "DELETE", KEY_DELETE );
    addKeyName( keyboard, "HOME", KEY_HOME );
    addKeyName( keyboard, "PAGE UP", KEY_PAGEUP );
    addKeyName( keyboard, "PAGE DOWN", KEY_PAGEDOWN );

    addKeyName( keyboard, "BACKSPACE", KEY_BACKSPACE );
    addKeyName( keyboard, "TAB", KEY_TAB );
    addKeyName( keyboard, "SPACE", KEY_SPACE );
    addKeyName( keyboard, ",", KEY_COMMA );
    addKeyName( keyboard, "-", KEY_MINUS );
    addKeyName( keyboard, ".", KEY_PERIOD );
    addKeyName( keyboard, "/", KEY_SLASH );
    addKeyName( keyboard, "=", KEY_EQUALS );
    addKeyName( keyboard, ";", KEY_SEMICOLON );
    addKeyName( keyboard, "[", KEY_LEFTBRACKET );
    addKeyName( keyboard, "\\", KEY_BACKSLASH );
    addKeyName( keyboard, "]", KEY_RIGHTBRACKET );
    addKeyName( keyboard, "`", KEY_GRAVE );
    addKeyName( keyboard, "'", KEY_APOSTROPHE );

    SDevice & mouse = m_deviceAry[NDefs::MOUSE];

    addKeyName( mouse, "LEFT MOUSE", MOUSE_BUTTON_LEFT );
    addKeyName( mouse, "MIDDLE MOUSE", MOUSE_BUTTON_MIDDLE );
    addKeyName( mouse, "RIGHT MOUSE", MOUSE_BUTTON_RIGHT );

    for( int i = 0; i < 8; ++i )
        addKeyName( mouse, NGenFunc::FormatString("MOUSE %d", i + 1), MOUSE_BUTTON_X1 + i );

    // Gamepad names match the Vulkan engine's
    SDevice & gamepad = m_deviceAry[NDefs::GAMEPAD];

    addKeyName( gamepad, "A", GAMEPAD_BUTTON_A );
    addKeyName( gamepad, "B", GAMEPAD_BUTTON_B );
    addKeyName( gamepad, "X", GAMEPAD_BUTTON_X );
    addKeyName( gamepad, "Y", GAMEPAD_BUTTON_Y );
    addKeyName( gamepad, "BACK", GAMEPAD_BUTTON_BACK );
    addKeyName( gamepad, "GUIDE", GAMEPAD_BUTTON_GUIDE );
    addKeyName( gamepad, "START", GAMEPAD_BUTTON_START );
    addKeyName( gamepad, "UP", GAMEPAD_BUTTON_DPAD_UP );
    addKeyName( gamepad, "DOWN", GAMEPAD_BUTTON_DPAD_DOWN );
    addKeyName( gamepad, "LEFT", GAMEPAD_BUTTON_DPAD_LEFT );
    addKeyName( gamepad, "RIGHT", GAMEPAD_BUTTON_DPAD_RIGHT );
    addKeyName( gamepad, "L STICK", GAMEPAD_BUTTON_LEFT_STICK );
    addKeyName( gamepad, "R STICK", GAMEPAD_BUTTON_RIGHT_STICK );
    addKeyName( gamepad, "L BUMPER", GAMEPAD_BUTTON_LEFT_SHOULDER );
    addKeyName( gamepad, "R BUMPER", GAMEPAD_BUTTON_RIGHT_SHOULDER );
    addKeyName( gamepad, "L TRIGGER", GAMEPAD_BUTTON_LEFT_TRIGGER );
    addKeyName( gamepad, "R TRIGGER", GAMEPAD_BUTTON_RIGHT_TRIGGER );

    addKeyName( gamepad, "L STICK UP", GAMEPAD_BUTTON_LSTICK_UP );
    addKeyName( gamepad, "L STICK DOWN", GAMEPAD_BUTTON_LSTICK_DOWN );
    addKeyName( gamepad, "L STICK LEFT", GAMEPAD_BUTTON_LSTICK_LEFT );
    addKeyName( gamepad, "L STICK RIGHT", GAMEPAD_BUTTON_LSTICK_RIGHT );
    addKeyName( gamepad, "R STICK UP", GAMEPAD_BUTTON_RSTICK_UP );
    addKeyName( gamepad, "R STICK DOWN", GAMEPAD_BUTTON_RSTICK_DOWN );
    addKeyName( gamepad, "R STICK LEFT", GAMEPAD_BUTTON_RSTICK_LEFT );
    addKeyName( gamepad, "R STICK RIGHT", GAMEPAD_BUTTON_RSTICK_RIGHT );
}


//
//  DESC: Add a key name
//
void CActionMgr::addKeyName( SDevice & device, const std::string & name, int keyCode )
{
    device.keyCodeMap.emplace( name, keyCode );
    device.keyNameMap.emplace( keyCode, name );

    if( (size_t)keyCode >= device.actionMaskVec.size() )
        device.actionMaskVec.resize( keyCode + 1, 0 );
}


//
//  DESC: Load the keyboard, mouse, and gamepad mappings from JSON, as the
//        JavaScript engine's controller mapping
//
void CActionMgr::loadFromJSON( const std::string & filePath )
{
    const NJsonParseHelper::Json json = NJsonParseHelper::openFile( filePath );

    if( !json.is_object() )
    {
        throw NExcept::CCriticalException("Action Manager Error!",
            NGenFunc::FormatString("JSON controller mapping is not an object (%s).\n\n%s\nLine: %d", filePath.c_str(), __FUNCTION__, __LINE__));
    }

    const std::pair<const char *, NDefs::EDeviceId> deviceAry[] =
    {
        { "keyboardMapping", NDefs::KEYBOARD },
        { "mouseMapping",    NDefs::MOUSE },
        { "gamepadMapping",  NDefs::GAMEPAD }
    };

    for( const auto & deviceEntry : deviceAry )
    {
        const NJsonParseHelper::Json * pDevice = NJsonParseHelper::getOptionalObject( json, deviceEntry.first, filePath );
        if( pDevice != nullptr )
        {
            SDevice & device = m_deviceAry[deviceEntry.second];

            const std::pair<const char *, bool> listAry[] =
            {
                { "playerHidden",  false },
                { "playerVisible", true }
            };

            for( const auto & listEntry : listAry )
            {
                const NJsonParseHelper::Json * pList = NJsonParseHelper::getOptionalArray( *pDevice, listEntry.first, filePath );
                if( pList != nullptr )
                {
                    for( const auto & action : *pList )
                    {
                        SBinding binding;
                        binding.actionId = addAction( NJsonParseHelper::loadString( action, "action", filePath ) );
                        binding.componentId = NJsonParseHelper::loadString( action, "componetId", filePath );
                        binding.defaultId = action.contains( "defaultId" ) ? NJsonParseHelper::loadString( action, "defaultId", filePath ) : "";
                        binding.configurable = NJsonParseHelper::loadBool( action, "configurable", false, filePath );
                        binding.visible = listEntry.second;

                        device.bindingVec.push_back( binding );
                    }
                }
            }
        }
    }

    postLoad();
}


//
//  DESC: Finish a load: the player's saved keys, then the action masks
//
void CActionMgr::postLoad()
{
    loadFromSaveFile();

    for( auto & device : m_deviceAry )
        rebuildActionMasks( device );
}


//
//  DESC: Copy the player's saved keys onto the configurable player visible
//        bindings. Only those come from the save, so actions, defaults, and
//        hidden bindings changed in the mapping file since the save still
//        load. A saved key with no name here is skipped.
//
void CActionMgr::loadFromSaveFile()
{
    const NJsonParseHelper::Json * pSaveNode = CUserSettings::Instance().getNode( SAVE_NODE );
    if( (pSaveNode != nullptr) && pSaveNode->is_object() )
    {
        for( size_t deviceId = 0; deviceId < m_deviceAry.size(); ++deviceId )
        {
            const auto deviceIter = pSaveNode->find( SAVE_DEVICE_NODE[deviceId] );
            if( (deviceIter == pSaveNode->end()) || !deviceIter->is_array() )
                continue;

            for( const auto & actionNode : *deviceIter )
            {
                if( !actionNode.is_object() )
                    continue;

                const auto actionIter = actionNode.find( "action" );
                const auto componentIter = actionNode.find( "componetId" );
                if( (actionIter == actionNode.end()) || (componentIter == actionNode.end()) ||
                    !actionIter->is_string() || !componentIter->is_string() )
                {
                    continue;
                }

                const std::string action = actionIter->get<std::string>();
                const std::string componentId = componentIter->get<std::string>();

                SBinding * pBinding = findVisibleBinding( NDefs::EDeviceId(deviceId), action );
                const bool known = (componentId == UNBOUND_KEYCODE_STR_ID) ||
                                   m_deviceAry[deviceId].keyCodeMap.contains( componentId );

                if( (pBinding != nullptr) && pBinding->configurable && known )
                    pBinding->componentId = componentId;
            }
        }
    }
}


//
//  DESC: Save the configurable player visible bindings to the save file
//
void CActionMgr::saveToFile()
{
    NJsonParseHelper::Json & saveNode = CUserSettings::Instance().replaceNode( SAVE_NODE );

    for( size_t deviceId = 0; deviceId < m_deviceAry.size(); ++deviceId )
    {
        NJsonParseHelper::Json deviceNode = NJsonParseHelper::Json::array();

        for( const auto & binding : m_deviceAry[deviceId].bindingVec )
        {
            if( binding.visible && binding.configurable )
            {
                NJsonParseHelper::Json actionNode = NJsonParseHelper::Json::object();
                actionNode["action"] = m_actionNameVec[binding.actionId];
                actionNode["componetId"] = binding.componentId;
                deviceNode.push_back( std::move( actionNode ) );
            }
        }

        saveNode[SAVE_DEVICE_NODE[deviceId]] = std::move( deviceNode );
    }

    CUserSettings::Instance().save();
}


//
//  DESC: Get the ID of an action, adding it if it's new
//
int CActionMgr::addAction( const std::string & actionName )
{
    int actionId = 0;
    while( ((size_t)actionId < m_actionNameVec.size()) && (m_actionNameVec[actionId] != actionName) )
        ++actionId;

    if( (size_t)actionId == m_actionNameVec.size() )
    {
        if( m_actionNameVec.size() == MAX_ACTIONS )
        {
            throw NExcept::CCriticalException("Action Manager Error!",
                NGenFunc::FormatString("More than %d actions (%s).\n\n%s\nLine: %d", (int)MAX_ACTIONS, actionName.c_str(), __FUNCTION__, __LINE__));
        }

        m_actionNameVec.push_back( actionName );
    }

    return actionId;
}


//
//  DESC: Rebuild the actions each key code hits from the bindings.
//        Unbound ("---") and unknown names (such as Android's AC_BACK) hit nothing.
//
void CActionMgr::rebuildActionMasks( SDevice & device )
{
    std::fill( device.actionMaskVec.begin(), device.actionMaskVec.end(), 0 );

    for( const auto & binding : device.bindingVec )
    {
        auto iter = device.keyCodeMap.find( binding.componentId );
        if( iter != device.keyCodeMap.end() )
            device.actionMaskVec[iter->second] |= (uint64_t)1 << binding.actionId;
    }
}


//
//  DESC: Get the ID of an action. Throws if unknown.
//
int CActionMgr::getActionId( const std::string & actionName ) const
{
    int actionId = 0;
    while( ((size_t)actionId < m_actionNameVec.size()) && (m_actionNameVec[actionId] != actionName) )
        ++actionId;

    if( (size_t)actionId == m_actionNameVec.size() )
    {
        throw NExcept::CCriticalException("Action Manager Error!",
            NGenFunc::FormatString("Action not in the controller mapping (%s).\n\n%s\nLine: %d", actionName.c_str(), __FUNCTION__, __LINE__));
    }

    return actionId;
}


//
//  DESC: Get the name of an action
//
const std::string & CActionMgr::getActionName( int actionId ) const
{
    return m_actionNameVec.at( actionId );
}


//
//  DESC: Get the actions a key code hits
//
uint64_t CActionMgr::getActionMask( const SDevice & device, int keyCode ) const
{
    uint64_t mask = 0;

    if( (keyCode >= 0) && ((size_t)keyCode < device.actionMaskVec.size()) )
        mask = device.actionMaskVec[keyCode];

    return mask;
}


//
//  DESC: Find the actions this event hit. Call once per event, before
//        anything asks about it. OS key repeats hit no actions.
//
void CActionMgr::handleEvent( const CEvent & rEvent )
{
    m_actionMask = 0;
    m_actionPress = NDefs::EAP_IDLE;

    if( ((rEvent.type == EVENT_KEY_DOWN) || (rEvent.type == EVENT_KEY_UP)) && !rEvent.key.repeat )
    {
        m_lastDeviceUsed = NDefs::KEYBOARD;

        if( m_allowAction )
        {
            m_actionMask = getActionMask( m_deviceAry[NDefs::KEYBOARD], rEvent.key.keyCode );
            m_actionPress = (rEvent.type == EVENT_KEY_DOWN) ? NDefs::EAP_DOWN : NDefs::EAP_UP;
        }
    }
    else if( (rEvent.type == EVENT_MOUSE_BUTTON_DOWN) || (rEvent.type == EVENT_MOUSE_BUTTON_UP) )
    {
        m_lastDeviceUsed = NDefs::MOUSE;
        m_mouseAbsolutePos.x = rEvent.button.x;
        m_mouseAbsolutePos.y = rEvent.button.y;

        if( m_allowAction )
        {
            m_actionMask = getActionMask( m_deviceAry[NDefs::MOUSE], rEvent.button.button );
            m_actionPress = (rEvent.type == EVENT_MOUSE_BUTTON_DOWN) ? NDefs::EAP_DOWN : NDefs::EAP_UP;
        }
    }
    else if( rEvent.type == EVENT_MOUSE_MOTION )
    {
        // Not every window system sends the relative motion
        m_lastDeviceUsed = NDefs::MOUSE;
        m_mouseRelativePos.x = rEvent.motion.x - m_mouseAbsolutePos.x;
        m_mouseRelativePos.y = rEvent.motion.y - m_mouseAbsolutePos.y;
        m_mouseAbsolutePos.x = rEvent.motion.x;
        m_mouseAbsolutePos.y = rEvent.motion.y;
    }
    else if( rEvent.type == EVENT_MOUSE_WHEEL )
    {
        m_lastDeviceUsed = NDefs::MOUSE;
        m_mouseAbsolutePos.x = rEvent.wheel.mouseX;
        m_mouseAbsolutePos.y = rEvent.wheel.mouseY;
    }
    else if( (rEvent.type == EVENT_GAMEPAD_BUTTON_DOWN) || (rEvent.type == EVENT_GAMEPAD_BUTTON_UP) )
    {
        m_lastDeviceUsed = NDefs::GAMEPAD;

        if( m_allowAction )
        {
            m_actionMask = getActionMask( m_deviceAry[NDefs::GAMEPAD], rEvent.gbutton.button );
            m_actionPress = (rEvent.type == EVENT_GAMEPAD_BUTTON_DOWN) ? NDefs::EAP_DOWN : NDefs::EAP_UP;
        }
    }
    else if( (rEvent.type == EVENT_GAMEPAD_AXIS) && (rEvent.gaxis.axis < GAMEPAD_AXIS_LEFT_TRIGGER) )
    {
        // A stick resting inside the dead zone doesn't count as using the gamepad
        const int stick = rEvent.gaxis.axis / 2;
        m_rawStickMap[rEvent.gaxis.id][stick][rEvent.gaxis.axis % 2] = rEvent.gaxis.value;

        if( updateStick( stick, rEvent.gaxis.id ) )
            m_lastDeviceUsed = NDefs::GAMEPAD;
    }
    else if( rEvent.type == EVENT_GAMEPAD_REMOVED )
    {
        m_rawStickMap.erase( rEvent.gdevice.id );
        updateStick( 0, -1 );
        updateStick( 1, -1 );
    }

    if( m_queueEvents )
        m_eventQueueVec.push_back( {rEvent, m_actionMask, m_actionPress} );
}


//
//  DESC: Get the key or button code of a key name
//  PARAM: NDefs::EDeviceId deviceId - keyboard, mouse, or gamepad
//         const std::string & keyName - the name, such as "LEFT SHIFT"
//  RET: int - the key or button code
//
int CActionMgr::getKeyCode( NDefs::EDeviceId deviceId, const std::string & keyName ) const
{
    if( (deviceId < NDefs::KEYBOARD) || (deviceId >= NDefs::MAX_UNIQUE_DEVICES) )
        throw NExcept::CCriticalException("Action Manager Error!",
            NGenFunc::FormatString("Unknown device ID (%d).\n\n%s\nLine: %d", deviceId, __FUNCTION__, __LINE__));

    auto iter = m_deviceAry[deviceId].keyCodeMap.find( keyName );
    if( iter == m_deviceAry[deviceId].keyCodeMap.end() )
        throw NExcept::CCriticalException("Action Manager Error!",
            NGenFunc::FormatString("Unknown key name (%s).\n\n%s\nLine: %d", keyName.c_str(), __FUNCTION__, __LINE__));

    return iter->second;
}


//
//  DESC: Keep each handled event for scripts, or stop and clear the queue
//  PARAM: bool value - keep events
//
void CActionMgr::enableEventQueue( bool value )
{
    m_queueEvents = value;
    clearQueue();
}


//
//  DESC: Clear the queued events. The queue keeps its capacity.
//
void CActionMgr::clearQueue()
{
    m_eventQueueVec.clear();
    m_pollIndex = 0;
}


//
//  DESC: Get the next unread queued event
//  RET: const SQueuedEvent * - the event, or null when every event was read
//
const CActionMgr::SQueuedEvent * CActionMgr::pollEvent()
{
    const SQueuedEvent * pEvent = nullptr;

    if( m_pollIndex < m_eventQueueVec.size() )
        pEvent = &m_eventQueueVec[m_pollIndex++];

    return pEvent;
}


//
//  DESC: Get the frame's queued events
//
const std::vector<CActionMgr::SQueuedEvent> & CActionMgr::getEventQueue() const
{
    return m_eventQueueVec;
}


//
//  DESC: Set a stick's position from the pad pushing it furthest, scaled to
//        -1 to 1 past the dead zone, which is round so diagonals aren't cut.
//        Returns true if this pad's stick is past the dead zone.
//
bool CActionMgr::updateStick( int stick, int padId )
{
    const float deadZone = std::clamp( CSettings::Instance().getGamePadStickDeadZone() / 100.f, 0.f, 0.99f );
    float bestX = 0.f;
    float bestY = 0.f;
    float bestLength = 0.f;
    bool padPast = false;

    for( const auto & [id, rawStickAry] : m_rawStickMap )
    {
        const float x = rawStickAry[stick][0] / STICK_MAX;
        const float y = rawStickAry[stick][1] / STICK_MAX;
        const float length = std::sqrt( (x * x) + (y * y) );

        if( id == padId )
            padPast = (length > deadZone);

        if( length > bestLength )
        {
            bestX = x;
            bestY = y;
            bestLength = length;
        }
    }

    CPoint<float> & pos = m_controllerPosAry[stick];
    pos.x = 0.f;
    pos.y = 0.f;

    if( bestLength > deadZone )
    {
        const float scale = std::min( (bestLength - deadZone) / (1.f - deadZone), 1.f ) / bestLength;
        pos.x = bestX * scale;
        pos.y = bestY * scale;
    }

    return padPast;
}


//
//  DESC: Stick positions from -1 to 1, +y up, with the dead zone taken out
//
const CPoint<float> & CActionMgr::getControllerPosLeft() const
{
    return m_controllerPosAry[0];
}

const CPoint<float> & CActionMgr::getControllerPosRight() const
{
    return m_controllerPosAry[1];
}


//
//  DESC: Did the current event press or release this action
//
bool CActionMgr::wasAction( int actionId, NDefs::EActionPress actionPress ) const
{
    return (((m_actionMask >> actionId) & 1) != 0) && (m_actionPress == actionPress);
}


//
//  DESC: The actions the current event hit, and whether it was a press or release
//
uint64_t CActionMgr::getActionMask() const
{
    return m_actionMask;
}

NDefs::EActionPress CActionMgr::getActionPress() const
{
    return m_actionPress;
}


//
//  DESC: The last device used
//
NDefs::EDeviceId CActionMgr::getLastDeviceUsed() const
{
    return m_lastDeviceUsed;
}

bool CActionMgr::wasLastDeviceKeyboard() const
{
    return (m_lastDeviceUsed == NDefs::KEYBOARD);
}

bool CActionMgr::wasLastDeviceMouse() const
{
    return (m_lastDeviceUsed == NDefs::MOUSE);
}

bool CActionMgr::wasLastDeviceGamepad() const
{
    return (m_lastDeviceUsed == NDefs::GAMEPAD);
}

void CActionMgr::resetLastUsedDevice()
{
    m_lastDeviceUsed = NDefs::DEVICE_NULL;
}


//
//  DESC: Mouse position in window pixels, and its motion from the last mouse event
//
const CPoint<float> & CActionMgr::getMouseAbsolutePos() const
{
    return m_mouseAbsolutePos;
}

const CPoint<float> & CActionMgr::getMouseRelativePos() const
{
    return m_mouseRelativePos;
}


//
//  DESC: Enable/Disable action handling
//
void CActionMgr::enableAction( bool value )
{
    m_allowAction = value;
}

bool CActionMgr::isAction() const
{
    return m_allowAction;
}


//
//  DESC: Get the display name of a key or button. Empty if it has none.
//
const std::string & CActionMgr::getKeyName( NDefs::EDeviceId deviceId, int keyCode ) const
{
    const std::string * pName = &m_emptyStr;

    if( (deviceId >= 0) && ((size_t)deviceId < m_deviceAry.size()) )
    {
        const auto & keyNameMap = m_deviceAry[deviceId].keyNameMap;
        auto iter = keyNameMap.find( keyCode );
        if( iter != keyNameMap.end() )
            pName = &iter->second;
    }

    return *pName;
}


//
//  DESC: Find the player visible binding of an action. Null if there's none.
//
CActionMgr::SBinding * CActionMgr::findVisibleBinding( NDefs::EDeviceId deviceId, const std::string & actionName )
{
    return const_cast<SBinding *>( static_cast<const CActionMgr *>(this)->findVisibleBinding( deviceId, actionName ) );
}

const CActionMgr::SBinding * CActionMgr::findVisibleBinding( NDefs::EDeviceId deviceId, const std::string & actionName ) const
{
    const SBinding * pBinding = nullptr;

    if( (deviceId >= 0) && ((size_t)deviceId < m_deviceAry.size()) )
    {
        for( const auto & binding : m_deviceAry[deviceId].bindingVec )
        {
            if( (pBinding == nullptr) && binding.visible && (m_actionNameVec[binding.actionId] == actionName) )
                pBinding = &binding;
        }
    }

    return pBinding;
}


//
//  DESC: Get the key or button name bound to a player visible action,
//        and whether the player can change it
//
std::string CActionMgr::getDeviceActionStr( NDefs::EDeviceId deviceId, const std::string & actionName, bool & configurable ) const
{
    std::string componentId;
    configurable = false;

    const SBinding * pBinding = findVisibleBinding( deviceId, actionName );
    if( pBinding != nullptr )
    {
        componentId = pBinding->componentId;
        configurable = pBinding->configurable;
    }

    return componentId;
}


//
//  DESC: Set the action groups, one bit per action ID. Menu actions are only
//        checked while a menu is open, so they may share keys with gameplay
//        actions. Exclusive actions (menu toggle and escape) are checked on
//        every input, so they share keys with nothing.
//
void CActionMgr::setActionGroups( uint64_t menuMask, uint64_t exclusiveMask )
{
    m_exclusiveActionMask = exclusiveMask;
    m_menuActionMask = menuMask & ~exclusiveMask;
}


//
//  DESC: Get the actions an action can't share a key with: every action for
//        an exclusive one, else its own group and the exclusive actions
//
uint64_t CActionMgr::getConflictMask( int actionId ) const
{
    const uint64_t bit = (uint64_t)1 << actionId;
    uint64_t mask = ~(uint64_t)0;

    if( (m_exclusiveActionMask & bit) == 0 )
    {
        if( (m_menuActionMask & bit) != 0 )
            mask = m_menuActionMask | m_exclusiveActionMask;
        else
            mask = ~m_menuActionMask;
    }

    return mask;
}


//
//  DESC: Bind a key or button to a player visible action. Binding the key
//        it already has unbinds it ("---"). An action of the same group
//        whose configurable key this is loses it ("---"), and unboundAction
//        names it; it's a move, not a swap. A key the action still can't
//        share (an exclusive action's key in another group, or a hidden
//        binding in the same group) is refused like a fixed binding.
//        Returns the new name, or empty when the action can't be changed,
//        the key is refused, or the key has no name.
//
std::string CActionMgr::resetAction( NDefs::EDeviceId deviceId, const std::string & actionName, int keyCode,
                                     std::string & unboundAction, bool & configurable )
{
    std::string componentId;
    unboundAction.clear();
    configurable = false;

    SBinding * pBinding = findVisibleBinding( deviceId, actionName );
    if( pBinding != nullptr )
    {
        configurable = pBinding->configurable;

        const std::string & keyName = getKeyName( deviceId, keyCode );
        if( configurable && !keyName.empty() )
        {
            SDevice & device = m_deviceAry[deviceId];
            SBinding * pOwner = nullptr;
            bool refused = false;

            if( keyName == pBinding->componentId )
            {
                componentId = UNBOUND_KEYCODE_STR_ID;
            }
            else
            {
                componentId = keyName;

                // The action of the same group whose configurable key this is
                const uint64_t bit = (uint64_t)1 << pBinding->actionId;
                const uint64_t groupMask = getConflictMask( pBinding->actionId ) & ~m_exclusiveActionMask;
                const uint64_t sameGroupMask = ((m_exclusiveActionMask & bit) != 0) ? m_exclusiveActionMask : groupMask;

                for( auto & binding : device.bindingVec )
                {
                    if( (pOwner == nullptr) && binding.visible && binding.configurable &&
                        (binding.actionId != pBinding->actionId) && (binding.componentId == keyName) &&
                        ((sameGroupMask & ((uint64_t)1 << binding.actionId)) != 0) )
                        pOwner = &binding;
                }

                // Any other action on the key that can't share it refuses the key
                uint64_t otherMask = getActionMask( device, keyCode ) & ~bit;
                if( pOwner != nullptr )
                    otherMask &= ~((uint64_t)1 << pOwner->actionId);

                refused = ((otherMask & getConflictMask( pBinding->actionId )) != 0);
            }

            if( refused )
            {
                componentId.clear();
                configurable = false;
            }
            else
            {
                pBinding->componentId = componentId;

                if( pOwner != nullptr )
                {
                    pOwner->componentId = UNBOUND_KEYCODE_STR_ID;
                    unboundAction = m_actionNameVec[pOwner->actionId];
                }

                rebuildActionMasks( device );
            }
        }
    }

    return componentId;
}


//
//  DESC: Reset all the configurable bindings to their defaults and save them
//
void CActionMgr::resetKeyBindingsToDefault()
{
    for( auto & device : m_deviceAry )
    {
        for( auto & binding : device.bindingVec )
        {
            if( binding.visible && binding.configurable && !binding.defaultId.empty() )
                binding.componentId = binding.defaultId;
        }

        rebuildActionMasks( device );
    }

    saveToFile();
}
