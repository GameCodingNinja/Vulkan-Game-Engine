
//
//  FILE:  vulkanrender.h
//  DESC:  Draws with Vulkan: the 2D pipelines, the bindless texture array,
//         and each frame's 2D vertices, clip rects, and additive color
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

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <vector>
#include <mutex>

// Forward declaration(s)
enum class EStencilMode : uint8_t;
class CMatrix;
class CTexture;
class CVisualComponent2d;

class CVulkanRender
{
public:

    // The bindless texture array's size. Must match the shaders.
    static constexpr uint32_t MAX_TEXTURES = 4096;

    // Get the instance
    static CVulkanRender & Instance()
    {
        static CVulkanRender vulkanRender;
        return vulkanRender;
    }

    // Create the pipelines, the texture array, and the white texture.
    // CVulkanDevice::create() comes first.
    void init();

    // Free everything, textures included. Comes before CVulkanDevice::destroy().
    void destroy();

    // Get the 2D pipeline for an object data shader name. Throws on a name
    // with no pipeline.
    static EPipeline2D getPipeline2D( const std::string & shaderName );

    // Upload a texture's pixels and give it a slot in the texture array.
    // Any thread may call it.
    void createTexture( CTexture & texture );

    // Free a texture's GPU copy and its slot
    void deleteTexture( CTexture & texture );

    // Set the window size the 2D display rect is fitted to
    void setDisplaySize( const CSize<int> & size );

    // Get the aspect-locked 2D display rect
    const CSize<float> & getHalfDisplay() const;
    const CSize<float> & getDisplayOffset() const;

    // Start collecting the frame's draws
    void beginFrame();

    // Add a 2D draw. Draws keep their order; a frame batches them into as
    // few GPU draws as their pipelines, stencil states, and clip rects allow.
    void render2D( const CMatrix & matrix, const CVisualComponent2d & visualComponent );

    // Clip 2D draws to a rect in window pixels (x2 and y2 exclusive), or stop clipping
    void setClipRect( const CRect<int> & rect );
    void clearClipRect();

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

    // Create the 2D pipelines
    void createPipelines2D();

    // Load a SPIR-V shader
    VkShaderModule createShaderModule( const std::string & filePath );

    // Make a buffer hold at least this many bytes, for a frame whose fence
    // has been waited on
    void growBuffer( VkBuffer & buffer, VmaAllocation & allocation, void *& pData,
                     VkDeviceSize & capacity, VkDeviceSize size, VkBufferUsageFlags usage );

private:

    // A 2D vertex, transformed to clip space on the CPU
    struct SVertex2D
    {
        float x, y;
        float u, v;
        float r, g, b, a;
        uint32_t texIndex;
    };

    // The stencil modes, as pipeline variants
    static constexpr int STENCIL_MODE_COUNT = 4;

    // A run of indexes drawn with one pipeline, stencil state, and clip rect
    struct SDraw2D
    {
        EPipeline2D pipeline;
        EStencilMode stencilMode;
        uint8_t stencilRef;
        VkRect2D scissor;
        uint32_t firstIndex;
        uint32_t indexCount;
    };

    // A texture array slot's image
    struct STextureSlot
    {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
    };

    // A frame in flight's vertex and index buffers
    struct SFrameBuffers
    {
        VkBuffer vertexBuffer = VK_NULL_HANDLE;
        VmaAllocation vertexAllocation = VK_NULL_HANDLE;
        void * pVertexData = nullptr;
        VkDeviceSize vertexCapacity = 0;

        VkBuffer indexBuffer = VK_NULL_HANDLE;
        VmaAllocation indexAllocation = VK_NULL_HANDLE;
        void * pIndexData = nullptr;
        VkDeviceSize indexCapacity = 0;
    };

    bool m_initialized;

    VkSampler m_sampler;
    VkDescriptorSetLayout m_descriptorSetLayout;
    VkDescriptorPool m_descriptorPool;
    VkDescriptorSet m_descriptorSet;
    VkPipelineLayout m_pipelineLayout;
    VkPipeline m_pipeline2DAry[static_cast<int>(EPipeline2D::COUNT)][STENCIL_MODE_COUNT];

    // The texture array's slots. Slot 0 is the white texture solid draws use.
    // Guarded by m_textureMutex, since the load thread creates textures.
    std::mutex m_textureMutex;
    std::vector<STextureSlot> m_textureSlotVec;
    std::vector<uint32_t> m_freeSlotVec;

    SFrameBuffers m_frameBuffersAry[CVulkanDevice::MAX_FRAMES_IN_FLIGHT];

    // The frame's draws, collected until endFrame()
    std::vector<SVertex2D> m_vertex2DVec;
    std::vector<uint32_t> m_index2DVec;
    std::vector<SDraw2D> m_draw2DVec;

    // The window size and the aspect-locked 2D display rect fitted to it
    CSize<int> m_displaySize;
    CSize<float> m_halfDisplay;
    CSize<float> m_displayOffset;

    // The scissor 2D draws use: the clip rect, or the whole window
    VkRect2D m_scissor;

    // The color the finished frame is multiplied by
    CColor<float> m_additiveColor;
};

#endif
