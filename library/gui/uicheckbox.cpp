
//
//  FILE:  uicheckbox.cpp
//  DESC:  A control that toggles on select. Its last sprite is the
//         check mark, drawn only while it's on.
//

// Physical component dependency
#include <gui/uicheckbox.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructor
//
CUICheckBox::CUICheckBox( const std::string & group ) :
    CUIControl( group, EControlType::CHECK_BOX ),
    m_toggleState( false )
{
}


//
//  DESC: Load the control. Throws without a check mark sprite.
//
void CUICheckBox::loadFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadFromXML( xmlNode );

    if( m_spriteVec.empty() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A check box needs sprites, the last one its check mark (%s).\n\n%s\nLine: %d",
                getLoadContext(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Set or get the toggle state
//
void CUICheckBox::setToggleState( bool value )
{
    m_toggleState = value;
}

bool CUICheckBox::getToggleState() const
{
    return m_toggleState;
}


//
//  DESC: Toggle, then do the control's action
//
void CUICheckBox::onSelectExecute( const CEvent & rEvent )
{
    if( getState() == EControlState::SELECT )
        m_toggleState = !m_toggleState;

    CUIControl::onSelectExecute( rEvent );
}


//
//  DESC: Render the sprites, and the check mark only while it's on
//
void CUICheckBox::render( const CCamera & camera )
{
    for( size_t i = 0; i < m_spriteVec.size() - 1; ++i )
        m_spriteVec[i]->render( camera );

    if( m_toggleState )
        m_spriteVec.back()->render( camera );
}
