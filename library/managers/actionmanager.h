
//
//  FILE:  actionmanager.h
//  DESC:  Maps keyboard, mouse, and gamepad input to actions, such as "menu_select",
//         from controllerMapping.cfg
//

#ifndef __action_manager_h__
#define __action_manager_h__

// Game lib dependencies
#include <common/defs.h>
#include <common/point.h>
#include <system/event.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <array>
#include <map>
#include <cstdint>

// Forward declaration(s)
struct XMLNode;

class CActionMgr
{
public:

    // An event kept for scripts, with the actions it hit
    struct SQueuedEvent
    {
        CEvent event;
        uint64_t actionMask;
        NDefs::EActionPress actionPress;
    };

    // Get the instance of the singleton class
    static CActionMgr & Instance()
    {
        static CActionMgr actionMgr;
        return actionMgr;
    }

    // Load the keyboard, mouse, and gamepad mappings, then the player's saved keys from the save file
    void loadFromFile( const std::string & filePath );

    // Save the player's keys (the configurable player visible bindings) to the save file
    void saveToFile();

    // Get the ID of an action, resolved once so events are tested with a bit check. Throws if unknown.
    int getActionId( const std::string & actionName ) const;

    // Get the name of an action
    const std::string & getActionName( int actionId ) const;

    // Find the actions this event hit. Call once per event, before anything asks about it.
    void handleEvent( const CEvent & rEvent );

    // Did the current event press or release this action
    bool wasAction( int actionId, NDefs::EActionPress actionPress = NDefs::EAP_DOWN ) const;

    // The actions the current event hit, one bit per action ID, and whether it was a press or release
    uint64_t getActionMask() const;
    NDefs::EActionPress getActionPress() const;

    // The last device used
    NDefs::EDeviceId getLastDeviceUsed() const;
    bool wasLastDeviceKeyboard() const;
    bool wasLastDeviceMouse() const;
    bool wasLastDeviceGamepad() const;
    void resetLastUsedDevice();

    // Mouse position in window pixels, and its motion from the last mouse event
    const CPoint<float> & getMouseAbsolutePos() const;
    const CPoint<float> & getMouseRelativePos() const;

    // Stick positions from -1 to 1, +y up, with the dead zone taken out
    const CPoint<float> & getControllerPosLeft() const;
    const CPoint<float> & getControllerPosRight() const;

    // Enable/Disable action handling
    void enableAction( bool value = true );
    bool isAction() const;

    // Get the display name of a key or button, such as "LEFT SHIFT". Empty if it has none.
    const std::string & getKeyName( NDefs::EDeviceId deviceId, int keyCode ) const;

    // Get the key or button name bound to a player visible action, and whether the player can change it
    std::string getDeviceActionStr( NDefs::EDeviceId deviceId, const std::string & actionName, bool & configurable ) const;

    // Set the action groups, one bit per action ID: menu actions, and exclusive actions (checked on
    // every input). Every other action is a gameplay action. Two actions of one group can't share a key.
    void setActionGroups( uint64_t menuMask, uint64_t exclusiveMask );

    // Bind a key or button to a player visible action. Binding the key it already has unbinds it ("---").
    // An action of the same group that has the key loses it ("---") and is named in unboundAction.
    // Returns the new name, or empty when the action can't be changed or the key is refused.
    std::string resetAction( NDefs::EDeviceId deviceId, const std::string & actionName, int keyCode,
                             std::string & unboundAction, bool & configurable );

    // Reset all the configurable bindings to their defaults and save them
    void resetKeyBindingsToDefault();

    // Get the key or button code of a key name, such as "LEFT SHIFT". Throws if unknown.
    int getKeyCode( NDefs::EDeviceId deviceId, const std::string & keyName ) const;

    // Keep each handled event, with its actions, for scripts that read the
    // frame's events. Off by default; a game that turns it on calls
    // clearQueue() before it polls each frame.
    void enableEventQueue( bool value = true );
    void clearQueue();

    // The next unread queued event, or null when every event was read
    const SQueuedEvent * pollEvent();

    // The frame's queued events
    const std::vector<SQueuedEvent> & getEventQueue() const;

private:

    CActionMgr();
    ~CActionMgr(){}

    // A line of the mapping file
    struct SBinding
    {
        int actionId;
        std::string componentId;
        std::string defaultId;
        bool configurable;
        bool visible;
    };

    // A device's key names, bindings, and the actions each key code hits
    struct SDevice
    {
        std::map<const std::string, int> keyCodeMap;
        std::map<int, std::string> keyNameMap;
        std::vector<SBinding> bindingVec;
        std::vector<uint64_t> actionMaskVec;
    };

    // Add a key name
    void addKeyName( SDevice & device, const std::string & name, int keyCode );

    // Load the bindings of a playerHidden or playerVisible node
    void loadBindings( const XMLNode & xmlNode, SDevice & device, bool visible );

    // Copy the player's saved keys onto the configurable player visible bindings
    void loadFromSaveFile();

    // Get the ID of an action, adding it if it's new
    int addAction( const std::string & actionName );

    // Rebuild the actions each key code hits from the bindings
    void rebuildActionMasks( SDevice & device );

    // Find the player visible binding of an action. Null if there's none.
    SBinding * findVisibleBinding( NDefs::EDeviceId deviceId, const std::string & actionName );
    const SBinding * findVisibleBinding( NDefs::EDeviceId deviceId, const std::string & actionName ) const;

    // Get the actions a key code hits
    uint64_t getActionMask( const SDevice & device, int keyCode ) const;

    // Get the actions an action can't share a key with: its group, or every action for an exclusive one
    uint64_t getConflictMask( int actionId ) const;

    // Set a stick's position from the pad pushing it furthest. Returns true if this pad's stick is past the dead zone.
    bool updateStick( int stick, int padId );

private:

    // Keyboard, mouse, and gamepad, indexed by EDeviceId
    std::array<SDevice, 3> m_deviceAry;

    // Action names, indexed by action ID
    std::vector<std::string> m_actionNameVec;

    // The current event's actions
    uint64_t m_actionMask;
    NDefs::EActionPress m_actionPress;

    // Action groups, one bit per action ID
    uint64_t m_menuActionMask;
    uint64_t m_exclusiveActionMask;

    // Last device used
    NDefs::EDeviceId m_lastDeviceUsed;

    // Mouse position and motion
    CPoint<float> m_mouseAbsolutePos;
    CPoint<float> m_mouseRelativePos;

    // Each pad's raw left and right sticks, by pad ID, and the stick
    // positions with the dead zone taken out
    std::map<int, std::array<std::array<int, 2>, 2>> m_rawStickMap;
    std::array<CPoint<float>, 2> m_controllerPosAry;

    // Flag to allow action handling
    bool m_allowAction;

    // The frame's events for scripts, the next one to read, and whether to keep them
    std::vector<SQueuedEvent> m_eventQueueVec;
    size_t m_pollIndex;
    bool m_queueEvents;

    // Empty string returned for unnamed keys
    const std::string m_emptyStr;
};

#endif
