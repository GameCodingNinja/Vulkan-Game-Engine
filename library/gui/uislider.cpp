
//
//  FILE:  uislider.cpp
//  DESC:  A slider: its first sub control is the button that moves
//         along the track. A vertical slider's minimum is at the top.
//

// Physical component dependency
#include <gui/uislider.h>

// Game lib dependencies
#include <gui/menumanager.h>
#include <gui/messagecracker.h>
#include <managers/actionmanager.h>
#include <common/camera.h>
#include <system/event.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cfloat>

namespace
{
    //
    //  DESC: Check that a label format has exactly one conversion, %d or %i
    //        for an int, or %f, %e, or %g for a float, with optional flags,
    //        width, and precision. %% is a literal percent sign.
    //
    bool isLabelFormatValid( const std::string & format, bool asInt )
    {
        int conversions = 0;
        bool valid = true;

        for( size_t i = 0; (i < format.size()) && valid; ++i )
        {
            if( format[i] == '%' )
            {
                ++i;
                if( (i < format.size()) && (format[i] != '%') )
                {
                    while( (i < format.size()) && (std::strchr( "-+ #0", format[i] ) != nullptr) )
                        ++i;

                    while( (i < format.size()) && std::isdigit( (unsigned char)format[i] ) )
                        ++i;

                    if( (i < format.size()) && (format[i] == '.') )
                    {
                        ++i;
                        while( (i < format.size()) && std::isdigit( (unsigned char)format[i] ) )
                            ++i;
                    }

                    const char conversion = (i < format.size()) ? format[i] : 0;
                    valid = (conversion != 0) &&
                            (std::strchr( asInt ? "di" : "feEgG", conversion ) != nullptr);
                    ++conversions;
                }
                else
                {
                    valid = (i < format.size());
                }
            }
        }

        return valid && (conversions == 1);
    }
}


//
//  DESC: Constructor
//
CUISlider::CUISlider( const std::string & group ) :
    CUISubControl( group, EControlType::SLIDER ),
    m_travelDistPixels( 0 ),
    m_vertical( false ),
    m_minValue( 0 ),
    m_maxValue( 0 ),
    m_curValue( 0 ),
    m_incValue( 0 ),
    m_displayValueAsInt( false ),
    m_shownValue( 0 ),
    m_labelShown( false ),
    m_pressType( NDefs::EAP_IDLE )
{
}


