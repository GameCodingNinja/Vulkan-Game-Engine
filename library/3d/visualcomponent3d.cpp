
//
//  FILE:  visualcomponent3d.cpp
//  DESC:  Class for handling the visual part of the sprite
//

// Physical component dependency
#include <3d/visualcomponent3d.h>

// Game lib dependencies
#include <objectdata/objectdata3d.h>
#include <objectdata/objectvisualdata3d.h>
#include <common/quad2d.h>
#include <utilities/statcounter.h>
#include <vulkan/vulkanrender.h>
#include <common/camera.h>

//
//  DESC: Constructer
//
CVisualComponent3d::CVisualComponent3d( const CObjectData3D & objectData )
    : m_visualData( objectData.getVisualData() ),
      m_vertexBufSize( sizeof(CVertex) ),
      m_uvOffset( sizeof(CPoint<float>) ),
      m_pTexture( m_visualData.getTexture() ),
      m_color( m_visualData.getColor() ),
      m_pVBO( m_visualData.getVBO() ),
      m_pIBO( m_visualData.getIBO() ),
      m_vertexCount( m_visualData.getVertexCount() ),
      m_IndexCount( m_visualData.getIndexCount() ),
      m_uniqueVerts( m_visualData.getUniqueVerts() ),
      m_vertToUniqueVec( m_visualData.getVertToUniqueVec() ),
      m_pLights( nullptr )
{
}

//
//  DESC: destructer
//
CVisualComponent3d::~CVisualComponent3d()
{
}

//
//  DESC: do the render
//
void CVisualComponent3d::render( const CMatrix & modelMatrix, const CCamera & camera )
{
    if( isActive() )
    {
        // Increment our stat counter to keep track of what is going on.
        CStatCounter::Instance().incDisplayCounter();

        // MVP matrix: vertexScale * model * view * projection
        CMatrix mvpMatrix;
        mvpMatrix.setScale( m_visualData.getVertexScale() ); // Needed for 2d to pre-scale a 2d image to it's pixel size for a 3D quad
        mvpMatrix *= modelMatrix;
        mvpMatrix.mergeMatrix( camera.getFinalMatrix() );

        // World-space model matrix for normal transformation (no view/projection)
        CMatrix worldMatrix;
        worldMatrix.setScale( m_visualData.getVertexScale() ); // Needed for 2d to pre-scale a 2d image to it's pixel size for a 3D quad
        worldMatrix *= modelMatrix;

        CVulkanRender::Instance().render3D( mvpMatrix, worldMatrix, camera, *this );
    }
}

//
//  DESC: Is this component active?
//
bool CVisualComponent3d::isActive()
{
    return (m_visualData.getGenerationType() != NDefs::EGT_NULL);
}

//
//  DESC: Set/Get the color
//
void CVisualComponent3d::setColor( const CColor<float> & color )
{
    m_color = color;
}

const CColor<float> & CVisualComponent3d::getColor() const
{
    return m_color;
}


//
//  DESC: Get the object data's color
//
const CColor<float> & CVisualComponent3d::getDefaultColor() const
{
    return m_visualData.getColor();
}


//
//  DESC: Get the number of frames (textures)
//
uint CVisualComponent3d::getFrameCount() const
{
    return m_visualData.getTextureCount();
}

//
//  DESC: Set the texture ID from index
//
void CVisualComponent3d::setTexture( uint index )
{
    m_pTexture = m_visualData.getTexture( index );
}


//
//  DESC: Get the texture
//
const CTexture * CVisualComponent3d::getTexture() const
{
    return m_pTexture;
}


//
//  DESC: Get the VBO
//
float * CVisualComponent3d::getVBO() const
{
    return m_pVBO;
}


//
//  DESC: Get the IBO
//
uint * CVisualComponent3d::getIBO() const
{
    return m_pIBO;
}


//
//  DESC: Get the vertex count
//
int CVisualComponent3d::getVertexCount() const
{
    return m_vertexCount;
}


//
//  DESC: Get the index count
//
int CVisualComponent3d::getIndexCount() const
{
    return m_IndexCount;
}


//
//  DESC: Get the unique verts
//
const std::vector<CPoint<float>*> & CVisualComponent3d::getUniqueVerts() const
{
    return m_uniqueVerts;
}


//
//  DESC: Get the vertex to unique position mapping
//
const std::vector<uint> & CVisualComponent3d::getVertToUniqueVec() const
{
    return m_vertToUniqueVec;
}


//
//  DESC: Get the shader function
//
FragmentShaderFunc CVisualComponent3d::getShader() const
{
    return m_visualData.getShader();
}


//
//  DESC: Get the blend mode
//
EBlendMode CVisualComponent3d::getBlendMode() const
{
    return m_visualData.getBlendMode();
}


//
//  DESC: Get the mesh's GPU copy
//
uint32_t CVisualComponent3d::getMeshIndex() const
{
    return m_visualData.getMeshIndex();
}


//
//  DESC: Set the active lights
//
void CVisualComponent3d::setLights( const std::vector<CLight> & lights )
{
    m_pLights = &lights;
}


//
//  DESC: Get the active lights
//
const std::vector<CLight> * CVisualComponent3d::getLights() const
{
    return m_pLights;
}
