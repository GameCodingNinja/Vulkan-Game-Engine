
//
//  FILE:  scriptactionmanager.cpp
//  DESC:  CActionMgr and CEvent AngelScript registration
//

// Physical component dependency
#include <script/scriptactionmanager.h>

// Game lib dependencies
#include <managers/actionmanager.h>
#include <common/size.h>
#include <script/scriptmanager.h>
#include <script/scriptglobals.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// AngelScript lib dependencies
#include <angelscript.h>
#include <autowrapper/aswrappedcall.h>

namespace NScriptActionManager
{
    //
    //  DESC: Wrappers that take the device as an int (NDeviceId in defs.as)
    //
    std::string GetDeviceActionStr( int deviceId, const std::string & actionName, bool & configurable, CActionMgr & actionMgr )
    {
        return actionMgr.getDeviceActionStr( NDefs::EDeviceId(deviceId), actionName, configurable );
    }

    // A generic call: the autowrapper takes at most four arguments
    void ResetAction( asIScriptGeneric * pScriptGen )
    {
        const int deviceId = static_cast<int>(pScriptGen->GetArgDWord(0));
        const std::string * pActionName = static_cast<const std::string *>(pScriptGen->GetArgAddress(1));
        const int keyCode = static_cast<int>(pScriptGen->GetArgDWord(2));
        std::string * pUnboundAction = static_cast<std::string *>(pScriptGen->GetArgAddress(3));
        bool * pConfigurable = static_cast<bool *>(pScriptGen->GetArgAddress(4));

        const std::string componentId = static_cast<CActionMgr *>(pScriptGen->GetObject())->resetAction(
            NDefs::EDeviceId(deviceId), *pActionName, keyCode, *pUnboundAction, *pConfigurable );

        new(pScriptGen->GetAddressOfReturnLocation()) std::string( componentId );
    }

    using SEvent = CActionMgr::SQueuedEvent;

    //
    //  DESC: Throw unless an event is one of two types, so a script can't
    //        read another event type's data
    //  PARAM: const SEvent & rEvent - the event
    //         EEventType type1, type2 - the types the call reads
    //         const char * pCall - the call, for the message
    //
    void CheckType( const SEvent & rEvent, EEventType type1, EEventType type2, const char * pCall )
    {
        if( (rEvent.event.type != type1) && (rEvent.event.type != type2) )
            throw NExcept::CCriticalException( "Script Event Error!",
                NGenFunc::FormatString( "CEvent::%s() doesn't apply to event type 0x%x.", pCall, (unsigned)rEvent.event.type ) );
    }

    //
    //  DESC: CEvent data, each for the event types that carry it
    //
    int GetCode( const SEvent & rEvent )
    {
        if( rEvent.event.type < EVENT_USER )
            throw NExcept::CCriticalException( "Script Event Error!",
                NGenFunc::FormatString( "CEvent::getCode() doesn't apply to event type 0x%x.", (unsigned)rEvent.event.type ) );

        return rEvent.event.user.code;
    }

