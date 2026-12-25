
//
//  FILE:  vulkanrender.h
//  DESC:  Draws with Vulkan: the 2D and 3D pipelines, the bindless texture
//         array, the 3D meshes, and each frame's draws, lights, clip rects,
//         and additive color
//

#ifndef __vulkanrender_h__
#define __vulkanrender_h__

// Physical component dependency
#include <vulkan/vulkandevice.h>
#include <vulkan/vulkandefs.h>

// Game lib dependencies
#include <common/size.h>
#include <common/color.h>
#include <common/rect.h>
#include <common/light.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <mutex>

// Forward declaration(s)
class CMatrix;
class CTexture;
class CCamera;
class CVisualComponent2d;
class CVisualComponent3d;

class CVulkanRender
{
public:

    // The bindless texture array's size. Must match the shaders.
    static constexpr uint32_t MAX_TEXTURES = 4096;

    // Set in a draw's texture slot to sample with the linear sampler
    // instead of the nearest one. Must match the shaders.
    static constexpr uint32_t LINEAR_FILTER_BIT = 0x80000000;

    // Get the instance
    static CVulkanRender & Instance()
    {
        static CVulkanRender vulkanRender;
        return vulkanRender;
    }

    // Create the pipelines, the texture array, and the white texture.
    // CVulkanDevice::create() comes first.
    void init();

    // Free everything, textures and meshes included. Comes before
    // CVulkanDevice::destroy().
    void destroy();

    // Get the blend mode for an object data shader name. Throws on a name
    // with no blend mode.
    static EBlendMode getBlendMode( const std::string & shaderName );

    // Get the texture filter for an object data <texture filter> value.
    // Throws on a value that isn't nearest or linear.
    static ETextureFilter getTextureFilter( const std::string & filterName );

    // Upload a texture's pixels, with mipmaps, and give it a slot in the
    // texture array. Any thread may call it.
    void createTexture( CTexture & texture );

    // Free a texture's GPU copy and its slot
    void deleteTexture( CTexture & texture );

    // Upload a 3D mesh's CVertex vertices and indexes to the GPU, once per
    // group and name (its mesh file or quad VBO name). Any thread may call
    // it. Returns the mesh's index, which is never 0.
    uint32_t createMesh( const std::string & group, const std::string & name,
                         const float * pVBO, int vertexCount, const uint * pIBO, int indexCount );

    // Free a group's meshes
    void deleteMeshGroup( const std::string & group );

    // Set the window size the 2D display rect is fitted to
    void setDisplaySize( const CSize<int> & size );

    // Get the aspect-locked 2D display rect
    const CSize<float> & getHalfDisplay() const;
    const CSize<float> & getDisplayOffset() const;

    // Start collecting the frame's draws
    void beginFrame();

    // Add a 2D draw. Draws keep their order; a frame batches 2D draws into
    // as few GPU draws as their pipelines, stencil states, and clip rects
    // allow.
    void render2D( const CMatrix & matrix, const CVisualComponent2d & visualComponent );

    // Add a 3D draw
    void render3D( const CMatrix & mvpMatrix, const CMatrix & worldMatrix, const CCamera & camera,
                   const CVisualComponent3d & visualComponent );

    // Clip 2D draws to a rect in window pixels (x2 and y2 exclusive), or stop clipping
    void setClipRect( const CRect<int> & rect );
    void clearClipRect();

    // Draw 2D into a rect in window pixels (x2 and y2 exclusive), or restore
    // the full aspect-locked 2D display rect
    void setViewport( const CRect<float> & rect );
    void clearViewport();

    // The color the finished frame is multiplied by, as Vulkan's additive
    // color: white leaves it alone, black fades it out. Scripts set it.
    void setAdditiveColor( const CColor<float> & color );
    const CColor<float> & getAdditiveColor() const;

    // Record the collected draws, submit them, and present the frame
    void endFrame();

private:

    // Constructor
    CVulkanRender();

    // Destructor
    ~CVulkanRender();

    // Create the samplers, the descriptor set layouts, the sets, and the
    // pipeline layout
    void createDescriptors();

    // Create the 2D and 3D pipelines
    void createPipelines();

    // Load a SPIR-V shader
    VkShaderModule createShaderModule( const std::string & filePath );

    // Make a buffer hold at least this many bytes, for a frame whose fence
    // has been waited on
    void growBuffer( VkBuffer & buffer, VmaAllocation & allocation, void *& pData,
                     VkDeviceSize & capacity, VkDeviceSize size, VkBufferUsageFlags usage );

    // Point a frame's descriptor set at its buffers
    void writeFrameDescriptors( uint32_t frameIndex );

    // Fallback mode: make the frame's texture descriptor sets for the
    // textures its draws use, keyed by texIndex (slot plus filter bit)
    void prepareFallbackTextureSets( uint32_t frameIndex, std::map<uint32_t, VkDescriptorSet> & setMap );

    // Add a light list to the frame's lights, once per frame, and get
    // where it starts
    uint32_t addLights( const std::vector<CLight> & lightVec );

private:

    // The stencil modes, as 2D pipeline variants
    static constexpr int STENCIL_MODE_COUNT = 4;

    // A 2D vertex, transformed to clip space on the CPU
    struct SVertex2D
    {
        float x, y;
        float u, v;
        float r, g, b, a;
        uint32_t texIndex;
    };

