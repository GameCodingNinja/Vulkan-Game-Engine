
//
//  FILE:  vulkandefs.h
//  DESC:  Render types object data uses, without the Vulkan headers
//

#ifndef __vulkandefs_h__
#define __vulkandefs_h__

// Standard lib dependencies
#include <cstdint>

// The blend modes, picked by an object data <shader name>. 2D and 3D
// pipelines come in one of each.
enum class EBlendMode : uint8_t
{
    NO_BLEND,           // default: the texel, no blending (OPAQUE is a wingdi.h macro)
    ALPHA_BLEND,        // alphaBlend: the texel, blended by its alpha
    TINT_ALPHA_BLEND,   // tintAlphaBlend and solidAlphaBlend: texel times color, blended
    COUNT
};

// How a draw samples its texture, picked by an object data <texture filter>
enum class ETextureFilter : uint8_t
{
    NEAREST,    // nearest: the nearest texel of the full-size image
    LINEAR      // linear: blended between texels and mipmaps (trilinear)
};

// The stencil mode, picked by an object data <stencil mode>. 2D pipelines
// come in one of each.
enum class EStencilMode : uint8_t
{
    OFF,
    WRITE,          // Writes the reference where the texel isn't fully transparent; no color
    TEST_EQUAL,     // Draws where the stencil equals the reference
    TEST_NOT_EQUAL  // Draws where it doesn't
};

#endif
