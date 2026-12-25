
//
//  FILE:  vulkanrender.cpp
//  DESC:  Draws with Vulkan: the 2D and 3D pipelines, the bindless texture
//         array, the 3D meshes, and each frame's draws, lights, clip rects,
//         and additive color
//

// Physical component dependency
#include <vulkan/vulkanrender.h>

// Game lib dependencies
#include <2d/visualcomponent2d.h>
#include <3d/visualcomponent3d.h>
#include <common/camera.h>
#include <common/lightdefs.h>
#include <common/matrix.h>
#include <common/texture.h>
#include <common/vertex.h>
#include <utilities/exceptionhandling.h>
#include <utilities/genfunc.h>
#include <utilities/settings.h>

// Standard lib dependencies
#include <algorithm>
#include <bit>
#include <cstring>

//
//  DESC: Constructor
//
CVulkanRender::CVulkanRender() :
    m_initialized(false),
    m_bindlessSupported(false),
    m_samplerAry{},
    m_textureSetLayout(VK_NULL_HANDLE),
    m_frameSetLayout(VK_NULL_HANDLE),
    m_texturePool(VK_NULL_HANDLE),
    m_framePool(VK_NULL_HANDLE),
    m_textureSet(VK_NULL_HANDLE),
    m_pipelineLayout(VK_NULL_HANDLE),
    m_pipeline2DAry{},
    m_pipeline3DAry{},
    m_scissor{ {0, 0}, {0, 0} },
    m_viewport{ 0.f, 0.f, 0.f, 0.f, 0.f, 1.f }
{
    // A 3D draw whose strategy sets no lights gets these: a dim ambient and
    // a directional light into the screen
    CLight ambient;
    ambient.m_type = ELightType::AMBIENT;
    ambient.m_intensity = 0.2f;
    m_defaultLightVec.push_back( ambient );

    CLight directional;
    directional.m_type = ELightType::DIRECTIONAL;
    directional.m_direction = CPoint<float>( 0.0f, 0.0f, -1.0f );
    directional.m_intensity = 1.0f;
    m_defaultLightVec.push_back( directional );
}


//
//  DESC: Destructor
//
CVulkanRender::~CVulkanRender()
{
}


