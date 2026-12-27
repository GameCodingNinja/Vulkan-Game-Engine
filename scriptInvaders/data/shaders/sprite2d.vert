#version 450

// 2D sprites, fonts, and solid quads. CVulkanRender transforms each vertex
// on the CPU to Vulkan clip space (Y down) inside the 2D display rect's
// viewport, so the shader passes it through.

layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) in vec4 inColor;
layout(location = 3) in uint inTexIndex;

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec4 outColor;
layout(location = 2) flat out uint outTexIndex;

void main()
{
    gl_Position = vec4( inPos, 0.0, 1.0 );
    outUV = inUV;
    outColor = inColor;
    outTexIndex = inTexIndex;
}
