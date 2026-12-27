
//
//  FILE:  uiprogressbar.cpp
//  DESC:  A bar that fills by scaling one of its sprites, or a stencil
//         mask sprite that the sprite is drawn through
//

// Physical component dependency
#include <gui/uiprogressbar.h>

// Game lib dependencies
#include <sprite/sprite.h>
#include <objectdata/objectdatamanager.h>
#include <objectdata/objectdata2d.h>
#include <utilities/xmlParser.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>

// Standard lib dependencies
#include <algorithm>
#include <cfloat>

//
//  DESC: Constructor
//
CUIProgressBar::CUIProgressBar( const std::string & group ) :
    CUIControl( group, EControlType::PROGRESS_BAR ),
    m_curValue( 0 ),
    m_minValue( 0 ),
    m_maxValue( 100 ),
    m_spriteApplyIndex( 0 ),
    m_vertical( false ),
    m_horzAlignment( NDefs::EHA_HORZ_LEFT ),
    m_vertAlignment( NDefs::EVA_VERT_TOP )
{
}


//
//  DESC: Destructor
//
CUIProgressBar::~CUIProgressBar()
{
}


//
//  DESC: Load the control. Throws on a bad range or sprite index.
//
void CUIProgressBar::loadFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadFromXML( xmlNode );

    const std::string context = getLoadContext();

    const XMLNode rangeNode = xmlNode.getChildNode( "range" );
    if( !rangeNode.isEmpty() )
    {
        NParseHelper::checkAttributes( rangeNode, {"cur", "min", "max"}, context );

        m_curValue = NParseHelper::loadFloat( rangeNode, "cur", m_curValue, -FLT_MAX, FLT_MAX, context );
        m_minValue = NParseHelper::loadFloat( rangeNode, "min", m_minValue, -FLT_MAX, FLT_MAX, context );
        m_maxValue = NParseHelper::loadFloat( rangeNode, "max", m_maxValue, -FLT_MAX, FLT_MAX, context );
    }

    if( !(m_maxValue > m_minValue) )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A progress bar needs a max greater than its min (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    // Vulkan's spelling of the node name
    const XMLNode orientNode = xmlNode.getChildNode( "orentation" );
    if( !orientNode.isEmpty() )
    {
        NParseHelper::checkAttributes( orientNode, {"type", "alignment"}, context );

        const std::string type = orientNode.isAttributeSet( "type" ) ? orientNode.getAttribute( "type" ) : "horz";
        if( (type != "horz") && (type != "vert") )
        {
            throw NExcept::CCriticalException( "Control Load Error!",
                NGenFunc::FormatString( "Progress bar orentation type must be horz or vert, not \"%s\" (%s).\n\n%s\nLine: %d",
                    type, context, __FUNCTION__, __LINE__ ) );
        }

        m_vertical = (type == "vert");

        if( orientNode.isAttributeSet( "alignment" ) )
        {
            const std::string align = orientNode.getAttribute( "alignment" );
            bool valid = true;

            if( align == "center" )
            {
                m_horzAlignment = NDefs::EHA_HORZ_CENTER;
                m_vertAlignment = NDefs::EVA_VERT_CENTER;
            }
            else if( !m_vertical && (align == "left") )
                m_horzAlignment = NDefs::EHA_HORZ_LEFT;
            else if( !m_vertical && (align == "right") )
                m_horzAlignment = NDefs::EHA_HORZ_RIGHT;
            else if( m_vertical && (align == "top") )
                m_vertAlignment = NDefs::EVA_VERT_TOP;
            else if( m_vertical && (align == "bottom") )
                m_vertAlignment = NDefs::EVA_VERT_BOTTOM;
            else
                valid = false;

            if( !valid )
            {
                throw NExcept::CCriticalException( "Control Load Error!",
                    NGenFunc::FormatString( "Bad progress bar alignment \"%s\" for a %s bar (%s).\n\n%s\nLine: %d",
                        align, type, context, __FUNCTION__, __LINE__ ) );
            }
        }
    }

    // The sprites come from the .ctrl file
    if( m_spriteVec.empty() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A progress bar needs sprites from its .ctrl file (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    setSizePos();
}


//
//  DESC: Load the .ctrl file's sprites and stencil mask. Without a mask
//        object, the bar scales the sprite at spriteIndex.
//
void CUIProgressBar::loadControlFromXML( const XMLNode & xmlNode )
{
    CUIControl::loadControlFromXML( xmlNode );

    const std::string context = getLoadContext();

    const XMLNode maskNode = xmlNode.getChildNode( "stencilMask" );
    if( !maskNode.isEmpty() )
    {
        NParseHelper::checkAttributes( maskNode, {"objectName", "spriteIndex"}, context );
        m_spriteApplyIndex = (int)NParseHelper::loadFloat( maskNode, "spriteIndex", 0, 0, 1000, context );
    }

    if( (size_t)m_spriteApplyIndex >= m_spriteVec.size() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "Progress bar spriteIndex %d is out of range; it has %d sprites (%s).\n\n%s\nLine: %d",
                m_spriteApplyIndex, (int)m_spriteVec.size(), context, __FUNCTION__, __LINE__ ) );
    }

    const std::string objectName = (!maskNode.isEmpty() && maskNode.isAttributeSet( "objectName" )) ? maskNode.getAttribute( "objectName" ) : "";
    CSprite * pScaled = m_spriteVec[m_spriteApplyIndex].get();

    if( !objectName.empty() )
    {
        m_upStencilMaskSprite = std::make_unique<CSprite>( CObjectDataMgr::Instance().getData( getGroup(), objectName ) );
        m_upStencilMaskSprite->loadTransFromXML( maskNode );
        pScaled = m_upStencilMaskSprite.get();
    }

    if( !pScaled->GetObjectData().Is2D() )
    {
        throw NExcept::CCriticalException( "Control Load Error!",
            NGenFunc::FormatString( "A progress bar's scaled sprite must be 2D (%s).\n\n%s\nLine: %d",
                context, __FUNCTION__, __LINE__ ) );
    }

    const CSize<int> & size = static_cast<const CObjectData2D &>(pScaled->GetObjectData()).getSize();
    m_barSize = CSize<float>( size.w, size.h );
    m_barPos = pScaled->getPos();
    m_barScale = pScaled->getScale();
}


