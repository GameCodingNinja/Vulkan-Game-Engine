
//
//  FILE:  menu.cpp
//  DESC:  A menu: static sprites and controls, mouse-only controls,
//         and the navigable menu controls
//

// Physical component dependency
#include <gui/menu.h>

// Game lib dependencies
#include <gui/uicontrol.h>
#include <gui/uicontrolfactory.h>
#include <gui/messagecracker.h>
#include <gui/menumanager.h>
#include <sprite/sprite.h>
#include <common/camera.h>
#include <objectdata/objectdatamanager.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <span>

const std::string_view CMenu::SCRIPT_KEYS[5] =
    { "initRootMenu", "rootTransIn", "transIn", "transOut", "event" };

//
//  DESC: Constructor
//
CMenu::CMenu( const std::string & name, const std::string & group ) :
    m_name( name ),
    m_group( group ),
    m_pActiveNode( nullptr ),
    m_state( EMenuState::INACTIVE ),
    m_type( EMT_NON_MODAL ),
    m_alpha( 0.f )
{
    // The menu starts hidden
    setVisible( false );
}


//
//  DESC: Destructor
//
CMenu::~CMenu()
{
}


//
//  DESC: Get the object a script receives as its first argument
//  RET: void * - the menu itself; CMenu handles aren't counted
//
void * CMenu::getScriptArg()
{
    return this;
}


//
//  DESC: Load the menu file. Throws on bad data, naming the menu and file.
//
void CMenu::load( const std::string & filePath )
{
    m_filePath = filePath;

    try
    {
        const XMLNode mainNode = NParseHelper::openFile( filePath.c_str(), "menu" );
        const std::string context = NGenFunc::FormatString( "menu \"%s\", %s", m_name, filePath );

        // The menu type: a modal menu can't be closed with Escape, Toggle, or Back
        if( mainNode.isAttributeSet( "type" ) )
        {
            const std::string type = mainNode.getAttribute( "type" );
            if( type == "modal" )
                m_type = EMT_MODAL;
            else
                throw NExcept::CCriticalException( "Menu Load Error!",
                    NGenFunc::FormatString( "Unknown menu type \"%s\" (%s).\n\n%s\nLine: %d",
                        type.c_str(), context, __FUNCTION__, __LINE__ ) );
        }

        loadScriptFromXML( mainNode, m_group, context, SCRIPT_KEYS );

        m_scrollParam.loadFromXML( mainNode, context );

        const XMLNode spriteListNode = mainNode.getChildNode( "spriteList" );
        for( int i = 0; i < spriteListNode.nChildNode( "sprite" ); ++i )
        {
            const XMLNode spriteNode = spriteListNode.getChildNode( "sprite", i );

            m_spriteVec.push_back( std::make_unique<CSprite>( CObjectDataMgr::Instance().getData( m_group, spriteNode.getAttribute( "objectName" ) ) ) );
            m_spriteVec.back()->loadTransFromXML( spriteNode );
            m_spriteVec.back()->loadScriptFromXML( spriteNode );
        }

        loadControlList( mainNode.getChildNode( "staticMenuControls" ), m_staticControlVec );
        loadControlList( mainNode.getChildNode( "mouseOnlyControls" ), m_mouseOnlyControlVec );

        const XMLNode controlListNode = mainNode.getChildNode( "menuControls" );
        loadControlList( controlListNode, m_controlVec );

        // Every menu control gets a nav node, so it needs a name
        std::map<std::string, CUIControlNavNode *> navNodeMap;
        for( auto & upControl : m_controlVec )
        {
            if( upControl->getName().empty() )
            {
                throw NExcept::CCriticalException( "Menu Load Error!",
                    NGenFunc::FormatString( "Every control in <menuControls> needs a name (%s).\n\n%s\nLine: %d",
                        context, __FUNCTION__, __LINE__ ) );
            }

            m_controlNodeVec.push_back( std::make_unique<CUIControlNavNode>( upControl.get() ) );
            navNodeMap.emplace( upControl->getName(), m_controlNodeVec.back().get() );
        }

        // Link each control's node by its own name
        for( int i = 0; i < controlListNode.nChildNode( "control" ); ++i )
            NUIControlFactory::loadNavigation( controlListNode.getChildNode( "control", i ), navNodeMap, context );
    }
    catch( NExcept::CCriticalException & ex )
    {
        throw NExcept::CCriticalException( ex.GetErrorTitle(),
            NGenFunc::FormatString( "%s\n\nWhile loading menu \"%s\" (%s).", ex.GetErrorMsg(), m_name, filePath ) );
    }
}


