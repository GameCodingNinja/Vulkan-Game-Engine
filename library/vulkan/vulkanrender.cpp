
//
//  FILE:  vulkanrender.cpp
//  DESC:  Draws with Vulkan: the 2D pipelines, the bindless texture array,
//         and each frame's 2D vertices, clip rects, and additive color
//

// Physical component dependency
#include <vulkan/vulkanrender.h>

// Game lib dependencies
#include <2d/visualcomponent2d.h>
#include <common/matrix.h>
#include <common/texture.h>
#include <common/vertex.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>

// Standard lib dependencies
#include <algorithm>
#include <cstring>

//
//  DESC: Constructor
//
CVulkanRender::CVulkanRender() :
    m_initialized(false),
    m_sampler(VK_NULL_HANDLE),
    m_descriptorSetLayout(VK_NULL_HANDLE),
    m_descriptorPool(VK_NULL_HANDLE),
    m_descriptorSet(VK_NULL_HANDLE),
    m_pipelineLayout(VK_NULL_HANDLE),
    m_pipeline2DAry{},
    m_scissor{ {0, 0}, {0, 0} }
{
}


//
//  DESC: Destructor
//
CVulkanRender::~CVulkanRender()
{
}


//
//  DESC: Create the sampler, the texture array, the 2D pipelines, and the
//        white texture solid draws sample
//
void CVulkanRender::init()
{
    VkDevice device = CVulkanDevice::Instance().getDevice();

    VkPhysicalDeviceVulkan12Properties props12 = {};
    props12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;
    VkPhysicalDeviceProperties2 props = {};
    props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    props.pNext = &props12;
    vkGetPhysicalDeviceProperties2( CVulkanDevice::Instance().getPhysicalDevice(), &props );

    if( props12.maxPerStageDescriptorUpdateAfterBindSampledImages < MAX_TEXTURES )
        throw NExcept::CCriticalException( "Vulkan Error!",
            NGenFunc::FormatString( "The graphics card allows %u textures in a shader; the engine needs %u.",
                props12.maxPerStageDescriptorUpdateAfterBindSampledImages, MAX_TEXTURES ) );

    // Nearest texels, as the software renderer sampled, so 1:1 art stays exact
    VkSamplerCreateInfo samplerInfo = {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    CVulkanDevice::check( vkCreateSampler( device, &samplerInfo, nullptr, &m_sampler ), "vkCreateSampler" );

    // One set holds every texture. Slots the frame doesn't use may be empty,
    // and the load thread may fill slots while frames that use others run.
    VkDescriptorSetLayoutBinding binding = {};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount = MAX_TEXTURES;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    const VkDescriptorBindingFlags bindingFlags =
        VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

    VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsInfo = {};
    bindingFlagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    bindingFlagsInfo.bindingCount = 1;
    bindingFlagsInfo.pBindingFlags = &bindingFlags;

    VkDescriptorSetLayoutCreateInfo layoutInfo = {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.pNext = &bindingFlagsInfo;
    layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &binding;
    CVulkanDevice::check( vkCreateDescriptorSetLayout( device, &layoutInfo, nullptr, &m_descriptorSetLayout ),
        "vkCreateDescriptorSetLayout" );

    VkDescriptorPoolSize poolSize = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MAX_TEXTURES };

    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    CVulkanDevice::check( vkCreateDescriptorPool( device, &poolInfo, nullptr, &m_descriptorPool ), "vkCreateDescriptorPool" );

    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = m_descriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &m_descriptorSetLayout;
    CVulkanDevice::check( vkAllocateDescriptorSets( device, &allocInfo, &m_descriptorSet ), "vkAllocateDescriptorSets" );

    // The additive color, pushed once per frame
    VkPushConstantRange pushRange = { VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) * 4 };

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &m_descriptorSetLayout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushRange;
    CVulkanDevice::check( vkCreatePipelineLayout( device, &pipelineLayoutInfo, nullptr, &m_pipelineLayout ),
        "vkCreatePipelineLayout" );

    createPipelines2D();

    m_initialized = true;

    // The first texture takes slot 0: the white texel solid draws sample
    uchar whitePixel[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
    CTexture white;
    white.m_size = CSize<int>( 1, 1 );
    white.m_pData = whitePixel;
    createTexture( white );
}


//
//  DESC: Create the 2D pipelines. They share the shaders; the fragment
//        shader's TINT constant and the blend state differ.
//
void CVulkanRender::createPipelines2D()
{
    VkDevice device = CVulkanDevice::Instance().getDevice();

    VkShaderModule vertModule = createShaderModule( "data/shaders/sprite2d.vert.spv" );
    VkShaderModule fragModule = createShaderModule( "data/shaders/sprite2d.frag.spv" );

    VkVertexInputBindingDescription bindingDesc = { 0, sizeof(SVertex2D), VK_VERTEX_INPUT_RATE_VERTEX };

    const VkVertexInputAttributeDescription attribAry[] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SVertex2D, x) },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SVertex2D, u) },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SVertex2D, r) },
        { 3, 0, VK_FORMAT_R32_UINT, offsetof(SVertex2D, texIndex) } };

    VkPipelineVertexInputStateCreateInfo vertexInput = {};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &bindingDesc;
    vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(std::size(attribAry));
    vertexInput.pVertexAttributeDescriptions = attribAry;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    // Viewport and scissor are set per frame and per clip rect
    VkPipelineViewportStateCreateInfo viewportState = {};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    // Masks set their stencil reference per draw
    const VkDynamicState dynamicAry[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_STENCIL_REFERENCE };
    VkPipelineDynamicStateCreateInfo dynamicState = {};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(std::size(dynamicAry));
    dynamicState.pDynamicStates = dynamicAry;

    // 2D draws both windings
    VkPipelineRasterizationStateCreateInfo raster = {};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample = {};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment = {};
    blendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

    VkPipelineColorBlendStateCreateInfo blendState = {};
    blendState.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blendState.attachmentCount = 1;
    blendState.pAttachments = &blendAttachment;

    // 2D never tests depth. The stencil ops are set per variant below.
    VkPipelineDepthStencilStateCreateInfo depthStencil = {};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_FALSE;
    depthStencil.depthWriteEnable = VK_FALSE;

    const VkFormat colorFormat = CVulkanDevice::SWAPCHAIN_FORMAT;
    const VkFormat depthStencilFormat = CVulkanDevice::Instance().getDepthStencilFormat();
    VkPipelineRenderingCreateInfo renderingInfo = {};
    renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthStencilFormat;
    renderingInfo.stencilAttachmentFormat = depthStencilFormat;

    // TINT (constant 0) and DISCARD_TRANSPARENT (constant 1)
    const VkSpecializationMapEntry specEntryAry[] = {
        { 0, 0, sizeof(VkBool32) },
        { 1, sizeof(VkBool32), sizeof(VkBool32) } };
    VkBool32 specDataAry[2] = { VK_FALSE, VK_FALSE };
    VkSpecializationInfo specInfo = { 2, specEntryAry, sizeof(specDataAry), specDataAry };

    VkPipelineShaderStageCreateInfo stageAry[2] = {};
    stageAry[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stageAry[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stageAry[0].module = vertModule;
    stageAry[0].pName = "main";
    stageAry[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stageAry[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stageAry[1].module = fragModule;
    stageAry[1].pName = "main";
    stageAry[1].pSpecializationInfo = &specInfo;

    VkGraphicsPipelineCreateInfo pipelineInfo = {};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.pNext = &renderingInfo;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stageAry;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &raster;
    pipelineInfo.pMultisampleState = &multisample;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &blendState;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = m_pipelineLayout;

    const VkColorComponentFlags allColor =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    for( int i = 0; i < static_cast<int>(EPipeline2D::COUNT); ++i )
    {
        const EPipeline2D pipeline = static_cast<EPipeline2D>(i);
        blendAttachment.blendEnable = (pipeline == EPipeline2D::NO_BLEND) ? VK_FALSE : VK_TRUE;
        specDataAry[0] = (pipeline == EPipeline2D::TINT_ALPHA_BLEND) ? VK_TRUE : VK_FALSE;

        for( int j = 0; j < STENCIL_MODE_COUNT; ++j )
        {
            const EStencilMode stencilMode = static_cast<EStencilMode>(j);

            // A mask writes its reference where its texels aren't fully
            // transparent and draws no color, as the software renderer did.
            // Tests draw where the stencil does or doesn't match.
            VkStencilOpState stencilOp = {};
            stencilOp.failOp = VK_STENCIL_OP_KEEP;
            stencilOp.passOp = VK_STENCIL_OP_KEEP;
            stencilOp.depthFailOp = VK_STENCIL_OP_KEEP;
            stencilOp.compareOp = VK_COMPARE_OP_ALWAYS;
            stencilOp.compareMask = 0xFF;
            stencilOp.writeMask = 0;

            if( stencilMode == EStencilMode::WRITE )
            {
                stencilOp.passOp = VK_STENCIL_OP_REPLACE;
                stencilOp.writeMask = 0xFF;
            }
            else if( stencilMode == EStencilMode::TEST_EQUAL )
            {
                stencilOp.compareOp = VK_COMPARE_OP_EQUAL;
            }
            else if( stencilMode == EStencilMode::TEST_NOT_EQUAL )
            {
                stencilOp.compareOp = VK_COMPARE_OP_NOT_EQUAL;
            }

            depthStencil.stencilTestEnable = (stencilMode == EStencilMode::OFF) ? VK_FALSE : VK_TRUE;
            depthStencil.front = stencilOp;
            depthStencil.back = stencilOp;
            blendAttachment.colorWriteMask = (stencilMode == EStencilMode::WRITE) ? 0 : allColor;
            specDataAry[1] = (stencilMode == EStencilMode::WRITE) ? VK_TRUE : VK_FALSE;

            CVulkanDevice::check( vkCreateGraphicsPipelines( device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_pipeline2DAry[i][j] ),
                "vkCreateGraphicsPipelines" );
        }
    }

    vkDestroyShaderModule( device, vertModule, nullptr );
    vkDestroyShaderModule( device, fragModule, nullptr );
}


//
//  DESC: Load a SPIR-V shader
//  PARAM: const std::string & filePath - the .spv file
//
VkShaderModule CVulkanRender::createShaderModule( const std::string & filePath )
{
    size_t size(0);
    std::shared_ptr<char[]> spBuf = NGenFunc::FileToBuf( filePath, size );

    // FileToBuf adds a terminator; SPIR-V is a whole number of words
    size -= size % sizeof(uint32_t);

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = size;
    createInfo.pCode = reinterpret_cast<const uint32_t *>(spBuf.get());

    VkShaderModule module = VK_NULL_HANDLE;
    CVulkanDevice::check( vkCreateShaderModule( CVulkanDevice::Instance().getDevice(), &createInfo, nullptr, &module ),
        "vkCreateShaderModule" );

    return module;
}


//
//  DESC: Free everything, textures included. The GPU is waited on first.
//
void CVulkanRender::destroy()
{
    if( m_initialized )
    {
        CVulkanDevice::Instance().waitIdle();

        VkDevice device = CVulkanDevice::Instance().getDevice();
        VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

        for( auto & slot : m_textureSlotVec )
        {
            if( slot.view != VK_NULL_HANDLE )
                vkDestroyImageView( device, slot.view, nullptr );

            if( slot.image != VK_NULL_HANDLE )
                vmaDestroyImage( allocator, slot.image, slot.allocation );
        }

        m_textureSlotVec.clear();
        m_freeSlotVec.clear();

        for( auto & buffers : m_frameBuffersAry )
        {
            if( buffers.vertexBuffer != VK_NULL_HANDLE )
                vmaDestroyBuffer( allocator, buffers.vertexBuffer, buffers.vertexAllocation );

            if( buffers.indexBuffer != VK_NULL_HANDLE )
                vmaDestroyBuffer( allocator, buffers.indexBuffer, buffers.indexAllocation );

            buffers = SFrameBuffers();
        }

        for( auto & pipelineAry : m_pipeline2DAry )
        for( auto & pipeline : pipelineAry )
        {
            if( pipeline != VK_NULL_HANDLE )
                vkDestroyPipeline( device, pipeline, nullptr );

            pipeline = VK_NULL_HANDLE;
        }

        vkDestroyPipelineLayout( device, m_pipelineLayout, nullptr );
        vkDestroyDescriptorPool( device, m_descriptorPool, nullptr );
        vkDestroyDescriptorSetLayout( device, m_descriptorSetLayout, nullptr );
        vkDestroySampler( device, m_sampler, nullptr );

        m_pipelineLayout = VK_NULL_HANDLE;
        m_descriptorPool = VK_NULL_HANDLE;
        m_descriptorSet = VK_NULL_HANDLE;
        m_descriptorSetLayout = VK_NULL_HANDLE;
        m_sampler = VK_NULL_HANDLE;

        m_initialized = false;
    }
}


//
//  DESC: Get the 2D pipeline for an object data shader name
//  PARAM: const std::string & shaderName - the <shader name> value
//
EPipeline2D CVulkanRender::getPipeline2D( const std::string & shaderName )
{
    EPipeline2D pipeline = EPipeline2D::NO_BLEND;

    if( shaderName == "default" )
        pipeline = EPipeline2D::NO_BLEND;

    else if( shaderName == "alphaBlend" )
        pipeline = EPipeline2D::ALPHA_BLEND;

    else if( (shaderName == "tintAlphaBlend") || (shaderName == "solidAlphaBlend") )
        pipeline = EPipeline2D::TINT_ALPHA_BLEND;

    else
        throw NExcept::CCriticalException( "Shader Error!",
            NGenFunc::FormatString( "No 2D pipeline for shader (%s). Use default, alphaBlend, tintAlphaBlend, or solidAlphaBlend.",
                shaderName.c_str() ) );

    return pipeline;
}


//
//  DESC: Upload a texture's BGRA pixels and give it a slot in the texture
//        array. Any thread may call it.
//  PARAM: CTexture & texture - the texture; gets its slot index
//
void CVulkanRender::createTexture( CTexture & texture )
{
    VkDevice device = CVulkanDevice::Instance().getDevice();
    VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

    const uint32_t width = static_cast<uint32_t>(texture.m_size.w);
    const uint32_t height = static_cast<uint32_t>(texture.m_size.h);
    const VkDeviceSize size = static_cast<VkDeviceSize>(width) * height * 4;

    // Copy the pixels to a staging buffer
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo stagingAllocInfo = {};
    stagingAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    stagingAllocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VmaAllocation stagingAllocation = VK_NULL_HANDLE;
    VmaAllocationInfo stagingInfo = {};
    CVulkanDevice::check( vmaCreateBuffer( allocator, &bufferInfo, &stagingAllocInfo, &stagingBuffer, &stagingAllocation, &stagingInfo ),
        "vmaCreateBuffer" );

    std::memcpy( stagingInfo.pMappedData, texture.m_pData, size );

    STextureSlot slot;

    VkImageCreateInfo imageInfo = {};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
    imageInfo.extent = { width, height, 1 };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo imageAllocInfo = {};
    imageAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;

    const VkResult imageResult = vmaCreateImage( allocator, &imageInfo, &imageAllocInfo, &slot.image, &slot.allocation, nullptr );
    if( imageResult != VK_SUCCESS )
        vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );
    CVulkanDevice::check( imageResult, "vmaCreateImage" );

    // Copy the staging buffer to the image and make it ready to sample
    CVulkanDevice::Instance().immediateSubmit( [&]( VkCommandBuffer cmdBuf )
    {
        VkImageMemoryBarrier2 barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
        barrier.srcAccessMask = VK_ACCESS_2_NONE;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = slot.image;
        barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

        VkDependencyInfo depInfo = {};
        depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        depInfo.imageMemoryBarrierCount = 1;
        depInfo.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2( cmdBuf, &depInfo );

        VkBufferImageCopy region = {};
        region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.imageExtent = { width, height, 1 };
        vkCmdCopyBufferToImage( cmdBuf, stagingBuffer, slot.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region );

        barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier2( cmdBuf, &depInfo );
    } );

    vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );

    VkImageViewCreateInfo viewInfo = {};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = slot.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
    viewInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    CVulkanDevice::check( vkCreateImageView( device, &viewInfo, nullptr, &slot.view ), "vkCreateImageView" );

    // Take a slot and point the texture array at the image
    std::lock_guard<std::mutex> lock( m_textureMutex );

    uint32_t index(0);
    if( !m_freeSlotVec.empty() )
    {
        index = m_freeSlotVec.back();
        m_freeSlotVec.pop_back();
        m_textureSlotVec[index] = slot;
    }
    else if( m_textureSlotVec.size() < MAX_TEXTURES )
    {
        index = static_cast<uint32_t>(m_textureSlotVec.size());
        m_textureSlotVec.push_back( slot );
    }
    else
    {
        vkDestroyImageView( device, slot.view, nullptr );
        vmaDestroyImage( allocator, slot.image, slot.allocation );
        throw NExcept::CCriticalException( "Texture Error!",
            NGenFunc::FormatString( "More than %u textures are loaded.", MAX_TEXTURES ) );
    }

    VkDescriptorImageInfo descImageInfo = { m_sampler, slot.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };

    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = m_descriptorSet;
    write.dstBinding = 0;
    write.dstArrayElement = index;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &descImageInfo;
    vkUpdateDescriptorSets( device, 1, &write, 0, nullptr );

    texture.m_index = index;
}


//
//  DESC: Free a texture's GPU copy and its slot. Waits for the GPU, since
//        frames in flight may sample it. Does nothing after destroy().
//  PARAM: CTexture & texture - the texture
//
void CVulkanRender::deleteTexture( CTexture & texture )
{
    if( m_initialized && (texture.m_index != 0) )
    {
        CVulkanDevice::Instance().waitIdle();

        std::lock_guard<std::mutex> lock( m_textureMutex );

        STextureSlot & slot = m_textureSlotVec[texture.m_index];
        vkDestroyImageView( CVulkanDevice::Instance().getDevice(), slot.view, nullptr );
        vmaDestroyImage( CVulkanDevice::Instance().getAllocator(), slot.image, slot.allocation );
        slot = STextureSlot();

        m_freeSlotVec.push_back( texture.m_index );
        texture.m_index = 0;
    }
}


//
//  DESC: Set the window size and fit the aspect-locked 2D display rect to
//        it: the largest rect with the native aspect ratio, centered. The
//        rest of the window stays black from the clear.
//  PARAM: const CSize<int> & size - the window size
//
void CVulkanRender::setDisplaySize( const CSize<int> & size )
{
    m_displaySize = size;

    const float nativeAspect = CSettings::Instance().getNativeAspectRatio();
    const float windowAspect = (float)size.w / (float)size.h;

    float displayW, displayH;

    if( windowAspect > nativeAspect )
    {
        // Wider: use the full height, constrain the width
        displayH = (float)size.h;
        displayW = nativeAspect * displayH;
    }
    else
    {
        // Taller: use the full width, constrain the height
        displayW = (float)size.w;
        displayH = displayW / nativeAspect;
    }

    m_halfDisplay.w = displayW / 2.f;
    m_halfDisplay.h = displayH / 2.f;
    m_displayOffset.w = ((float)size.w - displayW) / 2.f;
    m_displayOffset.h = ((float)size.h - displayH) / 2.f;

    clearClipRect();
}


//
//  DESC: Get the aspect-locked 2D display rect
//
const CSize<float> & CVulkanRender::getHalfDisplay() const
{
    return m_halfDisplay;
}

const CSize<float> & CVulkanRender::getDisplayOffset() const
{
    return m_displayOffset;
}


//
//  DESC: Start collecting the frame's draws
//
void CVulkanRender::beginFrame()
{
    m_vertex2DVec.clear();
    m_index2DVec.clear();
    m_draw2DVec.clear();

    clearClipRect();
}


//
//  DESC: Add a 2D draw: transform its vertices to clip space and append
//        them. A draw with the last one's pipeline, stencil state, and clip
//        rect extends it.
//  PARAM: const CMatrix & matrix - vertex scale * model * view * projection
//  PARAM: const CVisualComponent2d & visualComponent - what to draw
//
void CVulkanRender::render2D( const CMatrix & matrix, const CVisualComponent2d & visualComponent )
{
    const CVertex * pVert = reinterpret_cast<const CVertex *>(visualComponent.getVBO());
    const uint * pIBO = visualComponent.getIBO();
    const int vertCount = visualComponent.getVertexCount();
    const int indexCount = visualComponent.getIndexCount();
    const CColor<float> & color = visualComponent.getColor();
    const EPipeline2D pipeline = visualComponent.getPipeline();
    const EStencilMode stencilMode = visualComponent.getStencilMode();
    const uint8_t stencilRef = visualComponent.getStencilRef();

    // Untextured (solid) draws sample the white texture in slot 0
    const CTexture * pTexture = visualComponent.getTexture();
    const uint32_t texIndex = (pTexture != nullptr) ? pTexture->m_index : 0;

    const uint32_t baseVertex = static_cast<uint32_t>(m_vertex2DVec.size());
    const uint32_t firstIndex = static_cast<uint32_t>(m_index2DVec.size());

    for( int i = 0; i < vertCount; ++i )
    {
        CPoint<float> pos;
        matrix.transform( pos, pVert[i].vert );

        // +Y is up; Vulkan's clip space has +Y down
        m_vertex2DVec.push_back( { pos.x, -pos.y, pVert[i].uv.u, pVert[i].uv.v,
            color.r, color.g, color.b, color.a, texIndex } );
    }

    for( int i = 0; i < indexCount; ++i )
        m_index2DVec.push_back( baseVertex + pIBO[i] );

    if( !m_draw2DVec.empty() &&
        (m_draw2DVec.back().pipeline == pipeline) &&
        (m_draw2DVec.back().stencilMode == stencilMode) &&
        (m_draw2DVec.back().stencilRef == stencilRef) &&
        (std::memcmp( &m_draw2DVec.back().scissor, &m_scissor, sizeof(VkRect2D) ) == 0) )
    {
        m_draw2DVec.back().indexCount += static_cast<uint32_t>(indexCount);
    }
    else
    {
        m_draw2DVec.push_back( { pipeline, stencilMode, stencilRef, m_scissor, firstIndex, static_cast<uint32_t>(indexCount) } );
    }
}


//
//  DESC: Clip 2D draws to a rect in window pixels, x2 and y2 exclusive
//  PARAM: const CRect<int> & rect - the clip rect
//
void CVulkanRender::setClipRect( const CRect<int> & rect )
{
    const int x1 = std::clamp( rect.x1, 0, m_displaySize.w );
    const int y1 = std::clamp( rect.y1, 0, m_displaySize.h );
    const int x2 = std::clamp( rect.x2, x1, m_displaySize.w );
    const int y2 = std::clamp( rect.y2, y1, m_displaySize.h );

    m_scissor = { {x1, y1}, {static_cast<uint32_t>(x2 - x1), static_cast<uint32_t>(y2 - y1)} };
}


//
//  DESC: Stop clipping 2D draws
//
void CVulkanRender::clearClipRect()
{
    m_scissor = { {0, 0}, {static_cast<uint32_t>(m_displaySize.w), static_cast<uint32_t>(m_displaySize.h)} };
}


//
//  DESC: Set/Get the additive color
//
void CVulkanRender::setAdditiveColor( const CColor<float> & color )
{
    m_additiveColor = color;
}

const CColor<float> & CVulkanRender::getAdditiveColor() const
{
    return m_additiveColor;
}


//
//  DESC: Make a buffer hold at least this many bytes. It doubles past the
//        size needed, so growing is rare.
//
void CVulkanRender::growBuffer( VkBuffer & buffer, VmaAllocation & allocation, void *& pData,
                                VkDeviceSize & capacity, VkDeviceSize size, VkBufferUsageFlags usage )
{
    if( capacity < size )
    {
        VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

        if( buffer != VK_NULL_HANDLE )
            vmaDestroyBuffer( allocator, buffer, allocation );

        buffer = VK_NULL_HANDLE;
        allocation = VK_NULL_HANDLE;
        pData = nullptr;
        capacity = 0;

        const VkDeviceSize newCapacity = std::max<VkDeviceSize>( size * 2, 64 * 1024 );

        VkBufferCreateInfo bufferInfo = {};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = newCapacity;
        bufferInfo.usage = usage;

        VmaAllocationCreateInfo allocInfo = {};
        allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
        allocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

        VmaAllocationInfo info = {};
        CVulkanDevice::check( vmaCreateBuffer( allocator, &bufferInfo, &allocInfo, &buffer, &allocation, &info ), "vmaCreateBuffer" );

        pData = info.pMappedData;
        capacity = newCapacity;
    }
}


//
//  DESC: Record the collected draws, submit them, and present the frame.
//        Skips the frame when there's no swapchain image, such as while
//        minimized.
//
void CVulkanRender::endFrame()
{
    CVulkanDevice & rDevice = CVulkanDevice::Instance();

    VkCommandBuffer cmdBuf = rDevice.beginFrame();

    if( cmdBuf != VK_NULL_HANDLE )
    {
        if( !m_draw2DVec.empty() )
        {
            // beginFrame() waited on this frame's fence, so its buffers are free
            SFrameBuffers & buffers = m_frameBuffersAry[rDevice.getFrameIndex()];

            const VkDeviceSize vertexBytes = m_vertex2DVec.size() * sizeof(SVertex2D);
            const VkDeviceSize indexBytes = m_index2DVec.size() * sizeof(uint32_t);

            growBuffer( buffers.vertexBuffer, buffers.vertexAllocation, buffers.pVertexData,
                buffers.vertexCapacity, vertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT );
            growBuffer( buffers.indexBuffer, buffers.indexAllocation, buffers.pIndexData,
                buffers.indexCapacity, indexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT );

            std::memcpy( buffers.pVertexData, m_vertex2DVec.data(), vertexBytes );
            std::memcpy( buffers.pIndexData, m_index2DVec.data(), indexBytes );

            // The 2D display rect is the viewport, so clip space fills it
            const VkViewport viewport = { m_displayOffset.w, m_displayOffset.h,
                m_halfDisplay.w * 2.f, m_halfDisplay.h * 2.f, 0.f, 1.f };
            vkCmdSetViewport( cmdBuf, 0, 1, &viewport );

            const float additiveAry[4] = { m_additiveColor.r, m_additiveColor.g, m_additiveColor.b, m_additiveColor.a };
            vkCmdPushConstants( cmdBuf, m_pipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(additiveAry), additiveAry );

            {
                std::lock_guard<std::mutex> lock( m_textureMutex );
                vkCmdBindDescriptorSets( cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 1, &m_descriptorSet, 0, nullptr );
            }

            const VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers( cmdBuf, 0, 1, &buffers.vertexBuffer, &offset );
            vkCmdBindIndexBuffer( cmdBuf, buffers.indexBuffer, 0, VK_INDEX_TYPE_UINT32 );

            VkPipeline boundPipeline = VK_NULL_HANDLE;
            int boundStencilRef = -1;

            for( const auto & draw : m_draw2DVec )
            {
                VkPipeline pipeline = m_pipeline2DAry[static_cast<int>(draw.pipeline)][static_cast<int>(draw.stencilMode)];
                if( pipeline != boundPipeline )
                {
                    vkCmdBindPipeline( cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline );
                    boundPipeline = pipeline;
                }

                if( draw.stencilRef != boundStencilRef )
                {
                    vkCmdSetStencilReference( cmdBuf, VK_STENCIL_FACE_FRONT_AND_BACK, draw.stencilRef );
                    boundStencilRef = draw.stencilRef;
                }

                vkCmdSetScissor( cmdBuf, 0, 1, &draw.scissor );
                vkCmdDrawIndexed( cmdBuf, draw.indexCount, 1, draw.firstIndex, 0, 0 );
            }
        }

        rDevice.endFrame();
    }
}
