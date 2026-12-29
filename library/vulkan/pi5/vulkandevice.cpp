
//
//  FILE:  vulkandevice.cpp
//  DESC:  The Vulkan instance, device, queue, memory allocator, swapchain,
//         and frames in flight
//

// The one translation unit that compiles VMA
#define VMA_IMPLEMENTATION

// Physical component dependency
#include <vulkan/vulkandevice.h>

// Game lib dependencies
#include <system/iwindow.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>

// Standard lib dependencies
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

namespace
{
    // How long a teardown or resize waits for the last present to be shown
    const uint64_t PRESENT_WAIT_TIMEOUT_NS = 2000000000ULL;
}

#ifndef NDEBUG
namespace
{
    const char * VALIDATION_LAYER = "VK_LAYER_KHRONOS_validation";
}
#endif

//
//  DESC: Constructor
//
CVulkanDevice::CVulkanDevice() :
    m_instance(VK_NULL_HANDLE),
    m_debugMessenger(VK_NULL_HANDLE),
    m_surface(VK_NULL_HANDLE),
    m_physicalDevice(VK_NULL_HANDLE),
    m_device(VK_NULL_HANDLE),
    m_queue(VK_NULL_HANDLE),
    m_queueFamilyIndex(0),
    m_allocator(VK_NULL_HANDLE),
    m_commandPool(VK_NULL_HANDLE),
    m_uploadCommandPool(VK_NULL_HANDLE),
    m_uploadCmdBuf(VK_NULL_HANDLE),
    m_uploadFence(VK_NULL_HANDLE),
    m_swapchain(VK_NULL_HANDLE),
    m_swapchainExtent{0, 0},
    m_presentMode(VK_PRESENT_MODE_FIFO_KHR),
    m_depthStencilFormat(VK_FORMAT_UNDEFINED),
    m_depthStencilImage(VK_NULL_HANDLE),
    m_depthStencilAllocation(VK_NULL_HANDLE),
    m_depthStencilView(VK_NULL_HANDLE),
    m_sampleCount(VK_SAMPLE_COUNT_1_BIT),
    m_msaaImage(VK_NULL_HANDLE),
    m_msaaAllocation(VK_NULL_HANDLE),
    m_msaaView(VK_NULL_HANDLE),
    m_presentWait(false),
    m_pWaitForPresent(nullptr),
    m_presentCount(0),
    m_lastPresentId(0),
    m_frameCount(0),
    m_swapchainDirty(false),
    m_waylandSurface(false),
    m_paceFrames(false),
    m_nextPresentTime{},
    m_frameIndex(0),
    m_imageIndex(0)
{
}


//
//  DESC: Destructor
//
CVulkanDevice::~CVulkanDevice()
{
    destroy();
}


//
//  DESC: Create the instance, device, allocator, and swapchain for the window
//  PARAM: IWindow & window - the window to present to
//  PARAM: const CSize<int> & size - the window's size
//
void CVulkanDevice::create( IWindow & window, const CSize<int> & size )
{
    m_size = size;

    createInstance( window.GetVulkanSurfaceExtension() );
    m_surface = window.CreateVulkanSurface( m_instance );
    selectPhysicalDevice();
    selectDepthStencilFormat();
    selectSampleCount();
    createLogicalDevice();
    createAllocator();
    createFrames();
    createSwapchain();

    checkValidation();
}


//
//  DESC: Wait for the GPU and free everything create() made. Safe to call
//        after a partial create() and more than once. Free the resources
//        made with the allocator first.
//
void CVulkanDevice::destroy()
{
    if( m_device != VK_NULL_HANDLE )
    {
        vkDeviceWaitIdle( m_device );

        // The last present may still use the swapchain and its semaphores
        waitForLastPresent();

        destroySwapchainImages();

        // Presents are done once the last one has been waited for
        for( auto & retired : m_retiredSemaphoreVec )
            vkDestroySemaphore( m_device, retired.semaphore, nullptr );

        m_retiredSemaphoreVec.clear();

        if( m_swapchain != VK_NULL_HANDLE )
        {
            vkDestroySwapchainKHR( m_device, m_swapchain, nullptr );
            m_swapchain = VK_NULL_HANDLE;
        }

        for( auto & frame : m_frameAry )
        {
            if( frame.imageAcquiredSemaphore != VK_NULL_HANDLE )
                vkDestroySemaphore( m_device, frame.imageAcquiredSemaphore, nullptr );

            if( frame.inFlightFence != VK_NULL_HANDLE )
                vkDestroyFence( m_device, frame.inFlightFence, nullptr );

            frame = SFrame();
        }

        if( m_uploadFence != VK_NULL_HANDLE )
        {
            vkDestroyFence( m_device, m_uploadFence, nullptr );
            m_uploadFence = VK_NULL_HANDLE;
        }

        // Freeing a pool frees its command buffers
        if( m_uploadCommandPool != VK_NULL_HANDLE )
        {
            vkDestroyCommandPool( m_device, m_uploadCommandPool, nullptr );
            m_uploadCommandPool = VK_NULL_HANDLE;
            m_uploadCmdBuf = VK_NULL_HANDLE;
        }

        if( m_commandPool != VK_NULL_HANDLE )
        {
            vkDestroyCommandPool( m_device, m_commandPool, nullptr );
            m_commandPool = VK_NULL_HANDLE;
        }

        if( m_allocator != VK_NULL_HANDLE )
        {
            vmaDestroyAllocator( m_allocator );
            m_allocator = VK_NULL_HANDLE;
        }

        vkDestroyDevice( m_device, nullptr );
        m_device = VK_NULL_HANDLE;
        m_queue = VK_NULL_HANDLE;
    }

    if( m_instance != VK_NULL_HANDLE )
    {
        if( m_surface != VK_NULL_HANDLE )
        {
            vkDestroySurfaceKHR( m_instance, m_surface, nullptr );
            m_surface = VK_NULL_HANDLE;
        }

        if( m_debugMessenger != VK_NULL_HANDLE )
        {
            auto pDestroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr( m_instance, "vkDestroyDebugUtilsMessengerEXT" ) );
            pDestroy( m_instance, m_debugMessenger, nullptr );
            m_debugMessenger = VK_NULL_HANDLE;
        }

        vkDestroyInstance( m_instance, nullptr );
        m_instance = VK_NULL_HANDLE;
    }

    m_physicalDevice = VK_NULL_HANDLE;
}


