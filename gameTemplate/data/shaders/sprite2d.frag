#version 450
#extension GL_GOOGLE_include_directive : require

// 2D sprites, fonts, and solid quads. Solid quads sample the white texture
// at index 0. TINT multiplies the texel by the vertex color (the
// tintAlphaBlend and solidAlphaBlend shaders); without it the texel is
// drawn as is (default and alphaBlend). Blending is pipeline state.
// DISCARD_TRANSPARENT is set for stencil masks, which write the stencil
// only where the texel isn't fully transparent.

layout(constant_id = 0) const bool TINT = false;
layout(constant_id = 1) const bool DISCARD_TRANSPARENT = false;

#include "frame.glsl"

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec4 inColor;
layout(location = 2) flat in uint inTexIndex;

layout(location = 0) out vec4 outColor;

void main()
{
    // The nearest sampler, full size only, so 1:1 art stays exact
    vec4 color = texture( sampler2D( textures[nonuniformEXT(inTexIndex)], samplers[0] ), inUV );

    if( DISCARD_TRANSPARENT && (color.a == 0.0) )
        discard;

    if( TINT )
        color *= inColor;

    outColor = vec4( color.rgb * frame.additiveColor.rgb, color.a );
}
