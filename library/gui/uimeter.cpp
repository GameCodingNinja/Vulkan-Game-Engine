
//
//  FILE:  uimeter.cpp
//  DESC:  A meter that shows a whole number in its last font sprite and
//         counts ("bangs") up or down to a target over time
//

// Physical component dependency
#include <gui/uimeter.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/highresolutiontimer.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <cmath>
#include <cfloat>

//
//  DESC: Constructor
//
CUIMeter::CUIMeter( const std::string & group ) :
    CUIControl( group, EControlType::METER ),
    m_currentValue( 0 ),
    m_targetValue( 0 ),
    m_velocity( 0 ),
    m_terminalVelocity( 0 ),
    m_acceleration( 0 ),
    m_impulse( 0 ),
    m_direction( 1 ),
    m_fastBangTime( 0 ),
    m_bangUp( false ),
    m_displayedValue( 0 ),
    m_displayDirty( true ),
    m_pFontSprite( nullptr ),
    m_bangScaleAdjustment( 1, 1 ),
    m_scaleType( EScaleType::AXIS )
{
}


//
//  DESC: Destructor
//
CUIMeter::~CUIMeter()
{
}


//
//  DESC: Load the control. Throws on bad bang range or size data.
//  PARAM: const XMLNode & xmlNode - the control's node
//
void CUIMeter::loadFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadFromXML( xmlNode );

    const std::string context = getLoadContext();

    // The .ctrl file's last font sprite shows the value
    if( m_pFontSprite == nullptr )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A meter needs a .ctrl file with a font sprite to show its value (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    // Get the bang range info
    const XMLNode bangRangeNode = xmlNode.getChildNode( "bangRange" );
    if( !bangRangeNode.isEmpty() )
    {
        NParseHelper::checkAttributes( bangRangeNode, {"fastBangTime", "scaleType"}, context );

        // The fast bang divides by its time
        m_fastBangTime = NParseHelper::loadFloat( bangRangeNode, "fastBangTime", 0, 0, FLT_MAX, context );
        if( !(m_fastBangTime > 0) )
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "A meter <bangRange> needs a fastBangTime above 0 (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        // Set the scale type - How the font is scaled to fit within the meter
        if( bangRangeNode.isAttributeSet( "scaleType" ) )
        {
            const std::string scaleType = bangRangeNode.getAttribute( "scaleType" );
            if( scaleType == "accurate" )
                m_scaleType = EScaleType::ACCURATE;
            else if( scaleType != "axis" )
            {
                throw NExcept::CCriticalException( "Control Load Error!",
                    NGenFunc::FormatString( "Meter scaleType must be axis or accurate, not \"%s\" (%s).\n\n%s\nLine: %d",
                        scaleType, context, __FUNCTION__, __LINE__ ) );
            }
        }

        const int rangeCount = bangRangeNode.nChildNode( "range" );
        if( (rangeCount == 0) || (rangeCount != bangRangeNode.nChildNode()) )
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "A meter <bangRange> needs at least one <range> and no other nodes (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }

        m_bangRangeVec.reserve( rangeCount );

        for( int i = 0; i < rangeCount; ++i )
        {
            const XMLNode rangeNode = bangRangeNode.getChildNode( "range", i );
            NParseHelper::checkAttributes( rangeNode, {"target", "bangUpType", "velocity", "estimatedTime", "slowStartTime"}, context );

            SBangRange bangRange;

            if( rangeNode.isAttributeSet( "bangUpType" ) )
            {
                const std::string bangType = rangeNode.getAttribute( "bangUpType" );
                if( bangType == "linear" )
                    bangRange.bangType = EBangType::LINEAR;
                else if( bangType == "hybrid" )
                    bangRange.bangType = EBangType::HYBRID;
                else if( bangType != "rampUp" )
                {
                    throw NExcept::CCriticalException( "Control Load Error!",
                        NGenFunc::FormatString( "Meter bangUpType must be rampUp, linear, or hybrid, not \"%s\" (%s).\n\n%s\nLine: %d",
                            bangType, context, __FUNCTION__, __LINE__ ) );
                }
            }

            bangRange.target = NParseHelper::loadFloat( rangeNode, "target", 0, 0, FLT_MAX, context );
            bangRange.velocity = NParseHelper::loadFloat( rangeNode, "velocity", 0, 0, FLT_MAX, context );
            bangRange.slowStartTime = NParseHelper::loadFloat( rangeNode, "slowStartTime", 0, 0, FLT_MAX, context );

            // The bang ups divide by the estimated time
            bangRange.estimatedTime = NParseHelper::loadFloat( rangeNode, "estimatedTime", 0, 0, FLT_MAX, context );
            if( !(bangRange.estimatedTime > 0) )
            {
                throw NExcept::CCriticalException( "Control Load Error!",
                    NGenFunc::FormatString( "Meter <range> %d needs an estimatedTime above 0 (%s).\n\n%s\nLine: %d",
                        i, context, __FUNCTION__, __LINE__ ) );
            }

            m_bangRangeVec.push_back( bangRange );
        }
    }

    // Get the max size of the font string to fit within this meter.
    // As the string gets bigger, it's scaled to fit.
    const XMLNode sizeNode = xmlNode.getChildNode( "size" );
    if( !sizeNode.isEmpty() )
    {
        NParseHelper::checkAttributes( sizeNode, {"width", "height"}, context );

        m_maxFontStrSize.w = NParseHelper::loadFloat( sizeNode, "width", 0, 0, FLT_MAX, context );
        m_maxFontStrSize.h = NParseHelper::loadFloat( sizeNode, "height", 0, 0, FLT_MAX, context );

        if( !(m_maxFontStrSize.w > 0) || !(m_maxFontStrSize.h > 0) )
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "A meter <size> needs a width and height above 0 (%s).\n\n%s\nLine: %d",
                    context, __FUNCTION__, __LINE__ ) );
        }
    }
}


