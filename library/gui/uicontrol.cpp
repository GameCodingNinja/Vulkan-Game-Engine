
//
//  FILE:  uicontrol.cpp
//  DESC:  The base for GUI controls
//

// Physical component dependency
#include <gui/uicontrol.h>

// Game lib dependencies
#include <gui/messagecracker.h>
#include <gui/menumanager.h>
#include <sprite/sprite.h>
#include <objectdata/objectdatamanager.h>
#include <objectdata/objectdata2d.h>
#include <managers/actionmanager.h>
#include <system/event.h>
#include <common/camera.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cmath>
#include <cstring>
#include <cstdint>
#include <span>

const std::string_view CUIControl::SCRIPT_KEYS[11] =
    { "", "rootTransIn", "transIn", "transOut", "disable", "inactive", "active", "select", "change", "execute", "event" };

//
//  DESC: Constructor
//
CUIControl::CUIControl( const std::string & group, EControlType type ) :
    m_group( group ),
    m_type( type ),
    m_alpha( 0.f ),
    m_defaultState( EControlState::INACTIVE ),
    m_state( EControlState::_NULL ),
    m_lastState( EControlState::_NULL ),
    m_executionActionCrc( 0 ),
    m_actionType( EControlActionType::_NULL ),
    m_mouseSelectType( NDefs::EAP_UP ),
    m_hasEventScript( false )
{
}


//
//  DESC: Destructor
//
CUIControl::~CUIControl()
{
}


//
//  DESC: Load the control from its node and its <filePath> .ctrl file
//
void CUIControl::loadFromXML( const XMLNode & xmlNode )
{
    if( xmlNode.isAttributeSet( "name" ) )
        m_name = xmlNode.getAttribute( "name" );

    if( xmlNode.isAttributeSet( "faction" ) )
        m_faction = xmlNode.getAttribute( "faction" );

    const XMLNode filePathNode = xmlNode.getChildNode( "filePath" );
    if( !filePathNode.isEmpty() )
        m_ctrlFile = filePathNode.getAttribute( "file" );

    const std::string context = getLoadContext();

    // group and useSizeForRadiusCalc are read by the node system when the control is a node's payload
    NParseHelper::checkAttributes( xmlNode, {"controlType", "name", "faction", "defaultState", "mouseSelectDown", "mouseOnlyCtrl",
                                          "visible", "group", "useSizeForRadiusCalc"}, context );

    // Load the transform data and the dynamic offset
    loadTransFromXML( xmlNode );
    m_dynamicOffset = NParseHelper::loadDynamicOffset( xmlNode );
    setDynamicPos();

    // The control's strings. A font sprite shows the string of its index.
    const XMLNode stringListNode = xmlNode.getChildNode( "fontStringList" );
    for( int i = 0; i < stringListNode.nChildNode( "string" ); ++i )
        m_stringVec.push_back( stringListNode.getChildNode( "string", i ).getAttribute( "text" ) );

    // Load the .ctrl file's sprites, or the ones written inline in the node
    if( !m_ctrlFile.empty() )
        loadControlFromXML( NParseHelper::openFile( m_ctrlFile.c_str(), "UIControl" ) );
    else if( !xmlNode.getChildNode( "spriteList" ).isEmpty() )
        loadControlFromXML( xmlNode );

    // Set the default state
    if( xmlNode.isAttributeSet( "defaultState" ) )
    {
        const std::string state = xmlNode.getAttribute( "defaultState" );

        if( state == "inactive" )
            m_defaultState = EControlState::INACTIVE;
        else if( state == "active" )
            m_defaultState = EControlState::ACTIVE;
        else if( state == "disabled" )
            m_defaultState = EControlState::DISABLE;
        else if( state == "selected" )
            m_defaultState = EControlState::SELECT;
        else
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "Unknown defaultState \"%s\" (%s).\n\n%s\nLine: %d",
                    state, context, __FUNCTION__, __LINE__ ) );
        }
    }

    // Set if mouse selection is the down message
    if( NParseHelper::loadBool( xmlNode, "mouseSelectDown", false, context ) )
        m_mouseSelectType = NDefs::EAP_DOWN;

    // Set up the action
    const XMLNode actionNode = xmlNode.getChildNode( "action" );
    if( !actionNode.isEmpty() )
    {
        if( actionNode.isAttributeSet( "actionType" ) )
        {
            try
            {
                setActionType( actionNode.getAttribute( "actionType" ) );
            }
            catch( NExcept::CCriticalException & ex )
            {
                throw NExcept::CCriticalException( ex.GetErrorTitle(),
                    NGenFunc::FormatString( "%s (%s)", ex.GetErrorMsg(), context ) );
            }
        }

        if( actionNode.isAttributeSet( "executionAction" ) )
            setExecutionAction( actionNode.getAttribute( "executionAction" ) );
    }

    // Load the control's scripts
    loadScriptFromXML( xmlNode, m_group, context, SCRIPT_KEYS );
    m_hasEventScript = (m_scriptTable.size() > (size_t)EControlState::EVENT) &&
                       (m_scriptTable.get( (size_t)EControlState::EVENT ).pFunc != nullptr);

    // Load the scroll data
    m_scrollParam.loadFromXML( xmlNode, context );

    // Get the size modifier of the collision rect
    const CRect<int> rect = NParseHelper::loadRect( xmlNode );
    m_sizeModifier = CRect<float>( rect.x1, rect.y1, rect.x2, rect.y2 );

    // Init to the default state
    revertToDefaultState();
}


