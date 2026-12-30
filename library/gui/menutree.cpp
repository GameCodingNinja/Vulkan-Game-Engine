
//
//  FILE:  menutree.cpp
//  DESC:  A tree of menus: the path from its root or default menu
//         to the menu showing now, and the moves between them
//

// Physical component dependency
#include <gui/menutree.h>

// Game lib dependencies
#include <gui/menu.h>
#include <system/event.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

//
//  DESC: Constructor. Throws if the root or default menu isn't in the map.
//
CMenuTree::CMenuTree(
    const std::string & name,
    std::map<std::string, CMenu> & rMenuMap,
    const std::string & rootMenu,
    const std::string & defaultMenu ) :
    m_name( name ),
    m_nameCrc( NGenFunc::CalcCRC16( name ) ),
    m_pRootMenu( nullptr ),
    m_pDefaultMenu( nullptr ),
    m_pToMenu( nullptr ),
    m_state( EMenuState::IDLE )
{
    for( auto & iter : rMenuMap )
    {
        if( !m_menuCrcMap.emplace( NGenFunc::CalcCRC16( iter.first ), &iter.second ).second )
        {
            throw NExcept::CCriticalException( "Menu Tree Load Error!",
                NGenFunc::FormatString( "Menu \"%s\" has the same CRC16 as another menu in its group; rename one (tree \"%s\").\n\n%s\nLine: %d",
                    iter.first, name, __FUNCTION__, __LINE__ ) );
        }
    }

    const std::pair<const std::string *, CMenu **> menuAry[] = { {&rootMenu, &m_pRootMenu}, {&defaultMenu, &m_pDefaultMenu} };
    for( const auto & menu : menuAry )
    {
        if( !menu.first->empty() )
        {
            auto iter = rMenuMap.find( *menu.first );
            if( iter == rMenuMap.end() )
            {
                throw NExcept::CCriticalException( "Menu Tree Load Error!",
                    NGenFunc::FormatString( "Tree \"%s\" names menu \"%s\", which isn't in its group.\n\n%s\nLine: %d",
                        name, *menu.first, __FUNCTION__, __LINE__ ) );
            }

            *menu.second = &iter->second;
        }
    }

    if( (m_pRootMenu == nullptr) && (m_pDefaultMenu == nullptr) )
    {
        throw NExcept::CCriticalException( "Menu Tree Load Error!",
            NGenFunc::FormatString( "Tree \"%s\" needs a root or default menu.\n\n%s\nLine: %d",
                name, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Init the tree: start the path at the root menu, if there is one
//
void CMenuTree::init()
{
    m_pMenuPathVec.clear();
    m_pToMenu = nullptr;
    m_state = EMenuState::IDLE;

    if( m_pRootMenu != nullptr )
    {
        m_pMenuPathVec.push_back( m_pRootMenu );
        m_pRootMenu->initRootMenu();
    }
}


//
//  DESC: Is the update, transform, or render for this menu: the top
//        menu, and any menu under it that's still visible
//
bool CMenuTree::isDrawn( const CMenu * pMenu ) const
{
    return (pMenu == m_pMenuPathVec.back()) || pMenu->isVisible();
}


//
//  DESC: Update, transform, and render the top menu and any menu that's visible
//
void CMenuTree::update()
{
    for( auto pMenu : m_pMenuPathVec )
    {
        if( isDrawn( pMenu ) )
            pMenu->update();
    }
}

void CMenuTree::transform()
{
    for( auto pMenu : m_pMenuPathVec )
    {
        if( isDrawn( pMenu ) )
            pMenu->transform();
    }
}

void CMenuTree::render( const CCamera & camera )
{
    for( auto pMenu : m_pMenuPathVec )
        pMenu->render( camera );
}


//
//  DESC: Is a menu showing
//
bool CMenuTree::isActive() const
{
    return !m_pMenuPathVec.empty();
}


//
//  DESC: Does the tree have a root menu
//
bool CMenuTree::hasRootMenu() const
{
    return (m_pRootMenu != nullptr);
}


//
//  DESC: Handle events. Only the top menu gets them.
//
void CMenuTree::handleEvent( const CEvent & rEvent )
{
    if( !m_pMenuPathVec.empty() )
        m_pMenuPathVec.back()->handleEvent( rEvent );

    // A modal menu can't be closed with the user's Escape, Toggle, or Back
    // while the menu is idle. A control's own action leaves the menu in its
    // active state, so it still closes the menu, as in the JavaScript engine.
    if( (m_state == EMenuState::IDLE) && !m_pMenuPathVec.empty() &&
        m_pMenuPathVec.back()->isModal() && m_pMenuPathVec.back()->isIdle() )
    {
        if( (rEvent.type == NMenuEvent::ESCAPE_ACTION) ||
            (rEvent.type == NMenuEvent::TOGGLE_ACTION) ||
            (rEvent.type == NMenuEvent::BACK_ACTION) )
            return;
    }

    if( m_state == EMenuState::IDLE )
    {
        if( rEvent.type == NMenuEvent::ESCAPE_ACTION )
            onEscape( rEvent );

        else if( rEvent.type == NMenuEvent::TOGGLE_ACTION )
            onToggle( rEvent );

        else if( rEvent.type == NMenuEvent::BACK_ACTION )
            onBack( rEvent );

        else if( rEvent.type == NMenuEvent::TO_TREE )
            onToTree( rEvent );

        else if( rEvent.type == NMenuEvent::TO_MENU )
            onToMenu( rEvent );
    }
    else if( rEvent.type == NMenuEvent::TRANS_IN )
    {
        onTransIn( rEvent );
    }
    else if( rEvent.type == NMenuEvent::TRANS_OUT )
    {
        onTransOut( rEvent );
    }
}


//
//  DESC: Show a menu. Throws if it isn't in the tree's group.
//
void CMenuTree::activateMenu( const std::string & menuName )
{
    auto iter = m_menuCrcMap.find( NGenFunc::CalcCRC16( menuName ) );
    if( (iter == m_menuCrcMap.end()) || (iter->second->getName() != menuName) )
    {
        throw NExcept::CCriticalException( "Menu Display Error!",
            NGenFunc::FormatString( "Menu \"%s\" isn't in the group of tree \"%s\".\n\n%s\nLine: %d",
                menuName, m_name, __FUNCTION__, __LINE__ ) );
    }

    m_pToMenu = iter->second;
    m_state = EMenuState::ACTIVE;

    if( m_pMenuPathVec.empty() )
    {
        m_pMenuPathVec.push_back( m_pToMenu );
        NGenFunc::DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::BEGIN, m_pToMenu );
    }
    else
    {
        NGenFunc::DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::BEGIN, m_pMenuPathVec.back() );
    }
}


//
//  DESC: Open the default menu, or go back a menu
//
void CMenuTree::transitionMenu()
{
    if( m_pMenuPathVec.empty() )
    {
        if( m_pDefaultMenu == nullptr )
        {
            throw NExcept::CCriticalException( "Menu Display Error!",
                NGenFunc::FormatString( "Tree \"%s\" has no default menu to open.\n\n%s\nLine: %d",
                    m_name, __FUNCTION__, __LINE__ ) );
        }

        m_pMenuPathVec.push_back( m_pDefaultMenu );
        m_pToMenu = m_pDefaultMenu;
        m_state = EMenuState::ACTIVE;

        NGenFunc::DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::BEGIN, m_pDefaultMenu );
    }
    else if( m_pMenuPathVec.back() != m_pRootMenu )
    {
        m_state = EMenuState::ACTIVE;

        NGenFunc::DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::BEGIN, m_pMenuPathVec.back() );
    }
}


