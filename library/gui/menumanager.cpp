
//
//  FILE:  menumanager.cpp
//  DESC:  Loads the menu groups, turns input actions into menu events,
//         and runs the active menu trees
//

// Physical component dependency
#include <gui/menumanager.h>

// Game lib dependencies
#include <utilities/xmlparsehelper.h>
#include <utilities/jsonparsehelper.h>
#include <gui/messagecracker.h>
#include <gui/scrollparam.h>
#include <managers/actionmanager.h>
#include <managers/cameramanager.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/settings.h>
#include <system/device.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <algorithm>
#include <set>
#include <tuple>

//
//  DESC: Constructor
//
CMenuMgr::CMenuMgr() :
    m_backAction( -1 ),
    m_toggleAction( -1 ),
    m_escapeAction( -1 ),
    m_selectAction( -1 ),
    m_upAction( -1 ),
    m_downAction( -1 ),
    m_leftAction( -1 ),
    m_rightAction( -1 ),
    m_tabLeft( -1 ),
    m_tabRight( -1 ),
    m_defaultTreeCrc( -1 ),
    m_scrollMsg( -1 ),
    m_scrollTimer( 0 ),
    m_scrollDelay( 0 ),
    m_allow( false ),
    m_lastHideCursor( false ),
    m_pCamera( &CCameraMgr::Instance().getDefault() )
{
}


//
//  DESC: Destructor
//
CMenuMgr::~CMenuMgr()
{
}


//
//  DESC: Load the menu actions and the default tree from XML. Action names
//        become CActionMgr IDs here, so events are tested with a bit check.
//
void CMenuMgr::loadMenuActionFromXML( const std::string & filePath )
{
    const XMLNode xmlNode = NParseHelper::openFile( filePath.c_str(), "menuActionList" );

    const std::pair<const char *, int *> actionAry[] =
    {
        {"backAction",   &m_backAction},
        {"toggleAction", &m_toggleAction},
        {"escapeAction", &m_escapeAction},
        {"selectAction", &m_selectAction},
        {"upAction",     &m_upAction},
        {"downAction",   &m_downAction},
        {"leftAction",   &m_leftAction},
        {"rightAction",  &m_rightAction},
        {"tabLeft",      &m_tabLeft},
        {"tabRight",     &m_tabRight}
    };

    uint64_t menuMask = 0;

    for( const auto & action : actionAry )
    {
        const XMLNode actionNode = xmlNode.getChildNode( action.first );
        const char * pText = actionNode.isEmpty() ? nullptr : actionNode.getText();
        if( pText == nullptr )
        {
            throw NExcept::CCriticalException( "Menu Action Load Error!",
                NGenFunc::FormatString( "<%s> is missing (%s).\n\n%s\nLine: %d",
                    action.first, filePath, __FUNCTION__, __LINE__ ) );
        }

        *action.second = CActionMgr::Instance().getActionId( pText );
        menuMask |= (uint64_t)1 << *action.second;
    }

    // Toggle and escape are checked on every input; the other menu actions only while a menu is open
    CActionMgr::Instance().setActionGroups(
        menuMask, ((uint64_t)1 << m_toggleAction) | ((uint64_t)1 << m_escapeAction) );

    const XMLNode treeNode = xmlNode.getChildNode( "defaultTree" );
    if( !treeNode.isEmpty() && (treeNode.getText() != nullptr) )
    {
        m_defaultTree = treeNode.getText();
        m_defaultTreeCrc = NGenFunc::CalcCRC16( m_defaultTree );
    }
}


