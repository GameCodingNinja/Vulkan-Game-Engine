
//
//  FILE:  menumanager.h
//  DESC:  Loads the menu groups, turns input actions into menu events,
//         and runs the active menu trees
//

#ifndef __menu_manager_h__
#define __menu_manager_h__

// Physical component dependency
#include <managers/managerbase.h>

// Game lib dependencies
#include <gui/menu.h>
#include <gui/menutree.h>
#include <common/defs.h>

// Standard lib dependencies
#include <string>
#include <vector>
#include <map>
#include <cstdint>

// Forward declaration(s)
class CCamera;
union CEvent;

class CMenuMgr : public CManagerBase
{
public:

    // Get the instance of the singleton class
    static CMenuMgr & Instance()
    {
        static CMenuMgr menuMgr;
        return menuMgr;
    }

    // Load the menu actions and the default tree from XML. The action
    // bindings must be loaded first.
    void loadMenuActionFromXML( const std::string & filePath );

    // Load the menu actions and the default tree from JSON. The action
    // bindings must be loaded first.
    void loadMenuActionFromJSON( const std::string & filePath );

    // Load a menu group, and init it unless told not to. Throws on bad data.
    void loadGroup( const std::string & group, bool doInit = true );

    // Init a menu group's menus
    void initGroup( const std::string & group );

    // Free a menu group, deactivating its trees
    void freeGroup( const std::string & group );

    // Free all the groups
    void clear();

    // Show a menu in a tree. Throws if either is missing.
    void activateMenu( const std::string & treeName, const std::string & menuName );

    // Activate or deactivate trees. Throws if a tree is missing or already active.
    void activateTree( const std::string & treeName );
    void activateTreeLst( const std::vector<std::string> & treeNameVec );
    void deactivateTree( const std::string & treeName );
    void deactivateTreeLst( const std::vector<std::string> & treeNameVec );
    void clearActiveTrees();

    // Open a tree's default menu, or go back a menu
    void transitionMenu( const std::string & treeName );

    // Handle events. Call after CActionMgr::handleEvent().
    void handleEvent( const CEvent & rEvent );

    // Run the scroll repeat and the active trees' scripts
    void update();

    // Transform and render the active trees
    void transform();
    void render();

    // Is a menu showing
    bool isActive() const;

    // Is a control active in the showing menu
    bool isMenuItemActive();

    // Get a menu by name. Throws if it isn't loaded.
    CMenu & getMenu( const std::string & name );

    // Get the showing menu. Throws if none is showing.
    CMenu & getActiveMenu();

    // Get the tree that's showing a menu, or null
    CMenuTree * getActiveTree();

    // Get the default tree name
    const std::string & getDefaultTreeName() const;

    // Force a transform of every menu, or reset their dynamic offsets
    void resetTransform();
    void resetDynamicOffset();

    // Allow the menu actions. Off until the game is ready for them.
    void allow( bool allow = true );

    // Set/Get the camera the menus draw with
    void setCamera( const std::string & cameraId );
    CCamera & getCamera();

private:

    CMenuMgr();
    ~CMenuMgr();

    // Load a menu tree file of a group
    void load( const std::string & group, const std::string & filePath );

    // Get a tree by name. Throws if it isn't loaded.
    CMenuTree & getTree( const std::string & treeName );

    // Send an event to the active trees
    void handleEventForTrees( const CEvent & rEvent );

    // Start the scroll repeat for an action press, if the menu or control scrolls it
    void startScroll( const CEvent & rEvent );

    // Is this action in the current event, and was it a press or release
    NDefs::EActionPress getActionPress( int actionId ) const;

private:

    struct SGroup
    {
        std::map<std::string, CMenu> menuMap;
        std::map<std::string, CMenuTree> treeMap;
    };

    // The loaded groups
    std::map<std::string, SGroup> m_groupMap;

    // Every loaded menu and tree by name. Names are unique across groups. Not owned.
    std::map<std::string, CMenu *> m_menuIndex;
    std::map<std::string, CMenuTree *> m_treeIndex;

    // The active trees. Not owned.
    std::vector<CMenuTree *> m_pActiveTreeVec;

    // The menu action IDs, from CActionMgr
    int m_backAction;
    int m_toggleAction;
    int m_escapeAction;
    int m_selectAction;
    int m_upAction;
    int m_downAction;
    int m_leftAction;
    int m_rightAction;
    int m_tabLeft;
    int m_tabRight;

    // The tree escape and toggle open when no tree is showing, and its CRC16
    std::string m_defaultTree;
    int m_defaultTreeCrc;

    // The scroll event repeating, or -1, and the milliseconds to the next one
    int m_scrollMsg;
    double m_scrollTimer;
    int m_scrollDelay;

    // Are the menu actions allowed
    bool m_allow;

    // Previous cursor state applied by update()
    bool m_lastHideCursor;

    // The camera the menus draw with. Not owned.
    CCamera * m_pCamera;
};

#endif
