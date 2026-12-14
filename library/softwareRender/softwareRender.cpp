
//
//  FILE:  softwareRender.cpp
//  DESC:  Software Rendering device
//

// Physical component dependency
#include <softwareRender/softwareRender.h>

// Standard lib dependencies
#include <cstring>
#include <algorithm>
#include <cmath>
#include <emmintrin.h>

// Game lib dependencies
#include <common/matrix.h>
#include <utilities/threadpool.h>
#include <utilities/genfunc.h>
#include <utilities/exceptionhandling.h>
#include <common/texture.h>
#include <2d/visualcomponent2d.h>
#include <3d/visualcomponent3d.h>
#include <softwareRender/triangleslope.h>

#include <system/iframebuffer.h>
#include <utilities/settings.h>

// Render a single triangle within a screen strip, specialized for its stencil operation
template<ERasterStencil OP>
void RenderTriStrip2d( const CRender2d & render, int yMin, int yMax );

// Render all triangles within a screen strip (binned pointer list)
void RenderStrip2d( const std::vector<const CRender2d *> * pTriList, int yMin, int yMax );

// Render a single 3D triangle within a screen strip
void RenderTriStrip3d( const CRender3d & render, int yMin, int yMax );

// Render all 3D triangles within a screen strip (binned pointer list)
void RenderStrip3d( const std::vector<const CRender3d *> * pTriList, int yMin, int yMax );

//
//  DESC: Compute and cache triangle Y bounds for strip binning
//
template<typename T>
void CalcTriYBounds( T & tri )
{
    tri.m_triYMin = tri.m_vec[0].vert.y;
    tri.m_triYMax = tri.m_vec[0].vert.y;
    for( int i = 1; i < TRI; ++i )
    {
        if( tri.m_vec[i].vert.y < tri.m_triYMin ) tri.m_triYMin = tri.m_vec[i].vert.y;
        if( tri.m_vec[i].vert.y > tri.m_triYMax ) tri.m_triYMax = tri.m_vec[i].vert.y;
    }
}

//
//  DESC: Bin triangles into per-strip vectors based on cached Y bounds
//
template<typename T>
void BinTriangles( const std::vector<T> & triList, std::vector<std::vector<const T *>> & stripBins, int screenH, size_t threads )
{
    int stripH = screenH / threads;

    for( const auto & tri : triList )
    {
        for( size_t t = 0; t < threads; ++t )
        {
            int yMin = t * stripH;
            int yMax = (t == threads - 1) ? screenH : (t + 1) * stripH;

            if( tri.m_triYMax >= yMin && tri.m_triYMin < yMax )
                stripBins[t].push_back( &tri );
        }
    }
}

//
//  DESC: Constructor
//
CSoftwareRender::CSoftwareRender()
    : m_stencilIsDirty(false),
      m_clipEnabled(false),
      m_whiteTexel(0xFFFFFFFF),
      m_batch2D(false)
{
    m_whiteTexture.m_size = CSize<int>( 1, 1 );
    m_whiteTexture.m_pData = (uchar *)&m_whiteTexel;

    // Setup default lights (ambient + directional)
    CLight ambient;
    ambient.m_type = ELightType::AMBIENT;
    ambient.m_intensity = 0.2f;
    m_defaultLights.push_back( ambient );

    CLight directional;
    directional.m_type = ELightType::DIRECTIONAL;
    directional.m_direction = CPoint<float>(0.0f, 0.0f, -1.0f);
    directional.m_intensity = 1.0f;
    m_defaultLights.push_back( directional );

    /*CLight spot;
    spot.m_type = ELightType::SPOT;
    spot.m_position = CPoint<float>(-3.0f, 3.0f, 0.0f);
    spot.m_direction = CPoint<float>(0.55f, -0.38f, -0.74f); // upper-left-front, aimed at cube at (1.4, 0, -6)
    spot.m_intensity = 2.0f;
    spot.m_radius = 15.0f;
    spot.m_innerCone = 0.7f;    // ~45 degrees
    spot.m_outerCone = 0.5f;    // ~60 degrees
    m_defaultLights.push_back( spot );*/
}

//
//  DESC: destructor
//
CSoftwareRender::~CSoftwareRender()
{
}

//
//  DESC: Set the surface data from a framebuffer
//
void CSoftwareRender::setSurface( IFrameBuffer * pFrameBuffer )
{
    if( pFrameBuffer == nullptr )
        throw NExcept::CCriticalException("setSurface Error!",
            "Framebuffer pointer is null.");

    m_surfaceData.pixels = pFrameBuffer->getPixels();
    m_surfaceData.w = pFrameBuffer->getWidth();
    m_surfaceData.h = pFrameBuffer->getHeight();
    m_halfScreen.w = m_surfaceData.w / 2;
    m_halfScreen.h = m_surfaceData.h / 2;

    // Compute the aspect-locked display rect for 2D rendering.
    // This is the largest rect with the native aspect ratio that
    // fits inside the framebuffer, centered. 2D content renders
    // into this rect; the rest stays black from the clear.
    float nativeAspect = CSettings::Instance().getNativeAspectRatio();
    float fbAspect = (float)m_surfaceData.w / (float)m_surfaceData.h;

    float displayW, displayH;

    if( fbAspect > nativeAspect )
    {
        // Framebuffer is wider — use full height, constrain width
        displayH = (float)m_surfaceData.h;
        displayW = nativeAspect * displayH;
    }
    else
    {
        // Framebuffer is taller — use full width, constrain height
        displayW = (float)m_surfaceData.w;
        displayH = displayW / nativeAspect;
    }

    m_halfDisplay.w = displayW / 2.f;
    m_halfDisplay.h = displayH / 2.f;
    m_displayOffset.w = ((float)m_surfaceData.w - displayW) / 2.f;
    m_displayOffset.h = ((float)m_surfaceData.h - displayH) / 2.f;

    // Allocate z-buffer for 3D rendering
    m_zBuffer.resize( m_surfaceData.w * m_surfaceData.h, 0 );

    // Allocate the stencil buffer for 2D masking. A new size starts cleared.
    const size_t stencilSize = (size_t)m_surfaceData.w * (size_t)m_surfaceData.h;
    if( m_stencilBuffer.size() != stencilSize )
    {
        m_stencilBuffer.assign( stencilSize, 0 );
        m_stencilIsDirty = false;
    }

    m_surfaceData.stencil = m_stencilBuffer.data();
}


//
//  DESC: Get the aspect-locked 2D display rect
//
const CSize<float> & CSoftwareRender::getHalfDisplay() const
{
    return m_halfDisplay;
}

const CSize<float> & CSoftwareRender::getDisplayOffset() const
{
    return m_displayOffset;
}

