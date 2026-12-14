
//
//  FILE:  messagecracker.h
//  DESC:  Packs a select action's press type, device, and mouse
//         position in window pixels into the event's 32-bit code
//

#ifndef __message_cracker_h__
#define __message_cracker_h__

// Game lib dependencies
#include <common/defs.h>
#include <common/point.h>

class CSelectMsgCracker
{
public:

    CSelectMsgCracker()
    { m_unionValue.m_uintValue = 0; }

    // Set/Get the press type
    void setPressType( uint value )
    { m_unionValue.m_packedUint.m_pressType = value; }

    NDefs::EActionPress getPressType() const
    { return static_cast<NDefs::EActionPress>(m_unionValue.m_packedUint.m_pressType); }

    // Set/Get the device Id
    void setDeviceId( uint value )
    { m_unionValue.m_packedUint.m_deviceId = value; }

    NDefs::EDeviceId getDeviceId() const
    { return static_cast<NDefs::EDeviceId>(m_unionValue.m_packedUint.m_deviceId); }

    // Set/Get the mouse position in window pixels
    void setX( uint value )
    { m_unionValue.m_packedUint.m_x = value; }

    void setY( uint value )
    { m_unionValue.m_packedUint.m_y = value; }

    CPoint<float> getPos() const
    { return CPoint<float>( m_unionValue.m_packedUint.m_x, m_unionValue.m_packedUint.m_y ); }

    // Set/Get the packed uint
    void setPackedUnit( uint value )
    { m_unionValue.m_uintValue = value; }

    uint getPackedUnit() const
    { return m_unionValue.m_uintValue; }

    // Is this device a mouse?
    bool isDeviceMouse() const
    { return (getDeviceId() == NDefs::MOUSE); }

    // Is this a press down or up?
    bool isPressDown() const
    { return (getPressType() == NDefs::EAP_DOWN); }

    bool isPressUp() const
    { return (getPressType() == NDefs::EAP_UP); }

private:

    union
    {
        struct
        {
            uint m_pressType : 2;
            uint m_deviceId  : 2;
            uint m_x         : 14;
            uint m_y         : 14;
        } m_packedUint;

        uint m_uintValue;

    } m_unionValue;
};

#endif
