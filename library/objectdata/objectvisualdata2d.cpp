
//
//  FILE:  ojectvisualdata2d.cpp
//  DESC:  Class containing the 3D object's visual data
//

// Physical component dependency
#include <objectdata/objectvisualdata2d.h>

// Game lib dependencies
#include <managers/texturemanager.h>
#include <managers/vertexbuffermanager.h>
#include <utilities/xmlparsehelper.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <common/defs.h>
#include <vulkan/vulkanrender.h>
#include <managers/spritesheetmanager.h>

// Standard lib dependencies
#include <cstring>

//
//  DESC: Constructer
//
CObjectVisualData2D::CObjectVisualData2D()
    : m_pVBO(nullptr),
      m_pIBO(nullptr),
      m_genType(NDefs::EGT_NULL),
      m_vertexCount(0),
      m_indexCount(0),
      m_uv(0,0,1,1),
      m_vertexScale(1,1,1),
      m_blendMode(EBlendMode::NO_BLEND),
      m_stencilMode(EStencilMode::OFF),
      m_stencilRef(0),
      m_textureFilter(ETextureFilter::NEAREST)
{
}


//
//  DESC: Destructer
//
CObjectVisualData2D::~CObjectVisualData2D()
{
    // NOTE: Nothing should ever be deleted here
}