//
//  DESC: Compute per-vertex Gouraud lighting color
//
CColor<float> CSoftwareRender::computeVertexLighting(
    const CPoint<float> & transNorm,
    const CPoint<float> & viewPos,
    const std::vector<CLight> & lights )
{
    CColor<float> litColor(0.0f, 0.0f, 0.0f, 1.0f);

    // Lazy-compute normalized eye direction (only needed for specular)
    CPoint<float> toEye;
    bool haveToEye = false;

    for( const auto & light : lights )
    {
        switch( light.m_type )
        {
            case ELightType::AMBIENT:
            {
                litColor.r += light.m_color.r * light.m_intensity;
                litColor.g += light.m_color.g * light.m_intensity;
                litColor.b += light.m_color.b * light.m_intensity;
                break;
            }

            case ELightType::DIRECTIONAL:
            {
                // Negate direction to get light-to-surface vector
                CPoint<float> toLight( -light.m_direction.x, -light.m_direction.y, -light.m_direction.z );
                float NdotL = transNorm.getDotProduct( toLight );
                if( NdotL < 0.0f ) NdotL = 0.0f;

                litColor.r += light.m_color.r * light.m_intensity * NdotL;
                litColor.g += light.m_color.g * light.m_intensity * NdotL;
                litColor.b += light.m_color.b * light.m_intensity * NdotL;

                // Specular
                if( light.m_specular && NdotL > 0.0f )
                {
                    if( !haveToEye )
                    {
                        toEye.set( -viewPos.x, -viewPos.y, -viewPos.z );
                        toEye.normalize();
                        haveToEye = true;
                    }

                    float twoNdotL = 2.0f * NdotL;
                    CPoint<float> reflect( twoNdotL * transNorm.x - toLight.x,
                                           twoNdotL * transNorm.y - toLight.y,
                                           twoNdotL * transNorm.z - toLight.z );

                    float spec = reflect.getDotProduct( toEye );
                    if( spec > 0.0f )
                    {
                        spec = std::pow( spec, light.m_shininess );
                        litColor.r += light.m_color.r * light.m_intensity * spec;
                        litColor.g += light.m_color.g * light.m_intensity * spec;
                        litColor.b += light.m_color.b * light.m_intensity * spec;
                    }
                }
                break;
            }

            case ELightType::POINT:
            {
                CPoint<float> toLight( light.m_position.x - viewPos.x,
                                       light.m_position.y - viewPos.y,
                                       light.m_position.z - viewPos.z );

                // Early-out if outside radius (avoid sqrt)
                float distSq = toLight.getLengthSquared();
                float radiusSq = light.m_radius * light.m_radius;
                if( distSq >= radiusSq )
                    continue;

                float dist = std::sqrt( distSq );
                float invDist = (dist > 0.0f) ? (1.0f / dist) : 0.0f;
                toLight.x *= invDist;
                toLight.y *= invDist;
                toLight.z *= invDist;

                float atten = 1.0f - dist / light.m_radius;
                float NdotL = transNorm.getDotProduct( toLight );
                if( NdotL < 0.0f ) NdotL = 0.0f;

                float diffuse = light.m_intensity * NdotL * atten;
                litColor.r += light.m_color.r * diffuse;
                litColor.g += light.m_color.g * diffuse;
                litColor.b += light.m_color.b * diffuse;

                // Specular
                if( light.m_specular && NdotL > 0.0f )
                {
                    if( !haveToEye )
                    {
                        toEye.set( -viewPos.x, -viewPos.y, -viewPos.z );
                        toEye.normalize();
                        haveToEye = true;
                    }

                    float twoNdotL = 2.0f * NdotL;
                    CPoint<float> reflect( twoNdotL * transNorm.x - toLight.x,
                                           twoNdotL * transNorm.y - toLight.y,
                                           twoNdotL * transNorm.z - toLight.z );

                    float spec = reflect.getDotProduct( toEye );
                    if( spec > 0.0f )
                    {
                        spec = std::pow( spec, light.m_shininess ) * atten;
                        litColor.r += light.m_color.r * light.m_intensity * spec;
                        litColor.g += light.m_color.g * light.m_intensity * spec;
                        litColor.b += light.m_color.b * light.m_intensity * spec;
                    }
                }
                break;
            }

            case ELightType::SPOT:
            {
                CPoint<float> toLight( light.m_position.x - viewPos.x,
                                       light.m_position.y - viewPos.y,
                                       light.m_position.z - viewPos.z );

                // Early-out if outside radius
                float distSq = toLight.getLengthSquared();
                float radiusSq = light.m_radius * light.m_radius;
                if( distSq >= radiusSq )
                    continue;

                float dist = std::sqrt( distSq );
                float invDist = (dist > 0.0f) ? (1.0f / dist) : 0.0f;
                toLight.x *= invDist;
                toLight.y *= invDist;
                toLight.z *= invDist;

                // Cone test: dot(-toLight, direction) gives cosine of angle from spot axis
                float spotDot = (-toLight.x * light.m_direction.x)
                              + (-toLight.y * light.m_direction.y)
                              + (-toLight.z * light.m_direction.z);

                if( spotDot <= light.m_outerCone )
                    continue;

                // Smooth falloff between outer and inner cone
                float spotAtten = 1.0f;
                if( spotDot < light.m_innerCone )
                    spotAtten = (spotDot - light.m_outerCone) / (light.m_innerCone - light.m_outerCone);

                float distAtten = 1.0f - dist / light.m_radius;
                float atten = distAtten * spotAtten;

                float NdotL = transNorm.getDotProduct( toLight );
                if( NdotL < 0.0f ) NdotL = 0.0f;

                float diffuse = light.m_intensity * NdotL * atten;
                litColor.r += light.m_color.r * diffuse;
                litColor.g += light.m_color.g * diffuse;
                litColor.b += light.m_color.b * diffuse;

                // Specular
                if( light.m_specular && NdotL > 0.0f )
                {
                    if( !haveToEye )
                    {
                        toEye.set( -viewPos.x, -viewPos.y, -viewPos.z );
                        toEye.normalize();
                        haveToEye = true;
                    }

                    float twoNdotL = 2.0f * NdotL;
                    CPoint<float> reflect( twoNdotL * transNorm.x - toLight.x,
                                           twoNdotL * transNorm.y - toLight.y,
                                           twoNdotL * transNorm.z - toLight.z );

                    float spec = reflect.getDotProduct( toEye );
                    if( spec > 0.0f )
                    {
                        spec = std::pow( spec, light.m_shininess ) * atten;
                        litColor.r += light.m_color.r * light.m_intensity * spec;
                        litColor.g += light.m_color.g * light.m_intensity * spec;
                        litColor.b += light.m_color.b * light.m_intensity * spec;
                    }
                }
                break;
            }
        }
    }

    // Clamp to [0, 1]
    if( litColor.r > 1.0f ) litColor.r = 1.0f;
    if( litColor.g > 1.0f ) litColor.g = 1.0f;
    if( litColor.b > 1.0f ) litColor.b = 1.0f;

    return litColor;
}

//
//  Perspective Projection: ((trans.vert[0].vert.x / trans.vert[0].vert.z) * m_halfSize.w) + m_halfSize.w + 0.5f;
//  Orthographic Projection: (trans.vert[0].vert.x * m_halfSize.w) + m_halfSize.w + 0.5f;
//
void CSoftwareRender::render2D( const CMatrix & matrix, const CVisualComponent2d & visualComponent )
{
    CVertex * pVert = (CVertex *)visualComponent.getVBO();
    const uint vertCount = visualComponent.getVertexCount();
    const uint indexCount = visualComponent.getIndexCount();
    uint * pIBO = visualComponent.getIBO();
    const CTexture * pText = visualComponent.getTexture();
    const CColor<float> & color = visualComponent.getColor();
    const EStencilMode stencilMode = visualComponent.getStencilMode();

    // Untextured (solid) draws sample a white texel so the rasterizer never checks for a texture
    const bool solid( pText == nullptr );
    if( solid )
        pText = &m_whiteTexture;

    m_transVerts2D.resize( vertCount );
    CVertex * pTrans = m_transVerts2D.data();

    for( uint i = 0; i < vertCount; ++i )
    {
        // Transform the verts
        matrix.transform( pTrans[i].vert, pVert[i].vert );

        // Convert to screen coordinates using the aspect-locked display rect (+Y is up)
        pTrans[i].vert.x = (pTrans[i].vert.x * m_halfDisplay.w) + m_halfDisplay.w + m_displayOffset.w;
        pTrans[i].vert.y = (-pTrans[i].vert.y * m_halfDisplay.h) + m_halfDisplay.h + m_displayOffset.h;

        // Snap to 1/256 of a pixel, as GPUs do, so float error can't move an
        // edge that should be on a pixel boundary into the neighboring pixel
        pTrans[i].vert.x = std::nearbyint( pTrans[i].vert.x * 256.f ) * (1.f / 256.f);
        pTrans[i].vert.y = std::nearbyint( pTrans[i].vert.y * 256.f ) * (1.f / 256.f);

        // Transform the UV to pixel coordinates, snapped to 1/256 of a texel so
        // a texel edge stored as a fraction (such as 150/168) doesn't land just
        // short of it and sample the neighboring sprite sheet image
        pTrans[i].uv.u = std::nearbyint( pVert[i].uv.u * pText->m_size.w * 256.f ) * (1.f / 256.f);
        pTrans[i].uv.v = std::nearbyint( pVert[i].uv.v * pText->m_size.h * 256.f ) * (1.f / 256.f);
    }

    // Convert float color (0.0-1.0) to fixed-point (0-255) once per sprite
    CColor<uint32_t> color32( (uint32_t)(color.r * 255.0f), (uint32_t)(color.g * 255.0f), (uint32_t)(color.b * 255.0f), (uint32_t)(color.a * 255.0f) );

    // Settings shared by every triangle of this draw
    CRender2d proto( pText, &m_surfaceData, color32, visualComponent.getShader() );

    if( m_clipEnabled )
    {
        proto.m_clipX1 = std::max( m_clipRect.x1, 0 );
        proto.m_clipY1 = std::max( m_clipRect.y1, 0 );
        proto.m_clipX2 = std::min( m_clipRect.x2, m_surfaceData.w );
        proto.m_clipY2 = std::min( m_clipRect.y2, m_surfaceData.h );
    }

    proto.m_stencilRef = visualComponent.getStencilRef();

    if( stencilMode == EStencilMode::WRITE )
        proto.m_stencilOp = solid ? ERasterStencil::WRITE_SPAN : ERasterStencil::WRITE_ALPHA;

    else if( stencilMode == EStencilMode::TEST_EQUAL )
        proto.m_stencilOp = ERasterStencil::TEST_EQUAL;

    else if( stencilMode == EStencilMode::TEST_NOT_EQUAL )
        proto.m_stencilOp = ERasterStencil::TEST_NOT_EQUAL;

    const bool writesStencil( stencilMode == EStencilMode::WRITE );

    // Collect the visible triangles
    int triCount = indexCount / TRI;
    int vIndex(0);

    for( int i = 0; i < triCount; ++i )
    {
        CRender2d render2d( proto );

        // Copy over the verts for this triangle
        for( int j = 0; j < TRI; ++j )
            render2d.m_vec[j] = pTrans[ pIBO[vIndex++] ];

        // Only keep visible triangles
        if( !render2d.Cull() )
        {
            CalcTriYBounds( render2d );
            m_tri2DList.push_back( render2d );

            // Grow the stencil rect to clear next frame
            if( writesStencil )
            {
                for( int j = 0; j < TRI; ++j )
                {
                    const int x = (int)render2d.m_vec[j].vert.x;
                    const int y = (int)render2d.m_vec[j].vert.y;

                    if( !m_stencilIsDirty )
                    {
                        m_stencilDirty = CRect<int>( x, y, x + 1, y + 1 );
                        m_stencilIsDirty = true;
                    }
                    else
                    {
                        m_stencilDirty.x1 = std::min( m_stencilDirty.x1, x );
                        m_stencilDirty.y1 = std::min( m_stencilDirty.y1, y );
                        m_stencilDirty.x2 = std::max( m_stencilDirty.x2, x + 1 );
                        m_stencilDirty.y2 = std::max( m_stencilDirty.y2, y + 1 );
                    }
                }
            }
        }
    }

    if( !m_batch2D )
        flush2D();
}

