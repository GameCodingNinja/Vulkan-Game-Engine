
//
//  FILE:  render2d.h
//  DESC:  Render data passed to worker threads for
//         2D triangle rasterization
//

#pragma once

// Game lib dependencies
#include <softwareRender/renderdefs.h>

// Forward declaration(s)
class CTexture;

class CRender2d
{
public:

    CRender2d( const CTexture * pText, CSurfaceData * pSurface, const CColor<uint32_t> & color, FragmentShaderFunc shader = nullptr ) :
        m_pText(pText),
        m_pSurface(pSurface),
        m_color(color),
        m_shader(shader),
        m_clipX1(0),
        m_clipY1(0),
        m_clipX2(pSurface->w),
        m_clipY2(pSurface->h),
        m_stencilOp(ERasterStencil::OFF),
        m_stencilRef(0)
    {
        if( m_shader == nullptr )
            m_shader = NShaderDefault::shaderDefault;
    }

    // Texture pointer
    const CTexture * m_pText;

    // Surface data pointer
    CSurfaceData * m_pSurface;

    // Color modulation (0-255 fixed-point, 255 = 1.0 = no change)
    CColor<uint32_t> m_color;

    // The fragment shader function called per pixel
    FragmentShaderFunc m_shader;

    // Three 2D vertexes
    CVertex m_vec[TRI];

    // Cached triangle Y bounds for strip binning
    float m_triYMin;
    float m_triYMax;

    // Clip rect in screen pixels (x2 and y2 are exclusive), always inside the surface
    int m_clipX1;
    int m_clipY1;
    int m_clipX2;
    int m_clipY2;

    // Stencil operation and reference value
    ERasterStencil m_stencilOp;
    uint8_t m_stencilRef;

    // Cull if the projected points are outside the clip rect
    bool Cull()
    {
        int XMinInVis(0), XMaxInVis(0), YMinInVis(0), YMaxInVis(0);

        // Determine location of panel's 2D points
        for( int i = 0; i < TRI; ++i )
        {
            if( m_vec[ i ].vert.x < m_clipX1 )
                ++XMinInVis;

            else if( m_vec[ i ].vert.x > m_clipX2 )
                ++XMaxInVis;

            if( m_vec[ i ].vert.y < m_clipY1 )
                ++YMinInVis;

            else if( m_vec[ i ].vert.y > m_clipY2 )
                ++YMaxInVis;
        }

        if( TRI > XMinInVis && TRI > YMinInVis && 
            TRI > XMaxInVis && TRI > YMaxInVis )
            return false;

        return true;
    }
};