//
//  DESC: Load the controls of a list node into a vector. Names are unique in the menu.
//
void CMenu::loadControlList( const XMLNode & xmlNode, std::vector<std::unique_ptr<CUIControl>> & controlVec )
{
    for( int i = 0; i < xmlNode.nChildNode( "control" ); ++i )
    {
        controlVec.push_back( NUIControlFactory::create( xmlNode.getChildNode( "control", i ), m_group ) );

        const std::string & name = controlVec.back()->getName();
        if( !name.empty() && !m_controlMap.emplace( name, controlVec.back().get() ).second )
        {
            throw NExcept::CCriticalException( "Menu Load Error!",
                NGenFunc::FormatString( "Duplicate control name \"%s\".\n\n%s\nLine: %d",
                    name, __FUNCTION__, __LINE__ ) );
        }
    }
}


//
//  DESC: Load the dynamic offset from the menu list node
//
void CMenu::loadDynamicOffsetFromXML( const XMLNode & xmlNode )
{
    m_dynamicOffset = NParseHelper::loadDynamicOffset( xmlNode );

    if( m_dynamicOffset.IsDynamicOffset() )
        setPos( m_dynamicOffset.GetDynamicPos( CMenuMgr::Instance().getCamera().getProjSize() * 0.5f ) );
}


//
//  DESC: Throw if a control's to_menu or to_tree target isn't loaded.
//        Disabled controls are skipped.
//
void CMenu::checkActionTargets( const std::set<std::string> & menuNames, const std::set<std::string> & treeNames ) const
{
    const std::vector<std::unique_ptr<CUIControl>> * listAry[] = { &m_staticControlVec, &m_mouseOnlyControlVec, &m_controlVec };

    for( auto pList : listAry )
    {
        for( auto & upControl : *pList )
        {
            if( !upControl->isDisabled() )
            {
                const EControlActionType type = upControl->getActionType();
                const std::string & target = upControl->getExecutionAction();

                if( ((type == EControlActionType::TO_MENU) && (menuNames.find( target ) == menuNames.end())) ||
                    ((type == EControlActionType::TO_TREE) && (treeNames.find( target ) == treeNames.end())) )
                {
                    throw NExcept::CCriticalException( "Menu Load Error!",
                        NGenFunc::FormatString( "Control \"%s\" goes to %s \"%s\", which isn't loaded (menu \"%s\", %s).\n\n%s\nLine: %d",
                            upControl->getName(), (type == EControlActionType::TO_MENU) ? "menu" : "tree",
                            target, m_name, m_filePath, __FUNCTION__, __LINE__ ) );
                }
            }
        }
    }
}


//
//  DESC: Init the menu's controls
//
void CMenu::init()
{
    for( auto & upControl : m_staticControlVec )
        upControl->init();

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->init();

    for( auto & upControl : m_controlVec )
        upControl->init();

    for( auto & upSprite : m_spriteVec )
        upSprite->prepareOnInit();
}


//
//  DESC: Init the root menu
//
void CMenu::initRootMenu()
{
    m_state = EMenuState::IDLE;

    if( !prepare( SCRIPT_INIT_ROOT_MENU ) )
    {
        setAlpha( 1.f );
        setVisible( true );
        activateFirstInactiveControl();
    }
}


//
//  DESC: Run the menu's scripts
//
void CMenu::update()
{
    CObject::update();

    for( auto & upSprite : m_spriteVec )
        upSprite->update();

    for( auto & upControl : m_staticControlVec )
        upControl->update();

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->update();

    for( auto & upControl : m_controlVec )
        upControl->update();
}


//
//  DESC: Transform the menu
//
void CMenu::transform()
{
    CObject::transform();

    for( auto & upSprite : m_spriteVec )
        upSprite->transform( *this );

    for( auto & upControl : m_staticControlVec )
        upControl->transform( *this );

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->transform( *this );

    for( auto & upControl : m_controlVec )
        upControl->transform( *this );
}

void CMenu::transform( const CObject & object )
{
    CObject::transform( object );

    for( auto & upSprite : m_spriteVec )
        upSprite->transform( *this );

    for( auto & upControl : m_staticControlVec )
        upControl->transform( *this );

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->transform( *this );

    for( auto & upControl : m_controlVec )
        upControl->transform( *this );
}