//
//  DESC: Collect 2D draws until end2DBatch() so they render with one strip dispatch
//
void CSoftwareRender::begin2DBatch()
{
    m_batch2D = true;
}

void CSoftwareRender::end2DBatch()
{
    m_batch2D = false;
    flush2D();
}

//
//  DESC: Render the collected 2D triangles. Each thread owns a horizontal
//        strip of the screen so there are no write conflicts, and renders
//        its triangles in draw order.
//
void CSoftwareRender::flush2D()
{
    if( !m_tri2DList.empty() )
    {
        int screenH = m_surfaceData.h;
        size_t threads = CThreadPool::Instance().threadCount();

        if( threads > 0 )
        {
            // Bin triangles into per-strip lists
            m_stripBins2D.resize( threads );
            for( auto & bin : m_stripBins2D )
                bin.clear();

            BinTriangles( m_tri2DList, m_stripBins2D, screenH, threads );

            int stripH = screenH / threads;
            m_futures2D.clear();

            for( size_t t = 0; t < threads; ++t )
            {
                int yMin = t * stripH;
                int yMax = (t == threads - 1) ? screenH : (t + 1) * stripH;

                m_futures2D.emplace_back(
                    CThreadPool::Instance().post( RenderStrip2d, &m_stripBins2D[t], yMin, yMax ) );
            }

            for( auto & fut : m_futures2D )
                fut.get();
        }
        else
        {
            // Fallback: single-threaded (build a single bin with all triangles)
            m_stripBins2D.resize( 1 );
            m_stripBins2D[0].clear();
            for( const auto & tri : m_tri2DList )
                m_stripBins2D[0].push_back( &tri );

            RenderStrip2d( &m_stripBins2D[0], 0, screenH );
        }

        m_tri2DList.clear();
    }
}

//
//  DESC: Clip 2D draws to a rect in screen pixels (x2 and y2 exclusive)
//
void CSoftwareRender::setClipRect( const CRect<int> & rect )
{
    m_clipRect = rect;
    m_clipEnabled = true;
}

void CSoftwareRender::clearClipRect()
{
    m_clipEnabled = false;
}

//
//  DESC: Clear the part of the stencil buffer that 2D draws wrote since the last clear
//
void CSoftwareRender::clearStencilBuffer()
{
    if( m_stencilIsDirty )
    {
        const int x1 = std::max( m_stencilDirty.x1, 0 );
        const int y1 = std::max( m_stencilDirty.y1, 0 );
        const int x2 = std::min( m_stencilDirty.x2, m_surfaceData.w );
        const int y2 = std::min( m_stencilDirty.y2, m_surfaceData.h );

        if( (x1 < x2) && (y1 < y2) )
        {
            uint8_t * pRow = m_stencilBuffer.data() + (y1 * m_surfaceData.w) + x1;
            for( int y = y1; y < y2; ++y )
            {
                std::memset( pRow, 0, x2 - x1 );
                pRow += m_surfaceData.w;
            }
        }

        m_stencilIsDirty = false;
    }
}

//
//  DESC: Multiply the pixels in [pStart, pEnd) by the per-channel factors
//        (0 to 256, in the pixel's byte order: blue, green, red, unused)
//
static void MultiplyPixels( uint32_t * pStart, uint32_t * pEnd, __m128i factors )
{
    const __m128i zero = _mm_setzero_si128();
    uint32_t * pPixel = pStart;

    for( ; pPixel + 4 <= pEnd; pPixel += 4 )
    {
        __m128i px = _mm_loadu_si128( reinterpret_cast<__m128i *>(pPixel) );
        __m128i lo = _mm_srli_epi16( _mm_mullo_epi16( _mm_unpacklo_epi8( px, zero ), factors ), 8 );
        __m128i hi = _mm_srli_epi16( _mm_mullo_epi16( _mm_unpackhi_epi8( px, zero ), factors ), 8 );
        _mm_storeu_si128( reinterpret_cast<__m128i *>(pPixel), _mm_packus_epi16( lo, hi ) );
    }

    // The last 0 to 3 pixels
    alignas(16) uint16_t f[8];
    _mm_store_si128( reinterpret_cast<__m128i *>(f), factors );
    for( ; pPixel < pEnd; ++pPixel )
    {
        const uint32_t c = *pPixel;
        *pPixel = (((c & 0xFF) * f[0]) >> 8) |
                  (((((c >> 8) & 0xFF) * f[1]) >> 8) << 8) |
                  (((((c >> 16) & 0xFF) * f[2]) >> 8) << 16);
    }
}

//
//  DESC: The color the finished frame is multiplied by
//
void CSoftwareRender::setAdditiveColor( const CColor<float> & color )
{
    m_additiveColor = color;
}

const CColor<float> & CSoftwareRender::getAdditiveColor() const
{
    return m_additiveColor;
}

//
//  DESC: Multiply the finished frame by the additive color, unless it's white
//
void CSoftwareRender::applyAdditiveColor()
{
    // Channel factors from 0 to 256, where 256 leaves the channel alone
    const int r = (int)(std::clamp( m_additiveColor.r, 0.f, 1.f ) * 256.f);
    const int g = (int)(std::clamp( m_additiveColor.g, 0.f, 1.f ) * 256.f);
    const int b = (int)(std::clamp( m_additiveColor.b, 0.f, 1.f ) * 256.f);

    if( (r & g & b) != 256 )
    {
        const __m128i factors = _mm_set_epi16( 0, r, g, b, 0, r, g, b );
        uint32_t * pPixels = m_surfaceData.pixels;
        const size_t count = (size_t)m_surfaceData.w * m_surfaceData.h;
        const size_t threads = CThreadPool::Instance().threadCount();

        if( threads > 0 )
        {
            const size_t chunk = count / threads;
            m_futures2D.clear();

            for( size_t t = 0; t < threads; ++t )
            {
                uint32_t * pEnd = (t == threads - 1) ? pPixels + count : pPixels + ((t + 1) * chunk);
                m_futures2D.emplace_back(
                    CThreadPool::Instance().post( MultiplyPixels, pPixels + (t * chunk), pEnd, factors ) );
            }

            for( auto & fut : m_futures2D )
                fut.get();
        }
        else
        {
            MultiplyPixels( pPixels, pPixels + count, factors );
        }
    }
}

//
//  DESC: Render all triangles within a horizontal screen strip
//
void RenderStrip2d( const std::vector<const CRender2d *> * pTriList, int yMin, int yMax )
{
    for( const auto * pTri : *pTriList )
    {
        switch( pTri->m_stencilOp )
        {
            case ERasterStencil::OFF:
                RenderTriStrip2d<ERasterStencil::OFF>( *pTri, yMin, yMax );
                break;

            case ERasterStencil::WRITE_SPAN:
                RenderTriStrip2d<ERasterStencil::WRITE_SPAN>( *pTri, yMin, yMax );
                break;

            case ERasterStencil::WRITE_ALPHA:
                RenderTriStrip2d<ERasterStencil::WRITE_ALPHA>( *pTri, yMin, yMax );
                break;

            case ERasterStencil::TEST_EQUAL:
                RenderTriStrip2d<ERasterStencil::TEST_EQUAL>( *pTri, yMin, yMax );
                break;

            case ERasterStencil::TEST_NOT_EQUAL:
                RenderTriStrip2d<ERasterStencil::TEST_NOT_EQUAL>( *pTri, yMin, yMax );
                break;
        }
    }
}