//
//  DESC: Create the samplers, the texture array, the frames' buffers, the
//        pipelines, and the white texture solid draws sample
//
void CVulkanRender::init()
{
    m_bindlessSupported = CVulkanDevice::Instance().isBindlessSupported();

    VkPhysicalDeviceVulkan12Properties props12 = {};
    props12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;
    VkPhysicalDeviceProperties2 props = {};
    props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    props.pNext = &props12;
    vkGetPhysicalDeviceProperties2( CVulkanDevice::Instance().getPhysicalDevice(), &props );

    if( m_bindlessSupported && (props12.maxPerStageDescriptorUpdateAfterBindSampledImages < MAX_TEXTURES) )
        throw NExcept::CCriticalException( "Vulkan Error!",
            NGenFunc::FormatString( "The graphics card allows %u textures in a shader; the engine needs %u.",
                props12.maxPerStageDescriptorUpdateAfterBindSampledImages, MAX_TEXTURES ) );

    createDescriptors();

    // Each frame's uniform holds the additive color. The 3D draw and light
    // buffers start small and grow; they exist from the start so the
    // descriptor sets always point at buffers.
    for( uint32_t i = 0; i < CVulkanDevice::MAX_FRAMES_IN_FLIGHT; ++i )
    {
        SFrameData & frameData = m_frameDataAry[i];

        growBuffer( frameData.frameUniform.buffer, frameData.frameUniform.allocation, frameData.frameUniform.pData,
            frameData.frameUniform.capacity, sizeof(float) * 4, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT );
        growBuffer( frameData.draw3D.buffer, frameData.draw3D.allocation, frameData.draw3D.pData,
            frameData.draw3D.capacity, sizeof(SDraw3DData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT );
        growBuffer( frameData.light.buffer, frameData.light.allocation, frameData.light.pData,
            frameData.light.capacity, sizeof(SLightData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT );

        writeFrameDescriptors( i );
    }

    createPipelines();

    // Mesh index 0 means no mesh
    m_meshVec.resize( 1 );

    m_initialized = true;

    // The first texture takes slot 0: the white texel solid draws sample
    uchar whitePixel[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
    CTexture white;
    white.m_size = CSize<int>( 1, 1 );
    white.m_pData = whitePixel;
    createTexture( white );
}


//
//  DESC: Create the samplers, the descriptor set layouts, the sets, and the
//        pipeline layout. Set 0 holds every texture and both samplers; set
//        1, one per frame in flight, holds the frame's uniform, 3D draws,
//        and lights.
//
void CVulkanRender::createDescriptors()
{
    VkDevice device = CVulkanDevice::Instance().getDevice();

    // Nearest: the nearest texel of the full-size image, so 1:1 art stays
    // exact. 2D's default.
    VkSamplerCreateInfo samplerInfo = {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;
    CVulkanDevice::check( vkCreateSampler( device, &samplerInfo, nullptr, &m_samplerAry[0] ), "vkCreateSampler" );

    // Linear: blended between texels and mipmaps, edges clamped as before.
    // 3D's default.
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.maxLod = VK_LOD_CLAMP_NONE;
    CVulkanDevice::check( vkCreateSampler( device, &samplerInfo, nullptr, &m_samplerAry[1] ), "vkCreateSampler" );

    // Set 0. Bindless mode samples a 4096-image array with two immutable
    // samplers; update-after-bind lets the load thread fill slots while
    // frames are in flight. Fallback mode binds one combined image sampler
    // per draw instead, for GPUs without descriptor indexing (V3DV).
    VkDescriptorSetLayoutBinding textureBindingAry[2] = {};
    textureBindingAry[0].binding = 0;
    textureBindingAry[0].descriptorType = m_bindlessSupported ?
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    textureBindingAry[0].descriptorCount = m_bindlessSupported ? MAX_TEXTURES : 1;
    textureBindingAry[0].stageFlags = m_bindlessSupported ?
        VK_SHADER_STAGE_FRAGMENT_BIT :
        (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);

    VkDescriptorSetLayoutCreateInfo layoutInfo = {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;

    if( m_bindlessSupported )
    {
        textureBindingAry[1].binding = 1;
        textureBindingAry[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        textureBindingAry[1].descriptorCount = 2;
        textureBindingAry[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        textureBindingAry[1].pImmutableSamplers = m_samplerAry;

        const VkDescriptorBindingFlags textureBindingFlagsAry[2] = {
            VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
            VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT, 0 };

        VkDescriptorSetLayoutBindingFlagsCreateInfo bindingFlagsInfo = {};
        bindingFlagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
        bindingFlagsInfo.bindingCount = 2;
        bindingFlagsInfo.pBindingFlags = textureBindingFlagsAry;

        layoutInfo.pNext = &bindingFlagsInfo;
        layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
        layoutInfo.bindingCount = 2;
        layoutInfo.pBindings = textureBindingAry;
        CVulkanDevice::check( vkCreateDescriptorSetLayout( device, &layoutInfo, nullptr, &m_textureSetLayout ),
            "vkCreateDescriptorSetLayout" );

        const VkDescriptorPoolSize texturePoolSizeAry[] = {
            { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, MAX_TEXTURES },
            { VK_DESCRIPTOR_TYPE_SAMPLER, 2 } };

        VkDescriptorPoolCreateInfo poolInfo = {};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = static_cast<uint32_t>(std::size(texturePoolSizeAry));
        poolInfo.pPoolSizes = texturePoolSizeAry;
        CVulkanDevice::check( vkCreateDescriptorPool( device, &poolInfo, nullptr, &m_texturePool ), "vkCreateDescriptorPool" );

        VkDescriptorSetAllocateInfo textureAllocInfo = {};
        textureAllocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        textureAllocInfo.descriptorPool = m_texturePool;
        textureAllocInfo.descriptorSetCount = 1;
        textureAllocInfo.pSetLayouts = &m_textureSetLayout;
        CVulkanDevice::check( vkAllocateDescriptorSets( device, &textureAllocInfo, &m_textureSet ), "vkAllocateDescriptorSets" );
    }
    else
    {
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = textureBindingAry;
        CVulkanDevice::check( vkCreateDescriptorSetLayout( device, &layoutInfo, nullptr, &m_textureSetLayout ),
            "vkCreateDescriptorSetLayout" );
    }

    // Set 1
    const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    const VkDescriptorSetLayoutBinding frameBindingAry[] = {
        { 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, stages, nullptr },
        { 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, stages, nullptr },
        { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, stages, nullptr } };

    VkDescriptorSetLayoutCreateInfo frameLayoutInfo = {};
    frameLayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    frameLayoutInfo.bindingCount = static_cast<uint32_t>(std::size(frameBindingAry));
    frameLayoutInfo.pBindings = frameBindingAry;
    CVulkanDevice::check( vkCreateDescriptorSetLayout( device, &frameLayoutInfo, nullptr, &m_frameSetLayout ),
        "vkCreateDescriptorSetLayout" );

    const VkDescriptorPoolSize framePoolSizeAry[] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, CVulkanDevice::MAX_FRAMES_IN_FLIGHT },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, CVulkanDevice::MAX_FRAMES_IN_FLIGHT * 2 } };

    VkDescriptorPoolCreateInfo framePoolInfo = {};
    framePoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    framePoolInfo.maxSets = CVulkanDevice::MAX_FRAMES_IN_FLIGHT;
    framePoolInfo.poolSizeCount = static_cast<uint32_t>(std::size(framePoolSizeAry));
    framePoolInfo.pPoolSizes = framePoolSizeAry;
    CVulkanDevice::check( vkCreateDescriptorPool( device, &framePoolInfo, nullptr, &m_framePool ), "vkCreateDescriptorPool" );

    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;

    for( auto & frameData : m_frameDataAry )
    {
        allocInfo.descriptorPool = m_framePool;
        allocInfo.pSetLayouts = &m_frameSetLayout;
        allocInfo.descriptorSetCount = 1;
        CVulkanDevice::check( vkAllocateDescriptorSets( device, &allocInfo, &frameData.descriptorSet ), "vkAllocateDescriptorSets" );
    }

    const VkDescriptorSetLayout setLayoutAry[] = { m_textureSetLayout, m_frameSetLayout };

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 2;
    pipelineLayoutInfo.pSetLayouts = setLayoutAry;
    CVulkanDevice::check( vkCreatePipelineLayout( device, &pipelineLayoutInfo, nullptr, &m_pipelineLayout ),
        "vkCreatePipelineLayout" );
}


//
//  DESC: Create the 2D and 3D pipelines. Each kind shares its shaders; the
//        specialization constants, blend state, stencil state, and color
//        writes differ.
//
void CVulkanRender::createPipelines()
{
    VkDevice device = CVulkanDevice::Instance().getDevice();

    const std::string shaderSuffix = m_bindlessSupported ? ".spv" : ".fallback.spv";
    VkShaderModule vert2DModule = createShaderModule( "data/shaders/sprite2d.vert.spv" );
    VkShaderModule frag2DModule = createShaderModule( "data/shaders/sprite2d.frag" + shaderSuffix );
    VkShaderModule vert3DModule = createShaderModule( "data/shaders/mesh3d.vert" + shaderSuffix );
    VkShaderModule frag3DModule = createShaderModule( "data/shaders/mesh3d.frag" + shaderSuffix );

    const VkVertexInputBindingDescription binding2D = { 0, sizeof(SVertex2D), VK_VERTEX_INPUT_RATE_VERTEX };

    const VkVertexInputAttributeDescription attrib2DAry[] = {
        { 0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SVertex2D, x) },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(SVertex2D, u) },
        { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(SVertex2D, r) },
        { 3, 0, VK_FORMAT_R32_UINT, offsetof(SVertex2D, texIndex) } };

    // 3D meshes draw CObjectVisualData3D's CVertex data as it is
    const VkVertexInputBindingDescription binding3D = { 0, sizeof(CVertex), VK_VERTEX_INPUT_RATE_VERTEX };

    const VkVertexInputAttributeDescription attrib3DAry[] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(CVertex, vert) },
        { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(CVertex, uv) },
        { 2, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(CVertex, norm) } };

    VkPipelineVertexInputStateCreateInfo vertexInput = {};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly = {};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    // Viewport and scissor are set per frame, per clip rect, and per kind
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

    // 2D draws both windings. Front faces are
    // counter-clockwise with Y up; the 3D vertex shader's Y flip keeps that
    // on screen.
    VkPipelineRasterizationStateCreateInfo raster = {};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    // The settings' MSAA, which the device's attachments match
    VkPipelineMultisampleStateCreateInfo multisample = {};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = CVulkanDevice::Instance().getSampleCount();

    const VkColorComponentFlags allColor =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment = {};
    blendAttachment.colorWriteMask = allColor;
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

    // 2D never tests depth; its stencil ops are set per variant below
    VkPipelineDepthStencilStateCreateInfo depthStencil = {};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;

    const VkFormat colorFormat = CVulkanDevice::SWAPCHAIN_FORMAT;
    const VkFormat depthStencilFormat = CVulkanDevice::Instance().getDepthStencilFormat();
    VkPipelineRenderingCreateInfo renderingInfo = {};
    renderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthStencilFormat;
    renderingInfo.stencilAttachmentFormat = depthStencilFormat;

    // TINT (constant 0), DISCARD_TRANSPARENT (constant 1), and PHONG
    // (constant 2), from lightdefs.h's compile-time choice
    const VkSpecializationMapEntry specEntryAry[] = {
        { 0, 0, sizeof(VkBool32) },
        { 1, sizeof(VkBool32), sizeof(VkBool32) },
        { 2, sizeof(VkBool32) * 2, sizeof(VkBool32) } };
#ifdef LIGHTING_PHONG
    const VkBool32 phong = VK_TRUE;
#else
    const VkBool32 phong = VK_FALSE;
#endif
    VkBool32 specDataAry[3] = { VK_FALSE, VK_FALSE, phong };
    const VkSpecializationInfo specInfo = { 3, specEntryAry, sizeof(specDataAry), specDataAry };

    VkPipelineShaderStageCreateInfo stageAry[2] = {};
    stageAry[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stageAry[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stageAry[0].pName = "main";
    stageAry[0].pSpecializationInfo = &specInfo;
    stageAry[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stageAry[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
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

    // 2D: a variant per blend mode and stencil mode
    stageAry[0].module = vert2DModule;
    stageAry[1].module = frag2DModule;
    vertexInput.pVertexBindingDescriptions = &binding2D;
    vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(std::size(attrib2DAry));
    vertexInput.pVertexAttributeDescriptions = attrib2DAry;

    for( int i = 0; i < static_cast<int>(EBlendMode::COUNT); ++i )
    {
        const EBlendMode blendMode = static_cast<EBlendMode>(i);
        blendAttachment.blendEnable = (blendMode == EBlendMode::NO_BLEND) ? VK_FALSE : VK_TRUE;
        specDataAry[0] = (blendMode == EBlendMode::TINT_ALPHA_BLEND) ? VK_TRUE : VK_FALSE;

        for( int j = 0; j < STENCIL_MODE_COUNT; ++j )
        {
            const EStencilMode stencilMode = static_cast<EStencilMode>(j);

            // A mask writes its reference where its texels aren't fully
            // transparent and draws no color. Tests draw where the stencil does or doesn't match.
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

    // 3D: a variant per blend mode. Back faces are culled, nearer pixels
    // win, and every drawn pixel writes its depth.
    stageAry[0].module = vert3DModule;
    stageAry[1].module = frag3DModule;
    vertexInput.pVertexBindingDescriptions = &binding3D;
    vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(std::size(attrib3DAry));
    vertexInput.pVertexAttributeDescriptions = attrib3DAry;

    depthStencil = {};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    raster.cullMode = VK_CULL_MODE_BACK_BIT;
    blendAttachment.colorWriteMask = allColor;
    specDataAry[1] = VK_FALSE;

    for( int i = 0; i < static_cast<int>(EBlendMode::COUNT); ++i )
    {
        const EBlendMode blendMode = static_cast<EBlendMode>(i);
        blendAttachment.blendEnable = (blendMode == EBlendMode::NO_BLEND) ? VK_FALSE : VK_TRUE;
        specDataAry[0] = (blendMode == EBlendMode::TINT_ALPHA_BLEND) ? VK_TRUE : VK_FALSE;

        CVulkanDevice::check( vkCreateGraphicsPipelines( device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_pipeline3DAry[i] ),
            "vkCreateGraphicsPipelines" );
    }

    vkDestroyShaderModule( device, vert2DModule, nullptr );
    vkDestroyShaderModule( device, frag2DModule, nullptr );
    vkDestroyShaderModule( device, vert3DModule, nullptr );
    vkDestroyShaderModule( device, frag3DModule, nullptr );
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
//  DESC: Free everything, textures and meshes included. The GPU is waited
//        on first.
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

        for( auto & mesh : m_meshVec )
        {
            if( mesh.vertexBuffer != VK_NULL_HANDLE )
                vmaDestroyBuffer( allocator, mesh.vertexBuffer, mesh.vertexAllocation );

            if( mesh.indexBuffer != VK_NULL_HANDLE )
                vmaDestroyBuffer( allocator, mesh.indexBuffer, mesh.indexAllocation );
        }

        m_meshVec.clear();
        m_freeMeshVec.clear();
        m_meshGroupMap.clear();

        for( auto & frameData : m_frameDataAry )
        {
            for( SFrameBuffer * pBuffer : { &frameData.vertex2D, &frameData.index2D, &frameData.frameUniform,
                                            &frameData.draw3D, &frameData.light } )
            {
                if( pBuffer->buffer != VK_NULL_HANDLE )
                    vmaDestroyBuffer( allocator, pBuffer->buffer, pBuffer->allocation );
            }

            if( frameData.fallbackPool != VK_NULL_HANDLE )
                vkDestroyDescriptorPool( device, frameData.fallbackPool, nullptr );

            // Freeing the pool frees the frame's set 1
            frameData = SFrameData();
        }

        for( auto & pipelineAry : m_pipeline2DAry )
        for( auto & pipeline : pipelineAry )
        {
            if( pipeline != VK_NULL_HANDLE )
                vkDestroyPipeline( device, pipeline, nullptr );

            pipeline = VK_NULL_HANDLE;
        }

        for( auto & pipeline : m_pipeline3DAry )
        {
            if( pipeline != VK_NULL_HANDLE )
                vkDestroyPipeline( device, pipeline, nullptr );

            pipeline = VK_NULL_HANDLE;
        }

        vkDestroyPipelineLayout( device, m_pipelineLayout, nullptr );
        vkDestroyDescriptorPool( device, m_framePool, nullptr );
        if( m_texturePool != VK_NULL_HANDLE )
            vkDestroyDescriptorPool( device, m_texturePool, nullptr );
        vkDestroyDescriptorSetLayout( device, m_frameSetLayout, nullptr );
        vkDestroyDescriptorSetLayout( device, m_textureSetLayout, nullptr );

        for( auto & sampler : m_samplerAry )
        {
            vkDestroySampler( device, sampler, nullptr );
            sampler = VK_NULL_HANDLE;
        }

        m_pipelineLayout = VK_NULL_HANDLE;
        m_framePool = VK_NULL_HANDLE;
        m_texturePool = VK_NULL_HANDLE;
        m_textureSet = VK_NULL_HANDLE;
        m_frameSetLayout = VK_NULL_HANDLE;
        m_textureSetLayout = VK_NULL_HANDLE;

        m_initialized = false;
        m_bindlessSupported = false;
    }
}


//
//  DESC: Get the 2D pipeline for an object data shader name
//  PARAM: const std::string & shaderName - the <shader name> value
//
EBlendMode CVulkanRender::getBlendMode( const std::string & shaderName )
{
    EBlendMode pipeline = EBlendMode::NO_BLEND;

    if( shaderName == "default" )
        pipeline = EBlendMode::NO_BLEND;

    else if( shaderName == "alphaBlend" )
        pipeline = EBlendMode::ALPHA_BLEND;

    else if( (shaderName == "tintAlphaBlend") || (shaderName == "solidAlphaBlend") )
        pipeline = EBlendMode::TINT_ALPHA_BLEND;

    else
        throw NExcept::CCriticalException( "Shader Error!",
            NGenFunc::FormatString( "No 2D pipeline for shader (%s). Use default, alphaBlend, tintAlphaBlend, or solidAlphaBlend.",
                shaderName.c_str() ) );

    return pipeline;
}


//
//  DESC: Get the texture filter for an object data <texture filter> value
//  PARAM: const std::string & filterName - the filter attribute
//
ETextureFilter CVulkanRender::getTextureFilter( const std::string & filterName )
{
    ETextureFilter filter = ETextureFilter::NEAREST;

    if( filterName == "nearest" )
        filter = ETextureFilter::NEAREST;

    else if( filterName == "linear" )
        filter = ETextureFilter::LINEAR;

    else
        throw NExcept::CCriticalException( "Texture Error!",
            NGenFunc::FormatString( "No texture filter (%s). Use nearest or linear.", filterName.c_str() ) );

    return filter;
}


//
//  DESC: Upload a texture's BGRA pixels, make its mipmaps, and give it a
//        slot in the texture array. Any thread may call it. 2D samples only
//        the full-size image; 3D samples the mipmaps too.
//  PARAM: CTexture & texture - the texture; gets its slot index
//
void CVulkanRender::createTexture( CTexture & texture )
{
    VkDevice device = CVulkanDevice::Instance().getDevice();
    VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

    const uint32_t width = static_cast<uint32_t>(texture.m_size.w);
    const uint32_t height = static_cast<uint32_t>(texture.m_size.h);
    const VkDeviceSize size = static_cast<VkDeviceSize>(width) * height * 4;

    // Halve down to 1x1
    const uint32_t mipLevels = static_cast<uint32_t>(std::bit_width( std::max( width, height ) ));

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
    imageInfo.mipLevels = mipLevels;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo imageAllocInfo = {};
    imageAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;

    const VkResult imageResult = vmaCreateImage( allocator, &imageInfo, &imageAllocInfo, &slot.image, &slot.allocation, nullptr );
    if( imageResult != VK_SUCCESS )
        vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );
    CVulkanDevice::check( imageResult, "vmaCreateImage" );

    // Copy the staging buffer to the full-size image, halve each level into
    // the next, and make them all ready to sample
    CVulkanDevice::Instance().immediateSubmit( [&]( VkCommandBuffer cmdBuf )
    {
        VkImageMemoryBarrier2 barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
        barrier.srcAccessMask = VK_ACCESS_2_NONE;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = slot.image;
        barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, mipLevels, 0, 1 };

        VkDependencyInfo depInfo = {};
        depInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
        depInfo.imageMemoryBarrierCount = 1;
        depInfo.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2( cmdBuf, &depInfo );

        VkBufferImageCopy region = {};
        region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.imageExtent = { width, height, 1 };
        vkCmdCopyBufferToImage( cmdBuf, stagingBuffer, slot.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region );

        int32_t levelW = static_cast<int32_t>(width);
        int32_t levelH = static_cast<int32_t>(height);

        for( uint32_t level = 1; level < mipLevels; ++level )
        {
            // The level above is written; read it
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 1, 0, 1 };
            vkCmdPipelineBarrier2( cmdBuf, &depInfo );

            const int32_t nextW = std::max( levelW / 2, 1 );
            const int32_t nextH = std::max( levelH / 2, 1 );

            VkImageBlit blit = {};
            blit.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 0, 1 };
            blit.srcOffsets[1] = { levelW, levelH, 1 };
            blit.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1 };
            blit.dstOffsets[1] = { nextW, nextH, 1 };
            vkCmdBlitImage( cmdBuf, slot.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                slot.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR );

            // The level above is done
            barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            vkCmdPipelineBarrier2( cmdBuf, &depInfo );

            levelW = nextW;
            levelH = nextH;
        }

        // The last level was only written
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, mipLevels - 1, 1, 0, 1 };
        vkCmdPipelineBarrier2( cmdBuf, &depInfo );
    } );

    vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );

    VkImageViewCreateInfo viewInfo = {};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = slot.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
    viewInfo.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, mipLevels, 0, 1 };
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

    if( m_bindlessSupported )
    {
        VkDescriptorImageInfo descImageInfo = { VK_NULL_HANDLE, slot.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };

        VkWriteDescriptorSet write = {};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = m_textureSet;
        write.dstBinding = 0;
        write.dstArrayElement = index;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        write.pImageInfo = &descImageInfo;
        vkUpdateDescriptorSets( device, 1, &write, 0, nullptr );
    }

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
//  DESC: Copy a mesh's vertices and indexes to new device-local buffers.
//        Any thread may call it.
//  PARAM: SMesh & mesh - gets the buffers
//  PARAM: const float * pVBO - CVertex vertices
//  PARAM: int vertexCount - the vertex count
//  PARAM: const uint * pIBO - the indexes
//  PARAM: int indexCount - the index count
//
void CVulkanRender::uploadMesh( SMesh & mesh, const float * pVBO, int vertexCount, const uint * pIBO, int indexCount )
{
    VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

    const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(vertexCount) * sizeof(CVertex);
    const VkDeviceSize indexBytes = static_cast<VkDeviceSize>(indexCount) * sizeof(uint32_t);

    // One staging buffer holds both: the vertices, then the indexes
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = vertexBytes + indexBytes;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;

    VmaAllocationCreateInfo stagingAllocInfo = {};
    stagingAllocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    stagingAllocInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VmaAllocation stagingAllocation = VK_NULL_HANDLE;
    VmaAllocationInfo stagingInfo = {};
    CVulkanDevice::check( vmaCreateBuffer( allocator, &bufferInfo, &stagingAllocInfo, &stagingBuffer, &stagingAllocation, &stagingInfo ),
        "vmaCreateBuffer" );

    std::memcpy( stagingInfo.pMappedData, pVBO, vertexBytes );
    std::memcpy( static_cast<char *>(stagingInfo.pMappedData) + vertexBytes, pIBO, indexBytes );

    VmaAllocationCreateInfo meshAllocInfo = {};
    meshAllocInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

    bufferInfo.size = vertexBytes;
    bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkResult result = vmaCreateBuffer( allocator, &bufferInfo, &meshAllocInfo, &mesh.vertexBuffer, &mesh.vertexAllocation, nullptr );

    if( result == VK_SUCCESS )
    {
        bufferInfo.size = indexBytes;
        bufferInfo.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        result = vmaCreateBuffer( allocator, &bufferInfo, &meshAllocInfo, &mesh.indexBuffer, &mesh.indexAllocation, nullptr );

        if( result != VK_SUCCESS )
            vmaDestroyBuffer( allocator, mesh.vertexBuffer, mesh.vertexAllocation );
    }

    if( result != VK_SUCCESS )
        vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );
    CVulkanDevice::check( result, "vmaCreateBuffer" );

    // immediateSubmit() waits for the copies, so frames see them done
    CVulkanDevice::Instance().immediateSubmit( [&]( VkCommandBuffer cmdBuf )
    {
        const VkBufferCopy vertexCopy = { 0, 0, vertexBytes };
        vkCmdCopyBuffer( cmdBuf, stagingBuffer, mesh.vertexBuffer, 1, &vertexCopy );

        const VkBufferCopy indexCopy = { vertexBytes, 0, indexBytes };
        vkCmdCopyBuffer( cmdBuf, stagingBuffer, mesh.indexBuffer, 1, &indexCopy );
    } );

    vmaDestroyBuffer( allocator, stagingBuffer, stagingAllocation );
}


