
//
//  FILE:  uiscrollbox.cpp
//  DESC:  A scroll box: a list of controls (rows) that scrolls inside a mask
//

// Physical component dependency
#include <gui/uiscrollbox.h>

// Game lib dependencies
#include <gui/uicontrolfactory.h>
#include <gui/uislider.h>
#include <gui/messagecracker.h>
#include <sprite/sprite.h>
#include <objectdata/objectdatamanager.h>
#include <objectdata/objectdata2d.h>
#include <objectdata/objectvisualdata2d.h>
#include <softwareRender/softwareRender.h>
#include <common/camera.h>
#include <common/matrix.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace
{
    // Bits returned by the row selection
    const uint IN_VIEWABLE_AREA = 1;
    const uint NEW_ACTIVE_CTRL = 2;
}

//
//  DESC: Constructor
//
CUIScrollBox::CUIScrollBox( const std::string & group ) :
    CUISubControl( group, EControlType::SCROLL_BOX ),
    m_controlHeight(0),
    m_visibleCount(0),
    m_scrollCurPos(0),
    m_maxMoveAmount(0),
    m_visStartPos(0),
    m_visEndPos(0),
    m_firstScrollCtrlIndex(0),
    m_activeScrollCtrl(NUIDefs::NO_ACTIVE_CONTROL),
    m_scrollSpeed(0.05f),
    m_pageSpeed(0.05f),
    m_scrollVector(0),
    m_scrollCounter(0),
    m_scrollDistance(0),
    m_paging(false),
    m_endScroll(false),
    m_scrollMsg(false),
    m_endScrollSelection(false)
{
}


//
//  DESC: Destructor
//
CUIScrollBox::~CUIScrollBox()
{
}


//
//  DESC: Load the control. Throws without a slider, mask, or row height.
//
void CUIScrollBox::loadFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadFromXML( xmlNode );

    const std::string context = getLoadContext();

    // The slider covers the scroll range. With every row in view, there's nothing to scroll.
    if( m_maxMoveAmount > 0 )
        getSlider().setSliderMaxValue( m_maxMoveAmount );

    getSlider().setSliderPosValue();

    const XMLNode scrollNode = xmlNode.getChildNode( "scroll" );
    if( !scrollNode.isEmpty() )
    {
        m_scrollSpeed = NParseHelper::loadFloat( scrollNode, "scrollSpeed", m_scrollSpeed, FLT_MIN, FLT_MAX, context );
        m_pageSpeed = NParseHelper::loadFloat( scrollNode, "pageSpeed", m_pageSpeed, FLT_MIN, FLT_MAX, context );
    }

    setStartEndPos();
    repositionScrollControls();
}


