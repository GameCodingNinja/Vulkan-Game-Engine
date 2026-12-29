
//
//  FILE:  vulkandevice.h
//  DESC:  The Vulkan instance, device, queue, memory allocator, swapchain,
//         and frames in flight
//

#ifndef __vulkandevice_h__
#define __vulkandevice_h__

// Physical component dependency
#include <vulkan/vulkan.h>
// VMA is third-party code: its unused variable is only read with stats on
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#include <utilities/vk_mem_alloc.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// Game lib dependencies
#include <common/size.h>

// Standard lib dependencies
#include <cstdint>
#include <chrono>
#include <string>
#include <vector>
#include <mutex>
#include <functional>

// Forward declaration(s)
class IWindow;

class CVulkanDevice
{
public:

    // Frames the CPU can record while the GPU draws earlier ones
    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

    // The swapchain's format
    static constexpr VkFormat SWAPCHAIN_FORMAT = VK_FORMAT_B8G8R8A8_UNORM;

    // Get the instance
    static CVulkanDevice & Instance()
    {
        static CVulkanDevice vulkanDevice;
        return vulkanDevice;
    }

    // Create the instance, device, allocator, and swapchain for the window
    void create( IWindow & window, const CSize<int> & size );

    // Wait for the GPU and free everything create() made
    void destroy();

    // Recreate the swapchain for a new window size
    void recreateSwapchain( const CSize<int> & size );

    // Wait for the next frame in flight, acquire a swapchain image, and
    // begin rendering to it, cleared to black. Null when there's no image
    // to draw, such as while minimized; then skip endFrame().
    VkCommandBuffer beginFrame();

    // End rendering, submit the frame, and present it
    void endFrame();

    // Record commands on a one-time command buffer, submit them, and wait
    // for them. Any thread may call it.
    void immediateSubmit( const std::function<void(VkCommandBuffer)> & record );

    // Wait until the GPU is idle
    void waitIdle();

    // Wait until the last present is shown. Call it before hiding the window.
    void waitForLastPresent();

    // Get the frame in flight being recorded
    uint32_t getFrameIndex() const;

    // Get the device, GPU, and allocator
    VkDevice getDevice() const;
    VkPhysicalDevice getPhysicalDevice() const;
    VmaAllocator getAllocator() const;

    // Get the depth/stencil attachment's format, picked at create()
    VkFormat getDepthStencilFormat() const;

    // Get the samples per pixel every pipeline draws with: the settings'
    // MSAA, limited to what the GPU supports
    VkSampleCountFlagBits getSampleCount() const;

    // Throw on a failed Vulkan call
    static void check( VkResult result, const char * pCall );

private:

    // Constructor
    CVulkanDevice();

    // Destructor
    ~CVulkanDevice();

    // Create the Vulkan instance, with validation in debug builds
    void createInstance( const char * pSurfaceExtension );

    // Pick a Vulkan 1.3 GPU that can draw and present to the surface
    void selectPhysicalDevice();

    // Create the logical device and get its queue
    void createLogicalDevice();

    // Create the memory allocator
    void createAllocator();

    // Create the command pools, the frames in flight, and the upload fence
    void createFrames();

    // Create the swapchain, or none while the window has no area
    void createSwapchain();

    // Free the swapchain images' views, retire their semaphores, and free
    // the depth/stencil and MSAA images
    void destroySwapchainImages();

    // Does the window have area to make a swapchain for?
    bool surfaceHasArea() const;

    // Pick a depth/stencil format the GPU can attach
    void selectDepthStencilFormat();

    // Pick the sample count from the settings and the GPU
    void selectSampleCount();

    // Create the depth/stencil image, and with MSAA the multisampled color
    // image, for the swapchain's size
    void createAttachments();

    // Create an attachment image and its view
    void createAttachment( VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect,
                           VkImage & image, VmaAllocation & allocation, VkImageView & view );

    // Throw the first validation error the debug callback recorded
    void checkValidation();