//
//  DESC: Handle the escape action, which names its tree by CRC16
//
void CMenuTree::onEscape( const CEvent & rEvent )
{
    if( !m_pMenuPathVec.empty() || (rEvent.user.code == m_nameCrc) )
        transitionMenu();
}


//
//  DESC: Handle the toggle action, which closes the tree to its root,
//        or opens it if it's named. Code -1 names no tree.
//
void CMenuTree::onToggle( const CEvent & rEvent )
{
    if( !m_pMenuPathVec.empty() || (rEvent.user.code == m_nameCrc) )
    {
        if( m_pRootMenu == nullptr )
        {
            transitionMenu();

            // Go straight out from the current menu
            if( m_pMenuPathVec.size() > 1 )
            {
                CMenu * pCurMenu = m_pMenuPathVec.back();
                m_pMenuPathVec.clear();
                m_pMenuPathVec.push_back( pCurMenu );
            }
        }
        else
        {
            if( m_pMenuPathVec.size() > 1 )
                transitionMenu();

            // Go straight back to the root from the current menu
            if( m_pMenuPathVec.size() > 2 )
            {
                CMenu * pCurMenu = m_pMenuPathVec.back();
                m_pMenuPathVec.clear();
                m_pMenuPathVec.push_back( m_pRootMenu );
                m_pMenuPathVec.push_back( pCurMenu );
            }
        }
    }
}


