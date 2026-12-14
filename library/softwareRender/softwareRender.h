
//
//  FILE:  softwareRender.h
//  DESC:  Software Rendering device
//

#ifndef __software_render_h__
#define __software_render_h__

// Standard lib dependencies
#include <string>
#include <vector>
#include <future>

// Game lib dependencies
#include <common/defs.h>
#include <common/size.h>
#include <common/color.h>
#include <common/point.h>
#include <common/rect.h>
#include <common/texture.h>
#include <common/vertex.h>
#include <common/light.h>
#include <common/lightdefs.h>
#include <softwareRender/renderdefs.h>
#include <softwareRender/render2d.h>
#include <softwareRender/render3d.h>

// Forward declaration(s)
class CMatrix;
class IFrameBuffer;
class CVisualComponent2d;
class CVisualComponent3d;

class CSoftwareRender
{
public:

    // Get the instance of the singleton class
    static CSoftwareRender & Instance()
    {
        static CSoftwareRender softwareRender;
        return softwareRender;
    }

    // Set the surface data from a framebuffer
    void setSurface( IFrameBuffer * pFrameBuffer );

    // Render 2D (orthographic)
    void render2D( const CMatrix & matrix, const CVisualComponent2d & visualComponent );

    // Collect 2D draws until end2DBatch() so they render with one strip dispatch
    void begin2DBatch();
    void end2DBatch();

    // Clip 2D draws to a rect in screen pixels (x2 and y2 exclusive), or stop clipping
    void setClipRect( const CRect<int> & rect );
    void clearClipRect();

    // Render 3D (perspective with z-buffer)
    void render3D( const CMatrix & matrix, const CMatrix & modelViewMatrix, const CVisualComponent3d & visualComponent );

    // Clear the z-buffer
    void clearZBuffer();

    // Clear the part of the stencil buffer that 2D draws wrote since the last clear
    void clearStencilBuffer();

    // The color the finished frame is multiplied by, as Vulkan's additive
    // color: white leaves it alone, black fades it out. Scripts set it.
    void setAdditiveColor( const CColor<float> & color );
    const CColor<float> & getAdditiveColor() const;

    // Multiply the finished frame by the additive color, unless it's white
    void applyAdditiveColor();

    // Get the aspect-locked 2D display rect
    const CSize<float> & getHalfDisplay() const;
    const CSize<float> & getDisplayOffset() const;

private:

    // Constructor
    CSoftwareRender();

    // Destructor
    ~CSoftwareRender();

    // Render the collected 2D triangles
    void flush2D();

    // Struct for unique transformed positions
    struct SUniqueVert
    {
        CPoint<float> pos;  // Clip-space position (x, y, z from matrix transform)
        float w;            // Clip-space W (represents -eye.z for PerspectiveFovRH)
    };

    // Struct for clipping interpolation (stack-local, not per-mesh)
    struct SClipVert
    {
        CPoint<float> pos;
        float w;
        float u, v;
        CPoint<float> norm;
    };

public:

    // Compute lighting color from a normal and position against a light list
    static CColor<float> computeVertexLighting(
        const CPoint<float> & transNorm,
        const CPoint<float> & viewPos,
        const std::vector<CLight> & lights );

private:

    // Surface data for the render target
    CSurfaceData m_surfaceData;

    // Half size of full framebuffer (used by 3D perspective)
    CSize<float> m_halfScreen;

    // Aspect-locked display rect for 2D orthographic rendering
    CSize<float> m_halfDisplay;
    CSize<float> m_displayOffset;

    // Z-buffer for 3D depth testing
    std::vector<int32_t> m_zBuffer;

    // Stencil buffer for 2D masking and the screen rect written since the last clear
    std::vector<uint8_t> m_stencilBuffer;
    CRect<int> m_stencilDirty;
    bool m_stencilIsDirty;

    // 2D clip rect in screen pixels
    CRect<int> m_clipRect;
    bool m_clipEnabled;

    // The color the finished frame is multiplied by
    CColor<float> m_additiveColor;

    // 1x1 white texture sampled by untextured (solid) 2D draws
    uint32_t m_whiteTexel;
    CTexture m_whiteTexture;

    // Collected 2D triangles and their per-strip bins (reused to avoid per-draw allocation)
    std::vector<CRender2d> m_tri2DList;
    std::vector<std::vector<const CRender2d *>> m_stripBins2D;
    std::vector<std::future<void>> m_futures2D;
    bool m_batch2D;

    // Reusable scratch buffers for transformed vertices (avoids per-draw heap allocation)
    std::vector<CVertex> m_transVerts2D;

    // Reusable scratch buffer for unique transformed positions
    std::vector<SUniqueVert> m_transUniqueVerts;

    // Reusable scratch buffer for transformed normals (per-vertex)
    std::vector<CPoint<float>> m_transNormals;

    // Default lights (ambient + directional)
    std::vector<CLight> m_defaultLights;

};

#endif