    // Validation messages
    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT type,
        const VkDebugUtilsMessengerCallbackDataEXT * pCallbackData,
        void * pUserData );

private:

    // What each frame in flight owns
    struct SFrame
    {
        VkCommandBuffer cmdBuf = VK_NULL_HANDLE;
        VkFence inFlightFence = VK_NULL_HANDLE;
        VkSemaphore imageAcquiredSemaphore = VK_NULL_HANDLE;
    };

    VkInstance m_instance;
    VkDebugUtilsMessengerEXT m_debugMessenger;
    VkSurfaceKHR m_surface;
    VkPhysicalDevice m_physicalDevice;
    VkDevice m_device;
    VkQueue m_queue;
    uint32_t m_queueFamilyIndex;
    VmaAllocator m_allocator;
    VkCommandPool m_commandPool;

    // The queue is shared by the frames and the load thread's uploads
    std::mutex m_queueMutex;

    // immediateSubmit()'s pool, command buffer, and fence, used under m_uploadMutex
    std::mutex m_uploadMutex;
    VkCommandPool m_uploadCommandPool;
    VkCommandBuffer m_uploadCmdBuf;
    VkFence m_uploadFence;

    // The swapchain. Null while the window has no area, such as minimized.
    VkSwapchainKHR m_swapchain;
    VkExtent2D m_swapchainExtent;
    VkPresentModeKHR m_presentMode;
    std::vector<VkImage> m_swapchainImageVec;
    std::vector<VkImageView> m_swapchainViewVec;

    // The depth/stencil attachment, cleared each frame. Both frames in
    // flight share it; each frame's first use waits for the last frame's.
    // 3D uses the depth; 2D masks use the stencil.
    VkFormat m_depthStencilFormat;
    VkImage m_depthStencilImage;
    VmaAllocation m_depthStencilAllocation;
    VkImageView m_depthStencilView;

    // With MSAA, frames draw to this and resolve to the swapchain image
    VkSampleCountFlagBits m_sampleCount;
    VkImage m_msaaImage;
    VmaAllocation m_msaaAllocation;
    VkImageView m_msaaView;

    // One per swapchain image, since an image's present may still wait on it
    std::vector<VkSemaphore> m_renderDoneSemaphoreVec;

    // VK_KHR_present_id and VK_KHR_present_wait are enabled, so the last
    // present can be waited for before the swapchain is freed
    bool m_presentWait;
    PFN_vkWaitForPresentKHR m_pWaitForPresent;

    // Presents made, and the ID of the last one still in flight (0 when none)
    uint64_t m_presentCount;
    uint64_t m_lastPresentId;

    // A replaced swapchain's render-done semaphores. Device idle doesn't
    // cover a present's wait, so they're freed some frames later instead
    // of when the swapchain is.
    struct SRetiredSemaphore
    {
        VkSemaphore semaphore;
        uint64_t frameCount;
    };
    std::vector<SRetiredSemaphore> m_retiredSemaphoreVec;

    // Frames submitted
    uint64_t m_frameCount;

    // The swapchain needs recreating before the next frame
    bool m_swapchainDirty;

    // Wayland frame pacing: V3DV's Wayland FIFO present blocks the CPU and
    // drops refreshes, so VSync there uses a non-blocking MAILBOX swapchain
    // paced to the game's 60 fps. X11 and other surfaces use FIFO directly.
    bool m_waylandSurface;
    bool m_paceFrames;
    std::chrono::steady_clock::time_point m_nextPresentTime;

    // The window size the swapchain is made for
    CSize<int> m_size;

    SFrame m_frameAry[MAX_FRAMES_IN_FLIGHT];
    uint32_t m_frameIndex;

    // The swapchain image the frame being recorded draws to
    uint32_t m_imageIndex;

    // The first validation error, thrown from the main thread
    std::mutex m_validationMutex;
    std::string m_validationError;
};

#endif
