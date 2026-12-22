
//
//  FILE:  menu.h
//  DESC:  A menu: static sprites and controls, mouse-only controls,
//         and the navigable menu controls
//

#ifndef __menu_h__
#define __menu_h__

// Physical component dependency
#include <common/object.h>

// Game lib dependencies
#include <gui/uidefs.h>
#include <gui/scrollparam.h>
#include <gui/uicontrolnavnode.h>
#include <common/dynamicoffset.h>

// Standard lib dependencies
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <memory>

// Forward declaration(s)
class CSprite;
class CCamera;
class CUIControl;
union CEvent;
struct XMLNode;

class CMenu : public CObject
{
public:

    // The menu script keys
    enum EScript
    {
        SCRIPT_INIT_ROOT_MENU,
        SCRIPT_ROOT_TRANS_IN,
        SCRIPT_TRANS_IN,
        SCRIPT_TRANS_OUT,
        SCRIPT_EVENT
    };

    static const std::string_view SCRIPT_KEYS[5];

    // A modal menu can't be closed with Escape, Toggle, or Back
    enum EMenuType
    {
        EMT_NON_MODAL,
        EMT_MODAL
    };

    // Constructor
    CMenu( const std::string & name, const std::string & group );

    // Destructor
    virtual ~CMenu();

    CMenu( const CMenu & ) = delete;
    CMenu & operator=( const CMenu & ) = delete;

    // Load the menu file. Throws on bad data, naming the menu and file.
    void load( const std::string & filePath );

    // Load the dynamic offset from the menu list node
    void loadDynamicOffsetFromXML( const XMLNode & xmlNode );

    // Throw if a control's to_menu or to_tree target isn't loaded
    void checkActionTargets( const std::set<std::string> & menuNames, const std::set<std::string> & treeNames ) const;

    // Init the menu's controls
    void init();

    // Init the root menu
    void initRootMenu();

    // Run the menu's scripts
    void update();

    // Transform the menu
    void transform() override;
    void transform( const CObject & object ) override;

    // Render the menu if it's visible
    void render( const CCamera & camera );

    // Handle events
    void handleEvent( const CEvent & rEvent );

    // Get the name of the menu
    const std::string & getName() const;

    // Reset all controls
    void reset();

    // Get a control by name. Throws if it isn't there.
    CUIControl * getPtrToControl( const std::string & name );

    // Get a control by name, or null
    CUIControl * findControl( const std::string & name );

    // Get the active control, or null
    CUIControl * getPtrToActiveControl();

    // Set the position from the dynamic offsets
    void resetDynamicPos();

    // Get the scroll params for an action: the active control's if it scrolls it, otherwise the menu's
    const CScrollParam & getScrollParam( int msg ) const;

    // Is the menu idle or active (transitioning or acting on a select)
    bool isIdle() const;
    bool isActive() const;

    // Is this a modal menu
    bool isModal() const;

    // Set/Get the alpha of the menu
    void setAlpha( float alpha );
    float getAlpha() const;

    // Set the first inactive control to be active
    void activateFirstInactiveControl();

    // Deactivate all controls
    void deactivateAllControls();

protected:

    // Scripts receive the menu itself; CMenu handles aren't counted
    void * getScriptArg() override;

private:

    // Load the controls of a list node into a vector
    void loadControlList( const XMLNode & xmlNode, std::vector<std::unique_ptr<CUIControl>> & controlVec );

    // Route a control state change to the controls
    void onStateChange( const CEvent & rEvent );

    // Message handlers
    void onSelectAction( const CEvent & rEvent );
    void onRootTransIn( const CEvent & rEvent );
    void onTransIn( const CEvent & rEvent );
    void onTransOut( const CEvent & rEvent );
    void onMouseMove( const CEvent & rEvent );

    // Navigate the menu
    void navigateMenu( EAction action );

    // Find the nav node of a control, or null
    CUIControlNavNode * findNavNode( const CUIControl * pControl );

    // Prepare a menu script. Returns false when the menu has none for this key.
    bool prepare( EScript script, uint type = 0, int code = 0 );

private:

    // This menu's name and group
    std::string m_name;
    std::string m_group;

    // The menu file, for errors
    std::string m_filePath;

    // Static sprites
    std::vector<std::unique_ptr<CSprite>> m_spriteVec;

    // Static controls, mouse only controls, and menu controls
    std::vector<std::unique_ptr<CUIControl>> m_staticControlVec;
    std::vector<std::unique_ptr<CUIControl>> m_mouseOnlyControlVec;
    std::vector<std::unique_ptr<CUIControl>> m_controlVec;

    // Navigation nodes of the menu controls
    std::vector<std::unique_ptr<CUIControlNavNode>> m_controlNodeVec;

    // The named controls. Not owned.
    std::map<std::string, CUIControl *> m_controlMap;

    // Current active node. Not owned.
    CUIControlNavNode * m_pActiveNode;

    // Menu state and type
    EMenuState m_state;
    EMenuType m_type;

    // Dynamic offset
    CDynamicOffset m_dynamicOffset;

    // Scrolling parameters
    CScrollParam m_scrollParam;

    // Menu alpha
    float m_alpha;
};

#endif
