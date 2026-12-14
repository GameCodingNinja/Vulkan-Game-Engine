
//
//  FILE:  sprite.h
//  DESC:  Sprite class
//

#ifndef __sprite_h__
#define __sprite_h__

// Physical component dependency
#include <common/object.h>

// Game lib dependencies
#include <objectdata/iobjectdata.h>
#include <common/size.h>
#include <common/color.h>

// Standard lib dependencies
#include <memory>
#include <vector>
#include <span>
#include <string_view>

// Forward declaration(s)
class CMatrix;
class CCamera;
class CLight;
class iVisualComponent;
class CVisualComponentFont;
class CFontProperties;
class CCollisionComponent2D;
class CPhysicsComponent2D;
struct XMLNode;

class CSprite : public CObject
{
public:

    // Constructor
    CSprite( const iObjectData & objectData );

    // Destructor
    virtual ~CSprite();

    CSprite(const CSprite&) = delete;
    CSprite& operator=(const CSprite&) = delete;

    // Get the object data
    const iObjectData & GetObjectData() const;

    // Get the visual component
    iVisualComponent * GetVisualComponent();

    // Get the collision component. Null when the object data has no <collision>.
    CCollisionComponent2D * getCollisionComponent();
    const CCollisionComponent2D * getCollisionComponent() const;

    // Create the physics component when the 2D object data has a body, in
    // the world it names (which must be loaded). The node creates the body.
    // Returns the component, or null.
    CPhysicsComponent2D * initPhysics();

    // Get the physics component. Null until initPhysics(), or without a body.
    CPhysicsComponent2D * getPhysicsComponent();
    const CPhysicsComponent2D * getPhysicsComponent() const;

    // Transform, then bring the collision shapes up to date
    void transform() override;
    void transform( const CObject & object ) override;

    // Get the drawn size times the scale: a font sprite's string size,
    // otherwise its object data's size
    CSize<float> getSize() const;

    // Set the active lights
    void setLights( const std::vector<CLight> & lights );

    // Set the frame: a sprite sheet glyph, otherwise a texture
    void setFrame( uint index );

    // Get the frame count and the current frame
    uint getFrameCount() const;
    uint getCurrentFrame() const;

    // Set/Get the color
    void setColor( const CColor<float> & color );
    void setColor( float r, float g, float b, float a );
    const CColor<float> & getColor() const;

    // Set the color back to the object data's color, or get that color
    void setDefaultColor();
    const CColor<float> & getDefaultColor() const;

    // Set/Get the alpha. A value over 1.5 is 0-255. The alpha stops at the
    // object data's alpha unless allowToExceed.
    void setAlpha( float alpha, bool allowToExceed = false );
    float getAlpha() const;

    // Set the alpha back to the object data's alpha, or get that alpha
    void setDefaultAlpha();
    float getDefaultAlpha() const;

    // Load the scripts of a node's <scriptList>. Fixed keys take the index of
    // their position, for prepare( index ). The default group is the object data's.
    // The other script calls are CObject's.
    void loadScriptFromXML( const XMLNode & xmlNode, std::span<const std::string_view> fixedKeys = {} );

    // Set the frame from a frameIndex attribute, if there is one. Throws when
    // it isn't a whole number below the frame count.
    void loadFrameFromXML( const XMLNode & xmlNode );

    // do the render
    void render( const CCamera & camera );

    // Is this a font sprite (genType font)
    bool isFontSprite() const;

    // Font sprites only (genType font). These throw for other sprites.
    // Load the font properties and optional fontString from a node's <font> child
    void loadFontPropFromXML( const XMLNode & xmlNode );

    // Set the font properties. The next createFontString() rebuilds.
    void setFontProperties( const CFontProperties & fontProp );

    // Build the string's mesh. Does nothing when nothing changed. A '\n' starts a new line.
    void createFontString( const std::string & fontString );

    // Get the displayed string and its size
    const std::string & getFontString() const;
    const CSize<float> & getFontSize() const;

private:

    // Get the font component. Throws if this isn't a font sprite.
    CVisualComponentFont & getFontComponent() const;

    // The object data
    const iObjectData & m_objectData;

    // The visual part of the sprite
    std::unique_ptr<iVisualComponent> m_upVisualComponent;

    // The visual component when this is a font sprite, otherwise null
    CVisualComponentFont * m_pFontComponent;

    // The collision part of the sprite, or null
    std::unique_ptr<CCollisionComponent2D> m_upCollisionComponent;

    // The physics part of the sprite, or null
    std::unique_ptr<CPhysicsComponent2D> m_upPhysicsComponent;

    // The current frame
    uint m_frameIndex;

    // The projection matrix
    const CMatrix m_projectionMatrix;

};

#endif