//
//  DESC: Load the menu actions and the default tree from JSON, as the
//        JavaScript engine's flat menu_action object. Action names become
//        CActionMgr IDs here, so events are tested with a bit check.
//
void CMenuMgr::loadMenuActionFromJSON( const std::string & filePath )
{
    const NJsonParseHelper::Json json = NJsonParseHelper::openFile( filePath );

    const std::pair<const char *, int *> actionAry[] =
    {
        {"backAction",   &m_backAction},
        {"toggleAction", &m_toggleAction},
        {"escapeAction", &m_escapeAction},
        {"selectAction", &m_selectAction},
        {"upAction",     &m_upAction},
        {"downAction",   &m_downAction},
        {"leftAction",   &m_leftAction},
        {"rightAction",  &m_rightAction},
        {"tabLeft",      &m_tabLeft},
        {"tabRight",     &m_tabRight}
    };

    uint64_t menuMask = 0;

    for( const auto & action : actionAry )
    {
        const std::string actionName = NJsonParseHelper::loadString( json, action.first, filePath );

        *action.second = CActionMgr::Instance().getActionId( actionName );
        menuMask |= (uint64_t)1 << *action.second;
    }

    // Toggle and escape are checked on every input; the other menu actions only while a menu is open
    CActionMgr::Instance().setActionGroups(
        menuMask, ((uint64_t)1 << m_toggleAction) | ((uint64_t)1 << m_escapeAction) );

    if( json.contains( "defaultTree" ) )
    {
        m_defaultTree = NJsonParseHelper::loadString( json, "defaultTree", filePath );
        m_defaultTreeCrc = NGenFunc::CalcCRC16( m_defaultTree );
    }
}


