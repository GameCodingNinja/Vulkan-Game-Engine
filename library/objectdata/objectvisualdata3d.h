
//
//  FILE:  objectvisualdata3d.h
//  DESC:  Class containing the 3D object's visual data
//

#ifndef __object_visual_data_3d_h__
#define __object_visual_data_3d_h__

// Standard lib dependencies
#include <string>
#include <vector>

// Game lib dependencies
#include <common/size.h>
#include <common/color.h>
#include <common/rect.h>
#include <common/point.h>
#include <common/defs.h>
#include <utilities/xmlParser.h>
#include <softwareRender/renderdefs.h>
#include <vulkan/vulkandefs.h>

// Forward Declarations
class CTexture;
struct XMLNode;

class CObjectVisualData3D
{
public:

    // Constructor/Destructor
    CObjectVisualData3D();
    ~CObjectVisualData3D();

    // Load thes object data from node
    void loadFromXML( const XMLNode & objectNode );

    // Create the object from data
    void createFromData( const std::string & group, CSize<int> & rSize );

    // Get the gne type
    NDefs::EGenerationType getGenerationType() const;

    // Get the texture
    const CTexture * getTexture( uint index = 0 ) const;

    // Get the number of textures
    uint getTextureCount() const;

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

    // Get the shader function (nullptr = use default)
    FragmentShaderFunc getShader() const;

    // Get the blend mode the <shader name> picks
    EBlendMode getBlendMode() const;

    // Get the mesh's GPU copy, from CVulkanRender::createMesh()
    uint32_t getMeshIndex() const;

    // Get the unique verts
    const std::vector<CPoint<float>*> & getUniqueVerts() const;

    // Get the vertex to unique position mapping
    const std::vector<uint> & getVertToUniqueVec() const;

private:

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

    // Fragment shader function pointer (nullptr = use default built-in)
    FragmentShaderFunc m_shader;

    // The blend mode the <shader name> picks
    EBlendMode m_blendMode;

    // The mesh's GPU copy, freed with the group
    uint32_t m_meshIndex;

    // Pointers to unique vertex positions within the VBO
    std::vector<CPoint<float>*> m_uniqueVerts;

    // Per-vertex mapping to unique position index
    std::vector<uint> m_vertToUniqueVec;
};

#endif