//
//  DESC: Load the .ctrl file's sprites, slider, rows, and mask
//
void CUIScrollBox::loadControlFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadControlFromXML( xmlNode );

    const std::string context = getLoadContext();

    if( m_subControlVec.empty() || (m_subControlVec.front()->getType() != EControlType::SLIDER) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A scroll box needs a slider as its first sub control (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    const XMLNode stencilMaskNode = xmlNode.getChildNode( "stencilMask" );
    if( stencilMaskNode.isEmpty() || !stencilMaskNode.isAttributeSet( "objectName" ) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A scroll box needs a <stencilMask objectName> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    m_upStencilMaskSprite = std::make_unique<CSprite>(
        CObjectDataMgr::Instance().getData( getGroup(), stencilMaskNode.getAttribute( "objectName" ) ) );
    m_upStencilMaskSprite->loadTransFromXML( stencilMaskNode );

    const XMLNode listNode = xmlNode.getChildNode( "scrollBoxControlList" );
    if( !listNode.isEmpty() )
    {
        // The first row's offset
        m_initialOffset = NParseHelper::loadPosition( listNode );

        const XMLNode controlInfoNode = listNode.getChildNode( "controlInfo" );
        if( !controlInfoNode.isEmpty() )
        {
            m_controlHeight = (int)NParseHelper::loadFloat( controlInfoNode, "height", 0, 0, FLT_MAX, context );
            m_visibleCount = (int)NParseHelper::loadFloat( controlInfoNode, "visibleInScrollBox", 0, 0, FLT_MAX, context );
        }

        if( (m_controlHeight <= 0) || (m_visibleCount <= 0) )
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "A scroll box needs a <controlInfo> height and visibleInScrollBox above 0 (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        const int count = listNode.nChildNode( "control" );
        m_scrollControlVec.reserve( count );

        for( int i = 0; i < count; ++i )
            addScrollControlFromXML( listNode.getChildNode( "control", i ) );
    }
}


//
//  DESC: Add a row from its node. Rows go down from the first one (+Y is up).
//
void CUIScrollBox::addScrollControlFromXML( const XMLNode & xmlNode )
{
    m_scrollControlVec.push_back( NUIControlFactory::create( xmlNode, getGroup() ) );
    CUIControl * pCtrl = m_scrollControlVec.back().get();

    CPoint<float> pos( m_initialOffset );
    pos.y -= m_controlHeight * (float)(m_scrollControlVec.size() - 1);

    m_defaultOffsetVec.push_back( pos.y );

    pCtrl->setPos( pos );
    pCtrl->deactivateControl();

    // The scroll range in pixels
    if( m_scrollControlVec.size() > (size_t)m_visibleCount )
        m_maxMoveAmount = (float)(((int)m_scrollControlVec.size() - m_visibleCount) * m_controlHeight);
}


//
//  DESC: Get the slider
//
CUISlider & CUIScrollBox::getSlider() const
{
    return *static_cast<CUISlider *>( m_subControlVec.front().get() );
}


//
//  DESC: Init the control, its sub controls, and its rows
//
void CUIScrollBox::init()
{
    CUISubControl::init();

    for( auto & upCtrl : m_scrollControlVec )
        upCtrl->init();
}


//
//  DESC: Handle events. Only the rows in view get them.
//
void CUIScrollBox::handleEvent( const CEvent & rEvent )
{
    CUISubControl::handleEvent( rEvent );

    if( rEvent.type == EVENT_MOUSE_WHEEL )
    {
        onWheel( rEvent );
    }
    else if( isActive() )
    {
        if( rEvent.type == NMenuEvent::TAB_LEFT )
            onTabLeft( rEvent );

        else if( rEvent.type == NMenuEvent::TAB_RIGHT )
            onTabRight( rEvent );
    }

    for( int i = m_visStartPos; i < m_visEndPos; ++i )
        m_scrollControlVec[i]->handleEvent( rEvent );
}


//
//  DESC: Handle the wheel. It scrolls only the box under the mouse,
//        one row per notch.
//
void CUIScrollBox::onWheel( const CEvent & rEvent )
{
    if( (m_scrollVector == 0) && isPointInControl( CPoint<float>( rEvent.wheel.mouseX, rEvent.wheel.mouseY ) ) )
    {
        // +y scrolls up, toward the first row
        const float scrollCurPos = std::clamp( m_scrollCurPos - (rEvent.wheel.y * m_controlHeight), 0.f, m_maxMoveAmount );

        if( scrollCurPos != m_scrollCurPos )
        {
            // Don't leave an active row that scrolls out of view
            deactivateScrollControls();

            m_scrollCurPos = scrollCurPos;
            getSlider().setSliderPosValue( m_scrollCurPos );

            setStartEndPos();
            repositionScrollControls();
        }
    }
}


//
//  DESC: Handle the up and down actions. A release lets the scroll stop at the next row.
//
void CUIScrollBox::onUpAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handleKeyboardScroll( -1 );
    else
        m_endScroll = true;
}

void CUIScrollBox::onDownAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handleKeyboardScroll( 1 );
    else
        m_endScroll = true;
}


//
//  DESC: Handle the menu manager's scroll repeat
//
void CUIScrollBox::onUpScroll( const CEvent & rEvent )
{
    handleKeyboardScroll( -1 );
    m_scrollMsg = true;
}