//
//  DESC: Load a menu group, and init it unless told not to
//
void CMenuMgr::loadGroup( const std::string & group, bool doInit )
{
    auto listTableIter = m_listTableMap.find( group );
    if( listTableIter == m_listTableMap.end() )
    {
        throw NExcept::CCriticalException( "Menu Load Group Error!",
            NGenFunc::FormatString( "Menu group can't be found (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    if( !m_groupMap.emplace( std::piecewise_construct, std::forward_as_tuple( group ), std::forward_as_tuple() ).second )
    {
        throw NExcept::CCriticalException( "Menu Load Group Error!",
            NGenFunc::FormatString( "Menu group has already been loaded (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    for( auto & filePath : listTableIter->second )
        load( group, filePath );

    // Check the to_menu and to_tree targets now that the whole group is loaded
    std::set<std::string> menuNames;
    std::set<std::string> treeNames;
    for( auto & iter : m_menuIndex )
        menuNames.insert( iter.first );

    for( auto & iter : m_treeIndex )
        treeNames.insert( iter.first );

    for( auto & iter : m_groupMap[group].menuMap )
        iter.second.checkActionTargets( menuNames, treeNames );

    if( doInit )
        initGroup( group );
}


//
//  DESC: Load a menu tree file of a group
//
void CMenuMgr::load( const std::string & group, const std::string & filePath )
{
    SGroup & rGroup = m_groupMap[group];

    const XMLNode xmlNode = NParseHelper::openFile( filePath.c_str(), "menuTreeList" );

    if( xmlNode.isAttributeSet( "defaultCamera" ) )
        m_pCamera = &CCameraMgr::Instance().get( xmlNode.getAttribute( "defaultCamera" ) );

    const XMLNode menuListNode = xmlNode.getChildNode( "menuList" );
    for( int i = 0; i < menuListNode.nChildNode( "menu" ); ++i )
    {
        const XMLNode menuNode = menuListNode.getChildNode( "menu", i );
        const std::string name = menuNode.getAttribute( "name" );

        if( m_menuIndex.find( name ) != m_menuIndex.end() )
        {
            throw NExcept::CCriticalException( "Menu Load Error!",
                NGenFunc::FormatString( "Duplicate menu name (%s, %s).\n\n%s\nLine: %d",
                    name, filePath, __FUNCTION__, __LINE__ ) );
        }

        auto iter = rGroup.menuMap.emplace( std::piecewise_construct, std::forward_as_tuple( name ), std::forward_as_tuple( name, group ) ).first;
        m_menuIndex.emplace( name, &iter->second );

        iter->second.loadTransFromXML( menuNode );
        iter->second.loadDynamicOffsetFromXML( menuNode );
        iter->second.load( menuNode.getAttribute( "file" ) );
    }

    const XMLNode treeListNode = xmlNode.getChildNode( "treeList" );
    for( int i = 0; i < treeListNode.nChildNode( "tree" ); ++i )
    {
        const XMLNode treeNode = treeListNode.getChildNode( "tree", i );
        const std::string name = treeNode.getAttribute( "name" );
        const std::string rootMenu = treeNode.isAttributeSet( "root" ) ? treeNode.getAttribute( "root" ) : "";
        const std::string defaultMenu = treeNode.isAttributeSet( "default" ) ? treeNode.getAttribute( "default" ) : "";

        // Interface (HUD) trees aren't ported yet
        if( treeNode.isAttributeSet( "interfaceTree" ) && (std::string( treeNode.getAttribute( "interfaceTree" ) ) == "true") )
        {
            throw NExcept::CCriticalException( "Menu Tree Load Error!",
                NGenFunc::FormatString( "Interface trees aren't supported yet (%s, %s).\n\n%s\nLine: %d",
                    name, filePath, __FUNCTION__, __LINE__ ) );
        }

        if( m_treeIndex.find( name ) != m_treeIndex.end() )
        {
            throw NExcept::CCriticalException( "Menu Tree Load Error!",
                NGenFunc::FormatString( "Duplicate tree name (%s, %s).\n\n%s\nLine: %d",
                    name, filePath, __FUNCTION__, __LINE__ ) );
        }

        auto iter = rGroup.treeMap.emplace(
            std::piecewise_construct,
            std::forward_as_tuple( name ),
            std::forward_as_tuple( name, rGroup.menuMap, rootMenu, defaultMenu ) ).first;

        m_treeIndex.emplace( name, &iter->second );
    }
}


//
//  DESC: Init a menu group's menus
//
void CMenuMgr::initGroup( const std::string & group )
{
    auto groupIter = m_groupMap.find( group );
    if( groupIter == m_groupMap.end() )
    {
        throw NExcept::CCriticalException( "Menu Init Group Error!",
            NGenFunc::FormatString( "Menu group isn't loaded (%s).\n\n%s\nLine: %d",
                group, __FUNCTION__, __LINE__ ) );
    }

    for( auto & iter : groupIter->second.menuMap )
        iter.second.init();
}


//
//  DESC: Free a menu group, deactivating its trees
//
void CMenuMgr::freeGroup( const std::string & group )
{
    auto groupIter = m_groupMap.find( group );
    if( groupIter != m_groupMap.end() )
    {
        for( auto & iter : groupIter->second.treeMap )
        {
            std::erase( m_pActiveTreeVec, &iter.second );
            m_treeIndex.erase( iter.first );
        }

        for( auto & iter : groupIter->second.menuMap )
            m_menuIndex.erase( iter.first );

        // A repeating scroll may belong to a freed menu
        m_scrollMsg = -1;

        m_groupMap.erase( groupIter );
    }
}


//
//  DESC: Free all the groups
//
void CMenuMgr::clear()
{
    m_allow = false;
    clearActiveTrees();
    m_treeIndex.clear();
    m_menuIndex.clear();
    m_groupMap.clear();
}


//
//  DESC: Get a tree by name. Throws if it isn't loaded.
//
CMenuTree & CMenuMgr::getTree( const std::string & treeName )
{
    auto iter = m_treeIndex.find( treeName );
    if( iter == m_treeIndex.end() )
    {
        throw NExcept::CCriticalException( "Menu Tree Error!",
            NGenFunc::FormatString( "Menu tree isn't loaded (%s).\n\n%s\nLine: %d",
                treeName, __FUNCTION__, __LINE__ ) );
    }

    return *iter->second;
}


//
//  DESC: Show a menu in a tree
//
void CMenuMgr::activateMenu( const std::string & treeName, const std::string & menuName )
{
    getTree( treeName ).activateMenu( menuName );
}


//
//  DESC: Activate or deactivate trees
//
void CMenuMgr::activateTree( const std::string & treeName )
{
    CMenuTree & rTree = getTree( treeName );

    if( std::find( m_pActiveTreeVec.begin(), m_pActiveTreeVec.end(), &rTree ) != m_pActiveTreeVec.end() )
    {
        throw NExcept::CCriticalException( "Menu Tree Activate Error!",
            NGenFunc::FormatString( "Menu tree is already active (%s).\n\n%s\nLine: %d",
                treeName, __FUNCTION__, __LINE__ ) );
    }

    m_pActiveTreeVec.push_back( &rTree );
    rTree.init();
}

void CMenuMgr::activateTreeLst( const std::vector<std::string> & treeNameVec )
{
    for( auto & name : treeNameVec )
        activateTree( name );
}

void CMenuMgr::deactivateTree( const std::string & treeName )
{
    std::erase( m_pActiveTreeVec, &getTree( treeName ) );
}

void CMenuMgr::deactivateTreeLst( const std::vector<std::string> & treeNameVec )
{
    for( auto & name : treeNameVec )
        deactivateTree( name );
}

void CMenuMgr::clearActiveTrees()
{
    m_scrollMsg = -1;
    m_pActiveTreeVec.clear();
}


//
//  DESC: Open a tree's default menu, or go back a menu
//
void CMenuMgr::transitionMenu( const std::string & treeName )
{
    getTree( treeName ).transitionMenu();
}


//
//  DESC: Is this action in the current event, and was it a press or release
//
NDefs::EActionPress CMenuMgr::getActionPress( int actionId ) const
{
    const CActionMgr & rActionMgr = CActionMgr::Instance();
    NDefs::EActionPress press = NDefs::EAP_IDLE;

    if( (actionId >= 0) && (((rActionMgr.getActionMask() >> actionId) & 1) != 0) )
        press = rActionMgr.getActionPress();

    return press;
}


//
//  DESC: Handle events. Input events become menu events; menu events go
//        to the active trees.
//
void CMenuMgr::handleEvent( const CEvent & rEvent )
{
    if( rEvent.type < EVENT_USER )
    {
        // A key binding control turns actions off to capture the next key,
        // mouse button, or gamepad button release. Its event script gets the raw event.
        if( !CActionMgr::Instance().isAction() )
        {
            if( m_allow && isActive() &&
                (((rEvent.type == EVENT_KEY_UP) && !rEvent.key.repeat) ||
                 (rEvent.type == EVENT_MOUSE_BUTTON_UP) || (rEvent.type == EVENT_GAMEPAD_BUTTON_UP)) )
                handleEventForTrees( rEvent );
        }
        else if( m_allow && ((rEvent.type == EVENT_MOUSE_MOTION) || (rEvent.type == EVENT_MOUSE_WHEEL) ||
                             (CActionMgr::Instance().getActionMask() != 0)) )
        {
            NDefs::EActionPress press = NDefs::EAP_IDLE;

            if( getActionPress( m_escapeAction ) == NDefs::EAP_DOWN )
            {
                CMenuTree * pTree = getActiveTree();
                NGenFunc::DispatchEvent( NMenuEvent::ESCAPE_ACTION, (pTree != nullptr) ? pTree->getNameCrc() : m_defaultTreeCrc );
            }
            else if( getActionPress( m_toggleAction ) == NDefs::EAP_DOWN )
            {
                CMenuTree * pTree = getActiveTree();
                NGenFunc::DispatchEvent( NMenuEvent::TOGGLE_ACTION, (pTree != nullptr) ? pTree->getNameCrc() : m_defaultTreeCrc );
            }
            // Checked here so the first input after a menu opens isn't dropped
            else if( isActive() )
            {
                if( (rEvent.type == EVENT_MOUSE_MOTION) || (rEvent.type == EVENT_MOUSE_WHEEL) )
                {
                    handleEventForTrees( rEvent );
                }
                else if( (press = getActionPress( m_selectAction )) != NDefs::EAP_IDLE )
                {
                    CSelectMsgCracker msgCracker;
                    msgCracker.setPressType( press );
                    msgCracker.setDeviceId( CActionMgr::Instance().getLastDeviceUsed() );

                    if( msgCracker.isDeviceMouse() )
                    {
                        msgCracker.setX( rEvent.button.x );
                        msgCracker.setY( rEvent.button.y );
                    }

                    NGenFunc::DispatchEvent( NMenuEvent::SELECT_ACTION, msgCracker.getPackedUnit() );
                }
                else if( getActionPress( m_backAction ) == NDefs::EAP_DOWN )
                    NGenFunc::DispatchEvent( NMenuEvent::BACK_ACTION );

                else if( (press = getActionPress( m_upAction )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::UP_ACTION, press );

                else if( (press = getActionPress( m_downAction )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::DOWN_ACTION, press );

                else if( (press = getActionPress( m_leftAction )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::LEFT_ACTION, press );

                else if( (press = getActionPress( m_rightAction )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::RIGHT_ACTION, press );

                else if( (press = getActionPress( m_tabLeft )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::TAB_LEFT, press );

                else if( (press = getActionPress( m_tabRight )) != NDefs::EAP_IDLE )
                    NGenFunc::DispatchEvent( NMenuEvent::TAB_RIGHT, press );
            }
        }
    }
    else if( (rEvent.type > NMenuEvent::USER_EVENTS) && (rEvent.type <= NMenuEvent::ACTION_EVENT) )
    {
        // Any action press or release stops the scroll repeat; a press may start it again
        if( (rEvent.type >= NMenuEvent::UP_ACTION) && (rEvent.type <= NMenuEvent::RIGHT_ACTION) )
        {
            m_scrollMsg = -1;

            if( rEvent.user.code == NDefs::EAP_DOWN )
                startScroll( rEvent );
        }

        handleEventForTrees( rEvent );
    }
}


//
//  DESC: Send an event to the active trees
//
void CMenuMgr::handleEventForTrees( const CEvent & rEvent )
{
    for( auto pTree : m_pActiveTreeVec )
        pTree->handleEvent( rEvent );
}


//
//  DESC: Start the scroll repeat for an action press, if the showing
//        menu or its active control scrolls it
//
void CMenuMgr::startScroll( const CEvent & rEvent )
{
    CMenuTree * pTree = getActiveTree();
    if( pTree != nullptr )
    {
        const CScrollParam & rScrollParam = pTree->getScrollParam( rEvent.type );
        const int msg = rScrollParam.getScrollMsg( rEvent.type );

        if( msg >= 0 )
        {
            m_scrollMsg = msg;
            m_scrollTimer = rScrollParam.getStartDelay();
            m_scrollDelay = rScrollParam.getScrollDelay();
        }
    }
}


//
//  DESC: Run the scroll repeat and the active trees' scripts
//
void CMenuMgr::update()
{
    if( m_scrollMsg >= 0 )
    {
        if( !isActive() )
        {
            m_scrollMsg = -1;
        }
        else
        {
            m_scrollTimer -= CHighResTimer::Instance().GetElapsedTime();
            if( m_scrollTimer <= 0 )
            {
                NGenFunc::DispatchEvent( m_scrollMsg );
                m_scrollTimer += m_scrollDelay;
            }
        }
    }

    for( auto pTree : m_pActiveTreeVec )
    {
        if( pTree->isActive() )
            pTree->update();
    }

    // Apply the developer-only cursor settings after updating the menus.
    // If the cursor can't be locked to the window, hiding only happens in
    // full screen. A gamepad keeps the cursor hidden in menus while hiding
    // during gameplay.
    const CSettings & rSettings = CSettings::Instance();
    if( rSettings.getHideDuringGamePlay() )
    {
        const bool fullscreen = rSettings.getFullScreen();
        const bool canHideCursor = fullscreen || CDevice::Instance().canLockMouse();
        const bool keepHiddenInMenu = CActionMgr::Instance().wasLastDeviceGamepad();

        const bool hideCursor = rSettings.getHideDuringGamePlay() && canHideCursor &&
            ( !isActive() || keepHiddenInMenu );

        const bool lockCursor = rSettings.getLockToWindow() && hideCursor && !fullscreen;

        if( hideCursor != m_lastHideCursor )
        {
            m_lastHideCursor = hideCursor;
            CDevice::Instance().setMouseVisible( !hideCursor );
            CDevice::Instance().setMouseLocked( lockCursor );
        }
    }
}


//
//  DESC: Transform the active trees
//
void CMenuMgr::transform()
{
    for( auto pTree : m_pActiveTreeVec )
    {
        if( pTree->isActive() )
            pTree->transform();
    }
}


//
//  DESC: Render the active trees
//
void CMenuMgr::render()
{
    if( isActive() )
    {
        for( auto pTree : m_pActiveTreeVec )
        {
            if( pTree->isActive() )
                pTree->render( *m_pCamera );
        }
    }
}


//
//  DESC: Is a menu showing
//
bool CMenuMgr::isActive() const
{
    bool result = false;

    for( size_t i = 0; (i < m_pActiveTreeVec.size()) && !result; ++i )
        result = m_pActiveTreeVec[i]->isActive();

    return result;
}


//
//  DESC: Is a control active in the showing menu
//
bool CMenuMgr::isMenuItemActive()
{
    CMenuTree * pTree = getActiveTree();

    return (pTree != nullptr) && pTree->isMenuItemActive();
}


//
//  DESC: Get a menu by name. Throws if it isn't loaded.
//
CMenu & CMenuMgr::getMenu( const std::string & name )
{
    auto iter = m_menuIndex.find( name );
    if( iter == m_menuIndex.end() )
    {
        throw NExcept::CCriticalException( "Menu Error!",
            NGenFunc::FormatString( "Menu isn't loaded (%s).\n\n%s\nLine: %d",
                name, __FUNCTION__, __LINE__ ) );
    }

    return *iter->second;
}


//
//  DESC: Get the showing menu. Throws if none is showing.
//
CMenu & CMenuMgr::getActiveMenu()
{
    CMenuTree * pTree = getActiveTree();
    if( pTree == nullptr )
    {
        throw NExcept::CCriticalException( "Menu Error!",
            NGenFunc::FormatString( "There is no active menu.\n\n%s\nLine: %d",
                __FUNCTION__, __LINE__ ) );
    }

    return pTree->getActiveMenu();
}


//
//  DESC: Get the tree that's showing a menu, or null
//
CMenuTree * CMenuMgr::getActiveTree()
{
    CMenuTree * pTree = nullptr;

    for( size_t i = 0; (i < m_pActiveTreeVec.size()) && (pTree == nullptr); ++i )
    {
        if( m_pActiveTreeVec[i]->isActive() )
            pTree = m_pActiveTreeVec[i];
    }

    return pTree;
}


//
//  DESC: Get the default tree name
//
const std::string & CMenuMgr::getDefaultTreeName() const
{
    return m_defaultTree;
}


//
//  DESC: Force a transform of every menu, or reset their dynamic offsets
//
void CMenuMgr::resetTransform()
{
    for( auto & iter : m_menuIndex )
        iter.second->forceTransform();
}

void CMenuMgr::resetDynamicOffset()
{
    for( auto & iter : m_menuIndex )
        iter.second->resetDynamicPos();
}


//
//  DESC: Allow the menu actions
//
void CMenuMgr::allow( bool allow )
{
    m_allow = allow;
}


//
//  DESC: Set/Get the camera the menus draw with
//
void CMenuMgr::setCamera( const std::string & cameraId )
{
    m_pCamera = &CCameraMgr::Instance().get( cameraId );
}

CCamera & CMenuMgr::getCamera()
{
    return *m_pCamera;
}
