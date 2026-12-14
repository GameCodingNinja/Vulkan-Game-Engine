
//
//  FILE:  uilabel.cpp
//  DESC:  Class for user interface labels
//

// Physical component dependency
#include <gui/uilabel.h>

//
//  DESC: Constructor
//
CUILabel::CUILabel( const std::string & group ) :
    CUIControl( group, EControlType::LABEL )
{
}


//
//  DESC: Destructor
//
CUILabel::~CUILabel()
{
}
