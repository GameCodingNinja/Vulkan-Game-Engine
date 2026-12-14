
//
//  FILE:  uisubcontrol.cpp
//  DESC:  A control made of other controls
//

// Physical component dependency
#include <gui/uisubcontrol.h>

// Game lib dependencies
#include <gui/uicontrolfactory.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <map>

//
//  DESC: Constructor
//
CUISubControl::CUISubControl( const std::string & group, EControlType type ) :
    CUIControl( group, type ),
    m_pActiveNode( nullptr ),
    m_respondsToSelectMsg( false )
{
}


//
//  DESC: Destructor
//
CUISubControl::~CUISubControl()
{
}


//
//  DESC: Load the .ctrl file's sprites and sub controls
//
void CUISubControl::loadControlFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadControlFromXML( xmlNode );

    const std::string context = getLoadContext();

    // Does this sub control respond to select? The default is false.
    const XMLNode settingsNode = xmlNode.getChildNode( "subControlSettings" );
    if( !settingsNode.isEmpty() )
        m_respondsToSelectMsg = NParseHelper::loadBool( settingsNode, "respondsToSelectMsg", false, context );

    const XMLNode controlListNode = xmlNode.getChildNode( "subControlList" );
    if( !controlListNode.isEmpty() )
    {
        std::map<std::string, CUIControlNavNode *> navNodeMap;

        for( int i = 0; i < controlListNode.nChildNode( "control" ); ++i )
        {
            m_subControlVec.push_back( NUIControlFactory::create( controlListNode.getChildNode( "control", i ), m_group ) );

            // A named control gets a navigation node
            const std::string & name = m_subControlVec.back()->getName();
            if( !name.empty() )
            {
                m_controlNodeVec.push_back( std::make_unique<CUIControlNavNode>( m_subControlVec.back().get() ) );
                if( !navNodeMap.emplace( name, m_controlNodeVec.back().get() ).second )
                {
                    throw NExcept::CCriticalException( "Control Load Error!",
                        NGenFunc::FormatString( "Duplicate sub control name \"%s\" (%s).\n\n%s\nLine: %d",
                            name, context, __FUNCTION__, __LINE__ ) );
                }
            }
        }

        // Link each control's node by its own name, not its position in the list
        for( int i = 0; i < controlListNode.nChildNode( "control" ); ++i )
            NUIControlFactory::loadNavigation( controlListNode.getChildNode( "control", i ), navNodeMap, context );
    }
}


//
//  DESC: Init the control and its sub controls
//
void CUISubControl::init()
{
    CUIControl::init();

    for( auto & upControl : m_subControlVec )
        upControl->init();
}


//
//  DESC: Run the scripts of the control and its sub controls
//
void CUISubControl::update()
{
    CUIControl::update();

    for( auto & upControl : m_subControlVec )
        upControl->update();
}


//
//  DESC: Transform the control and its sub controls
//
void CUISubControl::transform()
{
    CUIControl::transform();

    for( auto & upControl : m_subControlVec )
        upControl->transform( *this );
}

void CUISubControl::transform( const CObject & object )
{
    CUIControl::transform( object );

    for( auto & upControl : m_subControlVec )
        upControl->transform( *this );
}


//
//  DESC: Render the control and its sub controls
//
void CUISubControl::render( const CCamera & camera )
{
    CUIControl::render( camera );

    for( auto & upControl : m_subControlVec )
        upControl->render( camera );
}


//
//  DESC: Is this event an action press (not a release)
//
bool CUISubControl::isPress( const CEvent & rEvent )
{
    return (rEvent.user.code == static_cast<int>(NDefs::EAP_DOWN));
}


//
//  DESC: Handle events
//
void CUISubControl::handleEvent( const CEvent & rEvent )
{
    CUIControl::handleEvent( rEvent );

    for( auto & upControl : m_subControlVec )
        upControl->handleEvent( rEvent );

    if( isActive() )
    {
        if( rEvent.type == NMenuEvent::UP_ACTION )
            onUpAction( rEvent );

        else if( rEvent.type == NMenuEvent::DOWN_ACTION )
            onDownAction( rEvent );

        else if( rEvent.type == NMenuEvent::LEFT_ACTION )
            onLeftAction( rEvent );

        else if( rEvent.type == NMenuEvent::RIGHT_ACTION )
            onRightAction( rEvent );

        else if( rEvent.type == NMenuEvent::SCROLL_UP )
            onUpScroll( rEvent );

        else if( rEvent.type == NMenuEvent::SCROLL_DOWN )
            onDownScroll( rEvent );

        else if( rEvent.type == NMenuEvent::SCROLL_LEFT )
            onLeftScroll( rEvent );

        else if( rEvent.type == NMenuEvent::SCROLL_RIGHT )
            onRightScroll( rEvent );
    }
}