//
//  DESC: Load the .ctrl file's sprites
//
void CUIControl::loadControlFromXML( const XMLNode & xmlNode )
{
    const XMLNode spriteListNode = xmlNode.getChildNode( "spriteList" );
    size_t fontSpriteCount = 0;

    for( int i = 0; i < spriteListNode.nChildNode( "sprite" ); ++i )
        loadSpriteFromXML( spriteListNode.getChildNode( "sprite", i ), fontSpriteCount );
}


//
//  DESC: Load a sprite of the .ctrl file's <spriteList>
//
void CUIControl::loadSpriteFromXML( const XMLNode & xmlNode, size_t & fontSpriteCount )
{
    const iObjectData & objectData = CObjectDataMgr::Instance().getData( m_group, xmlNode.getAttribute( "objectName" ) );
    if( !objectData.Is2D() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "Control sprites must be 2D (%s, %s).\n\n%s\nLine: %d",
                objectData.GetName(), getLoadContext(), __FUNCTION__, __LINE__ ) );
    }

    m_spriteVec.push_back( std::make_unique<CSprite>( objectData ) );
    CSprite & rSprite = *m_spriteVec.back();

    rSprite.loadTransFromXML( xmlNode );
    rSprite.loadScriptFromXML( xmlNode, SCRIPT_KEYS );

    if( rSprite.isFontSprite() )
    {
        rSprite.loadFontPropFromXML( xmlNode );
        m_fontSpriteIndexVec.push_back( m_spriteVec.size() - 1 );
        ++fontSpriteCount;
    }
    else
    {
        // The control is as big as its largest sprite, plus that sprite's offset
        const CSize<int> & size = static_cast<const CObjectData2D &>(objectData).getSize();
        const float width = (float)size.w + std::fabs( rSprite.getPos().x );
        const float height = (float)size.h + std::fabs( rSprite.getPos().y );

        if( width > m_size.w )
            m_size.w = width;

        if( height > m_size.h )
            m_size.h = height;
    }
}


//
//  DESC: A description for load errors, naming the control
//
std::string CUIControl::getLoadContext() const
{
    return NGenFunc::FormatString( "control \"%s\", %s", m_name, m_ctrlFile.empty() ? "no .ctrl file" : m_ctrlFile );
}


