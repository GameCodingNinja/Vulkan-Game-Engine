
//
//  FILE:  ivisualcomponent.h
//  DESC:  iVisualComponent Interface
//

#ifndef __ivisual_component_h__
#define __ivisual_component_h__

// Game lib dependencies
#include <common/color.h>
#include <common/defs.h>
#include <vector>

// Forward declaration(s)
class CMatrix;
class CCamera;
class CLight;

class iVisualComponent
{
public:

    // Constructor
    iVisualComponent(){}

    // Destructor
    virtual ~iVisualComponent(){}

    // do the render
    virtual void render( const CMatrix & modelMatrix, const CCamera & camera ) = 0;

    // Is this component active?
    virtual bool isActive() = 0;

    // Set/Get the color
    virtual void setColor( const CColor<float> & color ) = 0;
    virtual const CColor<float> & getColor() const = 0;

    // Get the object data's color
    virtual const CColor<float> & getDefaultColor() const = 0;

    // Set the texture from index
    virtual void setTexture( uint index ) = 0;

    // Set the frame from index: a sprite sheet glyph, otherwise a texture
    virtual void setFrame( uint index ) = 0;

    // Get the number of frames
    virtual uint getFrameCount() const = 0;

    // Set/get the active lights
    virtual void setLights( const std::vector<CLight> & lights ) {};
    virtual const std::vector<CLight> * getLights() const { return nullptr; };
};

#endif
