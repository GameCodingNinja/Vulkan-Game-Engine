
//
//  FILE:  uibuttonlist.cpp
//  DESC:  A list of choices stepped through with its dec and inc
//         buttons, which are its first two sub controls
//

// Physical component dependency
#include <gui/uibuttonlist.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructor
//
CUIButtonList::CUIButtonList( const std::string & group ) :
    CUISubControl( group, EControlType::BUTTON_LIST ),
    m_activeIndex( 0 ),
    m_imageLstIndex( -1 ),
    m_actionMask( 0 )
{
}


//
//  DESC: Load the control. Throws without the dec and inc buttons.
//
void CUIButtonList::loadFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadFromXML( xmlNode );

    const std::string context = getLoadContext();

    if( m_subControlVec.size() < 2 )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A button list needs the dec and inc buttons as its first two sub controls (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    // See what the control will respond to
    const XMLNode actionResponse = xmlNode.getChildNode( "actionResponse" );
    if( !actionResponse.isEmpty() )
    {
        NParseHelper::checkAttributes( actionResponse, {"up", "down", "left", "right"}, context );

        if( NParseHelper::loadBool( actionResponse, "up", false, context ) )
            m_actionMask |= static_cast<int>(EAction::UP);

        if( NParseHelper::loadBool( actionResponse, "down", false, context ) )
            m_actionMask |= static_cast<int>(EAction::DOWN);

        if( NParseHelper::loadBool( actionResponse, "left", false, context ) )
            m_actionMask |= static_cast<int>(EAction::LEFT);

        if( NParseHelper::loadBool( actionResponse, "right", false, context ) )
            m_actionMask |= static_cast<int>(EAction::RIGHT);
    }
}


//
//  DESC: Load the .ctrl file
//
void CUIButtonList::loadControlFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadControlFromXML( xmlNode );

    // See if there is an image list
    for( size_t i = 0; (i < m_spriteVec.size()) && (m_imageLstIndex < 0); ++i )
    {
        if( m_spriteVec[i]->getFrameCount() > 1 )
            m_imageLstIndex = i;
    }
}


//
//  DESC: Select the dec or inc button
//
void CUIButtonList::dec()
{
    NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::SELECT),
        m_subControlVec[static_cast<int>(EAction::DEC)].get() );
}

void CUIButtonList::inc()
{
    NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::SELECT),
        m_subControlVec[static_cast<int>(EAction::INC)].get() );
}


//
//  DESC: Handle action and scroll events
//
void CUIButtonList::onUpAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) && (m_actionMask & static_cast<int>(EAction::UP)) )
        inc();
}

void CUIButtonList::onDownAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) && (m_actionMask & static_cast<int>(EAction::DOWN)) )
        dec();
}

void CUIButtonList::onLeftAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) && (m_actionMask & static_cast<int>(EAction::LEFT)) )
        dec();
}

void CUIButtonList::onRightAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) && (m_actionMask & static_cast<int>(EAction::RIGHT)) )
        inc();
}

void CUIButtonList::onUpScroll( const CEvent & rEvent )
{
    if( m_actionMask & static_cast<int>(EAction::UP) )
        inc();
}

void CUIButtonList::onDownScroll( const CEvent & rEvent )
{
    if( m_actionMask & static_cast<int>(EAction::DOWN) )
        dec();
}

void CUIButtonList::onLeftScroll( const CEvent & rEvent )
{
    if( m_actionMask & static_cast<int>(EAction::LEFT) )
        dec();
}

void CUIButtonList::onRightScroll( const CEvent & rEvent )
{
    if( m_actionMask & static_cast<int>(EAction::RIGHT) )
        inc();
}


//
//  DESC: Handle the state change. Selecting the dec or inc button steps the list.
//
void CUIButtonList::onStateChange( const CEvent & rEvent )
{
    CUISubControl::onStateChange( rEvent );

    if( static_cast<EControlState>(rEvent.user.code) == EControlState::SELECT )
    {
        if( rEvent.user.data1 == m_subControlVec[static_cast<int>(EAction::DEC)].get() )
        {
            decList();
            updateDisplay();
            prepareControlScript( EControlState::CHANGE );
        }
        else if( rEvent.user.data1 == m_subControlVec[static_cast<int>(EAction::INC)].get() )
        {
            incList();
            updateDisplay();
            prepareControlScript( EControlState::CHANGE );
        }
    }
}


//
//  DESC: Step the list
//
void CUIButtonList::incList()
{
    if( !m_stringVec.empty() )
        m_activeIndex = (m_activeIndex + 1) % m_stringVec.size();
}

void CUIButtonList::decList()
{
    if( !m_stringVec.empty() )
    {
        if( m_activeIndex > 0 )
            --m_activeIndex;
        else
            m_activeIndex = static_cast<int>(m_stringVec.size() - 1);
    }
}


//
//  DESC: Show the active string and image
//
void CUIButtonList::updateDisplay()
{
    createFontString( m_activeIndex );

    if( m_imageLstIndex > -1 )
        m_spriteVec[m_imageLstIndex]->setFrame( m_activeIndex );
}


//
//  DESC: Set the first inactive control to be active. The buttons inside
//        stay inactive; the list takes the actions.
//
bool CUIButtonList::activateFirstInactiveControl()
{
    return CUIControl::activateFirstInactiveControl();
}


//
//  DESC: Get/Set the active index
//
int CUIButtonList::getActiveIndex() const
{
    return m_activeIndex;
}

void CUIButtonList::setActiveIndex( int index )
{
    m_activeIndex = index;

    updateDisplay();
}


//
//  DESC: Number of items in the list
//
size_t CUIButtonList::size() const
{
    return m_stringVec.size();
}