//
//  DESC: Init the control: create its font strings and prepare its init scripts
//
void CUIControl::init()
{
    for( size_t i = 0; (i < m_fontSpriteIndexVec.size()) && (i < m_stringVec.size()); ++i )
        m_spriteVec[m_fontSpriteIndexVec[i]]->createFontString( m_stringVec[i] );

    for( auto & upSprite : m_spriteVec )
        upSprite->prepareOnInit();

    prepareOnInit();
}


//
//  DESC: Run the control's and its sprites' scripts
//
void CUIControl::update()
{
    CObject::update();

    for( auto & upSprite : m_spriteVec )
        upSprite->update();
}


//
//  DESC: Transform the control
//
void CUIControl::transform()
{
    CObject::transform();

    for( auto & upSprite : m_spriteVec )
        upSprite->transform( *this );

    transformCollision();
}

void CUIControl::transform( const CObject & object )
{
    CObject::transform( object );

    for( auto & upSprite : m_spriteVec )
        upSprite->transform( *this );

    transformCollision();
}


//
//  DESC: Transform the collision quad into world coordinates. Y is up.
//
void CUIControl::transformCollision()
{
    if( wasTranformed() && !m_size.isEmpty() )
    {
        const float halfWidth = m_size.w * 0.5f;
        const float halfHeight = m_size.h * 0.5f;

        // x1, y1, x2, y2 grow the left, top, right, and bottom
        CQuad quad;
        quad.point[0].x = -halfWidth - m_sizeModifier.x1;
        quad.point[0].y = halfHeight + m_sizeModifier.y1;
        quad.point[1].x = halfWidth + m_sizeModifier.x2;
        quad.point[1].y = halfHeight + m_sizeModifier.y1;
        quad.point[2].x = halfWidth + m_sizeModifier.x2;
        quad.point[2].y = -halfHeight - m_sizeModifier.y2;
        quad.point[3].x = -halfWidth - m_sizeModifier.x1;
        quad.point[3].y = -halfHeight - m_sizeModifier.y2;

        m_matrix.transform( m_collisionQuad, quad );
        m_matrix.transform( m_collisionCenter, CPoint<float>() );
    }
}


//
//  DESC: Render the control's sprites
//
void CUIControl::render( const CCamera & camera )
{
    for( auto & upSprite : m_spriteVec )
        upSprite->render( camera );
}


//
//  DESC: Handle events. The menu routes CONTROL_STATE_CHANGE to onStateChange().
//
void CUIControl::handleEvent( const CEvent & rEvent )
{
    if( rEvent.type == NMenuEvent::SELECT_EXECUTE )
    {
        onSelectExecute( rEvent );
    }
    // Menu after trans in, makes a control active
    else if( rEvent.type == NMenuEvent::SET_ACTIVE_CONTROL )
    {
        onSetActiveControl( rEvent );
    }
    // Called by script to reactivate a control after the select animation completes
    else if( rEvent.type == NMenuEvent::REACTIVATE )
    {
        onReactivate( rEvent );
    }
    else if( rEvent.type == NMenuEvent::ROOT_TRANS_IN )
    {
        onTransition( rEvent, EControlState::ROOT_TRANS_IN );
    }
    else if( rEvent.type == NMenuEvent::TRANS_IN )
    {
        onTransition( rEvent, EControlState::TRANS_IN );
    }
    else if( rEvent.type == NMenuEvent::TRANS_OUT )
    {
        onTransition( rEvent, EControlState::TRANS_OUT );
    }

    // Most controls have no event script. The code is the key or button
    // of an input event, otherwise the user event's code.
    if( m_hasEventScript )
    {
        int code = rEvent.user.code;

        if( (rEvent.type == EVENT_KEY_DOWN) || (rEvent.type == EVENT_KEY_UP) )
            code = rEvent.key.keyCode;

        else if( (rEvent.type == EVENT_MOUSE_BUTTON_DOWN) || (rEvent.type == EVENT_MOUSE_BUTTON_UP) )
            code = rEvent.button.button;

        else if( (rEvent.type == EVENT_GAMEPAD_BUTTON_DOWN) || (rEvent.type == EVENT_GAMEPAD_BUTTON_UP) )
            code = rEvent.gbutton.button;

        prepareControlScript( EControlState::EVENT, rEvent.type, code );
    }
}