void CUIScrollBox::onDownScroll( const CEvent & rEvent )
{
    handleKeyboardScroll( 1 );
    m_scrollMsg = true;
}


//
//  DESC: Handle the tab events: page up and down
//
void CUIScrollBox::onTabLeft( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handlePageScroll( -1 );
}

void CUIScrollBox::onTabRight( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handlePageScroll( 1 );
}


//
//  DESC: Handle the state change of this control, its slider, or a row.
//        A row's change makes the box active and goes to that row; the
//        other rows in view deactivate. As in Vulkan, the box restarts its
//        active animation whenever a row becomes active, so it stays in
//        sync with the row's.
//
void CUIScrollBox::onStateChange( const CEvent & rEvent )
{
    int rowIndex = NUIDefs::NO_ACTIVE_CONTROL;
    CUIControl * pCtrl = nullptr;
    for( int i = m_visStartPos; (i < m_visEndPos) && (rowIndex == NUIDefs::NO_ACTIVE_CONTROL); ++i )
    {
        pCtrl = m_scrollControlVec[i]->findControl( rEvent.user.data1 );
        if( pCtrl != nullptr )
            rowIndex = i;
    }

    if( rowIndex != NUIDefs::NO_ACTIVE_CONTROL )
    {
        const EControlState state = static_cast<EControlState>(rEvent.user.code);
        if( (state == EControlState::ACTIVE) && (pCtrl->getState() != state) )
        {
            setState( EControlState::ACTIVE, true );
            recycleContext();
            setDisplayState();
        }

        CUISubControl::deactivateSubControl();

        for( int i = m_visStartPos; i < m_visEndPos; ++i )
        {
            if( i == rowIndex )
                m_scrollControlVec[i]->onStateChange( rEvent );
            else
                m_scrollControlVec[i]->deactivateControl();
        }
    }
    else
    {
        CUISubControl::onStateChange( rEvent );

        for( int i = m_visStartPos; i < m_visEndPos; ++i )
            m_scrollControlVec[i]->deactivateControl();
    }
}


//
//  DESC: Handle the mouse move. Dragging the slider scrolls the rows.
//
bool CUIScrollBox::onMouseMove( const CEvent & rEvent )
{
    // onSubControlMouseMove() sets the row under the mouse
    m_activeScrollCtrl = NUIDefs::NO_ACTIVE_CONTROL;

    const bool result = CUISubControl::onMouseMove( rEvent );

    if( getSlider().isSliderMouseDown() )
    {
        // Don't leave an active row that scrolls out of view
        deactivateScrollControls();

        m_scrollCurPos = getSlider().getSliderPosValue();

        setStartEndPos();
        repositionScrollControls();
    }

    return result;
}


//
//  DESC: Handle the mouse move for the slider and the rows in view. The
//        rows only count inside the box, since the mask hides the rest.
//
bool CUIScrollBox::onSubControlMouseMove( const CEvent & rEvent )
{
    bool result = CUISubControl::onSubControlMouseMove( rEvent );

    if( !result && isPointInControl( CPoint<float>( rEvent.motion.x, rEvent.motion.y ) ) )
    {
        // Keep the focus on the slider while it's dragged
        if( getSlider().isSliderMouseDown() )
        {
            result = true;
        }
        else
        {
            for( int i = m_visStartPos; (i < m_visEndPos) && !result; ++i )
            {
                result = m_scrollControlVec[i]->onMouseMove( rEvent );

                if( result )
                    m_activeScrollCtrl = i;
            }
        }
    }

    return result;
}


//
//  DESC: Run the scripts and the scrolling
//
void CUIScrollBox::update()
{
    CUISubControl::update();

    for( int i = m_visStartPos; i < m_visEndPos; ++i )
        m_scrollControlVec[i]->update();

    handleScrollUpdate();
}