//
//  DESC: Render the menu if it's visible
//
void CMenu::render( const CCamera & camera )
{
    if( isVisible() )
    {
        for( auto & upSprite : m_spriteVec )
            upSprite->render( camera );

        for( auto & upControl : m_staticControlVec )
            upControl->render( camera );

        for( auto & upControl : m_mouseOnlyControlVec )
            upControl->render( camera );

        for( auto & upControl : m_controlVec )
            upControl->render( camera );
    }
}


//
//  DESC: Get the name of the menu
//
const std::string & CMenu::getName() const
{
    return m_name;
}


//
//  DESC: Handle events. A transition event for another menu is ignored.
//
void CMenu::handleEvent( const CEvent & rEvent )
{
    const bool transEvent = (rEvent.type == NMenuEvent::ROOT_TRANS_IN) ||
                            (rEvent.type == NMenuEvent::TRANS_IN) ||
                            (rEvent.type == NMenuEvent::TRANS_OUT);

    if( !transEvent || (rEvent.user.data1 == nullptr) || (rEvent.user.data1 == static_cast<void *>(this)) )
    {
        for( auto & upControl : m_controlVec )
            upControl->handleEvent( rEvent );

        for( auto & upControl : m_mouseOnlyControlVec )
            upControl->handleEvent( rEvent );

        // The controls only run their event script for a state change
        if( rEvent.type == NMenuEvent::CONTROL_STATE_CHANGE )
            onStateChange( rEvent );

        if( rEvent.type == NMenuEvent::ROOT_TRANS_IN )
        {
            onRootTransIn( rEvent );
        }
        else if( rEvent.type == NMenuEvent::TRANS_IN )
        {
            onTransIn( rEvent );
        }
        else if( rEvent.type == NMenuEvent::TRANS_OUT )
        {
            onTransOut( rEvent );
        }
        else if( rEvent.type == NMenuEvent::REACTIVATE )
        {
            m_state = EMenuState::IDLE;
        }
        else if( m_state == EMenuState::IDLE )
        {
            if( rEvent.type == NMenuEvent::SELECT_ACTION )
                onSelectAction( rEvent );

            else if( (rEvent.type == NMenuEvent::SET_ACTIVE_CONTROL) && (rEvent.user.code == NActiveControl::FIRST) )
                activateFirstInactiveControl();

            else if( rEvent.type == EVENT_MOUSE_MOTION )
                onMouseMove( rEvent );

            else if( (rEvent.type == NMenuEvent::SCROLL_UP) ||
                     ((rEvent.type == NMenuEvent::UP_ACTION) && (rEvent.user.code == NDefs::EAP_DOWN)) )
                navigateMenu( EAction::UP );

            else if( (rEvent.type == NMenuEvent::SCROLL_DOWN) ||
                     ((rEvent.type == NMenuEvent::DOWN_ACTION) && (rEvent.user.code == NDefs::EAP_DOWN)) )
                navigateMenu( EAction::DOWN );

            else if( (rEvent.type == NMenuEvent::SCROLL_LEFT) ||
                     ((rEvent.type == NMenuEvent::LEFT_ACTION) && (rEvent.user.code == NDefs::EAP_DOWN)) )
                navigateMenu( EAction::LEFT );

            else if( (rEvent.type == NMenuEvent::SCROLL_RIGHT) ||
                     ((rEvent.type == NMenuEvent::RIGHT_ACTION) && (rEvent.user.code == NDefs::EAP_DOWN)) )
                navigateMenu( EAction::RIGHT );
        }

        prepare( SCRIPT_EVENT, rEvent.type, rEvent.user.code );
    }
}


//
//  DESC: Route a control state change. The control that has the target
//        handles it; the rest deactivate.
//
void CMenu::onStateChange( const CEvent & rEvent )
{
    for( auto & upControl : m_controlVec )
        upControl->onStateChange( rEvent );

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->onStateChange( rEvent );
}


//
//  DESC: Navigate the menu. Find the next control node that isn't
//        disabled and make it the active control node. Stops at the
//        end of the links, or after visiting every node, so a loop of
//        disabled controls can't spin forever.
//
void CMenu::navigateMenu( EAction action )
{
    if( m_pActiveNode != nullptr )
    {
        CUIControlNavNode * pNavNode = m_pActiveNode->getNode( action );

        for( size_t i = 1; (i < m_controlNodeVec.size()) && (pNavNode != nullptr) && pNavNode->getControl()->isDisabled(); ++i )
            pNavNode = pNavNode->getNode( action );

        // The JavaScript engine re-sends ACTIVE even when the nav points back
        // to the active control: that is how a one-control menu reactivates
        // its button after the control was deactivated (focus loss, mouse)
        if( (pNavNode != nullptr) && !pNavNode->getControl()->isDisabled() )
        {
            m_pActiveNode = pNavNode;

            NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::ACTIVE), pNavNode->getControl() );
        }
    }
}