//
//  DESC: Create the Vulkan instance. Debug builds turn on the Khronos
//        validation layer when it's installed.
//  PARAM: const char * pSurfaceExtension - the window's surface extension
//
void CVulkanDevice::createInstance( const char * pSurfaceExtension )
{
    // The V3DV FIFO workaround below is only for Wayland. On X11 the
    // driver's FIFO present blocks at vblank correctly, so use it directly.
    m_waylandSurface = (std::strcmp( pSurfaceExtension, "VK_KHR_wayland_surface" ) == 0);

    uint32_t apiVersion = VK_API_VERSION_1_0;
    vkEnumerateInstanceVersion( &apiVersion );
    if( apiVersion < VK_API_VERSION_1_3 )
        throw NExcept::CCriticalException( "Vulkan Error!",
            "The Vulkan loader is older than version 1.3. Update the graphics driver." );

    std::vector<const char *> extensionVec = { VK_KHR_SURFACE_EXTENSION_NAME, pSurfaceExtension };
    std::vector<const char *> layerVec;

    #ifndef NDEBUG
    uint32_t layerCount(0);
    vkEnumerateInstanceLayerProperties( &layerCount, nullptr );
    std::vector<VkLayerProperties> layerPropVec( layerCount );
    vkEnumerateInstanceLayerProperties( &layerCount, layerPropVec.data() );

    const bool hasValidation = std::any_of( layerPropVec.begin(), layerPropVec.end(),
        []( const VkLayerProperties & prop ){ return std::strcmp( prop.layerName, VALIDATION_LAYER ) == 0; } );

    if( hasValidation )
    {
        layerVec.push_back( VALIDATION_LAYER );
        extensionVec.push_back( VK_EXT_DEBUG_UTILS_EXTENSION_NAME );
    }
    else
    {
        NGenFunc::PostDebugMsg( "Vulkan: VK_LAYER_KHRONOS_validation isn't installed; validation is off." );
    }
    #endif

    VkApplicationInfo appInfo = {};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Game Template";
    appInfo.pEngineName = "Vulkan Game Engine";
    appInfo.apiVersion = VK_API_VERSION_1_3;

    VkDebugUtilsMessengerCreateInfoEXT debugInfo = {};
    debugInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debugInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugInfo.messageType =
        VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugInfo.pfnUserCallback = debugCallback;
    debugInfo.pUserData = this;

    VkInstanceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensionVec.size());
    createInfo.ppEnabledExtensionNames = extensionVec.data();
    createInfo.enabledLayerCount = static_cast<uint32_t>(layerVec.size());
    createInfo.ppEnabledLayerNames = layerVec.data();

    // Also report problems in vkCreateInstance and vkDestroyInstance
    if( !layerVec.empty() )
        createInfo.pNext = &debugInfo;

    check( vkCreateInstance( &createInfo, nullptr, &m_instance ), "vkCreateInstance" );

    if( !layerVec.empty() )
    {
        auto pCreate = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr( m_instance, "vkCreateDebugUtilsMessengerEXT" ) );
        check( pCreate( m_instance, &debugInfo, nullptr, &m_debugMessenger ), "vkCreateDebugUtilsMessengerEXT" );
    }
}