//
//  DESC: Transform the control, the rows in view, and the mask
//
void CUIScrollBox::transform( const CObject & object )
{
    CUISubControl::transform( object );

    for( int i = m_visStartPos; i < m_visEndPos; ++i )
        m_scrollControlVec[i]->transform( *this );

    m_upStencilMaskSprite->transform( *this );
}


//
//  DESC: Render the control, then the rows in view inside the mask
//
void CUIScrollBox::render( const CCamera & camera )
{
    CUISubControl::render( camera );

    CRect<int> clipRect;
    if( getMaskClipRect( camera, clipRect ) )
    {
        CSoftwareRender::Instance().setClipRect( clipRect );

        for( int i = m_visStartPos; i < m_visEndPos; ++i )
            m_scrollControlVec[i]->render( camera );

        CSoftwareRender::Instance().clearClipRect();
    }
    else
    {
        // The mask writes the stencil and the rows' object data tests it
        m_upStencilMaskSprite->render( camera );

        for( int i = m_visStartPos; i < m_visEndPos; ++i )
            m_scrollControlVec[i]->render( camera );
    }
}


//
//  DESC: Get the window rect of an untextured, unrotated quad mask.
//        False for any other mask.
//
bool CUIScrollBox::getMaskClipRect( const CCamera & camera, CRect<int> & rect ) const
{
    bool result = false;

    const CObjectData2D & objectData = static_cast<const CObjectData2D &>( m_upStencilMaskSprite->GetObjectData() );
    const CObjectVisualData2D & visualData = objectData.getVisualData();

    if( (visualData.getTexture() == nullptr) && (visualData.getGenerationType() == NDefs::EGT_QUAD) )
    {
        const CSize<float> half( objectData.getSize().w / 2.f, objectData.getSize().h / 2.f );
        const CPoint<float> cornerAry[] = { {-half.w, -half.h, 0}, {half.w, -half.h, 0}, {half.w, half.h, 0}, {-half.w, half.h, 0} };

        // The camera stores its position negated
        CPoint<float> screenAry[4];
        for( int i = 0; i < 4; ++i )
        {
            CPoint<float> world;
            m_upStencilMaskSprite->getMatrix().transform( world, cornerAry[i] );
            screenAry[i] = camera.toScreenCoord( world + camera.getPos() );
        }

        // Axis aligned: each edge keeps its x or its y
        const float EPSILON = 0.01f;
        const bool aligned =
            (std::fabs( screenAry[0].y - screenAry[1].y ) < EPSILON) && (std::fabs( screenAry[1].x - screenAry[2].x ) < EPSILON) &&
            (std::fabs( screenAry[2].y - screenAry[3].y ) < EPSILON) && (std::fabs( screenAry[3].x - screenAry[0].x ) < EPSILON);

        if( aligned )
        {
            // Pixel edges, rounded as the rasterizer covers pixel centers
            rect.x1 = (int)std::lround( std::min( screenAry[0].x, screenAry[2].x ) );
            rect.x2 = (int)std::lround( std::max( screenAry[0].x, screenAry[2].x ) );
            rect.y1 = (int)std::lround( std::min( screenAry[0].y, screenAry[2].y ) );
            rect.y2 = (int)std::lround( std::max( screenAry[0].y, screenAry[2].y ) );
            result = true;
        }
    }

    return result;
}


//
//  DESC: Set the first inactive row in view to be active. The box keeps
//        its scroll position when the menu opens again.
//
bool CUIScrollBox::activateFirstInactiveControl()
{
    // Not a stale index from the last time the menu was open
    m_activeScrollCtrl = NUIDefs::NO_ACTIVE_CONTROL;

    // The box itself, not the slider
    if( CUIControl::activateFirstInactiveControl() )
    {
        const int end = std::min( m_firstScrollCtrlIndex + m_visibleCount, (int)m_scrollControlVec.size() );

        for( int i = m_firstScrollCtrlIndex; (i < end) && (m_activeScrollCtrl == NUIDefs::NO_ACTIVE_CONTROL); ++i )
        {
            if( m_scrollControlVec[i]->activateFirstInactiveControl() )
                m_activeScrollCtrl = i;
        }
    }

    return (m_activeScrollCtrl != NUIDefs::NO_ACTIVE_CONTROL);
}


