//
//  FILE:  gamepadmanager.cpp
//  DESC:  Finds gamepads, including ones plugged in while the game runs,
//         and pushes their buttons and axes onto the event queue. The
//         platform files read the devices; this file turns their states
//         into events.
//

// Physical component dependency
#include <system/gamepadmanager.h>

// Game lib dependencies
#include <system/eventqueue.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>

// Standard lib dependencies
#include <algorithm>

namespace
{
    // The JavaScript engine's base stick threshold, added to the player's dead zone
    const float ANALOG_STICK_MSG_MAX = 0.2f;

    // Largest stick value
    const float STICK_MAX = 32767.f;

    // A trigger pulled past half way acts as a button
    const int TRIGGER_PRESS = 16384;

    // The stick direction buttons, from the left stick's x axis on, in -/+ pairs
    const EGamepadButton STICK_BUTTON[4][2] = {
        { GAMEPAD_BUTTON_LSTICK_LEFT, GAMEPAD_BUTTON_LSTICK_RIGHT },
        { GAMEPAD_BUTTON_LSTICK_DOWN, GAMEPAD_BUTTON_LSTICK_UP },
        { GAMEPAD_BUTTON_RSTICK_LEFT, GAMEPAD_BUTTON_RSTICK_RIGHT },
        { GAMEPAD_BUTTON_RSTICK_DOWN, GAMEPAD_BUTTON_RSTICK_UP } };

    uint32_t Bit( EGamepadButton button )
    {
        return (uint32_t)1 << button;
    }

    //
    //  DESC: The stick value past which a direction acts as a button, as in
    //        the JavaScript engine: ANALOG_STICK_MSG_MAX plus the player's
    //        stick dead zone
    //
    int StickPress()
    {
        const float deadZone = std::clamp( CSettings::Instance().getGamePadStickDeadZone() / 100.f, 0.f, 1.f );
        return (int)( ( ANALOG_STICK_MSG_MAX + deadZone ) * STICK_MAX );
    }
}

//
//  DESC: Add a gamepad with the lowest free ID and push its added event
//
CGamepadMgr::SPad & CGamepadMgr::addPad()
{
    SPad pad;
    bool used = true;
    while( used )
    {
        used = false;
        for( const auto & iter : m_padVec )
            used = used || (iter.id == pad.id);

        if( used )
            ++pad.id;
    }

    CEvent event = {};
    event.gdevice.type = EVENT_GAMEPAD_ADDED;
    event.gdevice.id = pad.id;
    CEventQueue::Instance().PushEvent( event );

    m_padVec.push_back( pad );

    return m_padVec.back();
}


//
//  DESC: Push the pad's release events, then its removal, and remove it
//
void CGamepadMgr::removePad( size_t index )
{
    SPad & pad = m_padVec[index];
    pad.rawState = SState();
    updatePad( pad );

    CEvent event = {};
    event.gdevice.type = EVENT_GAMEPAD_REMOVED;
    event.gdevice.id = pad.id;
    CEventQueue::Instance().PushEvent( event );

    NGenFunc::PostDebugMsg( NGenFunc::FormatString( "Gamepad removed: %d", pad.id ) );

    m_padVec.erase( m_padVec.begin() + index );
}


//
//  DESC: Push the events between the pad's last state and its raw state.
//        Without window focus the pad reads as idle, so held buttons are
//        released when focus goes and pressed again when it comes back.
//
void CGamepadMgr::updatePad( SPad & pad )
{
    SState state;

    if( m_focus )
    {
        state = pad.rawState;
        const int stickPress = StickPress();

        for( int i = 0; i < 4; ++i )
        {
            if( state.axis[i] < -stickPress )
                state.buttons |= Bit( STICK_BUTTON[i][0] );
            else if( state.axis[i] > stickPress )
                state.buttons |= Bit( STICK_BUTTON[i][1] );
        }

        if( state.axis[GAMEPAD_AXIS_LEFT_TRIGGER] > TRIGGER_PRESS )
            state.buttons |= Bit( GAMEPAD_BUTTON_LEFT_TRIGGER );

        if( state.axis[GAMEPAD_AXIS_RIGHT_TRIGGER] > TRIGGER_PRESS )
            state.buttons |= Bit( GAMEPAD_BUTTON_RIGHT_TRIGGER );
    }

    CEvent event = {};

    for( int i = 0; i < GAMEPAD_AXIS_MAX; ++i )
    {
        if( state.axis[i] != pad.state.axis[i] )
        {
            event.gaxis.type = EVENT_GAMEPAD_AXIS;
            event.gaxis.id = pad.id;
            event.gaxis.axis = EGamepadAxis(i);
            event.gaxis.value = state.axis[i];
            CEventQueue::Instance().PushEvent( event );
        }
    }

    const uint32_t changed = state.buttons ^ pad.state.buttons;
    if( changed != 0 )
    {
        for( int i = 0; i < GAMEPAD_BUTTON_MAX; ++i )
        {
            const uint32_t bit = Bit( EGamepadButton(i) );
            if( (changed & bit) != 0 )
            {
                event.gbutton.type = ((state.buttons & bit) != 0) ? EVENT_GAMEPAD_BUTTON_DOWN : EVENT_GAMEPAD_BUTTON_UP;
                event.gbutton.id = pad.id;
                event.gbutton.button = EGamepadButton(i);
                CEventQueue::Instance().PushEvent( event );
            }
        }
    }

    pad.state = state;
}


//
//  DESC: While the window doesn't have focus, the gamepads read as idle
//
void CGamepadMgr::setFocus( bool focus )
{
    m_focus = focus;

    for( auto & pad : m_padVec )
        updatePad( pad );
}


//
//  DESC: Number of gamepads plugged in
//
size_t CGamepadMgr::getCount() const
{
    return m_padVec.size();
}