//
//  DESC: Load the control. Throws on a bad range, travel distance, or label format.
//
void CUISlider::loadFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadFromXML( xmlNode );

    const std::string context = getLoadContext();

    // A slider without a range in its data, such as a scroll box's, gets it from code
    bool rangeInData = false;

    const XMLNode settingsNode = xmlNode.getChildNode( "settings" );
    if( !settingsNode.isEmpty() )
    {
        rangeInData = settingsNode.isAttributeSet( "minValue" ) || settingsNode.isAttributeSet( "maxValue" );

        NParseHelper::checkAttributes( settingsNode, {"orientation", "minValue", "maxValue", "incValue", "defValue", "displayValueAsInt"}, context );

        if( settingsNode.isAttributeSet( "orientation" ) )
        {
            const std::string orientation = settingsNode.getAttribute( "orientation" );
            if( (orientation != "HORZ") && (orientation != "VERT") )
            {
                throw NExcept::CCriticalException( "Control Load Error!",
                    NGenFunc::FormatString( "Slider orientation must be HORZ or VERT, not \"%s\" (%s).\n\n%s\nLine: %d",
                        orientation, context, __FUNCTION__, __LINE__ ) );
            }

            m_vertical = (orientation == "VERT");
        }

        m_minValue = NParseHelper::loadFloat( settingsNode, "minValue", m_minValue, -FLT_MAX, FLT_MAX, context );
        m_maxValue = NParseHelper::loadFloat( settingsNode, "maxValue", m_maxValue, -FLT_MAX, FLT_MAX, context );
        m_incValue = NParseHelper::loadFloat( settingsNode, "incValue", m_incValue, -FLT_MAX, FLT_MAX, context );
        m_curValue = NParseHelper::loadFloat( settingsNode, "defValue", m_curValue, -FLT_MAX, FLT_MAX, context );
        m_displayValueAsInt = NParseHelper::loadBool( settingsNode, "displayValueAsInt", false, context );
    }

    if( rangeInData && !(m_maxValue > m_minValue) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A slider needs a maxValue greater than its minValue (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    // The last string is the label format, such as "Volume: %d%%"
    if( !m_stringVec.empty() && !isLabelFormatValid( m_stringVec.back(), m_displayValueAsInt ) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A slider label needs exactly one %s conversion, and %%%% for a percent sign, not \"%s\" (%s).\n\n%s\nLine: %d",
                m_displayValueAsInt ? "%d" : "%f", m_stringVec.back(), context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Load the .ctrl file. Throws without the button.
//
void CUISlider::loadControlFromXML( const XMLNode & xmlNode )
{
    CUISubControl::loadControlFromXML( xmlNode );

    const std::string context = getLoadContext();

    if( m_subControlVec.empty() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A slider needs its button as its first sub control (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    // The button's position is the center of the track
    m_defaultPos = getSubControl()->getPos();

    const XMLNode settingsNode = xmlNode.getChildNode( "settings" );
    if( !settingsNode.isEmpty() )
        m_travelDistPixels = NParseHelper::loadFloat( settingsNode, "maxTravelDistPixels", 0, 0, FLT_MAX, context );

    if( !(m_travelDistPixels > 0) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A slider needs a maxTravelDistPixels greater than 0 in its <settings> (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Init the control and its sub controls, then place the button
//
void CUISlider::init()
{
    CUISubControl::init();

    updateSlider();
}


//
//  DESC: Handle action and scroll events
//
void CUISlider::onLeftAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handleSliderChange( -m_incValue, true );
    else if( rEvent.user.code == NDefs::EAP_UP )
        prepareControlScript( EControlState::EXECUTE );
}

void CUISlider::onRightAction( const CEvent & rEvent )
{
    if( isPress( rEvent ) )
        handleSliderChange( m_incValue, true );
    else if( rEvent.user.code == NDefs::EAP_UP )
        prepareControlScript( EControlState::EXECUTE );
}

void CUISlider::onLeftScroll( const CEvent & rEvent )
{
    handleSliderChange( -m_incValue );
}

void CUISlider::onRightScroll( const CEvent & rEvent )
{
    handleSliderChange( m_incValue );
}


//
//  DESC: Move the slider by a world distance, converted to the control's units.
//        A vertical slider's value grows downward.
//
void CUISlider::moveByWorldDist( const CPoint<float> & dist )
{
    const CPoint<float> scale = getMatrix().getScale();

    if( m_vertical )
        incSliderMovePos( -dist.y / scale.y );
    else
        incSliderMovePos( dist.x / scale.x );
}


//
//  DESC: Handle the mouse move, dragging the button while the mouse holds it
//
bool CUISlider::onMouseMove( const CEvent & rEvent )
{
    const bool result = CUISubControl::onMouseMove( rEvent );

    if( isActive() && (m_pressType == NDefs::EAP_DOWN) )
    {
        // Not every window system sends the relative motion, so use the action manager's
        CCamera & rCamera = CMenuMgr::Instance().getCamera();
        const CPoint<float> & rel = CActionMgr::Instance().getMouseRelativePos();
        const CPoint<float> from = rCamera.toOrthoCoord( CPoint<float>( rEvent.motion.x - rel.x, rEvent.motion.y - rel.y ) );
        const CPoint<float> to = rCamera.toOrthoCoord( CPoint<float>( rEvent.motion.x, rEvent.motion.y ) );

        moveByWorldDist( to - from );

        prepareControlScript( EControlState::CHANGE );
    }

    return result;
}


//
//  DESC: Handle the select action. A mouse press on the track jumps the
//        button there and holds it for dragging.
//
bool CUISlider::handleSelectAction( const CSelectMsgCracker & msgCracker )
{
    const bool result = isActive() && msgCracker.isDeviceMouse() && isPointInControl( msgCracker.getPos() );

    if( result && (msgCracker.getPressType() == getMouseSelectType()) )
    {
        m_pressType = msgCracker.getPressType();

        if( msgCracker.isPressDown() )
        {
            CCamera & rCamera = CMenuMgr::Instance().getCamera();
            const CPoint<float> mousePos = rCamera.toOrthoCoord( msgCracker.getPos() ) - rCamera.getPos();

            moveByWorldDist( mousePos - getSubControl()->getCollisionPos() );

            prepareControlScript( EControlState::SELECT );
        }
    }
    else if( msgCracker.getPressType() != getMouseSelectType() )
    {
        // A mouse release after a drag executes the slider, as in JavaScript
        if( m_pressType == NDefs::EAP_DOWN )
            prepareControlScript( EControlState::EXECUTE );

        m_pressType = NDefs::EAP_IDLE;
    }

    return result;
}


//
//  DESC: Deactivate the control, ending a drag whose release may not come
//
void CUISlider::deactivateControl()
{
    CUISubControl::deactivateControl();

    if( m_pressType == NDefs::EAP_DOWN )
        prepareControlScript( EControlState::EXECUTE );

    m_pressType = NDefs::EAP_IDLE;
}


//
//  DESC: Reset the control, ending a drag whose release won't come
//
void CUISlider::reset( bool complete )
{
    CUISubControl::reset( complete );

    if( m_pressType == NDefs::EAP_DOWN )
        prepareControlScript( EControlState::EXECUTE );

    m_pressType = NDefs::EAP_IDLE;
}


//
//  DESC: Step the slider and blink the button
//
void CUISlider::handleSliderChange( float value, bool prepareOnSelect )
{
    if( isActive() )
    {
        NGenFunc::DispatchEvent( NMenuEvent::CONTROL_STATE_CHANGE, static_cast<int>(EControlState::SELECT), getSubControl() );

        m_curValue += value;
        updateSlider();

        if( prepareOnSelect )
            prepareControlScript( EControlState::SELECT );
    }
}


//
//  DESC: Set the slider min and max values
//
void CUISlider::setSliderMinValue( float value )
{
    m_minValue = value;
}

void CUISlider::setSliderMaxValue( float value )
{
    m_maxValue = value;
}


//
//  DESC: Get/Set the slider value
//
void CUISlider::setSliderPosValue( float value )
{
    m_curValue = value;

    updateSlider();
}

float CUISlider::getSliderPosValue() const
{
    return m_curValue;
}


//
//  DESC: Move the slider by a distance along its track, in the control's units
//
float CUISlider::incSliderMovePos( float value )
{
    m_curValue += value * ((m_maxValue - m_minValue) / m_travelDistPixels);

    updateSlider();

    return m_curValue;
}


//
//  DESC: Cap the value, place the button, and update the label
//
void CUISlider::updateSlider()
{
    if( m_curValue < m_minValue )
        m_curValue = m_minValue;
    else if( m_curValue > m_maxValue )
        m_curValue = m_maxValue;

    setSliderPos();

    // Format the label only when the value it shows changes
    if( !m_stringVec.empty() )
    {
        const float shownValue = m_displayValueAsInt ? (float)(int)m_curValue : m_curValue;
        if( !m_labelShown || (shownValue != m_shownValue) )
        {
            char label[128];
            if( m_displayValueAsInt )
                std::snprintf( label, sizeof(label), m_stringVec.back().c_str(), (int)m_curValue );
            else
                std::snprintf( label, sizeof(label), m_stringVec.back().c_str(), (double)m_curValue );

            createFontString( std::string( label ) );

            m_shownValue = shownValue;
            m_labelShown = true;
        }
    }
}


//
//  DESC: Place the button for the value
//
void CUISlider::setSliderPos()
{
    if( (m_maxValue > m_minValue) && !m_subControlVec.empty() )
    {
        const float startPos = -(m_travelDistPixels / 2);
        const float pixelsPerValue = m_travelDistPixels / (m_maxValue - m_minValue);
        const float pos = startPos + (pixelsPerValue * (m_curValue - m_minValue));

        if( m_vertical )
            getSubControl()->setPos( m_defaultPos + CPoint<float>( 0, -pos, 0 ) );
        else
            getSubControl()->setPos( m_defaultPos + CPoint<float>( pos, 0, 0 ) );
    }
}


//
//  DESC: Is the mouse holding the slider
//
bool CUISlider::isSliderMouseDown() const
{
    return (m_pressType == NDefs::EAP_DOWN);
}
