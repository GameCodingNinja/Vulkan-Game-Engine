
//
//  FILE:  renderdefs.h
//  DESC:  Render type definitions and shader interface
//

#pragma once

// Standard lib dependencies
#include <cstdint>

// Game lib dependencies
#include <common/vertex.h>
#include <common/color.h>
#include <common/defs.h>

//
//  Surface data struct for the render pipeline
//
struct CSurfaceData
{
    uint32_t* pixels = nullptr;
    uint8_t* stencil = nullptr;
    int w = 0;
    int h = 0;
};

//
//  Stencil mode set per object in object data
//
enum class EStencilMode : uint8_t
{
    OFF,
    WRITE,
    TEST_EQUAL,
    TEST_NOT_EQUAL
};

//
//  Stencil operation the 2D rasterizer runs for a triangle.
//  WRITE becomes WRITE_SPAN for untextured draws (fills the span) and
//  WRITE_ALPHA for textured draws (writes where texel alpha is not 0).
//
enum class ERasterStencil : uint8_t
{
    OFF,
    WRITE_SPAN,
    WRITE_ALPHA,
    TEST_EQUAL,
    TEST_NOT_EQUAL
};

//
//  Fragment shader function signature.
//  The rasterizer calls this once per pixel.
//
typedef bool (*FragmentShaderFunc)( uint32_t texel, uint32_t * pDBuffer, uint32_t texU, uint32_t texV, const CColor<uint32_t> & color );

//
//  Default fallback shader (engine-side, no game dependency)
//
namespace NShaderDefault
{
    inline bool shaderDefault( uint32_t texel, uint32_t * pDBuffer, uint32_t texU, uint32_t texV, const CColor<uint32_t> & color )
    {
        *pDBuffer = texel;
        return true;
    }
}
