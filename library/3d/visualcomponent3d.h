
//
//  FILE:  visualcomponent3d.h
//  DESC:  Class for handling the visual part of the sprite
//

#ifndef __visual_component_3d_h__
#define __visual_component_3d_h__

// Standard lib dependencies
#include <string>

// Game lib dependencies
#include <common/ivisualcomponent.h>
#include <common/matrix.h>
#include <common/color.h>
#include <common/point.h>
#include <common/defs.h>
#include <vulkan/vulkandefs.h>

// Forward declaration(s)
class CTexture;
class CObjectData3D;
class CObjectVisualData3D;

class CVisualComponent3d : public iVisualComponent
{
public:

    // Constructor
    CVisualComponent3d( const CObjectData3D & objectData );

    // Destructor
    virtual ~CVisualComponent3d();

    // do the render
    void render( const CMatrix & modelMatrix, const CCamera & camera ) override;

    // Is this component active?
    bool isActive() override;

    // Set/Get the color
    void setColor( const CColor<float> & color ) override;
    const CColor<float> & getColor() const override;

    // Get the object data's color
    const CColor<float> & getDefaultColor() const override;

    // Set the texture from index
    void setTexture( uint index ) override;

    // Set the frame from index (3D frames are textures)
    void setFrame( uint index ) override { setTexture( index ); }

    // Get the number of frames (textures)
    uint getFrameCount() const override;

    // Get the texture
    const CTexture * getTexture() const;

    // Get the index count
    int getIndexCount() const;

    // Get the blend mode
    EBlendMode getBlendMode() const;

    // Get the texture filter
    ETextureFilter getTextureFilter() const;

    // Get the mesh's GPU copy
    uint32_t getMeshIndex() const;

    // Set the active lights
    void setLights( const std::vector<CLight> & lights );

    // Get the active lights
    const std::vector<CLight> * getLights() const;

private:

    // Reference to object visual data
    const CObjectVisualData3D & m_visualData;

    // Loaded texture data
    const CTexture * m_pTexture;

    // Color
    CColor<float> m_color;

    // Index count
    int m_IndexCount;

    // Active lights (nullptr = use renderer defaults)
    const std::vector<CLight> * m_pLights;
};

#endif
