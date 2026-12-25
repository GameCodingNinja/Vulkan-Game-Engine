// The descriptor sets every shader shares, and the lighting the 3D mesh
// shaders run. Included, not compiled on its own.

#ifndef SINGLE_TEXTURE
#extension GL_EXT_nonuniform_qualifier : require

// Must match CVulkanRender::MAX_TEXTURES
layout(set = 0, binding = 0) uniform texture2D textures[4096];

// 0: nearest, full size only. 1: linear with mipmaps (trilinear).
layout(set = 0, binding = 1) uniform sampler samplers[2];
#else
// Fallback mode for GPUs without descriptor indexing: set 0 holds one
// combined image sampler, bound by CVulkanRender for each draw.
layout(set = 0, binding = 0) uniform sampler2D fallbackTexture;
#endif

// Set in a draw's texture slot to sample with samplers[1]. Must match
// CVulkanRender::LINEAR_FILTER_BIT.
const uint LINEAR_FILTER_BIT = 0x80000000u;

// Sample a draw's texture with the sampler its slot's top bit picks
vec4 sampleTexture( uint texIndex, vec2 uv )
{
#ifdef SINGLE_TEXTURE
    return texture( fallbackTexture, uv );
#else
    uint slot = texIndex & ~LINEAR_FILTER_BIT;
    uint samplerIndex = texIndex >> 31;

    // The combined sampler is marked non-uniform too: a 2D batch mixes
    // textures and filters, and the sample instruction reads this value
    return texture( nonuniformEXT( sampler2D( textures[nonuniformEXT(slot)], samplers[nonuniformEXT(samplerIndex)] ) ), uv );
#endif
}

// Set once per frame. The scripts' CVisual additive color multiplies every
// draw, which blending makes the same as multiplying the finished frame.
layout(set = 1, binding = 0) uniform SFrame
{
    vec4 additiveColor;
} frame;

// A 3D draw, picked by gl_InstanceIndex. Matches CVulkanRender::SDraw3DData.
struct SDraw3D
{
    mat4 mvp;
    mat4 world;
    vec4 color;
    vec4 eyePos;        // The camera's world position
    uint lightOffset;   // The draw's lights in lights[]
    uint lightCount;
    uint texIndex;
    uint pad;
};

layout(std430, set = 1, binding = 1) readonly buffer SDraws3D
{
    SDraw3D draws[];
};

// Matches CVulkanRender::SLightData and ELightType
const uint LIGHT_AMBIENT = 0;
const uint LIGHT_DIRECTIONAL = 1;
const uint LIGHT_POINT = 2;
const uint LIGHT_SPOT = 3;

struct SLight
{
    vec4 color;         // rgb: color times intensity
    vec4 position;      // World space
    vec4 direction;     // World space, normalized
    float radius;
    float innerCone;    // Cosines of the half angles
    float outerCone;
    float shininess;
    uint type;
    uint specular;
    uint pad0;
    uint pad1;
};

layout(std430, set = 1, binding = 2) readonly buffer SLights
{
    SLight lights[];
};

// The light reaching a surface, clamped to 1: ambient, then N.L diffuse
// and reflected specular for the rest, faded linearly to 0 at the radius
// and, for spot lights, between the inner and outer cones. Positions are
// world space.
vec3 computeLighting( vec3 normal, vec3 worldPos, vec3 eyePos, uint lightOffset, uint lightCount )
{
    vec3 lit = vec3( 0.0 );
    vec3 toEye = normalize( eyePos - worldPos );

    for( uint i = lightOffset; i < lightOffset + lightCount; ++i )
    {
        SLight light = lights[i];

        if( light.type == LIGHT_AMBIENT )
        {
            lit += light.color.rgb;
        }
        else
        {
            vec3 toLight;
            float atten = 1.0;

            if( light.type == LIGHT_DIRECTIONAL )
            {
                toLight = -light.direction.xyz;
            }
            else
            {
                toLight = light.position.xyz - worldPos;
                float dist = length( toLight );

                if( dist >= light.radius )
                    continue;

                toLight = (dist > 0.0) ? (toLight / dist) : vec3( 0.0 );
                atten = 1.0 - (dist / light.radius);

                if( light.type == LIGHT_SPOT )
                {
                    float spotDot = dot( -toLight, light.direction.xyz );

                    if( spotDot <= light.outerCone )
                        continue;

                    if( spotDot < light.innerCone )
                        atten *= (spotDot - light.outerCone) / (light.innerCone - light.outerCone);
                }
            }

            float NdotL = max( dot( normal, toLight ), 0.0 );
            lit += light.color.rgb * (NdotL * atten);

            if( (light.specular != 0) && (NdotL > 0.0) )
            {
                vec3 reflected = (2.0 * NdotL * normal) - toLight;
                float spec = dot( reflected, toEye );

                if( spec > 0.0 )
                    lit += light.color.rgb * (pow( spec, light.shininess ) * atten);
            }
        }
    }

    return min( lit, vec3( 1.0 ) );
}