//
//  DESC: Handle a menu transition's begin
//
void CUIControl::onTransition( const CEvent & rEvent, EControlState state )
{
    if( rEvent.user.code == NTransCode::BEGIN )
    {
        if( state == EControlState::TRANS_OUT )
        {
            reset();
            recycleContext();
        }

        // Set the script functions for the current displayed state
        if( m_lastState != m_state )
            setDisplayState();

        prepareControlScript( state );
    }
}


//
//  DESC: Handle the state change of this control or a control inside it
//
void CUIControl::onStateChange( const CEvent & rEvent )
{
    if( rEvent.user.data1 == static_cast<void *>(this) )
        changeState( EControlState(rEvent.user.code) );
    else
        deactivateControl();
}


//
//  DESC: Do the control's action after its select animation
//
void CUIControl::onSelectExecute( const CEvent & rEvent )
{
    if( m_state == EControlState::SELECT )
    {
        if( m_actionType == EControlActionType::TO_TREE )
            NGenFunc::DispatchEvent( NMenuEvent::TO_TREE, m_executionActionCrc );

        else if( m_actionType == EControlActionType::TO_MENU )
            NGenFunc::DispatchEvent( NMenuEvent::TO_MENU, m_executionActionCrc, this );

        else if( m_actionType == EControlActionType::BACK )
            NGenFunc::DispatchEvent( NMenuEvent::BACK_ACTION );

        // -1 names no tree; a CRC16 is never negative
        else if( m_actionType == EControlActionType::CLOSE )
            NGenFunc::DispatchEvent( NMenuEvent::TOGGLE_ACTION, -1 );

        else if( m_actionType == EControlActionType::GAME_STATE_CHANGE )
            NGenFunc::DispatchEvent( NMenuEvent::GAME_STATE_CHANGE, NTransCode::BEGIN, reinterpret_cast<void *>( (uintptr_t)m_executionActionCrc ) );

        else if( m_actionType == EControlActionType::QUIT_GAME )
            NGenFunc::DispatchEvent( EVENT_QUIT );

        else if( m_actionType == EControlActionType::ACTION_EVENT )
            NGenFunc::DispatchEvent( NMenuEvent::ACTION_EVENT, m_executionActionCrc, this );

        else if( m_actionType == EControlActionType::SCRIPT_EXECUTE )
            prepare( m_executionAction );

        prepareControlScript( EControlState::EXECUTE );
    }
}


//
//  DESC: Make the last active control active again after a menu transitions in
//
void CUIControl::onSetActiveControl( const CEvent & rEvent )
{
    if( (rEvent.user.code == NActiveControl::LAST) && (m_lastState > EControlState::INACTIVE) )
    {
        m_lastState = m_state = EControlState::ACTIVE;

        // Don't animate the control if the mouse was used and isn't over it
        if( !CActionMgr::Instance().wasLastDeviceMouse() ||
            isPointInControl( CActionMgr::Instance().getMouseAbsolutePos() ) )
        {
            recycleContext();
            setDisplayState();
        }
    }
}


//
//  DESC: Make the control active again after its select animation
//
void CUIControl::onReactivate( const CEvent & rEvent )
{
    if( m_state > EControlState::INACTIVE )
    {
        m_lastState = m_state = EControlState::ACTIVE;

        // Don't animate the control if the mouse was used and isn't over it
        if( !CActionMgr::Instance().wasLastDeviceMouse() ||
            isPointInControl( CActionMgr::Instance().getMouseAbsolutePos() ) )
        {
            recycleContext();
            setDisplayState();
        }
    }
}