//
//  DESC: Load the object data from node
//
void CObjectVisualData2D::loadFromXML( const XMLNode & objectNode )
{
    const XMLNode visualNode = objectNode.getChildNode( "visual" );

    if( !visualNode.isEmpty() )
    {
        // See if we have a texture list
        const XMLNode textureNode = visualNode.getChildNode("texture");
        if( !textureNode.isEmpty() )
        {
            // nearest or linear sampling; the default is nearest in 2D and linear in 3D
            if( textureNode.isAttributeSet("filter") )
                m_textureFilter = CVulkanRender::getTextureFilter( textureNode.getAttribute("filter") );

            // Clear any info from the default values
            m_textureFileVec.clear();

            if( textureNode.isAttributeSet("count") )
            {
                const uint count = std::atoi( textureNode.getAttribute( "count" ) );
                const std::string file( textureNode.getAttribute( "file" ) );

                m_textureFileVec.reserve( count );

                for( uint i = 0; i < count; ++i )
                    m_textureFileVec.push_back( NGenFunc::FormatString(file.c_str(), i) );
            }
            else if( textureNode.isAttributeSet("file") && (*textureNode.getAttribute( "file" ) != 0) )
            {
                m_textureFileVec.push_back( textureNode.getAttribute( "file" ) );
            }
        }

        // Get the mesh node
        const XMLNode meshNode = visualNode.getChildNode( "mesh" );
        if( !meshNode.isEmpty() )
        {
            if( meshNode.isAttributeSet("genType") )
            {
                std::string genTypeStr = meshNode.getAttribute( "genType" );

                if( genTypeStr == "quad" )
                    m_genType = NDefs::EGT_QUAD;

                else if( genTypeStr == "sprite_sheet" )
                    m_genType = NDefs::EGT_SPRITE_SHEET;

                else if( genTypeStr == "scaled_frame" )
                    m_genType = NDefs::EGT_SCALED_FRAME;

                else if( (genTypeStr == "file") || (genTypeStr == "mesh_file") )
                    m_genType = NDefs::EGT_MESH_FILE;

                else if( genTypeStr == "font" )
                    m_genType = NDefs::EGT_FONT;

                else if( genTypeStr == "null" )
                    m_genType = NDefs::EGT_NULL;
            }

            // Mesh file (Vulkan form)
            if( meshNode.isAttributeSet("file") )
                m_meshFile = meshNode.getAttribute( "file" );

            // Sprite sheet file and the glyphs to use from it
            const XMLNode spriteSheetNode = meshNode.getChildNode( "spriteSheet" );
            if( !spriteSheetNode.isEmpty() )
            {
                if( spriteSheetNode.isAttributeSet("file") )
                    m_spriteSheetFile = spriteSheetNode.getAttribute( "file" );

                // Glyphs listed here replace any inherited from the default
                const int glyphCount = spriteSheetNode.nChildNode( "glyph" );
                if( glyphCount > 0 )
                {
                    m_glyphIDs.clear();
                    for( int i = 0; i < glyphCount; ++i )
                        m_glyphIDs.push_back( spriteSheetNode.getChildNode( "glyph", i ).getAttribute( "id" ) );
                }
            }

            const XMLNode quadNode = meshNode.getChildNode( "quad" );
            if( !quadNode.isEmpty() )
            {
                m_uv.x1 = std::atof(quadNode.getAttribute( "uv.x1" ));
                m_uv.y1 = std::atof(quadNode.getAttribute( "uv.y1" ));
                m_uv.x2 = std::atof(quadNode.getAttribute( "uv.x2" ));
                m_uv.y2 = std::atof(quadNode.getAttribute( "uv.y2" ));
            }

            const XMLNode scaledFrameNode = meshNode.getChildNode( "scaledFrame" );
            if( !scaledFrameNode.isEmpty() )
            {
                m_scaledFrame.m_frame.w = std::atof(scaledFrameNode.getAttribute( "thicknessWidth" ));
                m_scaledFrame.m_frame.h = std::atof(scaledFrameNode.getAttribute( "thicknessHeight" ));

                if( scaledFrameNode.isAttributeSet("centerQuad") )
                    m_scaledFrame.m_centerQuad = (std::string(scaledFrameNode.getAttribute( "centerQuad" )) != "false");
            }

            const XMLNode fileNode = meshNode.getChildNode( "file" );
            if( !fileNode.isEmpty() )
            {
                m_meshFile = fileNode.getAttribute( "name" );
            }
        }

        // Check for color
        m_color = NParseHelper::loadColor( visualNode, m_color );

        // Check for a named shader
        const XMLNode shaderNode = visualNode.getChildNode("shader");
        if( !shaderNode.isEmpty() && shaderNode.isAttributeSet("name") )
        {
            m_blendMode = CVulkanRender::getBlendMode( shaderNode.getAttribute("name") );
        }

        // Check for a stencil state
        const XMLNode stencilNode = visualNode.getChildNode("stencil");
        if( !stencilNode.isEmpty() )
        {
            const std::string modeStr = stencilNode.isAttributeSet("mode") ? stencilNode.getAttribute("mode") : "";

            if( modeStr == "write" )
                m_stencilMode = EStencilMode::WRITE;

            else if( modeStr == "test_equal" )
                m_stencilMode = EStencilMode::TEST_EQUAL;

            else if( modeStr == "test_not_equal" )
                m_stencilMode = EStencilMode::TEST_NOT_EQUAL;

            else if( modeStr == "off" )
                m_stencilMode = EStencilMode::OFF;

            else
                throw NExcept::CCriticalException("Object Data Error!",
                    NGenFunc::FormatString("Unknown stencil mode (%s).\n\n%s\nLine: %d", modeStr.c_str(), __FUNCTION__, __LINE__));

            if( stencilNode.isAttributeSet("ref") )
                m_stencilRef = (uint8_t)std::atoi( stencilNode.getAttribute("ref") );
        }
    }

}