//
//  DESC: Pick a Vulkan 1.3 GPU with dynamic rendering, synchronization2,
//        and a queue family that both draws and presents to the surface.
//        The Pi 5 renderer uses a single-texture descriptor set, so no
//        bindless descriptor-indexing features are requested. Hardware GPUs
//        (V3D/V3DV) beat the CPU, and a discrete GPU beats the others.
//
void CVulkanDevice::selectPhysicalDevice()
{
    uint32_t deviceCount(0);
    vkEnumeratePhysicalDevices( m_instance, &deviceCount, nullptr );
    std::vector<VkPhysicalDevice> deviceVec( deviceCount );
    vkEnumeratePhysicalDevices( m_instance, &deviceCount, deviceVec.data() );

    VkPhysicalDevice bestDevice = VK_NULL_HANDLE;
    uint32_t bestFamily = 0;
    VkPhysicalDeviceType bestType = VK_PHYSICAL_DEVICE_TYPE_OTHER;

    for( auto physicalDevice : deviceVec )
    {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties( physicalDevice, &props );

        VkPhysicalDeviceVulkan13Features features13 = {};
        features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
        VkPhysicalDeviceVulkan12Features features12 = {};
        features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        features12.pNext = &features13;
        VkPhysicalDeviceFeatures2 features = {};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features.pNext = &features12;
        vkGetPhysicalDeviceFeatures2( physicalDevice, &features );

        uint32_t extCount(0);
        vkEnumerateDeviceExtensionProperties( physicalDevice, nullptr, &extCount, nullptr );
        std::vector<VkExtensionProperties> extVec( extCount );
        vkEnumerateDeviceExtensionProperties( physicalDevice, nullptr, &extCount, extVec.data() );

        const bool hasSwapchain = std::any_of( extVec.begin(), extVec.end(),
            []( const VkExtensionProperties & ext ){ return std::strcmp( ext.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME ) == 0; } );

        uint32_t familyCount(0);
        vkGetPhysicalDeviceQueueFamilyProperties( physicalDevice, &familyCount, nullptr );
        std::vector<VkQueueFamilyProperties> familyVec( familyCount );
        vkGetPhysicalDeviceQueueFamilyProperties( physicalDevice, &familyCount, familyVec.data() );

        int family(-1);
        for( uint32_t i = 0; (i < familyCount) && (family < 0); ++i )
        {
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR( physicalDevice, i, m_surface, &presentSupport );

            if( ((familyVec[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) && (presentSupport == VK_TRUE) )
                family = static_cast<int>(i);
        }

        const bool suitable =
            (props.apiVersion >= VK_API_VERSION_1_3) && hasSwapchain && (family >= 0) &&
            (features13.dynamicRendering == VK_TRUE) && (features13.synchronization2 == VK_TRUE);

        if( suitable )
        {
            bool better = (bestDevice == VK_NULL_HANDLE);

            if( !better )
            {
                const bool candidateCpu = (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU);
                const bool bestCpu = (bestType == VK_PHYSICAL_DEVICE_TYPE_CPU);

                if( candidateCpu != bestCpu )
                    better = !candidateCpu;
                else if( props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU )
                    better = (bestType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU);
            }

            if( better )
            {
                bestDevice = physicalDevice;
                bestFamily = static_cast<uint32_t>(family);
                bestType = props.deviceType;
            }
        }
    }

    if( bestDevice == VK_NULL_HANDLE )
        throw NExcept::CCriticalException( "Vulkan Error!",
            "No graphics card supports Vulkan 1.3, dynamic rendering, synchronization2, and presenting to this window." );

    m_physicalDevice = bestDevice;
    m_queueFamilyIndex = bestFamily;

    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties( m_physicalDevice, &props );
    NGenFunc::PostDebugMsg( std::string("Vulkan device: ") + props.deviceName + " (Pi 5 single-texture)" );
}


//
//  DESC: Create the logical device with the Vulkan 1.3 features the
//        renderer uses, and get its queue
//
void CVulkanDevice::createLogicalDevice()
{
    const float priority = 1.0f;

    VkDeviceQueueCreateInfo queueInfo = {};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = m_queueFamilyIndex;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    VkPhysicalDeviceVulkan13Features features13 = {};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.dynamicRendering = VK_TRUE;
    features13.synchronization2 = VK_TRUE;

    // Vulkan 1.3 requires it; shaders compiled for 1.3 discard with it
    features13.shaderDemoteToHelperInvocation = VK_TRUE;

    VkPhysicalDeviceVulkan12Features features12 = {};
    features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    features12.pNext = &features13;

    uint32_t extCount(0);
    vkEnumerateDeviceExtensionProperties( m_physicalDevice, nullptr, &extCount, nullptr );
    std::vector<VkExtensionProperties> extVec( extCount );
    vkEnumerateDeviceExtensionProperties( m_physicalDevice, nullptr, &extCount, extVec.data() );

    auto hasExt = [&extVec]( const char * pName )
        { return std::any_of( extVec.begin(), extVec.end(),
            [pName]( const VkExtensionProperties & ext ){ return std::strcmp( ext.extensionName, pName ) == 0; } ); };

    VkPhysicalDevicePresentWaitFeaturesKHR waitFeatures = {};
    waitFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR;

    VkPhysicalDevicePresentIdFeaturesKHR idFeatures = {};
    idFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
    idFeatures.pNext = &waitFeatures;

    VkPhysicalDeviceFeatures2 supported = {};
    supported.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    supported.pNext = &idFeatures;
    vkGetPhysicalDeviceFeatures2( m_physicalDevice, &supported );

    m_presentWait = hasExt( VK_KHR_PRESENT_ID_EXTENSION_NAME ) && hasExt( VK_KHR_PRESENT_WAIT_EXTENSION_NAME ) &&
        (idFeatures.presentId == VK_TRUE) && (waitFeatures.presentWait == VK_TRUE);

    std::vector<const char *> extensionNameVec = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    if( m_presentWait )
    {
        idFeatures.presentId = VK_TRUE;
        waitFeatures.presentWait = VK_TRUE;
        features13.pNext = &idFeatures;
        extensionNameVec.push_back( VK_KHR_PRESENT_ID_EXTENSION_NAME );
        extensionNameVec.push_back( VK_KHR_PRESENT_WAIT_EXTENSION_NAME );
    }

    VkDeviceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.pNext = &features12;
    createInfo.queueCreateInfoCount = 1;
    createInfo.pQueueCreateInfos = &queueInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensionNameVec.size());
    createInfo.ppEnabledExtensionNames = extensionNameVec.data();

    check( vkCreateDevice( m_physicalDevice, &createInfo, nullptr, &m_device ), "vkCreateDevice" );

    if( m_presentWait )
        m_pWaitForPresent = reinterpret_cast<PFN_vkWaitForPresentKHR>(
            vkGetDeviceProcAddr( m_device, "vkWaitForPresentKHR" ) );

    vkGetDeviceQueue( m_device, m_queueFamilyIndex, 0, &m_queue );
}


//
//  DESC: Create the memory allocator. VMA calls Vulkan through the loader.
//
void CVulkanDevice::createAllocator()
{
    VmaAllocatorCreateInfo createInfo = {};
    createInfo.vulkanApiVersion = VK_API_VERSION_1_3;
    createInfo.instance = m_instance;
    createInfo.physicalDevice = m_physicalDevice;
    createInfo.device = m_device;

    check( vmaCreateAllocator( &createInfo, &m_allocator ), "vmaCreateAllocator" );
}


//
//  DESC: Create the command pools, each frame's command buffer, fence, and
//        semaphore, and immediateSubmit()'s command buffer and fence. Frame
//        fences start signaled so the first wait passes.
//
void CVulkanDevice::createFrames()
{
    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = m_queueFamilyIndex;
    check( vkCreateCommandPool( m_device, &poolInfo, nullptr, &m_commandPool ), "vkCreateCommandPool" );

    // Used by one thread at a time under m_uploadMutex, and reset whole
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    check( vkCreateCommandPool( m_device, &poolInfo, nullptr, &m_uploadCommandPool ), "vkCreateCommandPool" );

    VkCommandBufferAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = m_uploadCommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    check( vkAllocateCommandBuffers( m_device, &allocInfo, &m_uploadCmdBuf ), "vkAllocateCommandBuffers" );

    VkFenceCreateInfo fenceInfo = {};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    check( vkCreateFence( m_device, &fenceInfo, nullptr, &m_uploadFence ), "vkCreateFence" );

    allocInfo.commandPool = m_commandPool;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    VkSemaphoreCreateInfo semaphoreInfo = {};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for( auto & frame : m_frameAry )
    {
        check( vkAllocateCommandBuffers( m_device, &allocInfo, &frame.cmdBuf ), "vkAllocateCommandBuffers" );
        check( vkCreateFence( m_device, &fenceInfo, nullptr, &frame.inFlightFence ), "vkCreateFence" );
        check( vkCreateSemaphore( m_device, &semaphoreInfo, nullptr, &frame.imageAcquiredSemaphore ), "vkCreateSemaphore" );
    }
}


//
//  DESC: Create the swapchain for m_size, handing over any old one. A window
//        with no area, such as a minimized one, gets none until a later
//        frame finds it has area.
//
void CVulkanDevice::createSwapchain()
{
    VkSurfaceCapabilitiesKHR caps;
    check( vkGetPhysicalDeviceSurfaceCapabilitiesKHR( m_physicalDevice, m_surface, &caps ),
        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR" );

    // Wayland leaves the size to the client; X11 and Windows set it
    VkExtent2D extent = caps.currentExtent;
    if( extent.width == UINT32_MAX )
    {
        extent.width = std::clamp( static_cast<uint32_t>(std::max(m_size.w, 0)), caps.minImageExtent.width, caps.maxImageExtent.width );
        extent.height = std::clamp( static_cast<uint32_t>(std::max(m_size.h, 0)), caps.minImageExtent.height, caps.maxImageExtent.height );
    }

    m_swapchainDirty = false;
    m_paceFrames = false;

    if( (extent.width > 0) && (extent.height > 0) )
    {
        uint32_t formatCount(0);
        vkGetPhysicalDeviceSurfaceFormatsKHR( m_physicalDevice, m_surface, &formatCount, nullptr );
        std::vector<VkSurfaceFormatKHR> formatVec( formatCount );
        vkGetPhysicalDeviceSurfaceFormatsKHR( m_physicalDevice, m_surface, &formatCount, formatVec.data() );

        const bool hasFormat = std::any_of( formatVec.begin(), formatVec.end(),
            []( const VkSurfaceFormatKHR & format )
            { return (format.format == SWAPCHAIN_FORMAT) && (format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR); } );

        if( !hasFormat )
            throw NExcept::CCriticalException( "Vulkan Error!",
                "The window doesn't support the B8G8R8A8_UNORM swapchain format." );

        // Present mode from the VSync setting, as in the reference engine.
        // FIFO is always supported.
        uint32_t modeCount(0);
        vkGetPhysicalDeviceSurfacePresentModesKHR( m_physicalDevice, m_surface, &modeCount, nullptr );
        std::vector<VkPresentModeKHR> modeVec( modeCount );
        vkGetPhysicalDeviceSurfacePresentModesKHR( m_physicalDevice, m_surface, &modeCount, modeVec.data() );

        auto hasMode = [&modeVec]( VkPresentModeKHR mode )
            { return std::find( modeVec.begin(), modeVec.end(), mode ) != modeVec.end(); };

        VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
        m_paceFrames = false;

        if( CSettings::Instance().getVSync() )
        {
            // V3DV's Wayland FIFO present blocks the CPU and drops about
            // every other refresh. Use non-blocking MAILBOX and pace in
            // endFrame() instead when the surface supports it. On X11
            // (where the Pi 4 runs), FIFO presents at vblank without
            // tearing and without needing the software 60 fps cap.
            if( m_waylandSurface && hasMode( VK_PRESENT_MODE_MAILBOX_KHR ) )
            {
                presentMode = VK_PRESENT_MODE_MAILBOX_KHR;
                m_paceFrames = true;
            }
        }
        else
        {
            if( hasMode( VK_PRESENT_MODE_IMMEDIATE_KHR ) )
                presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
            else if( hasMode( VK_PRESENT_MODE_FIFO_RELAXED_KHR ) )
                presentMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
        }

        uint32_t imageCount = caps.minImageCount + 1;
        if( caps.maxImageCount > 0 )
            imageCount = std::min( imageCount, caps.maxImageCount );

        VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        if( (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0 )
            compositeAlpha = static_cast<VkCompositeAlphaFlagBitsKHR>(
                caps.supportedCompositeAlpha & ~(caps.supportedCompositeAlpha - 1) );

        VkSwapchainKHR oldSwapchain = m_swapchain;

        VkSwapchainCreateInfoKHR createInfo = {};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = m_surface;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = SWAPCHAIN_FORMAT;
        createInfo.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        createInfo.imageExtent = extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.preTransform = caps.currentTransform;
        createInfo.compositeAlpha = compositeAlpha;
        createInfo.presentMode = presentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = oldSwapchain;

        check( vkCreateSwapchainKHR( m_device, &createInfo, nullptr, &m_swapchain ), "vkCreateSwapchainKHR" );

        m_presentMode = presentMode;

        if( oldSwapchain != VK_NULL_HANDLE )
            vkDestroySwapchainKHR( m_device, oldSwapchain, nullptr );

        m_swapchainExtent = extent;

        uint32_t swapImageCount(0);
        vkGetSwapchainImagesKHR( m_device, m_swapchain, &swapImageCount, nullptr );
        m_swapchainImageVec.resize( swapImageCount );
        vkGetSwapchainImagesKHR( m_device, m_swapchain, &swapImageCount, m_swapchainImageVec.data() );

        VkSemaphoreCreateInfo semaphoreInfo = {};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkImageViewCreateInfo viewInfo = {};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = SWAPCHAIN_FORMAT;
        viewInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

        m_swapchainViewVec.resize( swapImageCount, VK_NULL_HANDLE );
        m_renderDoneSemaphoreVec.resize( swapImageCount, VK_NULL_HANDLE );

        for( uint32_t i = 0; i < swapImageCount; ++i )
        {
            viewInfo.image = m_swapchainImageVec[i];
            check( vkCreateImageView( m_device, &viewInfo, nullptr, &m_swapchainViewVec[i] ), "vkCreateImageView" );
            check( vkCreateSemaphore( m_device, &semaphoreInfo, nullptr, &m_renderDoneSemaphoreVec[i] ), "vkCreateSemaphore" );
        }

        createAttachments();
    }
}


//
//  DESC: Pick a depth/stencil format the GPU can attach. 3D uses the
//        depth; 2D masks use the stencil.
//
void CVulkanDevice::selectDepthStencilFormat()
{
    const VkFormat candidateAry[] = { VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT };

    m_depthStencilFormat = VK_FORMAT_UNDEFINED;

    for( auto format : candidateAry )
    {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties( m_physicalDevice, format, &props );

        if( (m_depthStencilFormat == VK_FORMAT_UNDEFINED) &&
            ((props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) )
            m_depthStencilFormat = format;
    }

    if( m_depthStencilFormat == VK_FORMAT_UNDEFINED )
        throw NExcept::CCriticalException( "Vulkan Error!",
            "The GPU has no depth/stencil format with a stencil." );
}


//
//  DESC: Pick the sample count: the settings' MSAA rounded down to a power
//        of two, then lowered until the GPU can draw color, depth, and
//        stencil with it
//
void CVulkanDevice::selectSampleCount()
{
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties( m_physicalDevice, &props );

    const VkSampleCountFlags supported =
        props.limits.framebufferColorSampleCounts &
        props.limits.framebufferDepthSampleCounts &
        props.limits.framebufferStencilSampleCounts;

    uint32_t count = 1;
    while( (count * 2) <= static_cast<uint32_t>(std::clamp( CSettings::Instance().getMsaaSamples(), 1, 64 )) )
        count *= 2;

    while( (count > 1) && ((supported & count) == 0) )
        count /= 2;

    m_sampleCount = static_cast<VkSampleCountFlagBits>(count);
}


//
//  DESC: Create the depth/stencil image, and with MSAA the multisampled
//        color image, for the swapchain's size
//
void CVulkanDevice::createAttachments()
{
    createAttachment( m_depthStencilFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT,
        m_depthStencilImage, m_depthStencilAllocation, m_depthStencilView );

    // Resolved every frame and never read again, so it may stay in tile memory
    if( m_sampleCount != VK_SAMPLE_COUNT_1_BIT )
        createAttachment( SWAPCHAIN_FORMAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT, m_msaaImage, m_msaaAllocation, m_msaaView );
}


//
//  DESC: Create an attachment image with the swapchain's size and sample
//        count, and its view
//
void CVulkanDevice::createAttachment( VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect,
                                      VkImage & image, VmaAllocation & allocation, VkImageView & view )
{
    VkImageCreateInfo imageInfo = {};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = format;
    imageInfo.extent = { m_swapchainExtent.width, m_swapchainExtent.height, 1 };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = m_sampleCount;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = usage;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo allocInfo = {};
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    allocInfo.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;

    check( vmaCreateImage( m_allocator, &imageInfo, &allocInfo, &image, &allocation, nullptr ), "vmaCreateImage" );

    VkImageViewCreateInfo viewInfo = {};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.image = image;
    viewInfo.subresourceRange = { aspect, 0, 1, 0, 1 };

    check( vkCreateImageView( m_device, &viewInfo, nullptr, &view ), "vkCreateImageView" );
}


//
//  DESC: Free the swapchain images' views, retire their render-done
//        semaphores, and free the depth/stencil and MSAA images. The GPU
//        must be idle.
//
void CVulkanDevice::destroySwapchainImages()
{
    for( auto view : m_swapchainViewVec )
        vkDestroyImageView( m_device, view, nullptr );

    for( auto semaphore : m_renderDoneSemaphoreVec )
        m_retiredSemaphoreVec.push_back( { semaphore, m_frameCount } );

    m_swapchainViewVec.clear();
    m_renderDoneSemaphoreVec.clear();
    m_swapchainImageVec.clear();

    if( m_depthStencilView != VK_NULL_HANDLE )
    {
        vkDestroyImageView( m_device, m_depthStencilView, nullptr );
        m_depthStencilView = VK_NULL_HANDLE;
    }

    if( m_depthStencilImage != VK_NULL_HANDLE )
    {
        vmaDestroyImage( m_allocator, m_depthStencilImage, m_depthStencilAllocation );
        m_depthStencilImage = VK_NULL_HANDLE;
        m_depthStencilAllocation = VK_NULL_HANDLE;
    }

    if( m_msaaView != VK_NULL_HANDLE )
    {
        vkDestroyImageView( m_device, m_msaaView, nullptr );
        m_msaaView = VK_NULL_HANDLE;
    }

    if( m_msaaImage != VK_NULL_HANDLE )
    {
        vmaDestroyImage( m_allocator, m_msaaImage, m_msaaAllocation );
        m_msaaImage = VK_NULL_HANDLE;
        m_msaaAllocation = VK_NULL_HANDLE;
    }
}


//
//  DESC: Does the window have area to make a swapchain for? A minimized
//        window reports a 0x0 extent on Windows and X11; Wayland leaves the
//        size to the client.
//  RET: bool - true when a swapchain can be made
//
bool CVulkanDevice::surfaceHasArea() const
{
    VkSurfaceCapabilitiesKHR caps;
    check( vkGetPhysicalDeviceSurfaceCapabilitiesKHR( m_physicalDevice, m_surface, &caps ),
        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR" );

    return (caps.currentExtent.width != 0) && (caps.currentExtent.height != 0);
}


//
//  DESC: Recreate the swapchain for a new window size. Called between
//        frames from CDevice::handleResolutionChange().
//  PARAM: const CSize<int> & size - the window's new size
//
void CVulkanDevice::recreateSwapchain( const CSize<int> & size )
{
    m_size = size;

    // Locked, since the load thread may be submitting an upload
    waitIdle();

    // Keep the old swapchain for createSwapchain() to hand over
    destroySwapchainImages();
    createSwapchain();

    // No area: free the old swapchain createSwapchain() didn't replace
    if( m_swapchainImageVec.empty() && (m_swapchain != VK_NULL_HANDLE) )
    {
        vkDestroySwapchainKHR( m_device, m_swapchain, nullptr );
        m_swapchain = VK_NULL_HANDLE;
    }
}


//
//  DESC: Wait for the next frame in flight, acquire a swapchain image, and
//        begin rendering to it, cleared to black
//  RET: VkCommandBuffer - the frame's command buffer, or null when there's
//       no image to draw; then skip endFrame()
//
VkCommandBuffer CVulkanDevice::beginFrame()
{
    VkCommandBuffer cmdBuf = VK_NULL_HANDLE;

    // Report what the load thread's uploads or the last frame found
    checkValidation();

    // A minimized window may have area again. Asking is cheap; recreating
    // waits for the GPU, so it waits until there's area.
    if( m_swapchainDirty || ((m_swapchain == VK_NULL_HANDLE) && surfaceHasArea()) )
        recreateSwapchain( m_size );

    // With nothing to present, nothing paces the game loop
    if( m_swapchain == VK_NULL_HANDLE )
        std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );

    if( m_swapchain != VK_NULL_HANDLE )
    {
        SFrame & frame = m_frameAry[m_frameIndex];

        check( vkWaitForFences( m_device, 1, &frame.inFlightFence, VK_TRUE, UINT64_MAX ), "vkWaitForFences" );

        // A replaced swapchain's last presents were queued before the frames
        // since, so their waits are done by now
        std::erase_if( m_retiredSemaphoreVec, [this]( const SRetiredSemaphore & retired )
        {
            const bool done = (m_frameCount >= retired.frameCount + MAX_FRAMES_IN_FLIGHT + 1);
            if( done )
                vkDestroySemaphore( m_device, retired.semaphore, nullptr );
            return done;
        } );

        const VkResult acquireResult = vkAcquireNextImageKHR(
            m_device, m_swapchain, UINT64_MAX, frame.imageAcquiredSemaphore, VK_NULL_HANDLE, &m_imageIndex );

        if( acquireResult == VK_ERROR_OUT_OF_DATE_KHR )
        {
            // Nothing was acquired; try again with a new swapchain next frame
            m_swapchainDirty = true;
        }
        else
        {
            if( acquireResult == VK_SUBOPTIMAL_KHR )
                m_swapchainDirty = true;
            else
                check( acquireResult, "vkAcquireNextImageKHR" );

            // Reset only once work will be submitted, or the next wait never ends
            check( vkResetFences( m_device, 1, &frame.inFlightFence ), "vkResetFences" );

            VkCommandBufferBeginInfo beginInfo = {};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            check( vkBeginCommandBuffer( frame.cmdBuf, &beginInfo ), "vkBeginCommandBuffer" );

            // The image's old contents don't matter. The acquire semaphore's
            // wait is at the color output stage, so start there.
            VkImageMemoryBarrier2 barrierAry[3] = {};
            VkImageMemoryBarrier2 & barrier = barrierAry[0];
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            barrier.srcAccessMask = VK_ACCESS_2_NONE;
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = m_swapchainImageVec[m_imageIndex];
            barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

            // The depth/stencil is cleared, so its old contents don't matter
            // either, but the last frame's tests must finish with it first
            VkImageMemoryBarrier2 & dsBarrier = barrierAry[1];
            dsBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
            dsBarrier.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dsBarrier.srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dsBarrier.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
            dsBarrier.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dsBarrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            dsBarrier.newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            dsBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            dsBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            dsBarrier.image = m_depthStencilImage;
            dsBarrier.subresourceRange = { VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1 };

            // The multisampled color is cleared too, after the last frame's
            // resolve read it
            VkImageMemoryBarrier2 & msaaBarrier = barrierAry[2];
            msaaBarrier = barrier;
            msaaBarrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
            msaaBarrier.image = m_msaaImage;

            VkDependencyInfo depInfo = {};
            depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            depInfo.imageMemoryBarrierCount = (m_msaaImage != VK_NULL_HANDLE) ? 3 : 2;
            depInfo.pImageMemoryBarriers = barrierAry;
            vkCmdPipelineBarrier2( frame.cmdBuf, &depInfo );

            VkRenderingAttachmentInfo colorInfo = {};
            colorInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            colorInfo.imageView = m_swapchainViewVec[m_imageIndex];
            colorInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            colorInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            colorInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            colorInfo.clearValue.color = {{ 0.0f, 0.0f, 0.0f, 1.0f }};

            // With MSAA, draw to the multisampled image and average it into
            // the swapchain image at the end
            if( m_msaaView != VK_NULL_HANDLE )
            {
                colorInfo.imageView = m_msaaView;
                colorInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                colorInfo.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
                colorInfo.resolveImageView = m_swapchainViewVec[m_imageIndex];
                colorInfo.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }

            VkRenderingInfo renderInfo = {};
            renderInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
            renderInfo.renderArea = { {0, 0}, m_swapchainExtent };
            renderInfo.layerCount = 1;
            renderInfo.colorAttachmentCount = 1;
            renderInfo.pColorAttachments = &colorInfo;

            // One combined image is both the depth and the stencil attachment
            VkRenderingAttachmentInfo depthStencilInfo = {};
            depthStencilInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            depthStencilInfo.imageView = m_depthStencilView;
            depthStencilInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            depthStencilInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            depthStencilInfo.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            depthStencilInfo.clearValue.depthStencil = { 1.0f, 0 };
            renderInfo.pDepthAttachment = &depthStencilInfo;
            renderInfo.pStencilAttachment = &depthStencilInfo;

            vkCmdBeginRendering( frame.cmdBuf, &renderInfo );

            cmdBuf = frame.cmdBuf;
        }
    }

    return cmdBuf;
}


//
//  DESC: End rendering, submit the frame, and present it
//
void CVulkanDevice::endFrame()
{
    SFrame & frame = m_frameAry[m_frameIndex];

    vkCmdEndRendering( frame.cmdBuf );

    // Hand the image to the presentation engine
    VkImageMemoryBarrier2 barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
    barrier.dstAccessMask = VK_ACCESS_2_NONE;
    barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = m_swapchainImageVec[m_imageIndex];
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

    VkDependencyInfo depInfo = {};
    depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    depInfo.imageMemoryBarrierCount = 1;
    depInfo.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2( frame.cmdBuf, &depInfo );

    check( vkEndCommandBuffer( frame.cmdBuf ), "vkEndCommandBuffer" );

    VkSemaphoreSubmitInfo waitInfo = {};
    waitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    waitInfo.semaphore = frame.imageAcquiredSemaphore;
    waitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSemaphoreSubmitInfo signalInfo = {};
    signalInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signalInfo.semaphore = m_renderDoneSemaphoreVec[m_imageIndex];
    signalInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkCommandBufferSubmitInfo cmdInfo = {};
    cmdInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    cmdInfo.commandBuffer = frame.cmdBuf;

    VkSubmitInfo2 submitInfo = {};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submitInfo.waitSemaphoreInfoCount = 1;
    submitInfo.pWaitSemaphoreInfos = &waitInfo;
    submitInfo.commandBufferInfoCount = 1;
    submitInfo.pCommandBufferInfos = &cmdInfo;
    submitInfo.signalSemaphoreInfoCount = 1;
    submitInfo.pSignalSemaphoreInfos = &signalInfo;

    VkPresentInfoKHR presentInfo = {};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &m_renderDoneSemaphoreVec[m_imageIndex];
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &m_swapchain;
    presentInfo.pImageIndices = &m_imageIndex;

    VkPresentIdKHR presentIdInfo = {};
    uint64_t presentId(0);

    if( m_presentWait )
    {
        presentId = ++m_presentCount;
        m_lastPresentId = presentId;

        presentIdInfo.sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR;
        presentIdInfo.swapchainCount = 1;
        presentIdInfo.pPresentIds = &presentId;
        presentInfo.pNext = &presentIdInfo;
    }

    VkResult presentResult;
    {
        std::lock_guard<std::mutex> lock( m_queueMutex );
        check( vkQueueSubmit2( m_queue, 1, &submitInfo, frame.inFlightFence ), "vkQueueSubmit2" );
        presentResult = vkQueuePresentKHR( m_queue, &presentInfo );
    }

    const bool presentOk = (presentResult == VK_SUCCESS);

    if( (presentResult == VK_ERROR_OUT_OF_DATE_KHR) || (presentResult == VK_SUBOPTIMAL_KHR) )
        m_swapchainDirty = true;
    else
        check( presentResult, "vkQueuePresentKHR" );

    if( m_paceFrames && presentOk )
    {
        // V3DV's Wayland FIFO present blocks the CPU and misses refreshes,
        // so VSync uses MAILBOX and caps frames to the 60 fps design rate
        // here. After a stall, restart the schedule instead of bursting.
        const auto frameTime = std::chrono::nanoseconds( 1000000000ULL / 60ULL );
        const auto now = std::chrono::steady_clock::now();

        if( (m_nextPresentTime.time_since_epoch().count() == 0) || (now > (m_nextPresentTime + frameTime)) )
            m_nextPresentTime = now + frameTime;
        else
            m_nextPresentTime += frameTime;

        std::this_thread::sleep_until( m_nextPresentTime );
    }

    m_frameIndex = (m_frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
    ++m_frameCount;

    checkValidation();
}


//
//  DESC: Record commands on a one-time command buffer, submit them, and
//        wait for them. Any thread may call it; calls take turns.
//  PARAM: const std::function<void(VkCommandBuffer)> & record - records the commands
//
void CVulkanDevice::immediateSubmit( const std::function<void(VkCommandBuffer)> & record )
{
    std::lock_guard<std::mutex> uploadLock( m_uploadMutex );

    // Also ends a recording a throw left open
    check( vkResetCommandPool( m_device, m_uploadCommandPool, 0 ), "vkResetCommandPool" );

    VkCommandBufferBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check( vkBeginCommandBuffer( m_uploadCmdBuf, &beginInfo ), "vkBeginCommandBuffer" );

    record( m_uploadCmdBuf );

    check( vkEndCommandBuffer( m_uploadCmdBuf ), "vkEndCommandBuffer" );

    VkCommandBufferSubmitInfo cmdInfo = {};
    cmdInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    cmdInfo.commandBuffer = m_uploadCmdBuf;

    VkSubmitInfo2 submitInfo = {};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submitInfo.commandBufferInfoCount = 1;
    submitInfo.pCommandBufferInfos = &cmdInfo;

    {
        std::lock_guard<std::mutex> queueLock( m_queueMutex );
        check( vkQueueSubmit2( m_queue, 1, &submitInfo, m_uploadFence ), "vkQueueSubmit2" );
    }

    check( vkWaitForFences( m_device, 1, &m_uploadFence, VK_TRUE, UINT64_MAX ), "vkWaitForFences" );
    check( vkResetFences( m_device, 1, &m_uploadFence ), "vkResetFences" );
}


//
//  DESC: Wait until the GPU is idle
//
void CVulkanDevice::waitIdle()
{
    if( m_device != VK_NULL_HANDLE )
    {
        std::lock_guard<std::mutex> lock( m_queueMutex );
        vkDeviceWaitIdle( m_device );
    }
}


//
//  DESC: Wait until the last present is shown. Without VK_KHR_present_wait
//        there is no way to know, so this only returns once the wait is
//        over or the timeout has passed (logged).
//
void CVulkanDevice::waitForLastPresent()
{
    if( m_presentWait && (m_swapchain != VK_NULL_HANDLE) && (m_lastPresentId != 0) )
    {
        // An immediate present has no queued frame to wait for, and waiting
        // on it can stall hiding the window (notably on Wayland)
        if( m_presentMode != VK_PRESENT_MODE_IMMEDIATE_KHR )
        {
            const VkResult result = m_pWaitForPresent( m_device, m_swapchain, m_lastPresentId, PRESENT_WAIT_TIMEOUT_NS );

            if( result == VK_TIMEOUT )
                NGenFunc::PostDebugMsg( "Vulkan: the last present didn't finish within the wait timeout." );
        }

        m_lastPresentId = 0;
    }
}


//
//  DESC: Get the frame in flight being recorded
//
uint32_t CVulkanDevice::getFrameIndex() const
{
    return m_frameIndex;
}


//
//  DESC: Get the device, GPU, and allocator
//
VkDevice CVulkanDevice::getDevice() const
{
    return m_device;
}

VkPhysicalDevice CVulkanDevice::getPhysicalDevice() const
{
    return m_physicalDevice;
}

VmaAllocator CVulkanDevice::getAllocator() const
{
    return m_allocator;
}

VkFormat CVulkanDevice::getDepthStencilFormat() const
{
    return m_depthStencilFormat;
}

VkSampleCountFlagBits CVulkanDevice::getSampleCount() const
{
    return m_sampleCount;
}


//
//  DESC: Throw on a failed Vulkan call
//  PARAM: VkResult result - the call's result
//  PARAM: const char * pCall - the call's name
//
void CVulkanDevice::check( VkResult result, const char * pCall )
{
    if( result != VK_SUCCESS )
        throw NExcept::CCriticalException( "Vulkan Error!",
            NGenFunc::FormatString( "%s failed with VkResult %d.", pCall, static_cast<int>(result) ) );
}


//
//  DESC: Throw the first validation error the debug callback recorded.
//        The callback can't throw through the Vulkan driver itself.
//
void CVulkanDevice::checkValidation()
{
    std::string error;
    {
        std::lock_guard<std::mutex> lock( m_validationMutex );
        error.swap( m_validationError );
    }

    if( !error.empty() )
        throw NExcept::CCriticalException( "Vulkan Validation Error!", error );
}


//
//  DESC: Validation messages. Posts warnings and errors, and records the
//        first error for checkValidation() to throw. May run on any thread.
//
VKAPI_ATTR VkBool32 VKAPI_CALL CVulkanDevice::debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT * pCallbackData,
    void * pUserData )
{
    NGenFunc::PostDebugMsg( std::string("Vulkan: ") + pCallbackData->pMessage );

    if( (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0 )
    {
        CVulkanDevice * pDevice = static_cast<CVulkanDevice *>(pUserData);
        std::lock_guard<std::mutex> lock( pDevice->m_validationMutex );

        if( pDevice->m_validationError.empty() )
            pDevice->m_validationError = pCallbackData->pMessage;
    }

    return VK_FALSE;
}