//
//  DESC: Render a single triangle, only writing scanlines in [yMin, yMax)
//        inside the triangle's clip rect. OP selects the stencil work at
//        compile time, so OFF is the plain shader loop.
//
template<ERasterStencil OP>
void RenderTriStrip2d( const CRender2d & render, int yMin, int yMax )
{
    // Limit the strip to the clip rect
    if( yMin < render.m_clipY1 )
        yMin = render.m_clipY1;

    if( yMax > render.m_clipY2 )
        yMax = render.m_clipY2;

    if( yMin < yMax )
    {
        // Define all the variables up here for speed reasons.
        int xStart, xEnd, width, height, slopeCount(TRI);
        int64_t fixU, fixV;
        double u, v;
        uint * pDBuffer;

        // Fixed point shift amount needed for UV (64-bit for precision on x64)
        const int UV_SHIFT(32);
        const double FIX_SCALE_UV = (double)(1LL << UV_SHIFT);

        // Setup local variables for faster access to data
        const int clipX1( render.m_clipX1 );
        const int clipX2( render.m_clipX2 );
        uint screenW( render.m_pSurface->w );
        uint textureW( render.m_pText->m_size.w );
        uint textureH( render.m_pText->m_size.h );
        uint * pPixels = (uint *)render.m_pSurface->pixels;
        uint8_t * pStencil = render.m_pSurface->stencil;
        uint * pText = (uint *)render.m_pText->m_pData;

        // Loop to find the top vert of the triangle to extablish vertex order
        int vTop(0);
        for( int i = 1; i < TRI; ++i )
            if( render.m_vec[i].vert.y < render.m_vec[vTop].vert.y )
                vTop = i;

        // Detect triangle winding order via 2D cross product.
        // If the winding is reversed (e.g. X or Y-axis flip), swap left/right slopes
        // so the rasterizer still produces positive scanline widths.
        float e1x = render.m_vec[1].vert.x - render.m_vec[0].vert.x;
        float e1y = render.m_vec[1].vert.y - render.m_vec[0].vert.y;
        float e2x = render.m_vec[2].vert.x - render.m_vec[0].vert.x;
        float e2y = render.m_vec[2].vert.y - render.m_vec[0].vert.y;

        CTriangleSlope::ESlopeType leftType  = CTriangleSlope::EST_LEFT;
        CTriangleSlope::ESlopeType rightType = CTriangleSlope::EST_RIGHT;

        const float cross = e1x * e2y - e1y * e2x;

        if( cross > 0.0f )
        {
            leftType  = CTriangleSlope::EST_RIGHT;
            rightType = CTriangleSlope::EST_LEFT;
        }

        // UV is a plane across a 2D triangle, so take its per-pixel steps from
        // the triangle once. Each scan line samples the plane at its first
        // pixel's center, nudged 1/1024 of a pixel inward so a texel edge that
        // falls on a pixel center picks the texel inside the triangle. Doubles
        // keep 1:1 steps exact, so texels don't drift a column across a span.
        const double invCross = (cross != 0.0f) ? 1.0 / ((double)e1x * e2y - (double)e1y * e2x) : 0.0;
        const double du1 = (double)render.m_vec[1].uv.u - render.m_vec[0].uv.u;
        const double du2 = (double)render.m_vec[2].uv.u - render.m_vec[0].uv.u;
        const double dv1 = (double)render.m_vec[1].uv.v - render.m_vec[0].uv.v;
        const double dv2 = (double)render.m_vec[2].uv.v - render.m_vec[0].uv.v;
        const double stepUX = (du1 * e2y - du2 * e1y) * invCross;
        const double stepUY = (du2 * e1x - du1 * e2x) * invCross;
        const double stepVX = (dv1 * e2y - dv2 * e1y) * invCross;
        const double stepVY = (dv2 * e1x - dv1 * e2x) * invCross;

        const double SAMPLE_OFFSET( 0.5 + (1.0 / 1024.0) );
        const double baseU = render.m_vec[0].uv.u + ((SAMPLE_OFFSET - render.m_vec[0].vert.x) * stepUX) + ((SAMPLE_OFFSET - render.m_vec[0].vert.y) * stepUY);
        const double baseV = render.m_vec[0].uv.v + ((SAMPLE_OFFSET - render.m_vec[0].vert.x) * stepVX) + ((SAMPLE_OFFSET - render.m_vec[0].vert.y) * stepVY);

        const int64_t fixStepU = (int64_t)(stepUX * FIX_SCALE_UV);
        const int64_t fixStepV = (int64_t)(stepVX * FIX_SCALE_UV);

        // Init the slope class for managing the scan lines
        CTriangleSlope leftSlope( render.m_vec, vTop, leftType );
        CTriangleSlope rightSlope( render.m_vec, vTop, rightType );

        while( slopeCount > 0 )
        {
            // Determine if the left side needs (re)initializing
            if( leftSlope.Init() )
                --slopeCount;

            // Determine if the right side needs (re)initializing
            if( rightSlope.Init() )
                --slopeCount;

            // Will the left side or the right side define
            // the starting point of the Y
            if( leftSlope.m_length < rightSlope.m_length )
            {
                // Number of scan lines to fill
                height = leftSlope.m_length;

                // Clip to the bottom of this strip
                if( (leftSlope.y + height) >= yMax )
                {
                    height = yMax - leftSlope.y;
                    slopeCount = 0;
                }
            }
            else
            {
                // Number of scan lines to fill
                height = rightSlope.m_length;

                // Clip to the bottom of this strip
                if( (rightSlope.y + height) >= yMax )
                {
                    height = yMax - rightSlope.y;
                    slopeCount = 0;
                }
            }

            ////////////////////////////////////////////
            // The real work is done from this point on.
            // This is where we spend most of our time
            ////////////////////////////////////////////

            // Skip scanlines above this strip's range in one shot
            if( leftSlope.y < yMin )
            {
                int skip = yMin - leftSlope.y;
                if( skip > height ) skip = height;
                if( skip > 0 )
                {
                    leftSlope.Advance( skip );
                    rightSlope.Advance( skip );
                    height -= skip;
                }
            }

            // Init the y index for scanline offset accumulation (avoids per-line multiply)
            int yIndex = leftSlope.y * (int)screenW;

            // Loop for the height of the slope
            while( height-- > 0 )
            {
                // Calculate initial values
                xStart = leftSlope.m_slope.vert.x;
                xEnd = rightSlope.m_slope.vert.x;
                width = xEnd - xStart;

                // Make sure we are within the bounds of the clip rect
                if( ( width > 0 ) && ( xEnd > clipX1 ) && ( xStart < clipX2 ) && (leftSlope.y < yMax) )
                {
                    // Clip the scan-line
                    if( xStart < clipX1 )
                    {
                        xStart = clipX1;
                        width = xEnd - xStart;
                    }

                    if( xEnd > clipX2 )
                    {
                        xEnd = clipX2;
                        width = xEnd - xStart;
                    }

                    if constexpr( OP == ERasterStencil::WRITE_SPAN )
                    {
                        // Untextured mask: fill the span
                        std::memset( pStencil + yIndex + xStart, render.m_stencilRef, width );
                    }
                    else
                    {
                        // Index into the starting point of the display buffers scan line
                        pDBuffer = pPixels + yIndex + xStart;

                        // UV at the first pixel, as 64-bit fixed point for speedy rendering.
                        // A pixel center just outside the triangle's edge can land
                        // below 0, so clamp it there.
                        u = baseU + (xStart * stepUX) + (leftSlope.y * stepUY);
                        v = baseV + (xStart * stepVX) + (leftSlope.y * stepVY);
                        if( u < 0.0 ) u = 0.0;
                        if( v < 0.0 ) v = 0.0;

                        fixU = (int64_t)(u * FIX_SCALE_UV);
                        fixV = (int64_t)(v * FIX_SCALE_UV);

                        if constexpr( OP == ERasterStencil::OFF )
                        {
                            while( width-- > 0 )
                            {
                                uint texU = (uint)(fixU >> UV_SHIFT);
                                uint texV = (uint)(fixV >> UV_SHIFT);

                                // Clamp texture coordinates
                                if( texU >= textureW ) texU = textureW - 1;
                                if( texV >= textureH ) texV = textureH - 1;

                                render.m_shader( *(pText + texV * textureW + texU), pDBuffer, texU, texV, render.m_color );

                                ++pDBuffer;
                                fixU += fixStepU;
                                fixV += fixStepV;
                            }
                        }
                        else if constexpr( OP == ERasterStencil::WRITE_ALPHA )
                        {
                            // Textured mask: write where the texel is not fully transparent
                            uint8_t * pSten = pStencil + yIndex + xStart;
                            const uint8_t ref( render.m_stencilRef );

                            while( width-- > 0 )
                            {
                                uint texU = (uint)(fixU >> UV_SHIFT);
                                uint texV = (uint)(fixV >> UV_SHIFT);

                                // Clamp texture coordinates
                                if( texU >= textureW ) texU = textureW - 1;
                                if( texV >= textureH ) texV = textureH - 1;

                                if( (*(pText + texV * textureW + texU) >> 24) != 0 )
                                    *pSten = ref;

                                ++pSten;
                                fixU += fixStepU;
                                fixV += fixStepV;
                            }
                        }
                        else
                        {
                            // Stencil test: compare 16 stencil bytes at a time and skip
                            // runs where no pixel passes
                            uint8_t * pSten = pStencil + yIndex + xStart;
                            const uint8_t ref( render.m_stencilRef );
                            const __m128i ref16 = _mm_set1_epi8( (char)ref );

                            while( width >= 16 )
                            {
                                int mask = _mm_movemask_epi8( _mm_cmpeq_epi8( _mm_loadu_si128( (const __m128i *)pSten ), ref16 ) );

                                if constexpr( OP == ERasterStencil::TEST_NOT_EQUAL )
                                    mask ^= 0xFFFF;

                                if( mask == 0 )
                                {
                                    pDBuffer += 16;
                                    fixU += fixStepU * 16;
                                    fixV += fixStepV * 16;
                                }
                                else
                                {
                                    for( int i = 0; i < 16; ++i )
                                    {
                                        if( mask & (1 << i) )
                                        {
                                            uint texU = (uint)(fixU >> UV_SHIFT);
                                            uint texV = (uint)(fixV >> UV_SHIFT);

                                            // Clamp texture coordinates
                                            if( texU >= textureW ) texU = textureW - 1;
                                            if( texV >= textureH ) texV = textureH - 1;

                                            render.m_shader( *(pText + texV * textureW + texU), pDBuffer, texU, texV, render.m_color );
                                        }

                                        ++pDBuffer;
                                        fixU += fixStepU;
                                        fixV += fixStepV;
                                    }
                                }

                                pSten += 16;
                                width -= 16;
                            }

                            while( width-- > 0 )
                            {
                                bool pass( *pSten == ref );

                                if constexpr( OP == ERasterStencil::TEST_NOT_EQUAL )
                                    pass = !pass;

                                if( pass )
                                {
                                    uint texU = (uint)(fixU >> UV_SHIFT);
                                    uint texV = (uint)(fixV >> UV_SHIFT);

                                    // Clamp texture coordinates
                                    if( texU >= textureW ) texU = textureW - 1;
                                    if( texV >= textureH ) texV = textureH - 1;

                                    render.m_shader( *(pText + texV * textureW + texU), pDBuffer, texU, texV, render.m_color );
                                }

                                ++pSten;
                                ++pDBuffer;
                                fixU += fixStepU;
                                fixV += fixStepV;
                            }
                        }
                    }
                }

                leftSlope.Inc();
                rightSlope.Inc();
                yIndex += screenW;
            }
        }
    }
}