//
//  DESC: Create the object from data
//
void CObjectVisualData2D::createFromData( const std::string & group, CSize<int> & rSize )
{
    if( !m_textureFileVec.empty() )
    {
        for( size_t i = 0; i < m_textureFileVec.size(); ++i )
        {
            const CTexture & texture = CTextureMgr::Instance().load( group, m_textureFileVec[i] );
            m_textureVec.push_back( &texture );
        }

        // If the passed in size reference is empty, set it to the texture size
        if( rSize.isEmpty() )
            rSize = m_textureVec.back()->getSize();
    }

    if( m_genType == NDefs::EGT_QUAD )
    {
        uint indexData[] = {0, 1, 2, 0, 2, 3};

        std::string vboName = NGenFunc::FormatString("quad_%g_%g_%g_%g", m_uv.x1, m_uv.y1, m_uv.x2, m_uv.y2);

        m_pVBO = CVertBufMgr::Instance().createQuadVBO( group, vboName, m_uv );
        m_pIBO = CVertBufMgr::Instance().createIBO( group, "quad_0123", indexData, sizeof(indexData) );

        // For this generation type, the image size is the default scale
        m_vertexScale.x = rSize.w;
        m_vertexScale.y = rSize.h;

        // A quad has 4 verts
        m_vertexCount = 4;

        // A quad has 6 indexes
        m_indexCount = 6;
    }
    else if( m_genType == NDefs::EGT_SPRITE_SHEET )
    {
        if( m_spriteSheetFile.empty() || m_glyphIDs.empty() || m_textureVec.empty() )
            throw NExcept::CCriticalException("Object Data Error!",
                NGenFunc::FormatString("Sprite sheet needs a texture, a file and a glyph.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));

        const CSpriteSheet & rSpriteSheet = CSpriteSheetMgr::Instance().load( m_spriteSheetFile );
        uint indexData[] = {0, 1, 2, 0, 2, 3};

        // One quad VBO per glyph so changing the frame only swaps the VBO
        for( const auto & glyphId : m_glyphIDs )
        {
            const CRect<float> & glyphUV = rSpriteSheet.findGlyph( glyphId ).getUV();
            const CRect<float> uv( glyphUV.x1, glyphUV.y1, glyphUV.x1 + glyphUV.x2, glyphUV.y1 + glyphUV.y2 );

            std::string vboName = NGenFunc::FormatString("quad_%g_%g_%g_%g", uv.x1, uv.y1, uv.x2, uv.y2);
            m_frameVBOVec.push_back( CVertBufMgr::Instance().createQuadVBO( group, vboName, uv ) );
        }

        m_pVBO = m_frameVBOVec.front();
        m_pIBO = CVertBufMgr::Instance().createIBO( group, "quad_0123", indexData, sizeof(indexData) );

        // For this generation type, the first glyph's size is the default scale
        rSize = rSpriteSheet.findGlyph( m_glyphIDs.front() ).getSize();
        m_vertexScale.x = rSize.w;
        m_vertexScale.y = rSize.h;

        m_vertexCount = 4;
        m_indexCount = 6;
    }
    else if( m_genType == NDefs::EGT_SCALED_FRAME )
    {
        if( m_textureVec.empty() )
            throw NExcept::CCriticalException("Object Data Error!",
                NGenFunc::FormatString("Scaled frame needs a texture.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));

        const CSize<int> & textSize = m_textureVec.back()->getSize();

        // Make the frame from a glyph in a sprite sheet, or the whole texture
        if( !m_spriteSheetFile.empty() && !m_glyphIDs.empty() )
        {
            const CSpriteSheetGlyph & rGlyph = CSpriteSheetMgr::Instance().load( m_spriteSheetFile ).findGlyph( m_glyphIDs.back() );
            createScaledFrame( group, textSize, rGlyph.getSize(), rSize, rGlyph.getUV() );
        }
        else
        {
            createScaledFrame( group, textSize, textSize, rSize, CRect<float>() );
        }
    }

}


//
//  DESC: Create a scaled frame VBO and IBO, with an optional .2dm mesh file
//        whose verts are added after the 16 frame verts
//  PARAM: const std::string & group - VBO/IBO group
//         const CSize<int> & textSize - texture size
//         const CSize<int> & glyphSize - size of the frame image inside the texture
//         const CSize<int> & size - frame size
//         const CRect<float> & uvOffset - top left of the frame image (x1, y1) as fractions of the texture
//
void CObjectVisualData2D::createScaledFrame(
    const std::string & group, const CSize<int> & textSize, const CSize<int> & glyphSize, const CSize<int> & size, const CRect<float> & uvOffset )
{
    if( (m_scaledFrame.m_frame.w == 0) || (m_scaledFrame.m_frame.h == 0) )
        throw NExcept::CCriticalException("Object Data Error!",
            NGenFunc::FormatString("Scaled frame thickness not set.\n\n%s\nLine: %d", __FUNCTION__, __LINE__));

    // The 8 frame quads, then the center quad
    uint indexData[] = {0,1,2,     0,3,1,
                        2,4,5,     2,1,4,
                        1,6,4,     1,7,6,
                        7,8,6,     7,9,8,
                        10,9,7,    10,11,9,
                        12,11,10,  12,13,11,
                        14,10,3,   14,12,10,
                        15,3,0,    15,14,3,
                        3,7,1,     3,10,7};

    const int frameIndexCount( 6 * 8 );

    // The verts depend on all of these, so they all go in the name
    std::string vboName = NGenFunc::FormatString("scaled_frame_%d_%d_%d_%d_%d_%d_%d_%d_%g_%g",
        size.w, size.h, (int)m_scaledFrame.m_frame.w, (int)m_scaledFrame.m_frame.h,
        textSize.w, textSize.h, glyphSize.w, glyphSize.h, uvOffset.x1, uvOffset.y1 );

    if( m_meshFile.empty() )
    {
        m_pVBO = CVertBufMgr::Instance().createScaledFrame(
            group, vboName, m_scaledFrame, textSize, glyphSize, size, uvOffset, std::vector<CVertex>() );

        m_pIBO = CVertBufMgr::Instance().createIBO( group, "scaled_frame", indexData, sizeof(indexData) );

        // The center quad is the last 6 indexes and reuses the frame verts
        m_vertexCount = 16;
        m_indexCount = frameIndexCount;
        if( m_scaledFrame.m_centerQuad )
            m_indexCount += 6;
    }
    else
    {
        std::vector<uint> iboVec( indexData, indexData + frameIndexCount );
        if( m_scaledFrame.m_centerQuad )
            iboVec.insert( iboVec.end(), indexData + frameIndexCount, indexData + frameIndexCount + 6 );

        std::vector<CVertex> meshVertVec;
        loadMeshFile( textSize, size, uvOffset, 16, meshVertVec, iboVec );

        vboName += "_" + m_meshFile;
        m_pVBO = CVertBufMgr::Instance().createScaledFrame(
            group, vboName, m_scaledFrame, textSize, glyphSize, size, uvOffset, meshVertVec );

        std::string iboName = NGenFunc::FormatString("scaled_frame_%d_", (int)m_scaledFrame.m_centerQuad) + m_meshFile;
        m_pIBO = CVertBufMgr::Instance().createIBO( group, iboName, iboVec.data(), iboVec.size() * sizeof(uint) );

        m_vertexCount = 16 + meshVertVec.size();
        m_indexCount = iboVec.size();
    }
}


//
//  DESC: Load the verts and indexes of a .2dm mesh file. The file's coordinates
//        are pixels with 0,0 at the top left; this converts them to a center
//        aligned, Y up mesh.
//  PARAM: const CSize<int> & textSize - texture size
//         const CSize<int> & size - mesh size
//         const CRect<float> & uvOffset - top left of the image (x1, y1) as fractions of the texture
//         uint iboOffset - added to each index
//         std::vector<CVertex> & rVertVec - loaded verts
//         std::vector<uint> & rIboVec - loaded indexes are added to the end
//
void CObjectVisualData2D::loadMeshFile(
    const CSize<int> & textSize, const CSize<int> & size, const CRect<float> & uvOffset,
    uint iboOffset, std::vector<CVertex> & rVertVec, std::vector<uint> & rIboVec ) const
{
    // Odd sizes are offset by 0.5 to land on pixel centers, as in CVertBufMgr::createQuad()
    const float additionalOffsetX = (size.w % 2 != 0) ? 0.5f : 0.f;
    const float additionalOffsetY = (size.h % 2 != 0) ? 0.5f : 0.f;

    const XMLNode mainNode = NParseHelper::openFile( m_meshFile.c_str(), "mesh" );

    const XMLNode vboNode = mainNode.getChildNode( "vbo" );
    const int vertCount = vboNode.nChildNode( "vert" );
    rVertVec.reserve( vertCount );

    for( int i = 0; i < vertCount; ++i )
    {
        const XMLNode vertNode = vboNode.getChildNode( "vert", i );

        CVertex vert;
        vert.vert.x = -(size.w / 2.f) + std::atof( vertNode.getAttribute( "x" ) ) + additionalOffsetX;
        vert.vert.y = (size.h / 2.f) - std::atof( vertNode.getAttribute( "y" ) ) + additionalOffsetY;
        vert.uv.u = uvOffset.x1 + (std::atof( vertNode.getAttribute( "u" ) ) / textSize.w);
        vert.uv.v = uvOffset.y1 + (std::atof( vertNode.getAttribute( "v" ) ) / textSize.h);

        rVertVec.push_back( vert );
    }

    const XMLNode iboNode = mainNode.getChildNode( "ibo" );
    const int indexCount = iboNode.nChildNode( "i" );

    for( int i = 0; i < indexCount; ++i )
        rIboVec.push_back( iboOffset + std::atoi( iboNode.getChildNode( "i", i ).getText() ) );
}


//
//  DESC: Get the gne type
//
NDefs::EGenerationType CObjectVisualData2D::getGenerationType() const 
{
    return m_genType;
}


//
//  DESC: Get the texture ID
//
const CTexture * CObjectVisualData2D::getTexture( uint index ) const 
{
    if( m_textureVec.empty() )
        return nullptr;
    else
        return m_textureVec[index];
}


//
//  DESC: Get the color
//
const CColor<float> & CObjectVisualData2D::getColor() const 
{
    return m_color;
}


//
//  DESC: Get the VBO
//
float * CObjectVisualData2D::getVBO() const 
{
    return m_pVBO;
}


//
//  DESC: Get the IBO
//
uint * CObjectVisualData2D::getIBO() const 
{
    return m_pIBO;
}


//
//  DESC: Get the vertex count
//
int CObjectVisualData2D::getVertexCount() const 
{
    return m_vertexCount;
}


//
//  DESC: Get the index count
//
int CObjectVisualData2D::getIndexCount() const 
{
    return m_indexCount;
}


//
//  DESC: Get the frame count
//
uint CObjectVisualData2D::getFrameCount() const 
{
    uint count = m_textureVec.size();

    if( m_genType == NDefs::EGT_SPRITE_SHEET )
        count = m_frameVBOVec.size();

    return count;
}


//
//  DESC: Get the vertex scale
//
const CPoint<float> & CObjectVisualData2D::getVertexScale() const 
{
    return m_vertexScale;
}



//
//  DESC: Get the blend mode the <shader name> picks
//
EBlendMode CObjectVisualData2D::getBlendMode() const
{
    return m_blendMode;
}


//
//  DESC: Get the stencil mode and reference value
//
EStencilMode CObjectVisualData2D::getStencilMode() const
{
    return m_stencilMode;
}

uint8_t CObjectVisualData2D::getStencilRef() const
{
    return m_stencilRef;
}


//
//  DESC: Get the texture filter the <texture filter> picks
//
ETextureFilter CObjectVisualData2D::getTextureFilter() const
{
    return m_textureFilter;
}


//
//  DESC: Get the VBO of a sprite sheet frame
//  PARAM: uint index - frame (glyph) index
//
float * CObjectVisualData2D::getFrameVBO( uint index ) const
{
    return m_frameVBOVec[index];
}
