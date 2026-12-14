
//
//  FILE:  uiscrollbox.h
//  DESC:  A scroll box: a list of controls (rows) that scrolls inside a
//         mask, with a vertical slider as its first sub control. Only the
//         rows in view are updated, transformed, rendered, and sent events.
//
//         The <stencilMask> object sets what's in view. An untextured quad
//         mask with no rotation becomes a clip rect, so the rows draw with
//         no stencil work and their object data needs no stencil mode. Any
//         other mask draws into the stencil buffer, and the rows' object
//         data needs a stencil test_equal mode with the mask's ref.
//

#ifndef __ui_scroll_box_h__
#define __ui_scroll_box_h__

// Physical component dependency
#include <gui/uisubcontrol.h>

// Game lib dependencies
#include <common/point.h>

// Standard lib dependencies
#include <vector>
#include <memory>

// Forward declaration(s)
class CSprite;
class CUISlider;

class CUIScrollBox : public CUISubControl
{
public:

    // Constructor
    CUIScrollBox( const std::string & group );

    // Destructor
    virtual ~CUIScrollBox();

    // Load the control. Throws without a slider, mask, or row height.
    void loadFromXML( const XMLNode & xmlNode ) override;

    // Init the control, its sub controls, and its rows
    void init() override;

    // Run the scripts and the scrolling
    void update() override;

    // Transform the control, the rows in view, and the mask
    void transform( const CObject & object ) override;

    // Render the control, then the rows in view inside the mask
    void render( const CCamera & camera ) override;

    // Handle events. The mouse wheel scrolls only when it's over the box.
    void handleEvent( const CEvent & rEvent ) override;

    // Handle the state change of this control, its slider, or a row
    void onStateChange( const CEvent & rEvent ) override;

    // Handle the mouse move
    bool onMouseMove( const CEvent & rEvent ) override;

    // Set the first inactive row in view to be active
    bool activateFirstInactiveControl() override;

    // Only deactivate the slider and the rows, never the box
    void deactivateControl() override;

    // Reset the control. A running scroll ends at its aligned position.
    void reset( bool complete = false ) override;

    // Set the alpha of the control and all its rows, so rows that scroll
    // into view have the menu's fade
    void setAlpha( float alpha ) override;

    // Get this control, a sub control, or a row in view
    CUIControl * findControl( const std::string & name ) override;
    CUIControl * findControl( const void * pVoid ) override;

    // Get the control a select acts on
    CUIControl * getPtrToActiveControl() override;

    // Number of rows
    size_t size() const override;

    // Get a row by index. Null if out of range.
    CUIControl * getScrollBoxControl( size_t index ) const;

protected:

    // Load the .ctrl file's sprites, slider, rows, and mask
    void loadControlFromXML( const XMLNode & xmlNode ) override;

    // Handle the select action
    bool handleSelectAction( const CSelectMsgCracker & msgCracker ) override;

    // Handle the action, scroll, and tab events
    void onUpAction( const CEvent & rEvent ) override;
    void onDownAction( const CEvent & rEvent ) override;
    void onUpScroll( const CEvent & rEvent ) override;
    void onDownScroll( const CEvent & rEvent ) override;

    // Handle the mouse move for the slider and the rows in view
    bool onSubControlMouseMove( const CEvent & rEvent ) override;

    // Deactivate the slider and the rows in view
    void deactivateSubControl() override;

private:

    // Add a row from its node
    void addScrollControlFromXML( const XMLNode & xmlNode );

    // Get the slider
    CUISlider & getSlider() const;

    // Handle the wheel over the box
    void onWheel( const CEvent & rEvent );

    // Handle the tab (page) events
    void onTabLeft( const CEvent & rEvent );
    void onTabRight( const CEvent & rEvent );

    // Handle the keyboard scrolling and the page scrolling
    void handleKeyboardScroll( int scrollVector );
    void handlePageScroll( int scrollVector );

    // Run the time based scrolling
    void handleScrollUpdate();

    // Move to the aligned stopping point, wiping the fractional scroll
    void alignScrollPosition();

    // Select the next row, and the paged row. Returns IN_VIEWABLE_AREA and NEW_ACTIVE_CTRL bits.
    uint selectNextControl( int scrollVector );
    void selectPagedControl( int scrollVector );

    // Make the first row in view active if the active row is out of view
    bool setActiveCtrlToViewableArea( int scrollVector );

    // Move to the next row in view. Returns IN_VIEWABLE_AREA and NEW_ACTIVE_CTRL bits.
    uint scrollToTheNextCtrlInViewableArea( int scrollVector );

    // Is the next row in this direction still in view
    bool inView( int scrollIndex, int scrollVector ) const;

    // Start scrolling the rows
    void initScrolling( int scrollVector, float distance, bool endScrollSelection = true, bool paging = false );

    // Get the fractional amount the rows are off their aligned position
    float getControlAlignment() const;

    // Activate a row if it's not disabled
    bool activateScrollCtrl( int scrollControlIndex );

    // Select a row in view and align it, before any scrolling
    bool selectAndRepositionCtrl( int scrollVector );

    // Deactivate the rows in view before the mouse scrolls them
    void deactivateScrollControls();

    // Set the first and last rows in view
    void setStartEndPos();

    // Move the rows in view to the scroll position
    void repositionScrollControls();

    // Get the window rect of an untextured, unrotated quad mask. False for any other mask.
    bool getMaskClipRect( const CCamera & camera, CRect<int> & rect ) const;

private:

    // The rows
    std::vector<std::unique_ptr<CUIControl>> m_scrollControlVec;

    // The default y offset of each row
    std::vector<float> m_defaultOffsetVec;

    // The first row's offset
    CPoint<float> m_initialOffset;

    // The mask that sets what's in view
    std::unique_ptr<CSprite> m_upStencilMaskSprite;

    // Row height, and how many rows are in view
    int m_controlHeight;
    int m_visibleCount;

    // Scroll position, from 0 to m_maxMoveAmount
    float m_scrollCurPos;
    float m_maxMoveAmount;

    // The rows to process: [m_visStartPos, m_visEndPos)
    int m_visStartPos;
    int m_visEndPos;

    // The first row fully in view, and the active row
    int m_firstScrollCtrlIndex;
    int m_activeScrollCtrl;

    // Scroll and page speeds, in pixels per millisecond
    float m_scrollSpeed;
    float m_pageSpeed;

    // The scroll direction (0 when not scrolling), and how far it goes
    int m_scrollVector;
    float m_scrollCounter;
    float m_scrollDistance;

    // Is this scroll a page
    bool m_paging;

    // Stop at the next row: the action was released
    bool m_endScroll;

    // The menu manager's scroll repeat is running
    bool m_scrollMsg;

    // Select the next row when the scroll ends
    bool m_endScrollSelection;
};

#endif
