
//
//  FILE:  uibuttonlist.h
//  DESC:  A list of choices stepped through with its dec and inc
//         buttons, which are its first two sub controls
//

#ifndef __ui_button_list_h__
#define __ui_button_list_h__

// Physical component dependency
#include <gui/uisubcontrol.h>

class CUIButtonList : public CUISubControl
{
public:

    // Constructor
    CUIButtonList( const std::string & group );

    // Load the control. Throws without the dec and inc buttons.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Set the first inactive control to be active
    bool activateFirstInactiveControl() override;

    // Handle the state change of this control or a control inside it
    void onStateChange( const CEvent & rEvent ) override;

    // Get/Set the active index
    int getActiveIndex() const;
    void setActiveIndex( int index );

    // Number of items in the list
    size_t size() const override;

protected:

    // Load the .ctrl file
    void loadControlFromXML( const XMLNode & xmlNode ) override;

private:

    // Select the dec or inc button
    void dec();
    void inc();

    // Handle action and scroll events
    void onUpAction( const CEvent & rEvent ) override;
    void onDownAction( const CEvent & rEvent ) override;
    void onLeftAction( const CEvent & rEvent ) override;
    void onRightAction( const CEvent & rEvent ) override;
    void onUpScroll( const CEvent & rEvent ) override;
    void onDownScroll( const CEvent & rEvent ) override;
    void onLeftScroll( const CEvent & rEvent ) override;
    void onRightScroll( const CEvent & rEvent ) override;

    // Step the list
    void incList();
    void decList();

    // Show the active string and image
    void updateDisplay();

private:

    // Active index into the list
    int m_activeIndex;

    // Index of the sprite with an image per choice, or -1
    int m_imageLstIndex;

    // The actions the control responds to (EAction bits)
    int m_actionMask;
};

#endif
