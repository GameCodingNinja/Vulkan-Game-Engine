
//
//  FILE:  uisubcontrol.h
//  DESC:  A control made of other controls, such as a button
//         list's arrows or a slider's button
//

#ifndef __ui_sub_control_h__
#define __ui_sub_control_h__

// Physical component dependency
#include <gui/uicontrol.h>

// Game lib dependencies
#include <gui/uicontrolnavnode.h>

// Standard lib dependencies
#include <vector>
#include <memory>

class CUISubControl : public CUIControl
{
public:

    // Constructor
    CUISubControl( const std::string & group, EControlType type = EControlType::SUB_CONTROL );

    // Destructor
    virtual ~CUISubControl();

    // Init the control and its sub controls
    void init() override;

    // Run the scripts of the control and its sub controls
    void update() override;

    // Transform the control and its sub controls
    void transform() override;
    void transform( const CObject & object ) override;

    // Render the control and its sub controls
    void render( const CCamera & camera ) override;

    // Handle events
    void handleEvent( const CEvent & rEvent ) override;

    // Handle the state change of this control or a control inside it
    void onStateChange( const CEvent & rEvent ) override;

    // Reset the control to inactive if it's not disabled
    void reset( bool complete = false ) override;

    // Handle the select action
    bool handleSelectAction( const CSelectMsgCracker & msgCracker ) override;

    // Set the first inactive control to be active
    bool activateFirstInactiveControl() override;

    // Deactivate, disable, and enable the control and its sub controls
    void deactivateControl() override;
    void disableControl() override;
    void enableControl() override;

    // Get this control or a control inside it
    CUIControl * findControl( const std::string & name ) override;
    CUIControl * findControl( const void * pVoid ) override;

    // Handle the mouse move
    bool onMouseMove( const CEvent & rEvent ) override;

    // Set the alpha of the control and its sub controls
    void setAlpha( float alpha ) override;

    // Get the control a select acts on
    CUIControl * getPtrToActiveControl() override;

    // Set the position from the dynamic offset, here and in the sub controls
    void setDynamicPos() override;

    // Get a sub control by index. Throws if out of range.
    CUIControl * getSubControl( size_t index = 0 ) const;

    // Get the number of sub controls
    size_t getSubControlCount() const;
    size_t size() const override;

protected:

    // Load the .ctrl file's sprites and sub controls
    void loadControlFromXML( const XMLNode & xmlNode ) override;

    // Handle action, scroll, and tab events while active
    virtual void onUpAction( const CEvent & rEvent );
    virtual void onDownAction( const CEvent & rEvent );
    virtual void onLeftAction( const CEvent & rEvent );
    virtual void onRightAction( const CEvent & rEvent );
    virtual void onUpScroll( const CEvent & rEvent );
    virtual void onDownScroll( const CEvent & rEvent );
    virtual void onLeftScroll( const CEvent & rEvent );
    virtual void onRightScroll( const CEvent & rEvent );

    // Handle the mouse move for the sub controls. Returns true when the mouse is over one.
    virtual bool onSubControlMouseMove( const CEvent & rEvent );

    // Deactivate the sub controls
    virtual void deactivateSubControl();

    // Is this event an action press (not a release)
    static bool isPress( const CEvent & rEvent );

private:

    // Move to the next enabled sub control in a direction
    void navigateMenu( EAction action );

protected:

    // The sub controls
    std::vector<std::unique_ptr<CUIControl>> m_subControlVec;

    // The navigation nodes of the named sub controls
    std::vector<std::unique_ptr<CUIControlNavNode>> m_controlNodeVec;

    // Current active node. Not owned.
    CUIControlNavNode * m_pActiveNode;

    // A sub control is a container, so normally it doesn't take select actions
    bool m_respondsToSelectMsg;
};

#endif
