
//
//  FILE:  sprite.cpp
//  DESC:  Sprite class
//

// Physical component dependency
#include <sprite/sprite.h>

// Game lib dependencies
#include <objectdata/iobjectdata.h>
#include <objectdata/objectdata2d.h>
#include <objectdata/objectdata3d.h>
#include <2d/visualcomponent2d.h>
#include <2d/visualcomponentfont.h>
#include <3d/visualcomponent3d.h>
#include <collision/collisioncomponent2d.h>
#include <physics/physicscomponent2d.h>
#include <physics/physicsworldmanager2d.h>
#include <common/camera.h>
#include <common/light.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/xmlParser.h>

//
//  DESC: Constructer
//
CSprite::CSprite( const iObjectData & objectData )
    : m_objectData( objectData ),
      m_pFontComponent( nullptr ),
      m_frameIndex( 0 )
{
    if( objectData.Is2D() )
    {
        const CObjectData2D & objectData2D = static_cast<const CObjectData2D &>(objectData);

        if( objectData2D.IsGenTypeFont() )
        {
            m_pFontComponent = new CVisualComponentFont( objectData2D );
            m_upVisualComponent.reset( m_pFontComponent );
        }
        else
        {
            m_upVisualComponent.reset( new CVisualComponent2d( objectData2D ) );
        }

        // Start with the object data's scale
        setScale( objectData2D.GetScale() );

        if( objectData2D.getCollisionData().isActive() )
            m_upCollisionComponent.reset( new CCollisionComponent2D( objectData2D.getCollisionData(), *this ) );
    }
    else if( objectData.Is3D() )
    {
        m_upVisualComponent.reset( new CVisualComponent3d( static_cast<const CObjectData3D &>(objectData) ) );
    }
}

//
//  DESC: destructer
//
CSprite::~CSprite()
{
}

//
//  DESC: Get the drawn size times the scale: a font sprite's string size,
//        otherwise its object data's size
//
CSize<float> CSprite::getSize() const
{
    CSize<float> size;

    if( m_pFontComponent != nullptr )
    {
        size = m_pFontComponent->getFontSize();
    }
    else if( m_objectData.Is2D() )
    {
        const CSize<int> & dataSize = static_cast<const CObjectData2D &>(m_objectData).getSize();
        size = CSize<float>( dataSize.w, dataSize.h );
    }
    else if( m_objectData.Is3D() )
    {
        const CSize<int> & dataSize = static_cast<const CObjectData3D &>(m_objectData).getSize();
        size = CSize<float>( dataSize.w, dataSize.h );
    }

    size.w *= m_scale.x;
    size.h *= m_scale.y;

    return size;
}

//
//  DESC: Set the active lights
//
void CSprite::setLights( const std::vector<CLight> & lights )
{
    m_upVisualComponent.get()->setLights( lights );
}

//
//  DESC: Set the frame: a sprite sheet glyph, otherwise a texture
//
void CSprite::setFrame( uint index )
{
    m_upVisualComponent->setFrame( index );
    m_frameIndex = index;
}


//
//  DESC: Set the frame from a frameIndex attribute, if there is one
//
void CSprite::loadFrameFromXML( const XMLNode & xmlNode )
{
    if( xmlNode.isAttributeSet( "frameIndex" ) )
    {
        const int index = NParseHelper::loadInt(
            xmlNode, "frameIndex", 0, 0, (int)getFrameCount() - 1, GetObjectData().GetName() );

        setFrame( (uint)index );
    }
}


//
//  DESC: Is this a font sprite (genType font)
//
bool CSprite::isFontSprite() const
{
    return (m_pFontComponent != nullptr);
}


//
//  DESC: Get the frame count and the current frame
//
uint CSprite::getFrameCount() const
{
    return m_upVisualComponent->getFrameCount();
}

uint CSprite::getCurrentFrame() const
{
    return m_frameIndex;
}


//
//  DESC: Set/Get the color
//
void CSprite::setColor( const CColor<float> & color )
{
    m_upVisualComponent->setColor( color );
}

void CSprite::setColor( float r, float g, float b, float a )
{
    m_upVisualComponent->setColor( CColor<float>( r, g, b, a ) );
}

const CColor<float> & CSprite::getColor() const
{
    return m_upVisualComponent->getColor();
}


//
//  DESC: Set the color back to the object data's color, or get that color
//
void CSprite::setDefaultColor()
{
    m_upVisualComponent->setColor( m_upVisualComponent->getDefaultColor() );
}

const CColor<float> & CSprite::getDefaultColor() const
{
    return m_upVisualComponent->getDefaultColor();
}