//
//  DESC: Upload a 3D mesh to the GPU, once per group and name. Objects
//        that share a mesh file or quad share its buffers. Any thread may
//        call it.
//  PARAM: const std::string & group - the object data group; its meshes
//         are freed together
//  PARAM: const std::string & name - the mesh file or quad VBO name
//  PARAM: const float * pVBO - CVertex vertices
//  PARAM: int vertexCount - the vertex count
//  PARAM: const uint * pIBO - the indexes
//  PARAM: int indexCount - the index count
//  RET: uint32_t - the mesh's index, never 0
//
uint32_t CVulkanRender::createMesh( const std::string & group, const std::string & name,
                                    const float * pVBO, int vertexCount, const uint * pIBO, int indexCount )
{
    uint32_t index(0);

    {
        std::lock_guard<std::mutex> lock( m_meshMutex );

        auto groupIter = m_meshGroupMap.find( group );
        if( groupIter != m_meshGroupMap.end() )
        {
            auto meshIter = groupIter->second.find( name );
            if( meshIter != groupIter->second.end() )
                index = meshIter->second;
        }
    }

    // Uploaded outside the lock, since it waits for the GPU
    if( index == 0 )
    {
        SMesh mesh;
        uploadMesh( mesh, pVBO, vertexCount, pIBO, indexCount );

        std::lock_guard<std::mutex> lock( m_meshMutex );

        if( !m_freeMeshVec.empty() )
        {
            index = m_freeMeshVec.back();
            m_freeMeshVec.pop_back();
            m_meshVec[index] = mesh;
        }
        else
        {
            index = static_cast<uint32_t>(m_meshVec.size());
            m_meshVec.push_back( mesh );
        }

        m_meshGroupMap[group][name] = index;
    }

    return index;
}