//
//  DESC: Clear the z-buffer for a new frame
//
void CSoftwareRender::clearZBuffer()
{
    std::memset( m_zBuffer.data(), 0, m_zBuffer.size() * sizeof(int32_t) );
}

//
//  DESC: Render 3D with perspective projection, near-Z clipping, and z-buffer.
//        Near-Z clipping uses the Sutherland-Hodgman algorithm against
//        the near plane (W >= nearClip), following the legacy tri3D approach.
//        Clipping is done in clip space before projection.
//
void CSoftwareRender::render3D( const CMatrix & matrix, const CMatrix & modelViewMatrix, const CVisualComponent3d & visualComponent )
{
    CVertex * pVert = (CVertex *)visualComponent.getVBO();
    const uint vertCount = visualComponent.getVertexCount();
    const uint indexCount = visualComponent.getIndexCount();
    uint * pIBO = visualComponent.getIBO();
    const CTexture * pText = visualComponent.getTexture();
    const std::vector<CPoint<float>*> & uniqueVerts = visualComponent.getUniqueVerts();
    const std::vector<uint> & vertToUniqueVec = visualComponent.getVertToUniqueVec();
    const CColor<float> & color = visualComponent.getColor();
    FragmentShaderFunc shader = visualComponent.getShader();

    // Use active lights or fall back to defaults
    const std::vector<CLight> * pLights = visualComponent.getLights();
    const std::vector<CLight> & lights = (pLights && !pLights->empty()) ? *pLights : m_defaultLights;

    // Get raw matrix data for W computation
    const float * mat = matrix();

    // Near clip distance — W must be >= this to be in front of the near plane.
    // W equals -eye.z for PerspectiveFovRH, so this matches the frustum near plane.
    const float nearClip = CSettings::Instance().getMinZdist();

    // Max clipped output verts from a triangle (clipping can add 1 vertex)
    const int MAX_CLIP_VERTS = 4;

#ifdef MATRIX_USE_SSE
    // Load the W-row of the projection matrix for SSE dot product
    const __m128 wRow = _mm_set_ps( mat[CMatrix::m33], mat[CMatrix::m23], mat[CMatrix::m13], mat[CMatrix::m03] );
#endif

    // Transform only unique vertex positions
    const uint uniqueCount = static_cast<uint>(uniqueVerts.size());
    m_transUniqueVerts.resize( uniqueCount );

    for( uint i = 0; i < uniqueCount; ++i )
    {
        matrix.transform( m_transUniqueVerts[i].pos, *uniqueVerts[i] );

#ifdef MATRIX_USE_SSE
        // Compute W via SSE: (x * m03) + (y * m13) + (z * m23) + m33
        __m128 vert = _mm_set_ps( 1.0f, uniqueVerts[i]->z, uniqueVerts[i]->y, uniqueVerts[i]->x );
        __m128 mul = _mm_mul_ps( vert, wRow );
        __m128 shuf1 = _mm_movehl_ps( mul, mul );
        __m128 sum1 = _mm_add_ps( mul, shuf1 );
        __m128 shuf2 = _mm_shuffle_ps( sum1, sum1, _MM_SHUFFLE(0,0,0,1) );
        m_transUniqueVerts[i].w = _mm_cvtss_f32( _mm_add_ss( sum1, shuf2 ) );
#else
        m_transUniqueVerts[i].w = ( uniqueVerts[i]->x * mat[CMatrix::m03] )
                                + ( uniqueVerts[i]->y * mat[CMatrix::m13] )
                                + ( uniqueVerts[i]->z * mat[CMatrix::m23] )
                                + mat[CMatrix::m33];
#endif
    }

    // Transform normals per-vertex using model-view matrix (no projection)
    // Normals must not be transformed by the projection matrix
    m_transNormals.resize( vertCount );

    for( uint i = 0; i < vertCount; ++i )
    {
        // Transform normal using upper-left 3x3 of model-view (rotation only, no translation)
        modelViewMatrix.transform3x3( m_transNormals[i], pVert[i].norm );
        m_transNormals[i].normalize();
    }

    // Convert float color (0.0-1.0) to fixed-point (0-255) once per mesh
    CColor<uint32_t> color32( (uint32_t)(color.r * 255.0f), (uint32_t)(color.g * 255.0f), (uint32_t)(color.b * 255.0f), (uint32_t)(color.a * 255.0f) );

    // Collect surviving triangles for strip-based rendering
    std::vector<CRender3d> triList;
    int triCount = indexCount / TRI;
    int vIndex(0);

    for( int i = 0; i < triCount; ++i )
    {
        // Get IBO indices for this triangle
        const uint iboIdx[TRI] = { pIBO[vIndex], pIBO[vIndex+1], pIBO[vIndex+2] };
        vIndex += TRI;

        // Look up transformed unique verts directly
        const SUniqueVert & v0 = m_transUniqueVerts[ vertToUniqueVec[iboIdx[0]] ];
        const SUniqueVert & v1 = m_transUniqueVerts[ vertToUniqueVec[iboIdx[1]] ];
        const SUniqueVert & v2 = m_transUniqueVerts[ vertToUniqueVec[iboIdx[2]] ];

        // Count how many verts are behind the near clip plane
        int behindCount = (v0.w < nearClip) + (v1.w < nearClip) + (v2.w < nearClip);

        // All verts behind near plane — skip entirely
        if( behindCount == TRI )
            continue;

        // Clipped output verts
        SClipVert clipped[MAX_CLIP_VERTS];
        int clipCount = 0;

        if( behindCount == 0 )
        {
            // No clipping needed — project directly from unique verts + pVert UVs
            CVertex projected[TRI];
            for( int j = 0; j < TRI; ++j )
            {
                const SUniqueVert & uv = m_transUniqueVerts[ vertToUniqueVec[iboIdx[j]] ];
                float oneOverW = 1.0f / uv.w;

                projected[j].vert.x = (uv.pos.x * oneOverW * m_halfScreen.w) + m_halfScreen.w;
                projected[j].vert.y = (-uv.pos.y * oneOverW * m_halfScreen.h) + m_halfScreen.h;
                projected[j].vert.z = oneOverW;
                projected[j].uv.u = pVert[iboIdx[j]].uv.u * oneOverW;
                projected[j].uv.v = pVert[iboIdx[j]].uv.v * oneOverW;

#ifdef LIGHTING_GOURAUD
                // Compute per-vertex lighting, store as color in norm (r,g,b) with perspective divide
                CColor<float> litColor = computeVertexLighting( m_transNormals[iboIdx[j]], uv.pos, lights );
                projected[j].norm.x = litColor.r * oneOverW;
                projected[j].norm.y = litColor.g * oneOverW;
                projected[j].norm.z = litColor.b * oneOverW;
#endif

#ifdef LIGHTING_PHONG
                // Store normal/W for per-pixel lighting
                projected[j].norm.x = m_transNormals[iboIdx[j]].x * oneOverW;
                projected[j].norm.y = m_transNormals[iboIdx[j]].y * oneOverW;
                projected[j].norm.z = m_transNormals[iboIdx[j]].z * oneOverW;
#endif
            }

            CRender3d render3d( pText, &m_surfaceData, m_zBuffer.data(), color32, shader );
            render3d.m_vec[0] = projected[0];
            render3d.m_vec[1] = projected[1];
            render3d.m_vec[2] = projected[2];
#ifdef LIGHTING_PHONG
            render3d.m_pLights = &lights;
#endif

            if( !render3d.Cull( m_surfaceData.w, m_surfaceData.h ) )
            {
                CalcTriYBounds( render3d );
                triList.push_back( render3d );
            }

            continue;
        }

        // Build clip verts only when clipping is needed
        const SUniqueVert * triUV[TRI] = { &v0, &v1, &v2 };
        SClipVert triVerts[TRI];
        for( int j = 0; j < TRI; ++j )
        {
            triVerts[j].pos = triUV[j]->pos;
            triVerts[j].w   = triUV[j]->w;
            triVerts[j].u   = pVert[iboIdx[j]].uv.u;
            triVerts[j].v   = pVert[iboIdx[j]].uv.v;
            triVerts[j].norm = m_transNormals[iboIdx[j]];
        }

        // Sutherland-Hodgman clip against near plane (W >= nearClip)
        // Following the legacy tri3D ClipProjectXYZ approach
        int startI = TRI - 1;

        for( int endI = 0; endI < TRI; ++endI )
        {
            bool startInside = (triVerts[startI].w >= nearClip);
            bool endInside   = (triVerts[endI].w >= nearClip);

            if( startInside )
            {
                if( endInside )
                {
                    // Case 1: Both inside — output end vertex
                    clipped[clipCount++] = triVerts[endI];
                }
                else
                {
                    // Case 2: Leaving view volume — output intersection
                    float deltaW = triVerts[endI].w - triVerts[startI].w;
                    float p = (nearClip - triVerts[startI].w) / deltaW;

                    clipped[clipCount].pos.x = triVerts[startI].pos.x + (triVerts[endI].pos.x - triVerts[startI].pos.x) * p;
                    clipped[clipCount].pos.y = triVerts[startI].pos.y + (triVerts[endI].pos.y - triVerts[startI].pos.y) * p;
                    clipped[clipCount].pos.z = triVerts[startI].pos.z + (triVerts[endI].pos.z - triVerts[startI].pos.z) * p;
                    clipped[clipCount].w = nearClip;
                    clipped[clipCount].u = triVerts[startI].u + (triVerts[endI].u - triVerts[startI].u) * p;
                    clipped[clipCount].v = triVerts[startI].v + (triVerts[endI].v - triVerts[startI].v) * p;
                    clipped[clipCount].norm.x = triVerts[startI].norm.x + (triVerts[endI].norm.x - triVerts[startI].norm.x) * p;
                    clipped[clipCount].norm.y = triVerts[startI].norm.y + (triVerts[endI].norm.y - triVerts[startI].norm.y) * p;
                    clipped[clipCount].norm.z = triVerts[startI].norm.z + (triVerts[endI].norm.z - triVerts[startI].norm.z) * p;
                    ++clipCount;
                }
            }
            else
            {
                if( endInside )
                {
                    // Case 3: Entering view volume — output intersection + end vertex
                    float deltaW = triVerts[endI].w - triVerts[startI].w;
                    float p = (nearClip - triVerts[startI].w) / deltaW;

                    clipped[clipCount].pos.x = triVerts[startI].pos.x + (triVerts[endI].pos.x - triVerts[startI].pos.x) * p;
                    clipped[clipCount].pos.y = triVerts[startI].pos.y + (triVerts[endI].pos.y - triVerts[startI].pos.y) * p;
                    clipped[clipCount].pos.z = triVerts[startI].pos.z + (triVerts[endI].pos.z - triVerts[startI].pos.z) * p;
                    clipped[clipCount].w = nearClip;
                    clipped[clipCount].u = triVerts[startI].u + (triVerts[endI].u - triVerts[startI].u) * p;
                    clipped[clipCount].v = triVerts[startI].v + (triVerts[endI].v - triVerts[startI].v) * p;
                    clipped[clipCount].norm.x = triVerts[startI].norm.x + (triVerts[endI].norm.x - triVerts[startI].norm.x) * p;
                    clipped[clipCount].norm.y = triVerts[startI].norm.y + (triVerts[endI].norm.y - triVerts[startI].norm.y) * p;
                    clipped[clipCount].norm.z = triVerts[startI].norm.z + (triVerts[endI].norm.z - triVerts[startI].norm.z) * p;
                    ++clipCount;

                    clipped[clipCount++] = triVerts[endI];
                }
                // Case 4: Both outside — output nothing
            }

            startI = endI;
        }

        // Skip degenerate results
        if( clipCount < TRI )
            continue;

        // Project clipped verts to screen space
        CVertex projected[MAX_CLIP_VERTS];
        for( int j = 0; j < clipCount; ++j )
        {
            float oneOverW = 1.0f / clipped[j].w;

            projected[j].vert.x = (clipped[j].pos.x * oneOverW * m_halfScreen.w) + m_halfScreen.w;
            projected[j].vert.y = (-clipped[j].pos.y * oneOverW * m_halfScreen.h) + m_halfScreen.h;
            projected[j].vert.z = oneOverW;
            projected[j].uv.u = clipped[j].u * oneOverW;
            projected[j].uv.v = clipped[j].v * oneOverW;

#ifdef LIGHTING_GOURAUD
            // Compute lighting from interpolated clip normal + position
            CColor<float> litColor = computeVertexLighting( clipped[j].norm, clipped[j].pos, lights );
            projected[j].norm.x = litColor.r * oneOverW;
            projected[j].norm.y = litColor.g * oneOverW;
            projected[j].norm.z = litColor.b * oneOverW;
#endif

#ifdef LIGHTING_PHONG
            // Store interpolated normal/W for per-pixel lighting
            projected[j].norm.x = clipped[j].norm.x * oneOverW;
            projected[j].norm.y = clipped[j].norm.y * oneOverW;
            projected[j].norm.z = clipped[j].norm.z * oneOverW;
#endif
        }

        // Fan-triangulate the clipped polygon (3 verts = 1 tri, 4 verts = 2 tris)
        for( int j = 1; j < clipCount - 1; ++j )
        {
            CRender3d render3d( pText, &m_surfaceData, m_zBuffer.data(), color32, shader );

            render3d.m_vec[0] = projected[0];
            render3d.m_vec[1] = projected[j];
            render3d.m_vec[2] = projected[j + 1];
#ifdef LIGHTING_PHONG
            render3d.m_pLights = &lights;
#endif

            // Only keep visible triangles
            if( !render3d.Cull( m_surfaceData.w, m_surfaceData.h ) )
            {
                CalcTriYBounds( render3d );
                triList.push_back( render3d );
            }
        }
    }

    // Dispatch strip-rendering jobs: each thread owns a horizontal
    // strip of the screen so there are no write conflicts
    if( !triList.empty() )
    {
        int screenH = m_surfaceData.h;
        size_t threads = CThreadPool::Instance().threadCount();

        if( threads > 0 )
        {
            // Bin triangles into per-strip lists
            std::vector<std::vector<const CRender3d *>> stripBins( threads );
            BinTriangles( triList, stripBins, screenH, threads );

            int stripH = screenH / threads;
            std::vector<std::future<void>> futures;

            for( size_t t = 0; t < threads; ++t )
            {
                int yMin = t * stripH;
                int yMax = (t == threads - 1) ? screenH : (t + 1) * stripH;

                futures.emplace_back(
                    CThreadPool::Instance().post( RenderStrip3d, &stripBins[t], yMin, yMax ) );
            }

            for( auto & fut : futures )
                fut.get();
        }
        else
        {
            // Fallback: single-threaded
            std::vector<const CRender3d *> allTris;
            allTris.reserve( triList.size() );
            for( const auto & tri : triList )
                allTris.push_back( &tri );
            RenderStrip3d( &allTris, 0, screenH );
        }
    }
}

