
//
//  FILE:  uicontrol.h
//  DESC:  The base for GUI controls. Each control type derives from
//         it. Type-specific calls go through getType() and static_cast.
//         It is also a CNode UI_CONTROL payload (loadFromXML, init,
//         update, render).
//

#ifndef __ui_control_h__
#define __ui_control_h__

// Physical component dependency
#include <common/object.h>

// Game lib dependencies
#include <gui/uidefs.h>
#include <gui/scrollparam.h>
#include <common/dynamicoffset.h>
#include <common/size.h>
#include <common/quad.h>
#include <common/rect.h>
#include <common/defs.h>

// Standard lib dependencies
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <cstdint>

// Forward declaration(s)
class CSprite;
class CCamera;
class CSelectMsgCracker;
union CEvent;
struct XMLNode;

class CUIControl : public CObject
{
public:

    // The control and sprite script keys, indexed by EControlState
    static const std::string_view SCRIPT_KEYS[11];

    // Constructor
    CUIControl( const std::string & group, EControlType type = EControlType::_NULL );

    // Destructor
    virtual ~CUIControl();

    CUIControl( const CUIControl & ) = delete;
    CUIControl & operator=( const CUIControl & ) = delete;

    // Load the control from its node and its <filePath> .ctrl file. Throws on bad data.
    virtual void loadFromXML( const XMLNode & xmlNode );

    // Init the control: create its font strings and prepare its init scripts
    virtual void init();

    // Run the control's and its sprites' scripts
    virtual void update();

    // Transform the control
    void transform() override;
    void transform( const CObject & object ) override;

    // Render the control's sprites
    virtual void render( const CCamera & camera );

    // Handle events. The menu routes CONTROL_STATE_CHANGE to onStateChange() instead.
    virtual void handleEvent( const CEvent & rEvent );

    // Handle the state change of this control or a control inside it.
    // Other controls only get deactivateControl() from the menu.
    virtual void onStateChange( const CEvent & rEvent );

    // Handle the mouse move. Returns true when the mouse is over the control.
    virtual bool onMouseMove( const CEvent & rEvent );

    // Handle the select action. Returns true when this control took it.
    virtual bool handleSelectAction( const CSelectMsgCracker & msgCracker );

    // Set the first inactive control to be active
    virtual bool activateFirstInactiveControl();

    // Get this control or a control inside it, by name or by pointer. Null if not found.
    virtual CUIControl * findControl( const std::string & name );
    virtual CUIControl * findControl( const void * pVoid );

    // Get the control a select acts on: this one, or the active control inside it
    virtual CUIControl * getPtrToActiveControl();

    // Reset the control to inactive if it's not disabled
    virtual void reset( bool complete = false );

    // Activate, deactivate, disable, and enable the control
    bool activateControl();
    virtual void deactivateControl();
    virtual void disableControl();
    virtual void enableControl();

    // Set the alpha of the control's sprites
    virtual void setAlpha( float alpha );
    float getAlpha() const;

    // Set the control back to its default state
    void revertToDefaultState();

    // Get/Set the state of this control
    EControlState getState() const;
    void setState( EControlState state, bool setLastState = false );

    // Change the control state and run its scripts
    void changeState( EControlState state );

    // Is this control disabled, inactive, active, selected, or selectable
    bool isDisabled() const;
    bool isInactive() const;
    bool isActive() const;
    bool isSelected() const;
    bool isSelectable() const;

    // Get/Set the type of action and the execution action. The string
    // version takes the XML name, such as "to_menu", and throws on others.
    EControlActionType getActionType() const;
    void setActionType( EControlActionType value );
    void setActionType( const std::string & value );
    const std::string & getExecutionAction() const;
    void setExecutionAction( const std::string & action );

    // Create the font string of the font sprite at spriteIndex, from a string
    // or from the control's string list
    void createFontString( const std::string & fontString, int spriteIndex = 0 );
    void createFontString( int stringIndex = 0, int spriteIndex = 0 );

    // Add a string to, or get, the control's string list
    void setStringToList( const std::string & str );
    const std::vector<std::string> & getStringVec() const;

    // The number of items: sub controls, or a button list's strings. 0 for others.
    virtual size_t size() const;

    // Get the collision center in world coordinates
    const CPoint<float> & getCollisionPos() const;

    // Get the scroll params, and whether this control is active and scrolls this action
    const CScrollParam & getScrollParam() const;
    bool canScroll( int msg ) const;

    // Get the mouse select type
    NDefs::EActionPress getMouseSelectType() const;

    // Get the size of this control
    const CSize<float> & getSize() const;

    // Get the object group, name, type, and faction
    const std::string & getGroup() const;
    const std::string & getName() const;
    EControlType getType() const;
    const std::string & getFaction() const;

    // Is this a sub control (a container of controls)
    bool isSubControl() const;

    // Prepare a script key on all the control's sprites, such as "changed"
    void prepareSpriteScript( const std::string & scriptKey );

    // Set the position from the dynamic offset, if there is one
    virtual void setDynamicPos();

protected:

    // Load the .ctrl file's sprites
    virtual void loadControlFromXML( const XMLNode & xmlNode );

    // Handle events
    virtual void onSelectExecute( const CEvent & rEvent );
    void onSetActiveControl( const CEvent & rEvent );
    void onReactivate( const CEvent & rEvent );
    void onTransition( const CEvent & rEvent, EControlState state );

    // Run the sprites' scripts for the current state
    void setDisplayState();

    // Prepare the sprites' or the control's script for a state
    void prepareSpriteScript( EControlState controlState );
    void prepareControlScript( EControlState controlState, uint type = 0, int code = 0 );

    // Stop the sprites' scripts
    void recycleContext();

    // Is a window position in pixels inside the control
    bool isPointInControl( const CPoint<float> & windowPos ) const;

    // A description for load errors, naming the control
    std::string getLoadContext() const;

    // Load a sprite of the .ctrl file's <spriteList>
    void loadSpriteFromXML( const XMLNode & xmlNode, size_t & fontSpriteCount );

private:

    // Transform the collision quad
    void transformCollision();

protected:

    // Object data group name
    std::string m_group;

    // Unique name
    std::string m_name;

    // The .ctrl file, for load errors
    std::string m_ctrlFile;

    // The type of control
    EControlType m_type;

    // Control string list
    std::vector<std::string> m_stringVec;

    // A name shared by similar controls
    std::string m_faction;

    // The sprites
    std::vector<std::unique_ptr<CSprite>> m_spriteVec;

    // The index into m_spriteVec of each font sprite
    std::vector<size_t> m_fontSpriteIndexVec;

    // Dynamic offset
    CDynamicOffset m_dynamicOffset;

    // Alpha value
    float m_alpha;

private:

    // Default, current, and last state
    EControlState m_defaultState;
    EControlState m_state;
    EControlState m_lastState;

    // Name of the action to perform under the correct circumstances
    std::string m_executionAction;

    // CRC16 of m_executionAction, sent in place of the string
    uint16_t m_executionActionCrc;

    // How the control should respond when selected
    EControlActionType m_actionType;

    // This control's size
    CSize<float> m_size;

    // How much the collision rect grows on the left, top, right, and bottom
    CRect<float> m_sizeModifier;

    // Collision quad and center in world coordinates
    CQuad m_collisionQuad;
    CPoint<float> m_collisionCenter;

    // Mouse selection type
    NDefs::EActionPress m_mouseSelectType;

    // Scrolling parameters
    CScrollParam m_scrollParam;

    // Is there an event script (checked before any event work)
    bool m_hasEventScript;
};

#endif
