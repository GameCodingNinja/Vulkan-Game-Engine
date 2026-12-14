#version 450
#extension GL_GOOGLE_include_directive : require

// 3D meshes. The draw's data is draws[gl_InstanceIndex]; CVulkanRender
// draws each mesh as one instance whose first instance is the draw's index.
// PHONG (lightdefs.h's LIGHTING_PHONG) lights each pixel in the fragment
// shader; without it the vertices are lit here (Gouraud).

#include "frame.glsl"

layout(constant_id = 2) const bool PHONG = false;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) in vec3 inNormal;

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec3 outLight;     // Gouraud: the lit color
layout(location = 2) out vec3 outNormal;    // Phong: world normal and position
layout(location = 3) out vec3 outWorldPos;
layout(location = 4) flat out uint outDrawIndex;

void main()
{
    SDraw3D draw = draws[gl_InstanceIndex];

    // The projection is Y up; Vulkan's clip space is Y down. Its depth is
    // already 0 to 1.
    gl_Position = draw.mvp * vec4( inPos, 1.0 );
    gl_Position.y = -gl_Position.y;

    // The world matrix's rotation and scale, then normalized, as the
    // software renderer did
    vec3 normal = normalize( mat3( draw.world ) * inNormal );
    vec3 worldPos = (draw.world * vec4( inPos, 1.0 )).xyz;

    outUV = inUV;
    outNormal = normal;
    outWorldPos = worldPos;
    outDrawIndex = gl_InstanceIndex;
    outLight = PHONG ? vec3( 1.0 ) : computeLighting( normal, worldPos, draw.eyePos.xyz, draw.lightOffset, draw.lightCount );
}
