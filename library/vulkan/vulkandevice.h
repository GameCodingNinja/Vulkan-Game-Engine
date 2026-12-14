
//
//  FILE:  vulkandevice.h
//  DESC:  The Vulkan instance, device, queue, swapchain, and frames in
//         flight
//

#ifndef __vulkandevice_h__
#define __vulkandevice_h__

// Physical component dependency
#include <vulkan/vulkan.h>

// Game lib dependencies
#include <common/size.h>

// Standard lib dependencies
#include <cstdint>
#include <string>
#include <vector>
#include <mutex>

// Forward declaration(s)
class IWindow;

class CVulkanDevice
{
public:

    // Get the instance
    static CVulkanDevice & Instance()
    {
        static CVulkanDevice vulkanDevice;
        return vulkanDevice;
    }

    // Create the instance, device, and swapchain for the window
    void create( IWindow & window, const CSize<int> & size );

    // Wait for the GPU and free everything create() made
    void destroy();

    // Recreate the swapchain for a new window size
    void recreateSwapchain( const CSize<int> & size );

    // Copy a frame of XRGB pixels to the next swapchain image and present it
    void present( const uint32_t * pPixels, int width, int height );

    // Wait until the GPU is idle
    void waitIdle();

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

    // Create the command pool and the frames in flight
    void createFrames();

    // Create the swapchain, or none while the window has no area
    void createSwapchain();

    // Free the swapchain and its semaphores
    void destroySwapchain();

    // Make the frame's staging buffer hold at least this many bytes
    void growStagingBuffer( uint32_t frameIndex, VkDeviceSize size );

    // Throw the first validation error the debug callback recorded
    void checkValidation();

    // Find a memory type with these properties
    uint32_t findMemoryType( uint32_t typeBits, VkMemoryPropertyFlags flags ) const;

    // Throw on a failed Vulkan call
    static void check( VkResult result, const char * pCall );

    // Validation messages
    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT severity,
        VkDebugUtilsMessageTypeFlagsEXT type,
        const VkDebugUtilsMessengerCallbackDataEXT * pCallbackData,
        void * pUserData );

private:

    // Frames the CPU can record while the GPU draws earlier ones
    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

    // What each frame in flight owns
    struct SFrame
    {
        VkCommandBuffer cmdBuf = VK_NULL_HANDLE;
        VkFence inFlightFence = VK_NULL_HANDLE;
        VkSemaphore imageAcquiredSemaphore = VK_NULL_HANDLE;

        // Host visible buffer the CPU frame is copied through
        VkBuffer stagingBuffer = VK_NULL_HANDLE;
        VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
        VkDeviceSize stagingSize = 0;
        void * pStagingData = nullptr;
    };

    VkInstance m_instance;
    VkDebugUtilsMessengerEXT m_debugMessenger;
    VkSurfaceKHR m_surface;
    VkPhysicalDevice m_physicalDevice;
    VkDevice m_device;
    VkQueue m_queue;
    uint32_t m_queueFamilyIndex;
    VkCommandPool m_commandPool;

    // The swapchain. Null while the window has no area, such as minimized.
    VkSwapchainKHR m_swapchain;
    VkExtent2D m_swapchainExtent;
    std::vector<VkImage> m_swapchainImageVec;

    // One per swapchain image, since an image's present may still wait on it
    std::vector<VkSemaphore> m_renderDoneSemaphoreVec;

    // The swapchain needs recreating before the next present
    bool m_swapchainDirty;

    // The window size the swapchain is made for
    CSize<int> m_size;

    SFrame m_frameAry[MAX_FRAMES_IN_FLIGHT];
    uint32_t m_frameIndex;

    // The first validation error, thrown from the main thread
    std::mutex m_validationMutex;
    std::string m_validationError;
};

#endif