//
//  DESC: Load the .ctrl file's sprites and find the font sprite.
//        loadFromXML() throws if there isn't one.
//  PARAM: const XMLNode & xmlNode - the .ctrl file's node
//  NOTE: The last font sprite shows the value
//
void CUIMeter::loadControlFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadControlFromXML( xmlNode );

    if( !m_fontSpriteIndexVec.empty() )
    {
        m_pFontSprite = m_spriteVec[m_fontSpriteIndexVec.back()].get();
        m_fontScale = m_pFontSprite->getScale();
    }
}


//
//  DESC: Init the control and display the current value
//
void CUIMeter::init()
{
    CUIControl::init();

    m_displayDirty = true;
    displayValue();
}


//
//  DESC: Set the value without banging up. Stops a bang in progress.
//  PARAM: double amount - the value to show
//
void CUIMeter::setMeterValue( double amount )
{
    m_currentValue = m_targetValue = amount;
    m_bangUp = false;

    // Display the value in the meter at full size
    resetFitScale();
    m_displayDirty = true;
    displayValue();
}


//
//  DESC: Bang up or down to an amount. Throws without a <bangRange>.
//  PARAM: double amount - the target value
//  NOTE: An amount equal to the current value ends a bang in progress there
//
void CUIMeter::startBangUp( double amount )
{
    if( amount != m_currentValue )
    {
        m_targetValue = amount;
        m_bangUp = true;

        setBangRange();
    }
    else if( m_bangUp )
    {
        setMeterValue( amount );
    }
}


//
//  DESC: Add to the target and bang to it. Throws without a <bangRange>.
//  PARAM: double amount - the amount to add to the target
//
void CUIMeter::incBangUp( double amount )
{
    m_targetValue += amount;
    m_bangUp = true;

    setBangRange();
}


//
//  DESC: Pick the bang range for the distance to the target, and init it.
//        The first range whose target covers the distance is used, else the last.
//
void CUIMeter::setBangRange()
{
    if( !m_bangRangeVec.empty() )
    {
        const double distance = std::fabs( m_targetValue - m_currentValue );
        size_t index = 0;

        while( (index < (m_bangRangeVec.size() - 1)) && (distance > m_bangRangeVec[index].target) )
            ++index;

        initBangRange( m_bangRangeVec[index] );
    }
    else
    {
        m_bangUp = false;

        throw NExcept::CCriticalException( "Meter Error!",
            NGenFunc::FormatString( "A meter needs a <bangRange> to bang up (%s).\n\n%s\nLine: %d",
                getLoadContext(), __FUNCTION__, __LINE__ ) );
    }
}


//
//  DESC: Init the bang range. The speeds are magnitudes for either direction.
//  PARAM: const SBangRange & bangRange - the range to bang with
//
void CUIMeter::initBangRange( const SBangRange & bangRange )
{
    m_bangRange = bangRange;
    m_terminalVelocity = 0.0;
    m_acceleration = 0.0;
    m_impulse = 0.0;

    // The string is drawn at full size until it's fitted again
    resetFitScale();
    m_displayDirty = true;

    m_velocity = bangRange.velocity / 1000.0;

    const double range = m_targetValue - m_currentValue;
    const double distance = std::fabs( range );
    m_direction = (range < 0) ? -1.0 : 1.0;

    // Ramp up from start to finish
    if( bangRange.bangType == EBangType::RAMP_UP )
    {
        m_impulse = distance / (bangRange.estimatedTime * bangRange.estimatedTime * 1000.0);
        m_acceleration = m_impulse;
    }
    // Linear bang up from the start
    else if( bangRange.bangType == EBangType::LINEAR )
    {
        m_acceleration = distance / (bangRange.estimatedTime * 1000.0);
    }
    // Combination of ramp up and linear
    else if( bangRange.bangType == EBangType::HYBRID )
    {
        m_terminalVelocity = distance / (bangRange.estimatedTime * 1000.0);
        m_impulse = distance / (bangRange.estimatedTime * bangRange.estimatedTime * 500.0);
        m_acceleration = m_impulse;
    }

    // Set the timer to allow the bang-up to start off slowly
    m_startUpTimer.Set( bangRange.slowStartTime );

    // Prepare the start script function if one exists
    m_pFontSprite->prepare( "start" );
}