//
//  DESC: Free a group's meshes. Waits for the GPU, since frames in flight
//        may draw them. Does nothing after destroy().
//  PARAM: const std::string & group - the object data group
//
void CVulkanRender::deleteMeshGroup( const std::string & group )
{
    if( m_initialized )
    {
        std::lock_guard<std::mutex> lock( m_meshMutex );

        auto iter = m_meshGroupMap.find( group );
        if( iter != m_meshGroupMap.end() )
        {
            CVulkanDevice::Instance().waitIdle();

            VmaAllocator allocator = CVulkanDevice::Instance().getAllocator();

            for( const auto & [name, index] : iter->second )
            {
                SMesh & mesh = m_meshVec[index];
                vmaDestroyBuffer( allocator, mesh.vertexBuffer, mesh.vertexAllocation );
                vmaDestroyBuffer( allocator, mesh.indexBuffer, mesh.indexAllocation );
                mesh = SMesh();

                m_freeMeshVec.push_back( index );
            }

            m_meshGroupMap.erase( iter );
        }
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
    clearViewport();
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
    m_draw3DDataVec.clear();
    m_lightDataVec.clear();
    m_lightListVec.clear();
    m_drawVec.clear();

    clearClipRect();
    clearViewport();
}


//
//  DESC: Add a 2D draw: transform its vertices to clip space and append
//        them. A draw with the last one's pipeline, stencil state, clip
//        rect, and viewport extends it.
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
    const EBlendMode blendMode = visualComponent.getBlendMode();
    const EStencilMode stencilMode = visualComponent.getStencilMode();
    const uint8_t stencilRef = visualComponent.getStencilRef();

    // Untextured (solid) draws sample the white texture in slot 0
    const CTexture * pTexture = visualComponent.getTexture();
    uint32_t texIndex = (pTexture != nullptr) ? pTexture->m_index : 0;

    // The top bit picks the sampler, so a filter change doesn't split a draw
    if( visualComponent.getTextureFilter() == ETextureFilter::LINEAR )
        texIndex |= LINEAR_FILTER_BIT;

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

    if( !m_drawVec.empty() &&
        !m_drawVec.back().is3D &&
        (m_bindlessSupported || (m_drawVec.back().texIndex == texIndex)) &&
        (m_drawVec.back().blendMode == blendMode) &&
        (m_drawVec.back().stencilMode == stencilMode) &&
        (m_drawVec.back().stencilRef == stencilRef) &&
        (std::memcmp( &m_drawVec.back().scissor, &m_scissor, sizeof(VkRect2D) ) == 0) &&
        (std::memcmp( &m_drawVec.back().viewport, &m_viewport, sizeof(VkViewport) ) == 0) )
    {
        m_drawVec.back().indexCount += static_cast<uint32_t>(indexCount);
    }
    else
    {
        m_drawVec.push_back( { false, blendMode, stencilMode, stencilRef, m_scissor, m_viewport,
            firstIndex, static_cast<uint32_t>(indexCount), 0, 0, texIndex } );
    }
}