//
//  DESC: Navigate on an action press, not its release
//
void CUISubControl::onUpAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        navigateMenu( EAction::UP );
}

void CUISubControl::onDownAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        navigateMenu( EAction::DOWN );
}

void CUISubControl::onLeftAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        navigateMenu( EAction::LEFT );
}

void CUISubControl::onRightAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        navigateMenu( EAction::RIGHT );
}

void CUISubControl::onUpScroll( const CEvent & rEvent )
{
    navigateMenu( EAction::UP );
}

void CUISubControl::onDownScroll( const CEvent & rEvent )
{
    navigateMenu( EAction::DOWN );
}

void CUISubControl::onLeftScroll( const CEvent & rEvent )
{
    navigateMenu( EAction::LEFT );
}

void CUISubControl::onRightScroll( const CEvent & rEvent )
{
    navigateMenu( EAction::RIGHT );
}


//
//  DESC: Move to the next enabled sub control in a direction. Stops at
//        the end of the links, or after visiting every node, so a loop
//        of disabled controls can't spin forever.
//
void CUISubControl::navigateMenu( EAction action )
{
    if( m_pActiveNode != nullptr )
    {
        CUIControlNavNode * pNavNode = m_pActiveNode->getNode( action );

        for( size_t i = 1; (i < m_controlNodeVec.size()) && (pNavNode != nullptr) && pNavNode->getControl()->isDisabled(); ++i )
            pNavNode = pNavNode->getNode( action );

        if( (pNavNode != nullptr) && (pNavNode != m_pActiveNode) && !pNavNode->getControl()->isDisabled() )
        {
            m_pActiveNode = pNavNode;

            NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::ACTIVE), pNavNode->getControl() );
        }
    }
}


//
//  DESC: Handle the state change of this control or a control inside it.
//        The sub controls get the change the same way: the one that has
//        the target handles it, and the rest deactivate.
//
void CUISubControl::onStateChange( const CEvent & rEvent )
{
    if( m_respondsToSelectMsg )
    {
        CUIControl::onStateChange( rEvent );
    }
    else
    {
        const EControlState state = static_cast<EControlState>(rEvent.user.code);
        CUIControl * pCtrl = nullptr;
        for( size_t i = 0; (i < m_subControlVec.size()) && (pCtrl == nullptr); ++i )
            pCtrl = m_subControlVec[i]->findControl( rEvent.user.data1 );

        // Restart the active state of the sub control if something
        // changed in the child controls or their children controls
        if( (state == EControlState::ACTIVE) && (pCtrl != nullptr) )
        {
            if( pCtrl->getState() != state )
            {
                setState( state, true );
                recycleContext();
                setDisplayState();
            }
        }
        // The sub control doesn't respond to the select message
        else if( state < EControlState::SELECT )
        {
            CUIControl::onStateChange( rEvent );
        }
    }

    for( auto & upControl : m_subControlVec )
    {
        if( upControl->findControl( rEvent.user.data1 ) != nullptr )
            upControl->onStateChange( rEvent );
        else
            upControl->deactivateControl();
    }
}


//
//  DESC: Reset the control and its sub controls
//
void CUISubControl::reset( bool complete )
{
    CUIControl::reset( complete );

    for( auto & upControl : m_subControlVec )
        upControl->reset( complete );
}


//
//  DESC: Handle the mouse move
//
bool CUISubControl::onMouseMove( const CEvent & rEvent )
{
    const bool result = CUIControl::onMouseMove( rEvent );

    const bool found = onSubControlMouseMove( rEvent );

    // If the mouse isn't over a sub control, deactivate them
    if( result && !found )
        deactivateSubControl();

    return result || found;
}


//
//  DESC: Handle the mouse move for the sub controls. Returns true when
//        the mouse is over one.
//
bool CUISubControl::onSubControlMouseMove( const CEvent & rEvent )
{
    bool found = false;
    for( size_t i = 0; (i < m_subControlVec.size()) && !found; ++i )
        found = m_subControlVec[i]->onMouseMove( rEvent );

    return found;
}