//
//  DESC: Handle the mouse move
//
void CMenu::onMouseMove( const CEvent & rEvent )
{
    for( auto & upNode : m_controlNodeVec )
    {
        if( upNode->getControl()->onMouseMove( rEvent ) )
            m_pActiveNode = upNode.get();
        else
            upNode->getControl()->deactivateControl();
    }

    for( auto & upControl : m_mouseOnlyControlVec )
    {
        if( !upControl->onMouseMove( rEvent ) )
            upControl->deactivateControl();
    }
}


//
//  DESC: Find the nav node of a control, or null
//
CUIControlNavNode * CMenu::findNavNode( const CUIControl * pControl )
{
    CUIControlNavNode * pNode = nullptr;

    for( size_t i = 0; (i < m_controlNodeVec.size()) && (pNode == nullptr); ++i )
    {
        if( m_controlNodeVec[i]->getControl() == pControl )
            pNode = m_controlNodeVec[i].get();
    }

    return pNode;
}


//
//  DESC: Handle the select action. A control with an action blocks the
//        menu until it's reactivated or the menu transitions.
//
void CMenu::onSelectAction( const CEvent & rEvent )
{
    bool selectionFound = false;
    CSelectMsgCracker msgCracker;
    msgCracker.setPackedUnit( rEvent.user.code );

    if( (m_pActiveNode != nullptr) && m_pActiveNode->getControl()->handleSelectAction( msgCracker ) )
    {
        selectionFound = true;

        CUIControl * pCtrl = m_pActiveNode->getControl()->getPtrToActiveControl();
        if( (pCtrl != nullptr) && (pCtrl->getActionType() > EControlActionType::IDLE) )
            m_state = EMenuState::ACTIVE;
    }
    else if( msgCracker.isDeviceMouse() )
    {
        for( size_t i = 0; (i < m_mouseOnlyControlVec.size()) && !selectionFound; ++i )
        {
            if( m_mouseOnlyControlVec[i]->handleSelectAction( msgCracker ) )
            {
                selectionFound = true;

                if( m_mouseOnlyControlVec[i]->getActionType() > EControlActionType::IDLE )
                    m_state = EMenuState::ACTIVE;
            }
        }
    }

    // The mouse may have been clicked over a control that isn't the active one
    if( !selectionFound && msgCracker.isDeviceMouse() && (m_pActiveNode != nullptr) &&
        (msgCracker.getPressType() == m_pActiveNode->getControl()->getMouseSelectType()) )
    {
        m_pActiveNode->getControl()->deactivateControl();

        for( size_t i = 0; (i < m_controlVec.size()) && !selectionFound; ++i )
        {
            if( m_controlVec[i]->handleSelectAction( msgCracker ) )
            {
                selectionFound = true;

                CUIControlNavNode * pNode = findNavNode( m_controlVec[i].get() );
                if( pNode != nullptr )
                    m_pActiveNode = pNode;

                // Test the clicked control, not the one that was active
                CUIControl * pCtrl = m_controlVec[i]->getPtrToActiveControl();
                if( (pCtrl != nullptr) && (pCtrl->getActionType() > EControlActionType::IDLE) )
                    m_state = EMenuState::ACTIVE;
            }
        }
    }
}


//
//  DESC: Handle the transitions. A menu without the script shows or
//        hides itself and ends the transition at once.
//
void CMenu::onRootTransIn( const CEvent & rEvent )
{
    if( rEvent.user.code == NTransCode::BEGIN )
    {
        m_state = EMenuState::ACTIVE;

        if( !prepare( SCRIPT_ROOT_TRANS_IN ) )
        {
            setAlpha( 1.f );
            setVisible( true );
            NGenFunc::DispatchEvent( NMenuEvent::ROOT_TRANS_IN, NTransCode::END, this );
        }
    }
    else if( rEvent.user.code == NTransCode::END )
    {
        m_state = EMenuState::IDLE;
    }
}

void CMenu::onTransIn( const CEvent & rEvent )
{
    if( rEvent.user.code == NTransCode::BEGIN )
    {
        m_state = EMenuState::ACTIVE;

        if( !prepare( SCRIPT_TRANS_IN ) )
        {
            setAlpha( 1.f );
            setVisible( true );
            NGenFunc::DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::END, this );
        }
    }
    else if( rEvent.user.code == NTransCode::END )
    {
        m_state = EMenuState::IDLE;
    }
}

