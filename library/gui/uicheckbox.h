
//
//  FILE:  uicheckbox.h
//  DESC:  A control that toggles on select. Its last sprite is the
//         check mark, drawn only while it's on.
//

#ifndef __ui_check_box_h__
#define __ui_check_box_h__

// Physical component dependency
#include <gui/uicontrol.h>

class CUICheckBox : public CUIControl
{
public:

    // Constructor
    CUICheckBox( const std::string & group );

    // Load the control. Throws without a check mark sprite.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Set or get the toggle state
    void setToggleState( bool value );
    bool getToggleState() const;

    // Render the sprites, and the check mark only while it's on
    void render( const CCamera & camera ) override;

protected:

    // Toggle, then do the control's action
    void onSelectExecute( const CEvent & rEvent ) override;

private:

    // Toggle state
    bool m_toggleState;
};

#endif