//
//  DESC: Transform the control and its mask
//
void CUIProgressBar::transform()
{
    CUIControl::transform();

    if( m_upStencilMaskSprite )
        m_upStencilMaskSprite->transform( *this );
}

void CUIProgressBar::transform( const CObject & object )
{
    CUIControl::transform( object );

    if( m_upStencilMaskSprite )
        m_upStencilMaskSprite->transform( *this );
}


//
//  DESC: Render the sprites, drawing the mask just before the sprite it masks
//
void CUIProgressBar::render( const CCamera & camera )
{
    if( m_upStencilMaskSprite )
    {
        for( size_t i = 0; i < m_spriteVec.size(); ++i )
        {
            if( (int)i == m_spriteApplyIndex )
                m_upStencilMaskSprite->render( camera );

            m_spriteVec[i]->render( camera );
        }
    }
    else
    {
        CUIControl::render( camera );
    }
}


//
//  DESC: Scale and place the fill sprite, or the mask, for the current value.
//        Y is up, so a top aligned bar moves its center up.
//
void CUIProgressBar::setSizePos()
{
    CPoint<float> scale( m_barScale );
    CPoint<float> pos( m_barPos );

    float scaler = (m_curValue - m_minValue) / (m_maxValue - m_minValue);
    if( scaler < 0.f )
        scaler = 0.f;
    else if( scaler > 1.f )
        scaler = 1.f;

    if( m_vertical )
    {
        scale.y *= scaler;
        const float offset = m_barSize.h * scaler;

        if( m_vertAlignment == NDefs::EVA_VERT_TOP )
            pos.y += (m_barSize.h - offset) / 2;
        else if( m_vertAlignment == NDefs::EVA_VERT_BOTTOM )
            pos.y -= (m_barSize.h - offset) / 2;
    }
    else
    {
        scale.x *= scaler;
        const float offset = m_barSize.w * scaler;

        if( m_horzAlignment == NDefs::EHA_HORZ_LEFT )
            pos.x -= (m_barSize.w - offset) / 2;
        else if( m_horzAlignment == NDefs::EHA_HORZ_RIGHT )
            pos.x += (m_barSize.w - offset) / 2;
    }

    CSprite & rSprite = m_upStencilMaskSprite ? *m_upStencilMaskSprite : *m_spriteVec[m_spriteApplyIndex];
    rSprite.setScale( scale );
    rSprite.setPos( pos );
}


//
//  DESC: Set/Get/Inc the current value. Values are kept within the min and
//        max, as in the JavaScript engine. The setters redraw the bar.
//
void CUIProgressBar::setProgressBarValue( float value )
{
    m_curValue = std::clamp( value, m_minValue, m_maxValue );
    setSizePos();
}

float CUIProgressBar::getProgressBarValue() const
{
    return m_curValue;
}

void CUIProgressBar::incProgressBarValue( float value )
{
    m_curValue = std::clamp( m_curValue + value, m_minValue, m_maxValue );
    setSizePos();
}


//
//  DESC: Set/Get the min and max values. A range that isn't positive keeps the old one.
//
void CUIProgressBar::setProgressBarMinValue( float value )
{
    if( m_maxValue > value )
    {
        m_minValue = value;
        m_curValue = std::clamp( m_curValue, m_minValue, m_maxValue );
        setSizePos();
    }
}

float CUIProgressBar::getProgressBarMinValue() const
{
    return m_minValue;
}

void CUIProgressBar::setProgressBarMaxValue( float value )
{
    if( value > m_minValue )
    {
        m_maxValue = value;
        m_curValue = std::clamp( m_curValue, m_minValue, m_maxValue );
        setSizePos();
    }
}

float CUIProgressBar::getProgressBarMaxValue() const
{
    return m_maxValue;
}