//
//  DESC: Handle the select action. Only a click inside the box can select
//        a row, since the mask hides the parts of rows outside it.
//
bool CUIScrollBox::handleSelectAction( const CSelectMsgCracker & msgCracker )
{
    bool result = CUISubControl::handleSelectAction( msgCracker );

    if( !result && (!msgCracker.isDeviceMouse() || isPointInControl( msgCracker.getPos() )) )
    {
        for( int i = m_visStartPos; (i < m_visEndPos) && !result; ++i )
        {
            result = m_scrollControlVec[i]->handleSelectAction( msgCracker );

            // Set the active row to the one the mouse clicked
            if( result && msgCracker.isDeviceMouse() )
                m_activeScrollCtrl = i;
        }
    }

    // A click or drag on the slider scrolls the rows
    if( result && msgCracker.isDeviceMouse() && msgCracker.isPressDown() )
    {
        m_scrollCurPos = getSlider().getSliderPosValue();

        setStartEndPos();
        repositionScrollControls();
    }

    return result;
}


//
//  DESC: Handle the page scrolling
//
void CUIScrollBox::handlePageScroll( int scrollVector )
{
    // Select a row in view first, if none is
    if( (m_scrollVector == 0) && !selectAndRepositionCtrl( scrollVector ) )
    {
        const bool scrollDown = (scrollVector > 0);
        const bool scrollUp = (scrollVector < 0);

        // Is there somewhere to page to
        if( (scrollUp && (m_firstScrollCtrlIndex > 0)) ||
            (scrollDown && ((m_firstScrollCtrlIndex + m_visibleCount) < (int)m_scrollControlVec.size())) )
        {
            int pageCount = m_visibleCount;

            // Cap the page to what's left
            if( scrollUp && (pageCount > m_firstScrollCtrlIndex) )
                pageCount = m_firstScrollCtrlIndex;

            else if( scrollDown && ((pageCount + m_firstScrollCtrlIndex + m_visibleCount - 1) >= (int)m_scrollControlVec.size()) )
                pageCount = (int)m_scrollControlVec.size() - m_firstScrollCtrlIndex - m_visibleCount;

            initScrolling( scrollVector, (float)(m_controlHeight * pageCount), true, true );

            // Deactivate the active row once the page starts
            if( (m_scrollVector != 0) && (m_activeScrollCtrl != NUIDefs::NO_ACTIVE_CONTROL) )
                m_scrollControlVec[m_activeScrollCtrl]->deactivateControl();
        }
        else
        {
            // Already at the end: go to the first or last row in view
            m_activeScrollCtrl = m_firstScrollCtrlIndex;

            if( scrollDown )
                m_activeScrollCtrl += m_visibleCount - 1;

            if( !activateScrollCtrl( m_activeScrollCtrl ) )
                selectNextControl( -scrollVector );
        }
    }
}


//
//  DESC: Handle the keyboard scrolling
//
void CUIScrollBox::handleKeyboardScroll( int scrollVector )
{
    // Select a row in view first, if none is
    if( !selectAndRepositionCtrl( scrollVector ) )
    {
        // Scroll when the next row is out of view
        if( (selectNextControl( scrollVector ) & IN_VIEWABLE_AREA) == 0 )
            initScrolling( scrollVector, (float)m_controlHeight );
    }
}


//
//  DESC: Select the next row. Returns IN_VIEWABLE_AREA and NEW_ACTIVE_CTRL bits.
//
uint CUIScrollBox::selectNextControl( int scrollVector )
{
    setActiveCtrlToViewableArea( scrollVector );

    const uint scrollResult = scrollToTheNextCtrlInViewableArea( scrollVector );

    // Still in view with no new row: keep the current one active
    if( ((scrollResult & IN_VIEWABLE_AREA) != 0) && ((scrollResult & NEW_ACTIVE_CTRL) == 0) )
    {
        NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::ACTIVE),
            m_scrollControlVec[m_activeScrollCtrl].get() );
    }

    return scrollResult;
}


