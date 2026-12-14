
//
//  FILE:  ojectvisualdata2d.h
//  DESC:  Class containing the 2D object's visual data
//

#ifndef __object_visual_data_2d_h__
#define __object_visual_data_2d_h__

// Standard lib dependencies
#include <string>
#include <vector>

// Game lib dependencies
#include <common/size.h>
#include <common/color.h>
#include <common/rect.h>
#include <common/point.h>
#include <common/defs.h>
#include <common/scaledframe.h>
#include <utilities/xmlParser.h>
#include <softwareRender/renderdefs.h>
#include <vulkan/vulkandefs.h>

// Forward Declarations
class CTexture;
struct XMLNode;

class CObjectVisualData2D
{
public:

    // Constructor/Destructor
    CObjectVisualData2D();
    ~CObjectVisualData2D();

    // Load thes object data from node
    void loadFromXML( const XMLNode & objectNode );

    // Create the object from data
    void createFromData( const std::string & group, CSize<int> & rSize );

    // Get the gne type
    NDefs::EGenerationType getGenerationType() const;

    // Get the texture
    const CTexture * getTexture( uint index = 0 ) const;

    // Get the color
    const CColor<float> & getColor() const;

    // Get the vertex scale
    const CPoint<float> & getVertexScale() const;

    // Get the VBO
    float * getVBO() const;

    // Get the IBO
    uint * getIBO() const;

    // Get the vertex count
    int getVertexCount() const;

    // Get Index count
    int getIndexCount() const;

    // Get the frame count
    uint getFrameCount() const;

    // Get the shader function (nullptr = use default)
    FragmentShaderFunc getShader() const;

    // Get the 2D pipeline the <shader name> picks
    EPipeline2D getPipeline() const;

    // Get the stencil mode and reference value
    EStencilMode getStencilMode() const;
    uint8_t getStencilRef() const;

    // Get the VBO of a sprite sheet frame
    float * getFrameVBO( uint index ) const;

private:

    // Create a scaled frame VBO and IBO, with an optional .2dm mesh file
    void createScaledFrame( const std::string & group, const CSize<int> & textSize, const CSize<int> & glyphSize, const CSize<int> & size, const CRect<float> & uvOffset );

    // Load the verts and indexes of a .2dm mesh file
    void loadMeshFile( const CSize<int> & textSize, const CSize<int> & size, const CRect<float> & uvOffset, uint iboOffset, std::vector<CVertex> & rVertVec, std::vector<uint> & rIboVec ) const;

    // Loaded texture data
    std::vector<const CTexture *> m_textureVec;

    // VBO
    float * m_pVBO;

    // IBO
    uint * m_pIBO;

    // VBO/IBO generation type
    NDefs::EGenerationType m_genType;

    // Initial color of the object
    CColor<float> m_color;

    // texture file path vector
    std::vector<std::string> m_textureFileVec;

    // mesh file path
    std::string m_meshFile;

    // vertex count
    int m_vertexCount;

    // index count
    int m_indexCount;

    // Quad UV data
    CRect<float> m_uv;

    // The vertex scale of the object
    CPoint<float> m_vertexScale;

    // Scaled frame
    CScaledFrame m_scaledFrame;

    // Fragment shader function pointer (nullptr = use default built-in)
    FragmentShaderFunc m_shader;

    // The 2D pipeline the <shader name> picks
    EPipeline2D m_pipeline;

    // Sprite sheet XML file and the glyphs to use from it
    std::string m_spriteSheetFile;
    std::vector<std::string> m_glyphIDs;

    // One quad VBO per sprite sheet glyph
    std::vector<float *> m_frameVBOVec;

    // Stencil mode and reference value
    EStencilMode m_stencilMode;
    uint8_t m_stencilRef;
};

#endif
