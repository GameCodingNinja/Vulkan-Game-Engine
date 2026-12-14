#version 450
#extension GL_GOOGLE_include_directive : require

// 3D meshes: the texel, times the color with TINT, times the light, times
// the frame's additive color. Blending is pipeline state.

#include "frame.glsl"

layout(constant_id = 0) const bool TINT = false;
layout(constant_id = 2) const bool PHONG = false;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec3 inLight;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inWorldPos;
layout(location = 4) flat in uint inDrawIndex;

layout(location = 0) out vec4 outColor;

void main()
{
    SDraw3D draw = draws[inDrawIndex];

    vec4 color = texture( sampler2D( textures[nonuniformEXT(draw.texIndex)], samplers[1] ), inUV );

    if( TINT )
        color *= draw.color;

    vec3 light = PHONG ?
        computeLighting( normalize( inNormal ), inWorldPos, draw.eyePos.xyz, draw.lightOffset, draw.lightCount ) :
        inLight;

    outColor = vec4( color.rgb * light * frame.additiveColor.rgb, color.a );
}