//
//  DESC: Speed up the bang so it ends within the fast bang time
//
void CUIMeter::fastBang()
{
    if( m_bangUp )
    {
        const double acceleration = std::fabs( m_targetValue - m_currentValue ) / m_fastBangTime;

        // Use the fast bang acceleration if the current one is less
        if( m_acceleration < acceleration )
            m_acceleration = acceleration;
    }
}


//
//  DESC: Count toward the target by the frame time
//
void CUIMeter::update()
{
    CUIControl::update();

    if( m_bangUp )
    {
        // Milliseconds since the last frame
        const double elapsedTime = CHighResTimer::Instance().GetElapsedTime();
        const bool slowStartDone = m_startUpTimer.Expired();

        m_currentValue += m_direction * m_velocity * elapsedTime;

        // Linear holds its start speed during the slow start
        if( slowStartDone || (m_bangRange.bangType != EBangType::LINEAR) )
            m_velocity += m_acceleration * elapsedTime;

        // Ramp up adds impulse after the slow start; hybrid stops at its terminal speed
        if( slowStartDone &&
            ((m_bangRange.bangType == EBangType::RAMP_UP) ||
             ((m_bangRange.bangType == EBangType::HYBRID) && (m_terminalVelocity > m_acceleration))) )
        {
            m_acceleration += m_impulse * elapsedTime;
        }

        // Check if the bang up has reached its target, counting either way
        if( (m_direction > 0) ? (m_currentValue >= m_targetValue) : (m_currentValue <= m_targetValue) )
        {
            m_currentValue = m_targetValue;
            m_bangUp = false;

            // Prepare the stop script function if one exists
            m_pFontSprite->prepare( "stop" );
        }

        displayValue();
    }
}


//
//  DESC: Show the current value if the shown whole number changed
//
void CUIMeter::displayValue()
{
    const int64_t value = (int64_t)m_currentValue;

    if( m_displayDirty || (value != m_displayedValue) )
    {
        m_displayedValue = value;
        m_displayDirty = false;

        m_pFontSprite->createFontString( std::to_string( value ) );

        // Without a max size, the font string isn't fitted
        if( !m_maxFontStrSize.isEmpty() )
        {
            const CSize<float> & size = m_pFontSprite->getFontSize();

            // Check if the font string size is greater than what is allowed
            if( (size.w > m_maxFontStrSize.w) || (size.h > m_maxFontStrSize.h) )
            {
                const float difW = m_maxFontStrSize.w / size.w;
                const float difH = m_maxFontStrSize.h / size.h;

                // Is the difference less than the last size change
                if( (difW < m_bangScaleAdjustment.w) || (difH < m_bangScaleAdjustment.h) )
                {
                    m_bangScaleAdjustment.set( difW, difH );

                    CPoint<float> scale( m_pFontSprite->getScale() );
                    if( difW < difH )
                    {
                        scale.x = m_fontScale.x * difW;

                        if( m_scaleType == EScaleType::ACCURATE )
                            scale.y = m_fontScale.y * difW;
                    }
                    else
                    {
                        scale.y = m_fontScale.y * difH;

                        if( m_scaleType == EScaleType::ACCURATE )
                            scale.x = m_fontScale.x * difH;
                    }

                    m_pFontSprite->setScale( scale );
                }
            }
        }
    }
}


//
//  DESC: Set the font sprite back to the scale it loaded with
//
void CUIMeter::resetFitScale()
{
    m_bangScaleAdjustment.set( 1, 1 );
    m_pFontSprite->setScale( m_fontScale );
}


//
//  DESC: Is the meter banging
//  RET: bool - true while counting toward the target
//
bool CUIMeter::isBanging() const
{
    return m_bangUp;
}


//
//  DESC: Set the meter to 0, run its clear script, and stop a bang in progress.
//        A clear script displays the meter itself.
//
void CUIMeter::clearMeter()
{
    m_currentValue = m_targetValue = 0;
    m_bangUp = false;
    resetFitScale();
    m_displayDirty = true;

    if( !m_pFontSprite->prepare( "clear" ) )
        displayValue();
}
