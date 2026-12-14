
//
//  FILE:  visualcomponent2d.h
//  DESC:  Class for handling the visual part of the sprite
//

#ifndef __visual_component_2d_h__
#define __visual_component_2d_h__

// Standard lib dependencies
#include <string>

// Game lib dependencies
#include <common/ivisualcomponent.h>
#include <common/matrix.h>
#include <common/color.h>
#include <common/point.h>
#include <common/defs.h>
#include <softwareRender/renderdefs.h>
#include <vulkan/vulkandefs.h>

// Forward declaration(s)
class CTexture;
class CObjectData2D;
class CObjectVisualData2D;

class CVisualComponent2d : public iVisualComponent
{
public:

    // Constructor
    CVisualComponent2d( const CObjectData2D & objectData );

    // Destructor
    virtual ~CVisualComponent2d();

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

    // Set the frame from index: a sprite sheet glyph, otherwise a texture
    void setFrame( uint index ) override;

    // Get the number of frames
    uint getFrameCount() const override;

    // Set/get the active lights (no-op for 2D)
    void setLights( const std::vector<CLight> & ) override {}
    const std::vector<CLight> * getLights() const override { return nullptr; }

    // Get the texture
    const CTexture * getTexture() const;

    // Get the VBO
    float * getVBO() const;

    // Get the IBO
    uint * getIBO() const;

    // Get the vertex count
    int getVertexCount() const;

    // Get the index count
    int getIndexCount() const;

    // Get the shader function
    FragmentShaderFunc getShader() const;

    // Get the 2D pipeline
    EPipeline2D getPipeline() const;

    // Get the stencil mode and reference value
    EStencilMode getStencilMode() const;
    uint8_t getStencilRef() const;

protected:

    // Reference to object visual data
    const CObjectVisualData2D & m_visualData;

    // offset variables
    const int m_vertexBufSize;
    const int m_uvOffset;

    // Loaded texture data
    const CTexture * m_pTexture;

    // Color
    CColor<float> m_color;

    // VBO
    float * m_pVBO;

    // IBO
    uint * m_pIBO;

    // Vertex count
    int m_vertexCount;

    // Index count
    int m_IndexCount;
};

#endif
