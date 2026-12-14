
//
//  FILE:  visualcomponent2d.cpp
//  DESC:  Class for handling the visual part of the sprite
//

// Physical component dependency
#include <2d/visualcomponent2d.h>

// Game lib dependencies
#include <objectdata/objectdata2d.h>
#include <objectdata/objectvisualdata2d.h>
#include <common/quad2d.h>
#include <utilities/statcounter.h>
#include <vulkan/vulkanrender.h>
#include <common/camera.h>

//
//  DESC: Constructer
//
CVisualComponent2d::CVisualComponent2d( const CObjectData2D & objectData )
    : m_visualData( objectData.getVisualData() ),
      m_vertexBufSize( sizeof(CVertex) ),
      m_uvOffset( sizeof(CPoint<float>) ),
      m_pTexture( m_visualData.getTexture() ),
      m_color( m_visualData.getColor() ),
      m_pVBO( m_visualData.getVBO() ),
      m_pIBO( m_visualData.getIBO() ),
      m_vertexCount( m_visualData.getVertexCount() ),
      m_IndexCount( m_visualData.getIndexCount() )
{
}


//
//  DESC: destructer
//
CVisualComponent2d::~CVisualComponent2d()
{
}


//
//  DESC: do the render
//
void CVisualComponent2d::render( const CMatrix & modelMatrix, const CCamera & camera )
{
    // Fonts have no VBO yet
    if( m_pVBO != nullptr )
    {
        // Increment our stat counter to keep track of what is going on.
        CStatCounter::Instance().incDisplayCounter();

        // Calculate the final matrix: vertexScale * model * view * projection
        // The vertex scale sizes a unit quad to its pixel size; meshes built in pixels use 1
        CMatrix finalMatrix;
        finalMatrix.setScale( m_visualData.getVertexScale() );
        finalMatrix *= modelMatrix;
        finalMatrix.mergeMatrix( camera.getFinalMatrix() );

        CVulkanRender::Instance().render2D( finalMatrix, *this );
    }

}


//
//  DESC: Is this component active?
//
bool CVisualComponent2d::isActive()
{
    return (m_visualData.getGenerationType() != NDefs::EGT_NULL);

}


//
//  DESC: Set/Get the color
//
void CVisualComponent2d::setColor( const CColor<float> & color )
{
    m_color = color;

}

const CColor<float> & CVisualComponent2d::getColor() const
{
    return m_color;

}


//
//  DESC: Get the object data's color
//
const CColor<float> & CVisualComponent2d::getDefaultColor() const
{
    return m_visualData.getColor();
}


//
//  DESC: Set the texture ID from index
//
void CVisualComponent2d::setTexture( uint index )
{
    m_pTexture = m_visualData.getTexture( index );
}


//
//  DESC: Set the frame from index: a sprite sheet glyph, otherwise a texture
//
void CVisualComponent2d::setFrame( uint index )
{
    if( m_visualData.getGenerationType() == NDefs::EGT_SPRITE_SHEET )
        m_pVBO = m_visualData.getFrameVBO( index );
    else
        m_pTexture = m_visualData.getTexture( index );
}


//
//  DESC: Get the number of frames
//
uint CVisualComponent2d::getFrameCount() const
{
    return m_visualData.getFrameCount();
}


//
//  DESC: Get the texture
//
const CTexture * CVisualComponent2d::getTexture() const
{
    return m_pTexture;
}


//
//  DESC: Get the VBO
//
float * CVisualComponent2d::getVBO() const
{
    return m_pVBO;
}


//
//  DESC: Get the IBO
//
uint * CVisualComponent2d::getIBO() const
{
    return m_pIBO;
}


//
//  DESC: Get the vertex count
//
int CVisualComponent2d::getVertexCount() const
{
    return m_vertexCount;
}


//
//  DESC: Get the index count
//
int CVisualComponent2d::getIndexCount() const
{
    return m_IndexCount;
}



//
//  DESC: Get the blend mode
//
EBlendMode CVisualComponent2d::getBlendMode() const
{
    return m_visualData.getBlendMode();
}


//
//  DESC: Get the stencil mode and reference value
//
EStencilMode CVisualComponent2d::getStencilMode() const
{
    return m_visualData.getStencilMode();
}

uint8_t CVisualComponent2d::getStencilRef() const
{
    return m_visualData.getStencilRef();
}


//
//  DESC: Get the texture filter
//
ETextureFilter CVisualComponent2d::getTextureFilter() const
{
    return m_visualData.getTextureFilter();
}