//
//  DESC: Handle the back action
//
void CMenuTree::onBack( const CEvent & rEvent )
{
    if( !m_pMenuPathVec.empty() && (m_pMenuPathVec.back() != m_pRootMenu) )
        transitionMenu();
}


//
//  DESC: Handle the to tree action, which names its tree by CRC16
//
void CMenuTree::onToTree( const CEvent & rEvent )
{
    if( (rEvent.user.code == m_nameCrc) && (m_pRootMenu == nullptr) )
        transitionMenu();
}


//
//  DESC: Handle the to menu action of the top menu's active control
//
void CMenuTree::onToMenu( const CEvent & rEvent )
{
    if( !m_pMenuPathVec.empty() &&
        (static_cast<void *>(m_pMenuPathVec.back()->getPtrToActiveControl()) == rEvent.user.data1) )
    {
        auto iter = m_menuCrcMap.find( static_cast<uint16_t>(rEvent.user.code) );
        if( iter == m_menuCrcMap.end() )
        {
            throw NExcept::CCriticalException( "Menu Display Error!",
                NGenFunc::FormatString( "A to_menu target isn't in the group of tree \"%s\".\n\n%s\nLine: %d",
                    m_name, __FUNCTION__, __LINE__ ) );
        }

        m_pToMenu = iter->second;
        m_state = EMenuState::ACTIVE;

        NGenFunc::DispatchEvent( NMenuEvent::TRANS_OUT, NTransCode::BEGIN, m_pMenuPathVec.back() );
    }
}


//
//  DESC: Is this transition event for the top menu. A null menu, as a
//        script sends, is for any menu.
//
bool CMenuTree::isForTopMenu( const CEvent & rEvent ) const
{
    return !m_pMenuPathVec.empty() &&
           ((rEvent.user.data1 == nullptr) || (rEvent.user.data1 == static_cast<void *>(m_pMenuPathVec.back())));
}


//
//  DESC: Handle the end of the top menu's transition out
//
void CMenuTree::onTransOut( const CEvent & rEvent )
{
    if( (rEvent.user.code == NTransCode::END) && isForTopMenu( rEvent ) )
    {
        if( m_pToMenu != nullptr )
        {
            m_pMenuPathVec.push_back( m_pToMenu );
            NGenFunc::DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::BEGIN, m_pToMenu );
        }
        else if( m_pMenuPathVec.back() != m_pRootMenu )
        {
            m_pMenuPathVec.back()->reset();
            m_pMenuPathVec.pop_back();

            if( !m_pMenuPathVec.empty() )
                NGenFunc::DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::BEGIN, m_pMenuPathVec.back() );
        }

        if( m_pMenuPathVec.empty() )
            m_state = EMenuState::IDLE;
    }
}


//
//  DESC: Handle the end of the top menu's transition in
//
void CMenuTree::onTransIn( const CEvent & rEvent )
{
    if( (rEvent.user.code == NTransCode::END) && isForTopMenu( rEvent ) )
    {
        NGenFunc::DispatchEvent( NMenuEvent::SET_ACTIVE_CONTROL,
            (m_pToMenu == nullptr) ? NActiveControl::LAST : NActiveControl::FIRST );

        m_state = EMenuState::IDLE;
        m_pToMenu = nullptr;
    }
}


//
//  DESC: Get the top menu. Throws if no menu is showing.
//
CMenu & CMenuTree::getActiveMenu()
{
    if( m_pMenuPathVec.empty() )
    {
        throw NExcept::CCriticalException( "Menu Error!",
            NGenFunc::FormatString( "Tree \"%s\" has no active menu.\n\n%s\nLine: %d",
                m_name, __FUNCTION__, __LINE__ ) );
    }

    return *m_pMenuPathVec.back();
}


//
//  DESC: Get the scroll params of the top menu. Throws if no menu is showing.
//
const CScrollParam & CMenuTree::getScrollParam( int msg ) const
{
    if( m_pMenuPathVec.empty() )
    {
        throw NExcept::CCriticalException( "Menu Error!",
            NGenFunc::FormatString( "Tree \"%s\" has no active menu.\n\n%s\nLine: %d",
                m_name, __FUNCTION__, __LINE__ ) );
    }

    return m_pMenuPathVec.back()->getScrollParam( msg );
}


//
//  DESC: Is a control active in the top menu
//
bool CMenuTree::isMenuItemActive()
{
    return !m_pMenuPathVec.empty() && (m_pMenuPathVec.back()->getPtrToActiveControl() != nullptr);
}


//
//  DESC: Get the name and its CRC16
//
const std::string & CMenuTree::getName() const
{
    return m_name;
}

uint16_t CMenuTree::getNameCrc() const
{
    return m_nameCrc;
}