//
//  DESC: Handle the select action
//
bool CUISubControl::handleSelectAction( const CSelectMsgCracker & msgCracker )
{
    bool result = false;

    if( m_respondsToSelectMsg )
    {
        result = CUIControl::handleSelectAction( msgCracker );
    }
    else
    {
        for( size_t i = 0; (i < m_subControlVec.size()) && !result; ++i )
            result = m_subControlVec[i]->handleSelectAction( msgCracker );
    }

    return result;
}


//
//  DESC: Get this control or a control inside it
//
CUIControl * CUISubControl::findControl( const std::string & name )
{
    CUIControl * pCtrl = CUIControl::findControl( name );

    for( size_t i = 0; (i < m_subControlVec.size()) && (pCtrl == nullptr); ++i )
        pCtrl = m_subControlVec[i]->findControl( name );

    return pCtrl;
}

CUIControl * CUISubControl::findControl( const void * pVoid )
{
    CUIControl * pCtrl = CUIControl::findControl( pVoid );

    for( size_t i = 0; (i < m_subControlVec.size()) && (pCtrl == nullptr); ++i )
        pCtrl = m_subControlVec[i]->findControl( pVoid );

    return pCtrl;
}


//
//  DESC: Get a sub control by index. Throws if out of range.
//
CUIControl * CUISubControl::getSubControl( size_t index ) const
{
    if( index >= m_subControlVec.size() )
    {
        throw NExcept::CCriticalException( "Index out of range",
            NGenFunc::FormatString( "Sub control index out of range (%d, %d) (%s).\n\n%s\nLine: %d",
                (int)index, (int)m_subControlVec.size(), getLoadContext(), __FUNCTION__, __LINE__ ) );
    }

    return m_subControlVec[index].get();
}


//
//  DESC: Get the number of sub controls
//
size_t CUISubControl::getSubControlCount() const
{
    return m_subControlVec.size();
}

size_t CUISubControl::size() const
{
    return m_subControlVec.size();
}


//
//  DESC: Set the first inactive control to be active
//
bool CUISubControl::activateFirstInactiveControl()
{
    bool result = false;

    if( CUIControl::activateFirstInactiveControl() )
    {
        bool found = false;
        for( auto & upNode : m_controlNodeVec )
        {
            if( !found && upNode->getControl()->activateFirstInactiveControl() )
            {
                m_pActiveNode = upNode.get();
                found = true;
            }
            else
            {
                upNode->getControl()->deactivateControl();
            }
        }

        result = true;
    }

    return result;
}


//
//  DESC: Deactivate, disable, and enable the control and its sub controls
//
void CUISubControl::deactivateControl()
{
    CUIControl::deactivateControl();
    deactivateSubControl();
}

void CUISubControl::deactivateSubControl()
{
    for( auto & upControl : m_subControlVec )
        upControl->deactivateControl();
}

void CUISubControl::disableControl()
{
    CUIControl::disableControl();

    for( auto & upControl : m_subControlVec )
        upControl->disableControl();
}

void CUISubControl::enableControl()
{
    CUIControl::enableControl();

    for( auto & upControl : m_subControlVec )
        upControl->enableControl();
}


//
//  DESC: Set the alpha of the control and its sub controls
//
void CUISubControl::setAlpha( float alpha )
{
    CUIControl::setAlpha( alpha );

    for( auto & upControl : m_subControlVec )
        upControl->setAlpha( alpha );
}


//
//  DESC: Get the control a select acts on
//
CUIControl * CUISubControl::getPtrToActiveControl()
{
    CUIControl * pResult = m_respondsToSelectMsg ? this : nullptr;

    bool found = false;
    for( size_t i = 0; (i < m_subControlVec.size()) && !found; ++i )
    {
        if( m_subControlVec[i]->getState() > EControlState::INACTIVE )
        {
            pResult = m_subControlVec[i]->getPtrToActiveControl();
            found = true;
        }
    }

    return pResult;
}


//
//  DESC: Set the position from the dynamic offset, here and in the sub controls
//
void CUISubControl::setDynamicPos()
{
    CUIControl::setDynamicPos();

    for( auto & upControl : m_subControlVec )
        upControl->setDynamicPos();
}