//
//  DESC: Handle the mouse move. Returns true when the mouse is over the control.
//
bool CUIControl::onMouseMove( const CEvent & rEvent )
{
    bool result = false;

    if( !isDisabled() && isPointInControl( CPoint<float>( rEvent.motion.x, rEvent.motion.y ) ) )
    {
        result = true;

        // Only send the message if it's not already active
        if( !isActive() )
            NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::ACTIVE), this );
    }

    return result;
}


//
//  DESC: Change the control state and run its scripts
//
void CUIControl::changeState( EControlState state )
{
    if( m_state != state )
    {
        m_state = state;

        prepareControlScript( m_state );

        recycleContext();

        setDisplayState();

        m_lastState = m_state;
    }
}


//
//  DESC: Activate the control
//
bool CUIControl::activateControl()
{
    bool result = false;

    // The focus has switched to this control
    if( !isDisabled() )
    {
        m_lastState = m_state = EControlState::ACTIVE;

        recycleContext();

        setDisplayState();

        result = true;
    }

    return result;
}


//
//  DESC: Deactivate the control
//
void CUIControl::deactivateControl()
{
    // The focus has switched away from this control
    if( (m_lastState == EControlState::_NULL) ||
        (m_lastState > EControlState::INACTIVE) )
    {
        reset();

        recycleContext();

        setDisplayState();

        m_lastState = m_state;
    }
}


//
//  DESC: Disable the control
//
void CUIControl::disableControl()
{
    if( (m_lastState == EControlState::_NULL) ||
        (m_lastState > EControlState::DISABLE) )
    {
        m_lastState = m_state = EControlState::DISABLE;

        recycleContext();

        setDisplayState();
    }
}


//
//  DESC: Enable the control to the inactive state
//
void CUIControl::enableControl()
{
    if( m_lastState <= EControlState::DISABLE )
    {
        m_lastState = m_state = EControlState::INACTIVE;

        recycleContext();

        setDisplayState();
    }
}


//
//  DESC: Run the sprites' scripts for the current state
//
void CUIControl::setDisplayState()
{
    prepareSpriteScript( m_state );
}


//
//  DESC: Prepare the sprites' script for a state
//
void CUIControl::prepareSpriteScript( EControlState controlState )
{
    if( (controlState < EControlState::ROOT_TRANS_IN) || (controlState > EControlState::SELECT) )
    {
        throw NExcept::CCriticalException( "Control State Error!",
            NGenFunc::FormatString( "Sprites have no script for control state %d (%s).\n\n%s\nLine: %d",
                (int)controlState, getLoadContext(), __FUNCTION__, __LINE__ ) );
    }

    for( auto & upSprite : m_spriteVec )
        upSprite->prepare( (size_t)controlState );
}


//
//  DESC: Prepare a script key on all the control's sprites, such as "changed"
//
void CUIControl::prepareSpriteScript( const std::string & scriptKey )
{
    for( auto & upSprite : m_spriteVec )
        upSprite->prepare( scriptKey );
}


//
//  DESC: Prepare the control's script for a state
//
void CUIControl::prepareControlScript( EControlState controlState, uint type, int code )
{
    // Only the event script gets the event's type and code
    if( controlState == EControlState::EVENT )
        prepare( (size_t)controlState, type, code );
    else
        prepare( (size_t)controlState );
}


//
//  DESC: Stop the sprites' scripts
//
void CUIControl::recycleContext()
{
    for( auto & upSprite : m_spriteVec )
        upSprite->resetAndRecycle();
}


//
//  DESC: Reset the control to inactive if it's not disabled
//
void CUIControl::reset( bool complete )
{
    if( m_state > EControlState::INACTIVE )
        m_state = EControlState::INACTIVE;

    if( complete )
        m_lastState = m_state;
}