//
//  DESC: Set/Get the alpha. A value over 1.5 is 0-255. The alpha stops
//        at the object data's alpha unless allowToExceed.
//
void CSprite::setAlpha( float alpha, bool allowToExceed )
{
    if( alpha > 1.5f )
        alpha *= defs_RGB_TO_DEC;

    const float defaultAlpha = getDefaultAlpha();
    if( !allowToExceed && (alpha > defaultAlpha) )
        alpha = defaultAlpha;

    CColor<float> color = m_upVisualComponent->getColor();
    color.a = alpha;
    m_upVisualComponent->setColor( color );
}

float CSprite::getAlpha() const
{
    return m_upVisualComponent->getColor().a;
}


//
//  DESC: Set the alpha back to the object data's alpha, or get that alpha
//
void CSprite::setDefaultAlpha()
{
    setAlpha( getDefaultAlpha() );
}

float CSprite::getDefaultAlpha() const
{
    return m_upVisualComponent->getDefaultColor().a;
}


//
//  DESC: Load the scripts of a node's <scriptList>
//
void CSprite::loadScriptFromXML( const XMLNode & xmlNode, std::span<const std::string_view> fixedKeys )
{
    CObject::loadScriptFromXML(
        xmlNode,
        m_objectData.GetGroup(),
        NGenFunc::FormatString( "sprite %s, %s", m_objectData.GetName(), m_objectData.GetGroup() ),
        fixedKeys );
}

//
//  DESC: do the render
//
void CSprite::render( const CCamera & camera )
{
    if( isVisible() )
        m_upVisualComponent->render( m_matrix, camera );

}

//
//  DESC: Get the visual component
//
iVisualComponent * CSprite::GetVisualComponent()
{
    return m_upVisualComponent.get();

}

//
//  DESC: Get the collision component. Null when the object data has no <collision>.
//
CCollisionComponent2D * CSprite::getCollisionComponent()
{
    return m_upCollisionComponent.get();

}

const CCollisionComponent2D * CSprite::getCollisionComponent() const
{
    return m_upCollisionComponent.get();

}

//
//  DESC: Create the physics component when the 2D object data has a body,
//        in the world it names. The node creates the body.
//  RET: CPhysicsComponent2D * - the component, or null
//
CPhysicsComponent2D * CSprite::initPhysics()
{
    if( (m_upPhysicsComponent == nullptr) && m_objectData.Is2D() )
    {
        const CObjectPhysicsData2D & physicsData = static_cast<const CObjectData2D &>(m_objectData).getPhysicsData();

        if( physicsData.isActive() )
        {
            m_upPhysicsComponent = std::make_unique<CPhysicsComponent2D>(
                physicsData, CPhysicsWorldMgr2D::Instance().getWorld( physicsData.getWorld() ) );
        }
    }

    return m_upPhysicsComponent.get();
}

//
//  DESC: Get the physics component. Null until initPhysics(), or without a body.
//
CPhysicsComponent2D * CSprite::getPhysicsComponent()
{
    return m_upPhysicsComponent.get();
}

const CPhysicsComponent2D * CSprite::getPhysicsComponent() const
{
    return m_upPhysicsComponent.get();
}

//
//  DESC: Transform, then bring the collision shapes up to date
//
void CSprite::transform()
{
    CObject::transform();

    if( m_upCollisionComponent != nullptr )
        m_upCollisionComponent->transform( m_matrix, wasTranformed() );

}

void CSprite::transform( const CObject & object )
{
    CObject::transform( object );

    if( m_upCollisionComponent != nullptr )
        m_upCollisionComponent->transform( m_matrix, wasTranformed() );

}

//
//  DESC: Get the object data
//
const iObjectData & CSprite::GetObjectData() const
{
    return m_objectData;

}

//
//  DESC: Get the font component. Throws if this isn't a font sprite.
//
CVisualComponentFont & CSprite::getFontComponent() const
{
    if( m_pFontComponent == nullptr )
    {
        throw NExcept::CCriticalException("Sprite Error!",
            NGenFunc::FormatString("Font call on a sprite that isn't a font.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));
    }

    return *m_pFontComponent;
}

//
//  DESC: Load the font properties and optional fontString from a node's <font> child
//
void CSprite::loadFontPropFromXML( const XMLNode & xmlNode )
{
    getFontComponent().loadFontPropFromXML( xmlNode );
}

//
//  DESC: Set the font properties. The next createFontString() rebuilds.
//
void CSprite::setFontProperties( const CFontProperties & fontProp )
{
    getFontComponent().setFontProperties( fontProp );
}

//
//  DESC: Build the string's mesh. Does nothing when nothing changed.
//
void CSprite::createFontString( const std::string & fontString )
{
    getFontComponent().createFontString( fontString );
}

//
//  DESC: Get the displayed string and its size
//
const std::string & CSprite::getFontString() const
{
    return getFontComponent().getFontString();
}

const CSize<float> & CSprite::getFontSize() const
{
    return getFontComponent().getFontSize();
}
