#version 450
#extension GL_EXT_nonuniform_qualifier : require

// 2D sprites, fonts, and solid quads. Solid quads sample the white texture
// at index 0. TINT multiplies the texel by the vertex color (the
// tintAlphaBlend and solidAlphaBlend shaders); without it the texel is
// drawn as is (default and alphaBlend). Blending is pipeline state.
// DISCARD_TRANSPARENT is set for stencil masks, which write the stencil
// only where the texel isn't fully transparent.

layout(constant_id = 0) const bool TINT = false;
layout(constant_id = 1) const bool DISCARD_TRANSPARENT = false;

// Must match CVulkanRender::MAX_TEXTURES
layout(set = 0, binding = 0) uniform sampler2D textures[4096];

// The scripts' CVisual additive color, set once per frame. The finished
// frame is multiplied by it, which blending makes the same as multiplying
// each draw.
layout(push_constant) uniform SFrameConstants
{
    vec4 additiveColor;
} frameConstants;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec4 inColor;
layout(location = 2) flat in uint inTexIndex;

layout(location = 0) out vec4 outColor;

void main()
{
    vec4 color = texture( textures[nonuniformEXT(inTexIndex)], inUV );

    if( DISCARD_TRANSPARENT && (color.a == 0.0) )
        discard;

    if( TINT )
        color *= inColor;

    outColor = vec4( color.rgb * frameConstants.additiveColor.rgb, color.a );
}