//
//  DESC: Add a 3D draw: its matrices, color, texture, camera position, and
//        lights go in the frame's 3D draw data, and the mesh draws from its
//        own buffers
//  PARAM: const CMatrix & mvpMatrix - vertex scale * model * view * projection
//  PARAM: const CMatrix & worldMatrix - vertex scale * model
//  PARAM: const CCamera & camera - the strategy's camera
//  PARAM: const CVisualComponent3d & visualComponent - what to draw
//
void CVulkanRender::render3D( const CMatrix & mvpMatrix, const CMatrix & worldMatrix, const CCamera & camera,
                              const CVisualComponent3d & visualComponent )
{
    const uint32_t meshIndex = visualComponent.getMeshIndex();

    if( meshIndex != 0 )
    {
        // A strategy with no lights, or an empty light group, gets the defaults
        const std::vector<CLight> * pLights = visualComponent.getLights();
        const std::vector<CLight> & lightVec =
            ((pLights != nullptr) && !pLights->empty()) ? *pLights : m_defaultLightVec;

        // The camera's world position is the view matrix's inverse
        // translation. The full 4x4 invert(): inverse() builds the
        // translation from the uninverted rotation.
        CMatrix eyeMatrix( camera.getMatrix() );
        eyeMatrix.invert();
        const float * pEye = eyeMatrix();

        const CColor<float> & color = visualComponent.getColor();
        const CTexture * pTexture = visualComponent.getTexture();

        SDraw3DData data;
        std::memcpy( data.mvp, mvpMatrix(), sizeof(data.mvp) );
        std::memcpy( data.world, worldMatrix(), sizeof(data.world) );
        data.color[0] = color.r;
        data.color[1] = color.g;
        data.color[2] = color.b;
        data.color[3] = color.a;
        data.eyePos[0] = pEye[CMatrix::m30];
        data.eyePos[1] = pEye[CMatrix::m31];
        data.eyePos[2] = pEye[CMatrix::m32];
        data.eyePos[3] = 1.0f;
        data.lightOffset = addLights( lightVec );
        data.lightCount = static_cast<uint32_t>(lightVec.size());
        data.texIndex = (pTexture != nullptr) ? pTexture->m_index : 0;

        if( visualComponent.getTextureFilter() == ETextureFilter::LINEAR )
            data.texIndex |= LINEAR_FILTER_BIT;
        data.pad = 0;

        const uint32_t draw3DIndex = static_cast<uint32_t>(m_draw3DDataVec.size());
        m_draw3DDataVec.push_back( data );

        // 3D isn't clipped; it draws over the whole window
        const VkRect2D scissor = { {0, 0}, {static_cast<uint32_t>(m_displaySize.w), static_cast<uint32_t>(m_displaySize.h)} };
        const VkViewport viewport = { 0.f, 0.f,
            static_cast<float>(m_displaySize.w), static_cast<float>(m_displaySize.h), 0.f, 1.f };

        m_drawVec.push_back( { true, visualComponent.getBlendMode(), EStencilMode::OFF, 0, scissor, viewport,
            0, static_cast<uint32_t>(visualComponent.getIndexCount()), meshIndex, draw3DIndex, data.texIndex } );
    }
}