//
//  DESC: Select a row in view and align it, before any scrolling.
//        Returns true when it did.
//
bool CUIScrollBox::selectAndRepositionCtrl( int scrollVector )
{
    bool result = false;

    if( setActiveCtrlToViewableArea( scrollVector ) )
    {
        // If the first row can't be selected, find one that can
        if( !activateScrollCtrl( m_activeScrollCtrl ) )
            selectNextControl( 1 );

        // Align the rows if they're off
        const float diff = getControlAlignment();
        if( diff > 0.1f )
        {
            const int pos = (int)(m_scrollCurPos / (float)m_controlHeight);
            const bool nextCtrl = (((m_activeScrollCtrl - m_firstScrollCtrlIndex) * m_controlHeight) != 0);

            if( nextCtrl || (m_firstScrollCtrlIndex > pos) )
                initScrolling( 1, (float)m_controlHeight - diff, false );
            else
                initScrolling( -1, diff, false );
        }

        result = true;
    }

    return result;
}


//
//  DESC: Select the paged row
//
void CUIScrollBox::selectPagedControl( int scrollVector )
{
    m_activeScrollCtrl += scrollVector * m_visibleCount;

    // Cap the row index
    if( m_activeScrollCtrl <= 0 )
    {
        m_activeScrollCtrl = 0;
        scrollVector = 1;
    }
    else if( m_activeScrollCtrl >= ((int)m_scrollControlVec.size() - 1) )
    {
        m_activeScrollCtrl = (int)m_scrollControlVec.size() - 1;
        scrollVector = -1;
    }

    if( !activateScrollCtrl( m_activeScrollCtrl ) )
        selectNextControl( scrollVector );
}


//
//  DESC: Make the first row in view active if the active row is out of
//        view. Deactivates the old row. Returns true when it did.
//
bool CUIScrollBox::setActiveCtrlToViewableArea( int scrollVector )
{
    bool result = false;

    if( (m_activeScrollCtrl < m_firstScrollCtrlIndex) || (m_activeScrollCtrl >= (m_firstScrollCtrlIndex + m_visibleCount)) )
    {
        if( m_activeScrollCtrl != NUIDefs::NO_ACTIVE_CONTROL )
            m_scrollControlVec[m_activeScrollCtrl]->deactivateControl();

        m_activeScrollCtrl = m_firstScrollCtrlIndex;
        result = true;
    }

    return result;
}


//
//  DESC: Move to the next row in view that can be active.
//        Returns IN_VIEWABLE_AREA and NEW_ACTIVE_CTRL bits.
//
uint CUIScrollBox::scrollToTheNextCtrlInViewableArea( int scrollVector )
{
    uint newActiveCtrl = 0;
    bool isInView = inView( m_activeScrollCtrl, scrollVector );

    if( isInView )
    {
        int tmpScrollCtrl = m_activeScrollCtrl;

        // Loop until a row can be active or the rows in view run out
        while( isInView && (newActiveCtrl == 0) )
        {
            tmpScrollCtrl += scrollVector;

            if( activateScrollCtrl( tmpScrollCtrl ) )
            {
                newActiveCtrl = NEW_ACTIVE_CTRL;
                m_activeScrollCtrl = tmpScrollCtrl;
            }
            else
            {
                isInView = inView( tmpScrollCtrl, scrollVector );
            }
        }
    }

    return (isInView ? IN_VIEWABLE_AREA : 0) | newActiveCtrl;
}