    // A 3D draw's data, read by the shaders as draws[gl_InstanceIndex].
    // Matches SDraw3D in frame.glsl.
    struct SDraw3DData
    {
        float mvp[16];
        float world[16];
        float color[4];
        float eyePos[4];
        uint32_t lightOffset;
        uint32_t lightCount;
        uint32_t texIndex;
        uint32_t pad;
    };

    // A light, as the shaders read it. Matches SLight in frame.glsl.
    struct SLightData
    {
        float color[4];
        float position[4];
        float direction[4];
        float radius;
        float innerCone;
        float outerCone;
        float shininess;
        uint32_t type;
        uint32_t specular;
        uint32_t pad0;
        uint32_t pad1;
    };

    // A GPU draw: a run of 2D indexes drawn with one pipeline, stencil
    // state, clip rect, and viewport, or one 3D mesh
    struct SDraw
    {
        bool is3D;
        EBlendMode blendMode;
        EStencilMode stencilMode;
        uint8_t stencilRef;
        VkRect2D scissor;
        VkViewport viewport;
        uint32_t firstIndex;
        uint32_t indexCount;
        uint32_t meshIndex;
        uint32_t draw3DIndex;
        uint32_t texIndex;      // Fallback mode: texture slot plus filter bit
    };

    // A texture array slot's image
    struct STextureSlot
    {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
    };

    // A 3D mesh's device-local vertex and index buffers
    struct SMesh
    {
        VkBuffer vertexBuffer = VK_NULL_HANDLE;
        VmaAllocation vertexAllocation = VK_NULL_HANDLE;
        VkBuffer indexBuffer = VK_NULL_HANDLE;
        VmaAllocation indexAllocation = VK_NULL_HANDLE;
    };

    // Copy a mesh to new device-local buffers
    void uploadMesh( SMesh & mesh, const float * pVBO, int vertexCount, const uint * pIBO, int indexCount );

    // A host-visible buffer a frame in flight writes
    struct SFrameBuffer
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        void * pData = nullptr;
        VkDeviceSize capacity = 0;
    };

    // A frame in flight's buffers and the descriptor set that points at them
    struct SFrameData
    {
        SFrameBuffer vertex2D;
        SFrameBuffer index2D;
        SFrameBuffer frameUniform;
        SFrameBuffer draw3D;
        SFrameBuffer light;
        VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

        // Fallback mode's set 0 pool and its capacity
        VkDescriptorPool fallbackPool = VK_NULL_HANDLE;
        uint32_t fallbackPoolCapacity = 0;
    };

    bool m_initialized;
    bool m_bindlessSupported;

    // 0: nearest, full size only. 1: linear with mipmaps (trilinear).
    VkSampler m_samplerAry[2];

    // Set 0 in bindless mode: the texture array and the samplers.
    // Set 0 in fallback mode: one combined image sampler. Set 1: a frame's uniform,
    // 3D draws, and lights.
    VkDescriptorSetLayout m_textureSetLayout;
    VkDescriptorSetLayout m_frameSetLayout;
    VkDescriptorPool m_texturePool;
    VkDescriptorPool m_framePool;
    VkDescriptorSet m_textureSet;
    VkPipelineLayout m_pipelineLayout;

    VkPipeline m_pipeline2DAry[static_cast<int>(EBlendMode::COUNT)][STENCIL_MODE_COUNT];
    VkPipeline m_pipeline3DAry[static_cast<int>(EBlendMode::COUNT)];

    // The texture array's slots. Slot 0 is the white texture solid draws use.
    // Guarded by m_textureMutex, since the load thread creates textures.
    std::mutex m_textureMutex;
    std::vector<STextureSlot> m_textureSlotVec;
    std::vector<uint32_t> m_freeSlotVec;

    // The meshes, by index, and each group's indexes by mesh name. Index 0
    // is never used. Guarded by m_meshMutex, since the load thread creates
    // meshes.
    std::mutex m_meshMutex;
    std::vector<SMesh> m_meshVec;
    std::vector<uint32_t> m_freeMeshVec;
    std::map<std::string, std::map<std::string, uint32_t>> m_meshGroupMap;

    SFrameData m_frameDataAry[CVulkanDevice::MAX_FRAMES_IN_FLIGHT];

    // The frame's draws, collected until endFrame()
    std::vector<SVertex2D> m_vertex2DVec;
    std::vector<uint32_t> m_index2DVec;
    std::vector<SDraw3DData> m_draw3DDataVec;
    std::vector<SLightData> m_lightDataVec;
    std::vector<SDraw> m_drawVec;

    // The light lists the frame's lights hold, and where each starts
    std::vector<std::pair<const std::vector<CLight> *, uint32_t>> m_lightListVec;

    // The lights a 3D draw gets when its strategy sets none
    std::vector<CLight> m_defaultLightVec;

    // The window size and the aspect-locked 2D display rect fitted to it
    CSize<int> m_displaySize;
    CSize<float> m_halfDisplay;
    CSize<float> m_displayOffset;

    // The scissor 2D draws use: the clip rect, or the whole window
    VkRect2D m_scissor;

    // The viewport 2D draws use: the display rect, or a sub-viewport such as
    // the radar strip
    VkViewport m_viewport;

    // The color the finished frame is multiplied by
    CColor<float> m_additiveColor;
};

#endif