//
//  DESC: Add a light list to the frame's lights. A list the frame already
//        holds isn't added again.
//  PARAM: const std::vector<CLight> & lightVec - the lights
//  RET: uint32_t - where the list starts in the frame's lights
//
uint32_t CVulkanRender::addLights( const std::vector<CLight> & lightVec )
{
    auto iter = std::find_if( m_lightListVec.begin(), m_lightListVec.end(),
        [&lightVec]( const auto & lightList ) { return lightList.first == &lightVec; } );

    uint32_t offset(0);

    if( iter != m_lightListVec.end() )
    {
        offset = iter->second;
    }
    else
    {
        offset = static_cast<uint32_t>(m_lightDataVec.size());
        m_lightListVec.push_back( { &lightVec, offset } );

        for( const auto & light : lightVec )
        {
            SLightData data = {};
            data.color[0] = light.m_color.r * light.m_intensity;
            data.color[1] = light.m_color.g * light.m_intensity;
            data.color[2] = light.m_color.b * light.m_intensity;
            data.position[0] = light.m_position.x;
            data.position[1] = light.m_position.y;
            data.position[2] = light.m_position.z;
            data.direction[0] = light.m_direction.x;
            data.direction[1] = light.m_direction.y;
            data.direction[2] = light.m_direction.z;
            data.radius = light.m_radius;
            data.innerCone = light.m_innerCone;
            data.outerCone = light.m_outerCone;
            data.shininess = light.m_shininess;
            data.type = static_cast<uint32_t>(light.m_type);
            data.specular = light.m_specular ? 1 : 0;

            m_lightDataVec.push_back( data );
        }
    }

    return offset;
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
//  DESC: Draw 2D into a rect in window pixels, x2 and y2 exclusive
//  PARAM: const CRect<float> & rect - the viewport
//
void CVulkanRender::setViewport( const CRect<float> & rect )
{
    const float maxX = static_cast<float>(m_displaySize.w);
    const float maxY = static_cast<float>(m_displaySize.h);
    const float x1 = std::clamp( rect.x1, -maxX, maxX );
    const float y1 = std::clamp( rect.y1, -maxY, maxY );
    const float x2 = std::clamp( rect.x2, x1, maxX );
    const float y2 = std::clamp( rect.y2, y1, maxY );

    m_viewport = { x1, y1, x2 - x1, y2 - y1, 0.f, 1.f };
}


//
//  DESC: Restore the full aspect-locked 2D display rect
//
void CVulkanRender::clearViewport()
{
    m_viewport = { m_displayOffset.w, m_displayOffset.h,
        m_halfDisplay.w * 2.f, m_halfDisplay.h * 2.f, 0.f, 1.f };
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
//  DESC: Point a frame's descriptor set at its uniform, 3D draw, and light
//        buffers. Only between frames that use the set.
//  PARAM: uint32_t frameIndex - the frame in flight
//
void CVulkanRender::writeFrameDescriptors( uint32_t frameIndex )
{
    SFrameData & frameData = m_frameDataAry[frameIndex];

    const VkDescriptorBufferInfo bufferInfoAry[] = {
        { frameData.frameUniform.buffer, 0, sizeof(float) * 4 },
        { frameData.draw3D.buffer, 0, VK_WHOLE_SIZE },
        { frameData.light.buffer, 0, VK_WHOLE_SIZE } };

    VkWriteDescriptorSet writeAry[3] = {};

    for( uint32_t i = 0; i < 3; ++i )
    {
        writeAry[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writeAry[i].dstSet = frameData.descriptorSet;
        writeAry[i].dstBinding = i;
        writeAry[i].descriptorCount = 1;
        writeAry[i].descriptorType = (i == 0) ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writeAry[i].pBufferInfo = &bufferInfoAry[i];
    }

    vkUpdateDescriptorSets( CVulkanDevice::Instance().getDevice(), 3, writeAry, 0, nullptr );
}


//
//  DESC: Fallback mode: make the frame's set 0 descriptor sets, one per
//        texture+filter pair its draws use. Runs after the frame's fence was
//        waited on, so its pool can be reset.
//  PARAM: uint32_t frameIndex - the frame in flight
//  PARAM: std::map<uint32_t, VkDescriptorSet> & setMap - set per texIndex
//
void CVulkanRender::prepareFallbackTextureSets( uint32_t frameIndex, std::map<uint32_t, VkDescriptorSet> & setMap )
{
    VkDevice device = CVulkanDevice::Instance().getDevice();
    SFrameData & frameData = m_frameDataAry[frameIndex];

    // Collect the texture+filter keys the frame's draws use
    std::map<uint32_t, bool> keyMap;
    for( const auto & draw : m_drawVec )
        keyMap.emplace( draw.texIndex, true );

    const uint32_t requiredSets = static_cast<uint32_t>(keyMap.size());
    if( requiredSets == 0 )
        return;

    if( (frameData.fallbackPool == VK_NULL_HANDLE) || (frameData.fallbackPoolCapacity < requiredSets) )
    {
        if( frameData.fallbackPool != VK_NULL_HANDLE )
            vkDestroyDescriptorPool( device, frameData.fallbackPool, nullptr );

        uint32_t capacity = 64;
        while( capacity < requiredSets )
            capacity *= 2;

        VkDescriptorPoolSize poolSize = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, capacity };
        VkDescriptorPoolCreateInfo poolInfo = {};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = capacity;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        CVulkanDevice::check( vkCreateDescriptorPool( device, &poolInfo, nullptr, &frameData.fallbackPool ),
            "vkCreateDescriptorPool" );
        frameData.fallbackPoolCapacity = capacity;
    }
    else
    {
        CVulkanDevice::check( vkResetDescriptorPool( device, frameData.fallbackPool, 0 ), "vkResetDescriptorPool" );
    }

    for( const auto & keyEntry : keyMap )
    {
        const uint32_t texIndex = keyEntry.first;
        const uint32_t slotIndex = texIndex & ~LINEAR_FILTER_BIT;
        VkImageView view = VK_NULL_HANDLE;

        {
            std::lock_guard<std::mutex> lock( m_textureMutex );
            if( slotIndex < m_textureSlotVec.size() )
                view = m_textureSlotVec[slotIndex].view;
        }

        if( view == VK_NULL_HANDLE )
            throw NExcept::CCriticalException( "Texture Error!",
                NGenFunc::FormatString( "Draw uses texture slot %u, which isn't loaded.", slotIndex ) );

        VkDescriptorSetAllocateInfo allocInfo = {};
        allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool = frameData.fallbackPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts = &m_textureSetLayout;

        VkDescriptorSet set = VK_NULL_HANDLE;
        CVulkanDevice::check( vkAllocateDescriptorSets( device, &allocInfo, &set ), "vkAllocateDescriptorSets" );

        const bool linear = (texIndex & LINEAR_FILTER_BIT) != 0;
        VkDescriptorImageInfo imageInfo = {};
        imageInfo.sampler = m_samplerAry[linear ? 1 : 0];
        imageInfo.imageView = view;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkWriteDescriptorSet write = {};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = set;
        write.dstBinding = 0;
        write.dstArrayElement = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &imageInfo;
        vkUpdateDescriptorSets( device, 1, &write, 0, nullptr );

        setMap.emplace( texIndex, set );
    }
}


//
//  DESC: Record the collected draws in order, submit them, and present the
//        frame. Skips the frame when there's no swapchain image, such as
//        while minimized.
//
void CVulkanRender::endFrame()
{
    CVulkanDevice & rDevice = CVulkanDevice::Instance();

    VkCommandBuffer cmdBuf = rDevice.beginFrame();

    if( cmdBuf != VK_NULL_HANDLE )
    {
        // beginFrame() waited on this frame's fence, so its buffers and
        // descriptor set are free
        const uint32_t frameIndex = rDevice.getFrameIndex();
        SFrameData & frameData = m_frameDataAry[frameIndex];

        const float additiveAry[4] = { m_additiveColor.r, m_additiveColor.g, m_additiveColor.b, m_additiveColor.a };
        std::memcpy( frameData.frameUniform.pData, additiveAry, sizeof(additiveAry) );

        // A grown 3D draw or light buffer is a new buffer the set must point at
        const VkBuffer oldDraw3DBuffer = frameData.draw3D.buffer;
        const VkBuffer oldLightBuffer = frameData.light.buffer;

        const VkDeviceSize draw3DBytes = m_draw3DDataVec.size() * sizeof(SDraw3DData);
        const VkDeviceSize lightBytes = m_lightDataVec.size() * sizeof(SLightData);

        growBuffer( frameData.draw3D.buffer, frameData.draw3D.allocation, frameData.draw3D.pData,
            frameData.draw3D.capacity, draw3DBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT );
        growBuffer( frameData.light.buffer, frameData.light.allocation, frameData.light.pData,
            frameData.light.capacity, lightBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT );

        if( (frameData.draw3D.buffer != oldDraw3DBuffer) || (frameData.light.buffer != oldLightBuffer) )
            writeFrameDescriptors( frameIndex );

        if( draw3DBytes > 0 )
            std::memcpy( frameData.draw3D.pData, m_draw3DDataVec.data(), draw3DBytes );

        if( lightBytes > 0 )
            std::memcpy( frameData.light.pData, m_lightDataVec.data(), lightBytes );

        if( !m_vertex2DVec.empty() )
        {
            const VkDeviceSize vertexBytes = m_vertex2DVec.size() * sizeof(SVertex2D);
            const VkDeviceSize indexBytes = m_index2DVec.size() * sizeof(uint32_t);

            growBuffer( frameData.vertex2D.buffer, frameData.vertex2D.allocation, frameData.vertex2D.pData,
                frameData.vertex2D.capacity, vertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT );
            growBuffer( frameData.index2D.buffer, frameData.index2D.allocation, frameData.index2D.pData,
                frameData.index2D.capacity, indexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT );

            std::memcpy( frameData.vertex2D.pData, m_vertex2DVec.data(), vertexBytes );
            std::memcpy( frameData.index2D.pData, m_index2DVec.data(), indexBytes );
        }

        if( !m_drawVec.empty() )
        {
            std::map<uint32_t, VkDescriptorSet> fallbackSetMap;
            VkDescriptorSet boundTextureSet = VK_NULL_HANDLE;

            if( m_bindlessSupported )
            {
                const VkDescriptorSet setAry[] = { m_textureSet, frameData.descriptorSet };

                {
                    std::lock_guard<std::mutex> lock( m_textureMutex );
                    vkCmdBindDescriptorSets( cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 2, setAry, 0, nullptr );
                }
            }
            else
            {
                // Set 1 is the frame's uniform/draw/light buffers; set 0
                // changes with each draw's texture
                vkCmdBindDescriptorSets( cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 1, 1,
                    &frameData.descriptorSet, 0, nullptr );

                prepareFallbackTextureSets( frameIndex, fallbackSetMap );
            }

            VkPipeline boundPipeline = VK_NULL_HANDLE;
            VkViewport boundViewport = {};
            bool boundViewportSet = false;
            int boundStencilRef = -1;
            int bound3D = -1;
            uint32_t boundMesh = 0;
            const VkDeviceSize offset = 0;

            for( const auto & draw : m_drawVec )
            {
                if( !m_bindlessSupported )
                {
                    auto setIter = fallbackSetMap.find( draw.texIndex );
                    if( setIter->second != boundTextureSet )
                    {
                        vkCmdBindDescriptorSets( cmdBuf, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineLayout, 0, 1,
                            &setIter->second, 0, nullptr );
                        boundTextureSet = setIter->second;
                    }
                }

                // Switching between 2D and 3D changes the buffers
                if( static_cast<int>(draw.is3D) != bound3D )
                {
                    if( !draw.is3D )
                    {
                        vkCmdBindVertexBuffers( cmdBuf, 0, 1, &frameData.vertex2D.buffer, &offset );
                        vkCmdBindIndexBuffer( cmdBuf, frameData.index2D.buffer, 0, VK_INDEX_TYPE_UINT32 );
                    }

                    bound3D = static_cast<int>(draw.is3D);
                    boundMesh = 0;
                }

                if( !boundViewportSet ||
                    (std::memcmp( &boundViewport, &draw.viewport, sizeof(VkViewport) ) != 0) )
                {
                    vkCmdSetViewport( cmdBuf, 0, 1, &draw.viewport );
                    boundViewport = draw.viewport;
                    boundViewportSet = true;
                }

                VkPipeline pipeline = draw.is3D ?
                    m_pipeline3DAry[static_cast<int>(draw.blendMode)] :
                    m_pipeline2DAry[static_cast<int>(draw.blendMode)][static_cast<int>(draw.stencilMode)];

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

                if( draw.is3D )
                {
                    // The draw's data is draws[gl_InstanceIndex]
                    if( draw.meshIndex != boundMesh )
                    {
                        // Locked, since the load thread may be adding meshes
                        SMesh mesh;
                        {
                            std::lock_guard<std::mutex> lock( m_meshMutex );
                            mesh = m_meshVec[draw.meshIndex];
                        }

                        vkCmdBindVertexBuffers( cmdBuf, 0, 1, &mesh.vertexBuffer, &offset );
                        vkCmdBindIndexBuffer( cmdBuf, mesh.indexBuffer, 0, VK_INDEX_TYPE_UINT32 );
                        boundMesh = draw.meshIndex;
                    }

                    vkCmdDrawIndexed( cmdBuf, draw.indexCount, 1, 0, 0, draw.draw3DIndex );
                }
                else
                {
                    vkCmdDrawIndexed( cmdBuf, draw.indexCount, 1, draw.firstIndex, 0, 0 );
                }
            }
        }

        rDevice.endFrame();
    }
}