//
//  DESC: Activate a row if it's not disabled
//
bool CUIScrollBox::activateScrollCtrl( int scrollControlIndex )
{
    bool result = false;

    if( (scrollControlIndex >= 0) &&
        (scrollControlIndex < (int)m_scrollControlVec.size()) &&
        !m_scrollControlVec[scrollControlIndex]->isDisabled() )
    {
        NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::ACTIVE),
            m_scrollControlVec[scrollControlIndex].get() );

        result = true;
    }

    return result;
}


//
//  DESC: Start scrolling the rows, if there's room in that direction
//
void CUIScrollBox::initScrolling( int scrollVector, float distance, bool endScrollSelection, bool paging )
{
    if( m_scrollVector == 0 )
    {
        if( ((scrollVector < 0) && (m_scrollCurPos > 0)) ||
            ((scrollVector > 0) && (m_scrollCurPos < m_maxMoveAmount)) )
        {
            m_scrollVector = scrollVector;
            m_scrollCounter = 0;
            m_endScroll = false;
            m_scrollMsg = false;
            m_paging = paging;
            m_endScrollSelection = endScrollSelection;
            m_scrollDistance = distance;
        }
    }
}


//
//  DESC: Run the time based scrolling
//
void CUIScrollBox::handleScrollUpdate()
{
    if( m_scrollVector != 0 )
    {
        const float dist = (float)CHighResTimer::Instance().GetElapsedTime() * (m_paging ? m_pageSpeed : m_scrollSpeed);

        m_scrollCurPos += (m_scrollVector > 0) ? dist : -dist;
        m_scrollCounter += dist;

        if( m_scrollCounter >= m_scrollDistance )
        {
            // Stop at this row unless the scroll repeat is still running
            if( m_endScroll || !m_scrollMsg || m_paging )
            {
                setStartEndPos();
                alignScrollPosition();

                if( m_endScrollSelection )
                {
                    if( m_paging )
                        selectPagedControl( m_scrollVector );
                    else
                        selectNextControl( m_scrollVector );
                }

                // This has to be last
                m_scrollVector = 0;
            }
            else
            {
                m_scrollDistance += m_controlHeight;
            }
        }

        // Past either end
        if( (m_scrollVector != 0) && ((m_scrollCurPos < 0) || (m_scrollCurPos > m_maxMoveAmount)) )
        {
            setStartEndPos();
            alignScrollPosition();
            m_scrollVector = 0;
        }

        getSlider().setSliderPosValue( m_scrollCurPos );

        setStartEndPos();
        repositionScrollControls();
    }
}


//
//  DESC: Get the fractional amount the rows are off their aligned position
//
float CUIScrollBox::getControlAlignment() const
{
    const float pos = m_scrollCurPos / (float)m_controlHeight;

    return (float)m_controlHeight * (pos - (int)pos);
}


//
//  DESC: Is the next row in this direction still in view
//
bool CUIScrollBox::inView( int scrollIndex, int scrollVector ) const
{
    return ((scrollVector < 0) && (scrollIndex > m_firstScrollCtrlIndex)) ||
           ((scrollVector > 0) && (scrollIndex < (m_firstScrollCtrlIndex + m_visibleCount - 1)));
}


//
//  DESC: Move to the aligned stopping point, wiping the fractional scroll.
//        The low cap is last, since the high cap is negative when every
//        row is in view.
//
void CUIScrollBox::alignScrollPosition()
{
    if( (m_firstScrollCtrlIndex + m_visibleCount) > (int)m_scrollControlVec.size() )
        m_firstScrollCtrlIndex = (int)m_scrollControlVec.size() - m_visibleCount;

    if( m_firstScrollCtrlIndex < 0 )
        m_firstScrollCtrlIndex = 0;

    m_scrollCurPos = (float)(m_firstScrollCtrlIndex * m_controlHeight);
}


//
//  DESC: Set the first and last rows in view
//
void CUIScrollBox::setStartEndPos()
{
    const float pos = m_scrollCurPos / (float)m_controlHeight;

    // Push the ceiling so that the starting index is viewable
    m_firstScrollCtrlIndex = (int)(pos + 0.7f);

    m_visStartPos = std::max( (int)pos, 0 );
    m_visEndPos = std::min( m_visStartPos + m_visibleCount + 1, (int)m_scrollControlVec.size() );
}


