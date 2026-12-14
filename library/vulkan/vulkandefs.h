
//
//  FILE:  vulkandefs.h
//  DESC:  Render types object data uses, without the Vulkan headers
//

#ifndef __vulkandefs_h__
#define __vulkandefs_h__

// Standard lib dependencies
#include <cstdint>

// The 2D pipelines, picked by an object data <shader name>
enum class EPipeline2D : uint8_t
{
    NO_BLEND,           // default: the texel, no blending (OPAQUE is a wingdi.h macro)
    ALPHA_BLEND,        // alphaBlend: the texel, blended by its alpha
    TINT_ALPHA_BLEND,   // tintAlphaBlend and solidAlphaBlend: texel times color, blended
    COUNT
};

#endif