//
//  DESC: Render all 3D triangles within a horizontal screen strip
//
void RenderStrip3d( const std::vector<const CRender3d *> * pTriList, int yMin, int yMax )
{
    for( const auto * pTri : *pTriList )
        RenderTriStrip3d( *pTri, yMin, yMax );
}

//
//  DESC: Render a single 3D triangle with z-buffer and perspective-correct
//        texture mapping, only writing scanlines in [yMin, yMax).
//        Follows the approach from the legacy tri3D library:
//        - Edge walking with left/right slope interpolation
//        - Per-pixel z-buffer depth testing
//        - Perspective-correct texture mapping via 1/Z, U/Z, V/Z
//        - Affine subdivision every 16 pixels for speed
//
void RenderTriStrip3d( const CRender3d & render, int yMin, int yMax )
{
    // Define all the variables up here for speed reasons
    int xStart, xEnd, width, height, slopeCount(TRI);
    float u, v, z, stepU, stepV, stepZ;
    int64_t fixZ, fixStepZ;
#ifdef LIGHTING_GOURAUD
    float lr, lg, lb, stepLR, stepLG, stepLB;
#endif
#ifdef LIGHTING_PHONG
    float pnx, pny, pnz, stepPNX, stepPNY, stepPNZ;
    float phongZ, phongStepZ;
#endif
    int64_t fixTx1, fixTy1;
    uint * pDBuffer;
    int32_t * pZBuffer;

    // Fixed point scale for Z-buffer (2^26 like legacy)
    const double FIX_SCALE_Z = 67108864.0; // 2^26

    // Fixed point shift for texture coordinates (32-bit fraction for precision)
    const int TEX_SHIFT(32);
    const double FIX_SCALE_TEX = (double)(1LL << TEX_SHIFT);

    // Subdivision run length
    const int RUN_LENGTH(16);
    const int RUN_SHIFT(4);

    // Setup local variables for faster access to data
    uint screenW( render.m_pSurface->w );
    uint textureW( render.m_pText->m_size.w );
    uint textureH( render.m_pText->m_size.h );
    uint * pPixels = (uint *)render.m_pSurface->pixels;
    uint * pText = (uint *)render.m_pText->m_pData;
    int32_t * pZBuf = render.m_pZBuffer;

    // Loop to find the top vert of the triangle
    int vTop(0);
    for( int i = 1; i < TRI; ++i )
        if( render.m_vec[i].vert.y < render.m_vec[vTop].vert.y )
            vTop = i;

    // Init the slope class for managing the scan lines
    CTriangleSlope leftSlope( render.m_vec, vTop, CTriangleSlope::EST_LEFT );
    CTriangleSlope rightSlope( render.m_vec, vTop, CTriangleSlope::EST_RIGHT );

    while( slopeCount > 0 )
    {
        // Determine if the left side needs (re)initializing
        if( leftSlope.Init() )
            --slopeCount;

        // Determine if the right side needs (re)initializing
        if( rightSlope.Init() )
            --slopeCount;

        // Will the left side or the right side define
        // the starting point of the Y
        if( leftSlope.m_length < rightSlope.m_length )
        {
            height = leftSlope.m_length;

            if( (leftSlope.y + height) >= yMax )
            {
                height = yMax - leftSlope.y;
                slopeCount = 0;
            }
        }
        else
        {
            height = rightSlope.m_length;

            if( (rightSlope.y + height) >= yMax )
            {
                height = yMax - rightSlope.y;
                slopeCount = 0;
            }
        }

        ////////////////////////////////////////////
        // The real work is done from this point on.
        // This is where we spend most of our time
        ////////////////////////////////////////////

        // Skip scanlines above this strip's range in one shot
        if( leftSlope.y < yMin )
        {
            int skip = yMin - leftSlope.y;
            if( skip > height ) skip = height;
            leftSlope.Advance( skip );
            rightSlope.Advance( skip );
            height -= skip;
        }

        // Init the y index for scanline offset accumulation
        int yIndex = leftSlope.y * (int)screenW;

        // Loop for the height of the slope
        while( height-- > 0 )
        {
            // Calculate initial values
            xStart = leftSlope.m_slope.vert.x;
            xEnd = rightSlope.m_slope.vert.x;
            width = xEnd - xStart;

            // Make sure we are within the bounds of the screen
            if( ( width > 0 ) && ( xEnd > 0 ) && ( xStart < (int)screenW ) && (leftSlope.y < yMax) )
            {
                // Get the interpolated 1/W and U/W, V/W at the left edge
                z = leftSlope.m_slope.vert.z;
                u = leftSlope.m_slope.uv.u;
                v = leftSlope.m_slope.uv.v;

                // Create the step amounts for the scan line
                stepZ = (rightSlope.m_slope.vert.z - z) / width;
                stepU = (rightSlope.m_slope.uv.u - u) / width;
                stepV = (rightSlope.m_slope.uv.v - v) / width;

#ifdef LIGHTING_GOURAUD
                lr = leftSlope.m_slope.norm.x;
                lg = leftSlope.m_slope.norm.y;
                lb = leftSlope.m_slope.norm.z;

                stepLR = (rightSlope.m_slope.norm.x - lr) / width;
                stepLG = (rightSlope.m_slope.norm.y - lg) / width;
                stepLB = (rightSlope.m_slope.norm.z - lb) / width;
#endif

#ifdef LIGHTING_PHONG
                pnx = leftSlope.m_slope.norm.x;
                pny = leftSlope.m_slope.norm.y;
                pnz = leftSlope.m_slope.norm.z;
                stepPNX = (rightSlope.m_slope.norm.x - pnx) / width;
                stepPNY = (rightSlope.m_slope.norm.y - pny) / width;
                stepPNZ = (rightSlope.m_slope.norm.z - pnz) / width;

                phongZ = z;
                phongStepZ = stepZ;
#endif

                // Clip the scan-line
                if( xStart < 0 )
                {
                    float clip = -xStart;

                    z += (stepZ * clip);
                    u += (stepU * clip);
                    v += (stepV * clip);

#ifdef LIGHTING_GOURAUD
                    lr += (stepLR * clip);
                    lg += (stepLG * clip);
                    lb += (stepLB * clip);
#endif

#ifdef LIGHTING_PHONG
                    pnx += (stepPNX * clip);
                    pny += (stepPNY * clip);
                    pnz += (stepPNZ * clip);
                    phongZ += (phongStepZ * clip);
#endif

                    xStart = 0;
                    width = xEnd;
                }

                if( xEnd > (int)screenW )
                {
                    xEnd = screenW;
                    width = xEnd - xStart;
                }

                // Index into the starting point of the display and z buffers
                pDBuffer = pPixels + yIndex + xStart;
                pZBuffer = pZBuf + yIndex + xStart;

                // Init the 64-bit fixed point Z for z-buffer testing
                fixZ = (int64_t)(z * FIX_SCALE_Z);
                fixStepZ = (int64_t)(stepZ * FIX_SCALE_Z);

                ////////////////////////////////////////////
                // Perspective-correct texture mapping with
                // affine subdivision (16-pixel runs)
                // Following the legacy tri3D approach
                ////////////////////////////////////////////

                // Calculate the first real texture coordinates
                // U/W divided by 1/W recovers raw U (0-1), multiply by texture size
                float realZ = 1.0f / z;
                fixTx1 = (int64_t)((double)(u * realZ) * (double)textureW * FIX_SCALE_TEX);
                fixTy1 = (int64_t)((double)(v * realZ) * (double)textureH * FIX_SCALE_TEX);

                // Calculate subdivision loops (width / 16)
                int runLoops = width >> RUN_SHIFT;

                // Premultiply steps for subdivision
                float subUStep = stepU * RUN_LENGTH;
                float subVStep = stepV * RUN_LENGTH;
                float subZStep = stepZ * RUN_LENGTH;

                // Loop for number of subdivisions
                for( int count = 0; count < runLoops; ++count )
                {
                    int length = RUN_LENGTH;

                    // Jump ahead to next subdivision
                    float nextU = u + subUStep;
                    float nextV = v + subVStep;
                    float nextZ = z + subZStep;

                    // Calculate the next point to interpolate
                    float nextRealZ = 1.0f / nextZ;
                    int64_t fixTx2 = (int64_t)((double)(nextU * nextRealZ) * (double)textureW * FIX_SCALE_TEX);
                    int64_t fixTy2 = (int64_t)((double)(nextV * nextRealZ) * (double)textureH * FIX_SCALE_TEX);

                    // Divide by 16 via shift
                    int64_t fixTxStep = (fixTx2 - fixTx1) >> RUN_SHIFT;
                    int64_t fixTyStep = (fixTy2 - fixTy1) >> RUN_SHIFT;

#ifdef LIGHTING_GOURAUD
                    // Recover light color at start and end of subdivision
                    float lightR1 = lr * realZ;
                    float lightG1 = lg * realZ;
                    float lightB1 = lb * realZ;
                    float nextLR = lr + stepLR * RUN_LENGTH;
                    float nextLG = lg + stepLG * RUN_LENGTH;
                    float nextLB = lb + stepLB * RUN_LENGTH;
                    float lightR2 = nextLR * nextRealZ;
                    float lightG2 = nextLG * nextRealZ;
                    float lightB2 = nextLB * nextRealZ;
                    // Fixed-point light color (8.16 format for smooth interpolation)
                    int32_t fixLR = (int32_t)(lightR1 * 65536.0f);
                    int32_t fixLG = (int32_t)(lightG1 * 65536.0f);
                    int32_t fixLB = (int32_t)(lightB1 * 65536.0f);
                    int32_t fixLRStep = ((int32_t)(lightR2 * 65536.0f) - fixLR) >> RUN_SHIFT;
                    int32_t fixLGStep = ((int32_t)(lightG2 * 65536.0f) - fixLG) >> RUN_SHIFT;
                    int32_t fixLBStep = ((int32_t)(lightB2 * 65536.0f) - fixLB) >> RUN_SHIFT;
#endif

                    int64_t fixTx = fixTx1;
                    int64_t fixTy = fixTy1;

                    // Loop for width of scan-line
                    while( length-- > 0 )
                    {
                        if( *pZBuffer < (int32_t)fixZ )
                        {
                            uint texX = (uint)(fixTx >> TEX_SHIFT);
                            uint texY = (uint)(fixTy >> TEX_SHIFT);

                            // Clamp texture coordinates
                            if( texX >= textureW ) texX = textureW - 1;
                            if( texY >= textureH ) texY = textureH - 1;

                            if( render.m_shader( *(pText + texY * textureW + texX), pDBuffer, texX, texY, render.m_color ) )
                            {
                                *pZBuffer = (int32_t)fixZ;

#ifdef LIGHTING_GOURAUD
                                // Apply light color modulation to the written pixel
                                uint32_t pixel = *pDBuffer;
                                uint32_t pr = ((pixel >> 16) & 0xFF) * fixLR >> 16;
                                uint32_t pg = ((pixel >> 8)  & 0xFF) * fixLG >> 16;
                                uint32_t pb = (pixel         & 0xFF) * fixLB >> 16;
                                if( pr > 255 ) pr = 255;
                                if( pg > 255 ) pg = 255;
                                if( pb > 255 ) pb = 255;
                                *pDBuffer = (pixel & 0xFF000000) | (pr << 16) | (pg << 8) | pb;
#endif

#ifdef LIGHTING_PHONG
                                // Per-pixel Phong: recover normal and position, compute lighting
                                float pRealZ = 1.0f / phongZ;
                                CPoint<float> pixNorm( pnx * pRealZ, pny * pRealZ, pnz * pRealZ );
                                pixNorm.normalize();
                                CPoint<float> pixPos;

                                CColor<float> litColor = CSoftwareRender::computeVertexLighting( pixNorm, pixPos, *render.m_pLights );

                                uint32_t pixel = *pDBuffer;
                                uint32_t pr = (uint32_t)(((pixel >> 16) & 0xFF) * litColor.r);
                                uint32_t pg = (uint32_t)(((pixel >> 8)  & 0xFF) * litColor.g);
                                uint32_t pb = (uint32_t)(( pixel        & 0xFF) * litColor.b);
                                if( pr > 255 ) pr = 255;
                                if( pg > 255 ) pg = 255;
                                if( pb > 255 ) pb = 255;
                                *pDBuffer = (pixel & 0xFF000000) | (pr << 16) | (pg << 8) | pb;
#endif
                            }
                        }

                        fixZ += fixStepZ;
                        fixTx += fixTxStep;
                        fixTy += fixTyStep;
#ifdef LIGHTING_GOURAUD
                        fixLR += fixLRStep;
                        fixLG += fixLGStep;
                        fixLB += fixLBStep;
#endif
#ifdef LIGHTING_PHONG
                        pnx += stepPNX;
                        pny += stepPNY;
                        pnz += stepPNZ;
                        phongZ += phongStepZ;
#endif
                        ++pDBuffer;
                        ++pZBuffer;
                    }

                    // Advance u, v, z to the next subdivision point
                    u = nextU;
                    v = nextV;
                    z = nextZ;
                    realZ = nextRealZ;
#ifdef LIGHTING_GOURAUD
                    lr = nextLR;
                    lg = nextLG;
                    lb = nextLB;
#endif

                    // Reuse the last calculations as the first
                    fixTx1 = fixTx2;
                    fixTy1 = fixTy2;
                }

                // Calculate remainder of scan-line left to rasterize
                int length = width & (RUN_LENGTH - 1);

                if( length > 0 )
                {
                    // Jump ahead to the remainder
                    float nextU = u + (stepU * length);
                    float nextV = v + (stepV * length);
                    float nextZ = z + (stepZ * length);

                    // Calculate the next point to interpolate
                    float nextRealZ = 1.0f / nextZ;
                    int64_t fixTx2 = (int64_t)((double)(nextU * nextRealZ) * (double)textureW * FIX_SCALE_TEX);
                    int64_t fixTy2 = (int64_t)((double)(nextV * nextRealZ) * (double)textureH * FIX_SCALE_TEX);

                    int64_t fixTxStep = (fixTx2 - fixTx1) / length;
                    int64_t fixTyStep = (fixTy2 - fixTy1) / length;

#ifdef LIGHTING_GOURAUD
                    // Recover light color at start and end of remainder
                    realZ = 1.0f / z;
                    float lightR1 = lr * realZ;
                    float lightG1 = lg * realZ;
                    float lightB1 = lb * realZ;
                    float nextLR = lr + stepLR * length;
                    float nextLG = lg + stepLG * length;
                    float nextLB = lb + stepLB * length;
                    float lightR2 = nextLR * nextRealZ;
                    float lightG2 = nextLG * nextRealZ;
                    float lightB2 = nextLB * nextRealZ;
                    // Fixed-point light color (8.16 format for smooth interpolation)
                    int32_t fixLR = (int32_t)(lightR1 * 65536.0f);
                    int32_t fixLG = (int32_t)(lightG1 * 65536.0f);
                    int32_t fixLB = (int32_t)(lightB1 * 65536.0f);
                    int32_t fixLRStep = ((int32_t)(lightR2 * 65536.0f) - fixLR) / length;
                    int32_t fixLGStep = ((int32_t)(lightG2 * 65536.0f) - fixLG) / length;
                    int32_t fixLBStep = ((int32_t)(lightB2 * 65536.0f) - fixLB) / length;
#endif

                    int64_t fixTx = fixTx1;
                    int64_t fixTy = fixTy1;

                    // Loop for remainder width
                    while( length-- > 0 )
                    {
                        if( *pZBuffer < (int32_t)fixZ )
                        {
                            uint texX = (uint)(fixTx >> TEX_SHIFT);
                            uint texY = (uint)(fixTy >> TEX_SHIFT);

                            // Clamp texture coordinates
                            if( texX >= textureW ) texX = textureW - 1;
                            if( texY >= textureH ) texY = textureH - 1;

                            if( render.m_shader( *(pText + texY * textureW + texX), pDBuffer, texX, texY, render.m_color ) )
                            {
                                *pZBuffer = (int32_t)fixZ;

#ifdef LIGHTING_GOURAUD
                                // Apply light color modulation to the written pixel
                                uint32_t pixel = *pDBuffer;
                                uint32_t pr = ((pixel >> 16) & 0xFF) * fixLR >> 16;
                                uint32_t pg = ((pixel >> 8)  & 0xFF) * fixLG >> 16;
                                uint32_t pb = (pixel         & 0xFF) * fixLB >> 16;
                                if( pr > 255 ) pr = 255;
                                if( pg > 255 ) pg = 255;
                                if( pb > 255 ) pb = 255;
                                *pDBuffer = (pixel & 0xFF000000) | (pr << 16) | (pg << 8) | pb;
#endif

#ifdef LIGHTING_PHONG
                                // Per-pixel Phong: recover normal and position, compute lighting
                                float pRealZ = 1.0f / phongZ;
                                CPoint<float> pixNorm( pnx * pRealZ, pny * pRealZ, pnz * pRealZ );
                                pixNorm.normalize();
                                CPoint<float> pixPos;

                                CColor<float> litColor = CSoftwareRender::computeVertexLighting( pixNorm, pixPos, *render.m_pLights );

                                uint32_t pixel = *pDBuffer;
                                uint32_t pr = (uint32_t)(((pixel >> 16) & 0xFF) * litColor.r);
                                uint32_t pg = (uint32_t)(((pixel >> 8)  & 0xFF) * litColor.g);
                                uint32_t pb = (uint32_t)(( pixel        & 0xFF) * litColor.b);
                                if( pr > 255 ) pr = 255;
                                if( pg > 255 ) pg = 255;
                                if( pb > 255 ) pb = 255;
                                *pDBuffer = (pixel & 0xFF000000) | (pr << 16) | (pg << 8) | pb;
#endif
                            }
                        }

                        fixZ += fixStepZ;
                        fixTx += fixTxStep;
                        fixTy += fixTyStep;
#ifdef LIGHTING_GOURAUD
                        fixLR += fixLRStep;
                        fixLG += fixLGStep;
                        fixLB += fixLBStep;
#endif
#ifdef LIGHTING_PHONG
                        pnx += stepPNX;
                        pny += stepPNY;
                        pnz += stepPNZ;
                        phongZ += phongStepZ;
#endif
                        ++pDBuffer;
                        ++pZBuffer;
                    }
                }
            }

            leftSlope.Inc();
            rightSlope.Inc();
            yIndex += screenW;
        }
    }
}