//
//  DESC: Move the rows in view to the scroll position
//
void CUIScrollBox::repositionScrollControls()
{
    for( int i = m_visStartPos; i < m_visEndPos; ++i )
    {
        CPoint<float> pos( m_scrollControlVec[i]->getPos() );
        pos.y = m_defaultOffsetVec[i] + m_scrollCurPos;

        m_scrollControlVec[i]->setPos( pos );
    }
}


//
//  DESC: Deactivate the rows in view before the mouse scrolls them. Rows
//        out of view aren't updated, so one left active could be selected.
//
void CUIScrollBox::deactivateScrollControls()
{
    for( int i = m_visStartPos; i < m_visEndPos; ++i )
        m_scrollControlVec[i]->deactivateControl();

    m_activeScrollCtrl = NUIDefs::NO_ACTIVE_CONTROL;
}


//
//  DESC: Deactivate the slider and the rows in view
//
void CUIScrollBox::deactivateSubControl()
{
    CUISubControl::deactivateSubControl();

    for( int i = m_visStartPos; i < m_visEndPos; ++i )
        m_scrollControlVec[i]->deactivateControl();
}


//
//  DESC: Only deactivate the slider and the rows, never the box
//
void CUIScrollBox::deactivateControl()
{
    deactivateSubControl();
}


//
//  DESC: Reset the control. A scroll still running (such as Down held
//        while the menu closes, so its release never arrives) ends at its
//        aligned position, or it would keep going when the menu reopens.
//
void CUIScrollBox::reset( bool complete )
{
    CUISubControl::reset( complete );

    if( m_scrollVector != 0 )
    {
        setStartEndPos();
        alignScrollPosition();
        getSlider().setSliderPosValue( m_scrollCurPos );
        setStartEndPos();
        repositionScrollControls();
        m_scrollVector = 0;
    }
}


//
//  DESC: Set the alpha of the control and all its rows, so rows that
//        scroll into view have the menu's fade
//
void CUIScrollBox::setAlpha( float alpha )
{
    CUISubControl::setAlpha( alpha );

    for( auto & upCtrl : m_scrollControlVec )
        upCtrl->setAlpha( alpha );
}


//
//  DESC: Get this control, a sub control, or a row in view
//
CUIControl * CUIScrollBox::findControl( const std::string & name )
{
    CUIControl * pCtrl = CUISubControl::findControl( name );

    for( int i = m_visStartPos; (i < m_visEndPos) && (pCtrl == nullptr); ++i )
        pCtrl = m_scrollControlVec[i]->findControl( name );

    return pCtrl;
}

CUIControl * CUIScrollBox::findControl( const void * pVoid )
{
    CUIControl * pCtrl = CUISubControl::findControl( pVoid );

    for( int i = m_visStartPos; (i < m_visEndPos) && (pCtrl == nullptr); ++i )
        pCtrl = m_scrollControlVec[i]->findControl( pVoid );

    return pCtrl;
}


//
//  DESC: Get the control a select acts on
//
CUIControl * CUIScrollBox::getPtrToActiveControl()
{
    CUIControl * pResult = CUISubControl::getPtrToActiveControl();

    for( int i = m_visStartPos; (i < m_visEndPos) && (pResult == nullptr); ++i )
    {
        if( m_scrollControlVec[i]->getState() > EControlState::INACTIVE )
            pResult = m_scrollControlVec[i]->getPtrToActiveControl();
    }

    return pResult;
}


//
//  DESC: Number of rows
//
size_t CUIScrollBox::size() const
{
    return m_scrollControlVec.size();
}


//
//  DESC: Get a row by index. Null if out of range.
//
CUIControl * CUIScrollBox::getScrollBoxControl( size_t index ) const
{
    return (index < m_scrollControlVec.size()) ? m_scrollControlVec[index].get() : nullptr;
}
