
//
//  FILE:  menutree.h
//  DESC:  A tree of menus: the path from its root or default menu
//         to the menu showing now, and the moves between them
//

#ifndef __menu_tree_h__
#define __menu_tree_h__

// Game lib dependencies
#include <gui/uidefs.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <map>
#include <cstdint>

// Forward declaration(s)
class CMenu;
class CCamera;
class CScrollParam;
union CEvent;

class CMenuTree
{
public:

    // Constructor. Throws if the root or default menu isn't in the map.
    CMenuTree(
        const std::string & name,
        std::map<std::string, CMenu> & rMenuMap,
        const std::string & rootMenu,
        const std::string & defaultMenu );

    CMenuTree( const CMenuTree & ) = delete;
    CMenuTree & operator=( const CMenuTree & ) = delete;

    // Init the tree: start the path at the root menu, if there is one
    void init();

    // Update, transform, and render the top menu and any menu that's visible
    void update();
    void transform();
    void render( const CCamera & camera );

    // Handle events
    void handleEvent( const CEvent & rEvent );

    // Show a menu. Throws if it isn't in the tree's group.
    void activateMenu( const std::string & menuName );

    // Open the default menu, or go back a menu
    void transitionMenu();

    // Is a menu showing
    bool isActive() const;

    // Does the tree have a root menu
    bool hasRootMenu() const;

    // Get the top menu. Throws if no menu is showing.
    CMenu & getActiveMenu();

    // Get the scroll params of the top menu. Throws if no menu is showing.
    const CScrollParam & getScrollParam( int msg ) const;

    // Is a control active in the top menu
    bool isMenuItemActive();

    // Get the name and its CRC16, which events carry in place of the name
    const std::string & getName() const;
    uint16_t getNameCrc() const;

private:

    // Message handlers
    void onEscape( const CEvent & rEvent );
    void onToggle( const CEvent & rEvent );
    void onBack( const CEvent & rEvent );
    void onToTree( const CEvent & rEvent );
    void onToMenu( const CEvent & rEvent );
    void onTransIn( const CEvent & rEvent );
    void onTransOut( const CEvent & rEvent );

    // Is this transition event for the top menu
    bool isForTopMenu( const CEvent & rEvent ) const;

    // Is the update, transform, or render for this menu
    bool isDrawn( const CMenu * pMenu ) const;

private:

    // The tree name and its CRC16
    std::string m_name;
    uint16_t m_nameCrc;

    // The menus of the group, by the CRC16 of their names. Not owned.
    std::map<uint16_t, CMenu *> m_menuCrcMap;

    // Root and default menus. Not owned.
    CMenu * m_pRootMenu;
    CMenu * m_pDefaultMenu;

    // The path of menus showing, top last. Not owned.
    std::vector<CMenu *> m_pMenuPathVec;

    // The menu being moved to, or null when going back. Not owned.
    CMenu * m_pToMenu;

    // Tree state
    EMenuState m_state;
};

#endif