void CMenu::onTransOut( const CEvent & rEvent )
{
    if( rEvent.user.code == NTransCode::BEGIN )
    {
        m_state = EMenuState::ACTIVE;

        if( !prepare( SCRIPT_TRANS_OUT ) )
        {
            setAlpha( 0.f );
            setVisible( false );
            NGenFunc::DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::END, this );
        }
    }
    else if( rEvent.user.code == NTransCode::END )
    {
        m_state = EMenuState::INACTIVE;
    }
}


//
//  DESC: Prepare a menu script. Returns false when the menu has none for this key.
//
bool CMenu::prepare( EScript script, uint type, int code )
{
    // Only the event script gets the event's type and code
    return (script == SCRIPT_EVENT) ? CObject::prepare( (size_t)script, type, code ) : CObject::prepare( (size_t)script );
}


//
//  DESC: Set the first inactive control to be active, and deactivate the rest
//
void CMenu::activateFirstInactiveControl()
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
}


//
//  DESC: Deactivate all controls
//
void CMenu::deactivateAllControls()
{
    for( auto & upNode : m_controlNodeVec )
        upNode->getControl()->deactivateControl();
}


//
//  DESC: Reset all controls
//
void CMenu::reset()
{
    for( auto & upControl : m_controlVec )
        upControl->reset( true );

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->reset( true );
}


//
//  DESC: Get a control by name. Throws if it isn't there.
//
CUIControl * CMenu::getPtrToControl( const std::string & name )
{
    CUIControl * pCtrl = findControl( name );

    if( pCtrl == nullptr )
    {
        throw NExcept::CCriticalException( "Menu Control Error!",
            NGenFunc::FormatString( "Control \"%s\" isn't in menu \"%s\".\n\n%s\nLine: %d",
                name, m_name, __FUNCTION__, __LINE__ ) );
    }

    return pCtrl;
}


//
//  DESC: Get a control by name, or null
//
CUIControl * CMenu::findControl( const std::string & name )
{
    auto iter = m_controlMap.find( name );

    return (iter != m_controlMap.end()) ? iter->second : nullptr;
}


//
//  DESC: Get the active control, or null
//
CUIControl * CMenu::getPtrToActiveControl()
{
    CUIControl * pResult = nullptr;

    for( size_t i = 0; (i < m_controlVec.size()) && (pResult == nullptr); ++i )
    {
        if( m_controlVec[i]->getState() > EControlState::INACTIVE )
            pResult = m_controlVec[i]->getPtrToActiveControl();
    }

    return pResult;
}


//
//  DESC: Set the position from the dynamic offsets
//
void CMenu::resetDynamicPos()
{
    if( m_dynamicOffset.IsDynamicOffset() )
        setPos( m_dynamicOffset.GetDynamicPos( CMenuMgr::Instance().getCamera().getProjSize() * 0.5f ) );

    for( auto & upControl : m_staticControlVec )
        upControl->setDynamicPos();

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->setDynamicPos();

    for( auto & upControl : m_controlVec )
        upControl->setDynamicPos();
}


//
//  DESC: Get the scroll params for an action: the active control's if it scrolls it, otherwise the menu's
//
const CScrollParam & CMenu::getScrollParam( int msg ) const
{
    const CScrollParam * pParam = &m_scrollParam;

    if( (m_pActiveNode != nullptr) && m_pActiveNode->getControl()->canScroll( msg ) )
        pParam = &m_pActiveNode->getControl()->getScrollParam();

    return *pParam;
}


//
//  DESC: Is the menu idle or active
//
bool CMenu::isIdle() const
{
    return (m_state == EMenuState::IDLE);
}

bool CMenu::isModal() const
{
    return (m_type == EMT_MODAL);
}


//
//  DESC: Is the menu active (transitioning or acting on a select)
//
bool CMenu::isActive() const
{
    return (m_state == EMenuState::ACTIVE);
}


//
//  DESC: Set/Get the alpha of the menu
//
void CMenu::setAlpha( float alpha )
{
    for( auto & upSprite : m_spriteVec )
        upSprite->setAlpha( alpha );

    for( auto & upControl : m_staticControlVec )
        upControl->setAlpha( alpha );

    for( auto & upControl : m_mouseOnlyControlVec )
        upControl->setAlpha( alpha );

    for( auto & upControl : m_controlVec )
        upControl->setAlpha( alpha );

    m_alpha = alpha;
}

float CMenu::getAlpha() const
{
    return m_alpha;
}