//
//  DESC: Handle the select action. Returns true when this control took it.
//
bool CUIControl::handleSelectAction( const CSelectMsgCracker & msgCracker )
{
    bool result = false;

    if( (isSelectable() &&
         msgCracker.isDeviceMouse() &&
         (msgCracker.getPressType() == m_mouseSelectType) &&
         isPointInControl( msgCracker.getPos() )) ||
        (isActive() && !msgCracker.isDeviceMouse() && msgCracker.isPressDown()) )
    {
        NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::SELECT), this );

        result = true;
    }

    return result;
}


//
//  DESC: Set the first inactive control to be active
//
bool CUIControl::activateFirstInactiveControl()
{
    bool result = false;

    // If the mouse was used, set the control as active but don't animate it,
    // so the keys can still navigate from here
    if( CActionMgr::Instance().wasLastDeviceMouse() )
    {
        if( !isDisabled() )
        {
            m_lastState = m_state = EControlState::ACTIVE;

            // Animate the control if the mouse just happens to be in it
            if( isPointInControl( CActionMgr::Instance().getMouseAbsolutePos() ) )
                activateControl();

            result = true;
        }
    }
    else
    {
        result = activateControl();
    }

    return result;
}


//
//  DESC: Is a window position in pixels inside the control
//
bool CUIControl::isPointInControl( const CPoint<float> & windowPos ) const
{
    CCamera & rCamera = CMenuMgr::Instance().getCamera();

    // The camera stores its position negated
    const CPoint<float> pos = rCamera.toOrthoCoord( windowPos ) - rCamera.getPos();

    return m_collisionQuad.isPointInQuad( pos.x, pos.y );
}


//
//  DESC: Get this control by name or by pointer. Null if not found.
//
CUIControl * CUIControl::findControl( const std::string & name )
{
    return (m_name == name) ? this : nullptr;
}

CUIControl * CUIControl::findControl( const void * pVoid )
{
    return (pVoid == static_cast<const void *>(this)) ? this : nullptr;
}


//
//  DESC: Get the control a select acts on
//
CUIControl * CUIControl::getPtrToActiveControl()
{
    return this;
}


//
//  DESC: Set the alpha of the control's sprites
//
void CUIControl::setAlpha( float alpha )
{
    for( auto & upSprite : m_spriteVec )
        upSprite->setAlpha( alpha );

    m_alpha = alpha;
}

float CUIControl::getAlpha() const
{
    return m_alpha;
}


//
//  DESC: Set the control back to its default state
//
void CUIControl::revertToDefaultState()
{
    m_state = m_defaultState;
}


//
//  DESC: Get/Set the state of this control
//
EControlState CUIControl::getState() const
{
    return m_state;
}

void CUIControl::setState( EControlState state, bool setLastState )
{
    m_state = state;

    if( setLastState )
        m_lastState = state;
}


//
//  DESC: Is this control disabled, inactive, active, selected, or selectable
//
bool CUIControl::isDisabled() const
{
    return (m_state == EControlState::DISABLE);
}

bool CUIControl::isInactive() const
{
    return (m_state == EControlState::INACTIVE);
}

bool CUIControl::isActive() const
{
    return (m_state == EControlState::ACTIVE);
}

bool CUIControl::isSelected() const
{
    return (m_state == EControlState::SELECT);
}

bool CUIControl::isSelectable() const
{
    return ((m_state == EControlState::INACTIVE) || (m_state == EControlState::ACTIVE));
}


//
//  DESC: Get/Set the type of action and the execution action
//
EControlActionType CUIControl::getActionType() const
{
    return m_actionType;
}

void CUIControl::setActionType( EControlActionType value )
{
    m_actionType = value;
}