    int GetKeyCode( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_KEY_DOWN, EVENT_KEY_UP, "getKeyCode" );
        return rEvent.event.key.keyCode;
    }

    bool IsRepeat( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_KEY_DOWN, EVENT_KEY_UP, "isRepeat" );
        return rEvent.event.key.repeat;
    }

    // A mouse or gamepad button
    int GetButton( const SEvent & rEvent )
    {
        int button = 0;

        if( (rEvent.event.type == EVENT_GAMEPAD_BUTTON_DOWN) || (rEvent.event.type == EVENT_GAMEPAD_BUTTON_UP) )
            button = rEvent.event.gbutton.button;
        else
        {
            CheckType( rEvent, EVENT_MOUSE_BUTTON_DOWN, EVENT_MOUSE_BUTTON_UP, "getButton" );
            button = rEvent.event.button.button;
        }

        return button;
    }

    // The mouse position in window pixels, for motion, button, and wheel events
    CPoint<float> GetMousePos( const SEvent & rEvent )
    {
        CPoint<float> pos;

        if( rEvent.event.type == EVENT_MOUSE_MOTION )
            pos = CPoint<float>( rEvent.event.motion.x, rEvent.event.motion.y );
        else if( rEvent.event.type == EVENT_MOUSE_WHEEL )
            pos = CPoint<float>( rEvent.event.wheel.mouseX, rEvent.event.wheel.mouseY );
        else
        {
            CheckType( rEvent, EVENT_MOUSE_BUTTON_DOWN, EVENT_MOUSE_BUTTON_UP, "getMousePos" );
            pos = CPoint<float>( rEvent.event.button.x, rEvent.event.button.y );
        }

        return pos;
    }

    CPoint<float> GetMouseRelPos( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_MOUSE_MOTION, EVENT_MOUSE_MOTION, "getMouseRelPos" );
        return CPoint<float>( rEvent.event.motion.xrel, rEvent.event.motion.yrel );
    }

    CPoint<float> GetWheel( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_MOUSE_WHEEL, EVENT_MOUSE_WHEEL, "getWheel" );
        return CPoint<float>( rEvent.event.wheel.x, rEvent.event.wheel.y );
    }

    // The gamepad ID, for gamepad device, button, and axis events
    int GetPadId( const SEvent & rEvent )
    {
        int id = 0;

        if( (rEvent.event.type == EVENT_GAMEPAD_ADDED) || (rEvent.event.type == EVENT_GAMEPAD_REMOVED) )
            id = rEvent.event.gdevice.id;
        else if( rEvent.event.type == EVENT_GAMEPAD_AXIS )
            id = rEvent.event.gaxis.id;
        else
        {
            CheckType( rEvent, EVENT_GAMEPAD_BUTTON_DOWN, EVENT_GAMEPAD_BUTTON_UP, "getPadId" );
            id = rEvent.event.gbutton.id;
        }

        return id;
    }

    int GetAxis( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_GAMEPAD_AXIS, EVENT_GAMEPAD_AXIS, "getAxis" );
        return rEvent.event.gaxis.axis;
    }

    int GetAxisValue( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_GAMEPAD_AXIS, EVENT_GAMEPAD_AXIS, "getAxisValue" );
        return rEvent.event.gaxis.value;
    }

    CSize<float> GetResize( const SEvent & rEvent )
    {
        CheckType( rEvent, EVENT_WINDOW_RESIZE, EVENT_WINDOW_RESIZE, "getResize" );
        return CSize<float>( rEvent.event.resize.width, rEvent.event.resize.height );
    }

    //
    //  DESC: Throw unless an action ID could come from getActionId(): an
    //        action is one bit of a 64 bit mask
    //
    void CheckActionId( int actionId )
    {
        if( (actionId < 0) || (actionId >= 64) )
            throw NExcept::CCriticalException( "Script Event Error!",
                NGenFunc::FormatString( "Action ID %d isn't from getActionId().", actionId ) );
    }

    //
    //  DESC: Did an event press or release an action
    //  PARAM: const SEvent & rEvent - the event
    //         int actionId - from getActionId()
    //         int actionPress - EActionPress
    //
    bool WasAction( const SEvent & rEvent, int actionId, int actionPress, CActionMgr & )
    {
        CheckActionId( actionId );

        return ((rEvent.actionMask & (uint64_t(1) << actionId)) != 0) &&
               (rEvent.actionPress == NDefs::EActionPress(actionPress));
    }

    //
    //  DESC: Get the next unread queued event
    //  PARAM: SEvent & rEvent - gets the event
    //  RET: bool - false when every event was read
    //
    bool PollEvent( SEvent & rEvent, CActionMgr & rMgr )
    {
        const SEvent * pEvent = rMgr.pollEvent();
        if( pEvent != nullptr )
            rEvent = *pEvent;

        return (pEvent != nullptr);
    }

    bool IsQueueEmpty( CActionMgr & rMgr )
    {
        // Did this frame queue no events, read or not
        return rMgr.getEventQueue().empty();
    }

    //
    //  DESC: Did any of the frame's events press or release an action
    //
    bool WasActionEvent( int actionId, int actionPress, CActionMgr & rMgr )
    {
        CheckActionId( actionId );

        bool result = false;

        for( const auto & rEvent : rMgr.getEventQueue() )
            result = result || WasAction( rEvent, actionId, actionPress, rMgr );

        return result;
    }

    //
    //  DESC: Was there an event of this type this frame, and for a game
    //        event, with this code
    //
    bool WasEvent( uint type, CActionMgr & rMgr )
    {
        bool result = false;

        for( const auto & rEvent : rMgr.getEventQueue() )
            result = result || (rEvent.event.type == type);

        return result;
    }

    bool WasGameEvent( uint type, int code, CActionMgr & rMgr )
    {
        bool result = false;

        for( const auto & rEvent : rMgr.getEventQueue() )
            result = result || ((rEvent.event.type == type) && (type >= EVENT_USER) && (rEvent.event.user.code == code));

        return result;
    }

    //
    //  DESC: Did a named key, mouse button, or gamepad button go down or up
    //        this frame. OS key repeats don't count. Throws on an unknown name.
    //  PARAM: const std::string & keyName - the name, as in controllerMapping.cfg
    //         int actionPress - EActionPress
    //
    template<NDefs::EDeviceId DEVICE>
    bool WasKeyEvent( const std::string & keyName, int actionPress, CActionMgr & rMgr )
    {
        const int keyCode = rMgr.getKeyCode( DEVICE, keyName );
        const bool down = (NDefs::EActionPress(actionPress) == NDefs::EAP_DOWN);
        bool result = false;

        for( const auto & rQueued : rMgr.getEventQueue() )
        {
            const CEvent & rEvent = rQueued.event;

            if( DEVICE == NDefs::KEYBOARD )
                result = result || ((rEvent.type == (down ? EVENT_KEY_DOWN : EVENT_KEY_UP)) &&
                                    !rEvent.key.repeat && (rEvent.key.keyCode == keyCode));

            else if( DEVICE == NDefs::MOUSE )
                result = result || ((rEvent.type == (down ? EVENT_MOUSE_BUTTON_DOWN : EVENT_MOUSE_BUTTON_UP)) &&
                                    (rEvent.button.button == keyCode));

            else
                result = result || ((rEvent.type == (down ? EVENT_GAMEPAD_BUTTON_DOWN : EVENT_GAMEPAD_BUTTON_UP)) &&
                                    (rEvent.gbutton.button == keyCode));
        }

        return result;
    }

    //
    //  DESC: Register the class with AngelScript: the key binding menu's
    //        calls, the last device and stick positions, and the event
    //        queue, which the game turns on with
    //        CActionMgr::enableEventQueue() and clears before each poll.
    //
    void Register()
    {
        using namespace NScriptGlobals; // Used for Throw

        asIScriptEngine * pEngine = CScriptMgr::Instance().getEnginePtr();

        // The event type values and action presses
        Throw( pEngine->RegisterEnum( "EEventType" ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_NONE",                EVENT_NONE ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_QUIT",                EVENT_QUIT ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_WINDOW_RESIZE",       EVENT_WINDOW_RESIZE ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_WINDOW_FOCUS_GAINED", EVENT_WINDOW_FOCUS_GAINED ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_WINDOW_FOCUS_LOST",   EVENT_WINDOW_FOCUS_LOST ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_KEY_DOWN",            EVENT_KEY_DOWN ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_KEY_UP",              EVENT_KEY_UP ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_MOUSE_MOTION",        EVENT_MOUSE_MOTION ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_MOUSE_BUTTON_DOWN",   EVENT_MOUSE_BUTTON_DOWN ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_MOUSE_BUTTON_UP",     EVENT_MOUSE_BUTTON_UP ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_MOUSE_WHEEL",         EVENT_MOUSE_WHEEL ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_GAMEPAD_ADDED",       EVENT_GAMEPAD_ADDED ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_GAMEPAD_REMOVED",     EVENT_GAMEPAD_REMOVED ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_GAMEPAD_BUTTON_DOWN", EVENT_GAMEPAD_BUTTON_DOWN ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_GAMEPAD_BUTTON_UP",   EVENT_GAMEPAD_BUTTON_UP ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_GAMEPAD_AXIS",        EVENT_GAMEPAD_AXIS ) );
        Throw( pEngine->RegisterEnumValue( "EEventType", "EVENT_USER",                EVENT_USER ) );

        Throw( pEngine->RegisterEnum( "EActionPress" ) );
        Throw( pEngine->RegisterEnumValue( "EActionPress", "EAP_IDLE", NDefs::EAP_IDLE ) );
        Throw( pEngine->RegisterEnumValue( "EActionPress", "EAP_DOWN", NDefs::EAP_DOWN ) );
        Throw( pEngine->RegisterEnumValue( "EActionPress", "EAP_UP",   NDefs::EAP_UP ) );

        // A queued event and the actions it hit, as a value type
        Throw( pEngine->RegisterObjectType( "CEvent", sizeof(SEvent), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<SEvent>() ) );
        Throw( pEngine->RegisterObjectProperty( "CEvent", "uint type", asOFFSET(SEvent, event.type) ) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getCode() const",           WRAP_OBJ_FIRST(GetCode),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getKeyCode() const",        WRAP_OBJ_FIRST(GetKeyCode),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "bool isRepeat() const",         WRAP_OBJ_FIRST(IsRepeat),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getButton() const",         WRAP_OBJ_FIRST(GetButton),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "CPoint getMousePos() const",    WRAP_OBJ_FIRST(GetMousePos),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "CPoint getMouseRelPos() const", WRAP_OBJ_FIRST(GetMouseRelPos), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "CPoint getWheel() const",       WRAP_OBJ_FIRST(GetWheel),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getPadId() const",          WRAP_OBJ_FIRST(GetPadId),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getAxis() const",           WRAP_OBJ_FIRST(GetAxis),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "int getAxisValue() const",      WRAP_OBJ_FIRST(GetAxisValue),   asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod( "CEvent", "CSize getResize() const",       WRAP_OBJ_FIRST(GetResize),      asCALL_GENERIC) );

        // Register type
        Throw( pEngine->RegisterObjectType( "CActionMgr", 0, asOBJ_REF|asOBJ_NOCOUNT) );

        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool pollEvent(CEvent &out)",                          WRAP_OBJ_LAST(PollEvent),                        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool isQueueEmpty()",                                  WRAP_OBJ_LAST(IsQueueEmpty),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void clearQueue()",                                    WRAP_MFN(CActionMgr, clearQueue),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "int getActionId(const string &in) const",              WRAP_MFN(CActionMgr, getActionId),               asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasAction(const CEvent &in, int, EActionPress press = EAP_DOWN)", WRAP_OBJ_LAST(WasAction),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasActionEvent(int, EActionPress press = EAP_DOWN)", WRAP_OBJ_LAST(WasActionEvent),            asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasEvent(uint)",                                  WRAP_OBJ_LAST(WasEvent),                         asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasGameEvent(uint, int code = 0)",                WRAP_OBJ_LAST(WasGameEvent),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasKeyboardEvent(const string &in, EActionPress press = EAP_DOWN)",  WRAP_OBJ_LAST(WasKeyEvent<NDefs::KEYBOARD>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasMouseBtnEvent(const string &in, EActionPress press = EAP_DOWN)",  WRAP_OBJ_LAST(WasKeyEvent<NDefs::MOUSE>),    asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasGamepadBtnEvent(const string &in, EActionPress press = EAP_DOWN)", WRAP_OBJ_LAST(WasKeyEvent<NDefs::GAMEPAD>), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getMouseAbsolutePos() const",           WRAP_MFN(CActionMgr, getMouseAbsolutePos),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getMouseRelativePos() const",           WRAP_MFN(CActionMgr, getMouseRelativePos),       asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void resetLastUsedDevice()",                           WRAP_MFN(CActionMgr, resetLastUsedDevice),       asCALL_GENERIC) );

        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void loadFromFile(const string &in)",                  WRAP_MFN(CActionMgr, loadFromFile),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void enableAction(bool value = true)",                 WRAP_MFN(CActionMgr, enableAction),              asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool isAction()",                                      WRAP_MFN(CActionMgr, isAction),                  asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "string getDeviceActionStr(int, string &in, bool &out)", WRAP_OBJ_LAST(GetDeviceActionStr),           asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "string resetAction(int, string &in, int, string &out, bool &out)",  asFUNCTION(ResetAction),                     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void saveToFile()",                                    WRAP_MFN(CActionMgr, saveToFile),                asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "void resetKeyBindingsToDefault()",                     WRAP_MFN(CActionMgr, resetKeyBindingsToDefault), asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceKeyboard()",                         WRAP_MFN(CActionMgr, wasLastDeviceKeyboard),     asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceMouse()",                            WRAP_MFN(CActionMgr, wasLastDeviceMouse),        asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "bool wasLastDeviceGamepad()",                          WRAP_MFN(CActionMgr, wasLastDeviceGamepad),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getControllerPosLeft()",                WRAP_MFN(CActionMgr, getControllerPosLeft),      asCALL_GENERIC) );
        Throw( pEngine->RegisterObjectMethod("CActionMgr", "const CPoint & getControllerPosRight()",               WRAP_MFN(CActionMgr, getControllerPosRight),     asCALL_GENERIC) );

        // Set this object registration as a global property to simulate a singleton
        Throw( pEngine->RegisterGlobalProperty("CActionMgr ActionMgr", &CActionMgr::Instance()) );
    }
}
