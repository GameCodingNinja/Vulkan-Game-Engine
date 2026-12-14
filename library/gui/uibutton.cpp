
//
//  FILE:  uibutton.cpp
//  DESC:  Class for user interface buttons
//

// Physical component dependency
#include <gui/uibutton.h>

//
//  DESC: Constructor
//
CUIButton::CUIButton( const std::string & group ) :
    CUIControl( group, EControlType::BUTTON )
{
}


//
//  DESC: Destructor
//
CUIButton::~CUIButton()
{
}