void CUIControl::setActionType( const std::string & value )
{
    if( value == "to_idle" )
        m_actionType = EControlActionType::IDLE;
    else if( value == "to_tree" )
        m_actionType = EControlActionType::TO_TREE;
    else if( value == "to_menu" )
        m_actionType = EControlActionType::TO_MENU;
    else if( value == "back" )
        m_actionType = EControlActionType::BACK;
    else if( value == "close" )
        m_actionType = EControlActionType::CLOSE;
    else if( value == "change_focus" )
        m_actionType = EControlActionType::CHANGE_FOCUS;
    else if( value == "game_state_change" )
        m_actionType = EControlActionType::GAME_STATE_CHANGE;
    else if( value == "quit_game" )
        m_actionType = EControlActionType::QUIT_GAME;
    else if( value == "action_event" )
        m_actionType = EControlActionType::ACTION_EVENT;
    else if( value == "script_execute" )
        m_actionType = EControlActionType::SCRIPT_EXECUTE;
    else
    {
        throw NExcept::CCriticalException( "Control Action Error!",
            NGenFunc::FormatString( "Unknown actionType \"%s\".\n\n%s\nLine: %d",
                value, __FUNCTION__, __LINE__ ) );
    }
}

const std::string & CUIControl::getExecutionAction() const
{
    return m_executionAction;
}

void CUIControl::setExecutionAction( const std::string & action )
{
    m_executionAction = action;
    m_executionActionCrc = NGenFunc::CalcCRC16( action );
}


//
//  DESC: Create the font string of the font sprite at spriteIndex
//
void CUIControl::createFontString( const std::string & fontString, int spriteIndex )
{
    if( (spriteIndex >= 0) && ((size_t)spriteIndex < m_fontSpriteIndexVec.size()) )
        m_spriteVec[m_fontSpriteIndexVec[spriteIndex]]->createFontString( fontString );
}

void CUIControl::createFontString( int stringIndex, int spriteIndex )
{
    if( (stringIndex >= 0) && ((size_t)stringIndex < m_stringVec.size()) )
        createFontString( m_stringVec[stringIndex], spriteIndex );
}


//
//  DESC: Add a string to, or get, the control's string list
//
void CUIControl::setStringToList( const std::string & str )
{
    m_stringVec.push_back( str );
}

const std::vector<std::string> & CUIControl::getStringVec() const
{
    return m_stringVec;
}


//
//  DESC: The number of items. 0 for a control without any.
//
size_t CUIControl::size() const
{
    return 0;
}


//
//  DESC: Get the collision center in world coordinates
//
const CPoint<float> & CUIControl::getCollisionPos() const
{
    return m_collisionCenter;
}


//
//  DESC: Get the scroll params, and whether this control is active and scrolls this action
//
const CScrollParam & CUIControl::getScrollParam() const
{
    return m_scrollParam;
}

bool CUIControl::canScroll( int msg ) const
{
    return isActive() && (m_scrollParam.getScrollMsg( msg ) >= 0);
}


//
//  DESC: Get the mouse select type
//
NDefs::EActionPress CUIControl::getMouseSelectType() const
{
    return m_mouseSelectType;
}


//
//  DESC: Get the size of this control
//
const CSize<float> & CUIControl::getSize() const
{
    return m_size;
}


//
//  DESC: Get the object group, name, type, and faction
//
const std::string & CUIControl::getGroup() const
{
    return m_group;
}

const std::string & CUIControl::getName() const
{
    return m_name;
}

EControlType CUIControl::getType() const
{
    return m_type;
}

const std::string & CUIControl::getFaction() const
{
    return m_faction;
}


//
//  DESC: Is this a sub control (a container of controls)
//
bool CUIControl::isSubControl() const
{
    return (m_type == EControlType::SUB_CONTROL) ||
           (m_type == EControlType::BUTTON_LIST) ||
           (m_type == EControlType::SLIDER);
}


//
//  DESC: Set the position from the dynamic offset, if there is one
//
void CUIControl::setDynamicPos()
{
    if( m_dynamicOffset.IsDynamicOffset() )
        setPos( m_dynamicOffset.GetDynamicPos( CMenuMgr::Instance().getCamera().getProjSize() * 0.5f ) );
}
