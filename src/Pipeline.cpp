#include "Pipeline.h"
#include "HdrFramebuffer.h"
#include "Vertex.h"
#include <fstream>
#include <stdexcept>
#include <iostream>

// 全レンダーパス・パイプラインを依存関係順に作成する。
void Pipeline::create(VkDevice device, VkExtent2D extent, VkFormat swapchainFormat,
                      VkDescriptorSetLayout descriptorSetLayout) {
    createHdrRenderPass(device);
    createTonemapRenderPass(device, swapchainFormat);
    createPipelineLayout(device, descriptorSetLayout);
    createScenePipeline(device, extent);
    createChromaticityPipeline(device, extent);
    createTonemapPipeline(device, extent);
    std::cout << "Graphics pipelines created (HDR scene + chromaticity + tone mapping)" << std::endl;
}

void Pipeline::cleanup(VkDevice device) {
    cleanupFramebuffers(device);

    if (m_tonemapPipeline        != VK_NULL_HANDLE) vkDestroyPipeline(device, m_tonemapPipeline, nullptr);
    if (m_chromaticityPipeline   != VK_NULL_HANDLE) vkDestroyPipeline(device, m_chromaticityPipeline, nullptr);
    if (m_scenePipeline          != VK_NULL_HANDLE) vkDestroyPipeline(device, m_scenePipeline, nullptr);
    if (m_pipelineLayout   != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, m_pipelineLayout, nullptr);
    if (m_tonemapRenderPass != VK_NULL_HANDLE) vkDestroyRenderPass(device, m_tonemapRenderPass, nullptr);
    if (m_hdrRenderPass    != VK_NULL_HANDLE) vkDestroyRenderPass(device, m_hdrRenderPass, nullptr);

    std::cout << "Pipeline cleaned up" << std::endl;
}

// トーンマッピングパス用のスワップチェーンフレームバッファを作成する。
void Pipeline::createFramebuffers(VkDevice device, const std::vector<VkImageView>& imageViews, VkExtent2D extent) {
    m_framebuffers.resize(imageViews.size());

    for (size_t i = 0; i < imageViews.size(); i++) {
        VkImageView attachments[] = {imageViews[i]};

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass      = m_tonemapRenderPass;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments    = attachments;
        framebufferInfo.width           = extent.width;
        framebufferInfo.height          = extent.height;
        framebufferInfo.layers          = 1;

        if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &m_framebuffers[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create framebuffer!");
        }
    }
    std::cout << "Swapchain framebuffers created (" << m_framebuffers.size() << ")" << std::endl;
}

void Pipeline::cleanupFramebuffers(VkDevice device) {
    for (auto framebuffer : m_framebuffers) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    m_framebuffers.clear();
}

std::vector<char> Pipeline::readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file: " + filename);
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

VkShaderModule Pipeline::createShaderModule(VkDevice device, const std::vector<char>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    createInfo.pCode    = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule shaderModule;
    if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create shader module!");
    }

    return shaderModule;
}

// Pass 1 レンダーパス: シーンをHDRオフスクリーンバッファに描画する。
// フォーマット: R16G16B16A16_SFLOAT
// finalLayout: SHADER_READ_ONLY_OPTIMAL（トーンマッピングパスでサンプリングするため）
// サブパス依存関係: カラーアタッチメント書き込み完了後にフラグメントシェーダー読み取りを許可する。
void Pipeline::createHdrRenderPass(VkDevice device) {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format         = HdrFramebuffer::HDR_FORMAT;
    colorAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout    = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments    = &colorAttachmentRef;

    // サブパス開始時の依存関係: カラーアタッチメント出力がイメージの準備完了を待つ
    VkSubpassDependency depIn{};
    depIn.srcSubpass    = VK_SUBPASS_EXTERNAL;
    depIn.dstSubpass    = 0;
    depIn.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    depIn.srcAccessMask = 0;
    depIn.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    depIn.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // サブパス終了時の依存関係: 次のフラグメントシェーダー読み取りがカラー書き込み完了を待つ
    VkSubpassDependency depOut{};
    depOut.srcSubpass    = 0;
    depOut.dstSubpass    = VK_SUBPASS_EXTERNAL;
    depOut.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    depOut.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    depOut.dstStageMask  = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    depOut.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkSubpassDependency dependencies[] = {depIn, depOut};

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments    = &colorAttachment;
    renderPassInfo.subpassCount    = 1;
    renderPassInfo.pSubpasses      = &subpass;
    renderPassInfo.dependencyCount = 2;
    renderPassInfo.pDependencies   = dependencies;

    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &m_hdrRenderPass) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create HDR render pass!");
    }
    std::cout << "HDR render pass created" << std::endl;
}

// Pass 2 レンダーパス: トーンマッピング結果をスワップチェーンに出力する。
// フォーマット: スワップチェーンフォーマット（通常 B8G8R8A8_SRGB）
// finalLayout: PRESENT_SRC_KHR（プレゼンテーション用）
void Pipeline::createTonemapRenderPass(VkDevice device, VkFormat swapchainFormat) {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format         = swapchainFormat;
    colorAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout    = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout     = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint    = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments    = &colorAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass    = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass    = 0;
    dependency.srcStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments    = &colorAttachment;
    renderPassInfo.subpassCount    = 1;
    renderPassInfo.pSubpasses      = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies   = &dependency;

    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &m_tonemapRenderPass) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create tonemap render pass!");
    }
    std::cout << "Tonemap render pass created" << std::endl;
}

// 両パイプラインで共有するパイプラインレイアウトを作成する（ディスクリプタセットレイアウト1つ）。
void Pipeline::createPipelineLayout(VkDevice device, VkDescriptorSetLayout descriptorSetLayout) {
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType          = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts    = &descriptorSetLayout;

    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &m_pipelineLayout) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create pipeline layout!");
    }
}

// シェーダーステージ・ビューポート・ラスタライザー等の共通固定機能ステートを設定して
// グラフィックスパイプラインを作成するヘルパー。
static VkPipeline buildGraphicsPipeline(VkDevice device,
                                         VkShaderModule vertModule,
                                         VkShaderModule fragModule,
                                         VkExtent2D extent,
                                         VkPipelineLayout layout,
                                         VkRenderPass renderPass) {
    VkPipelineShaderStageCreateInfo vertStage{};
    vertStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertStage.stage  = VK_SHADER_STAGE_VERTEX_BIT;
    vertStage.module = vertModule;
    vertStage.pName  = "main";

    VkPipelineShaderStageCreateInfo fragStage{};
    fragStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragStage.stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragStage.module = fragModule;
    fragStage.pName  = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertStage, fragStage};

    auto bindingDescription    = Vertex::getBindingDescription();
    auto attributeDescriptions = Vertex::getAttributeDescriptions();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType                           = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount   = 1;
    vertexInputInfo.pVertexBindingDescriptions      = &bindingDescription;
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
    vertexInputInfo.pVertexAttributeDescriptions    = attributeDescriptions.data();

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology               = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkViewport viewport{};
    viewport.x        = 0.0f;
    viewport.y        = 0.0f;
    viewport.width    = static_cast<float>(extent.width);
    viewport.height   = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = extent;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports    = &viewport;
    viewportState.scissorCount  = 1;
    viewportState.pScissors     = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable        = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode             = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth               = 1.0f;
    rasterizer.cullMode                = VK_CULL_MODE_NONE;
    rasterizer.frontFace               = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable         = VK_FALSE;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable  = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType             = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable     = VK_FALSE;
    colorBlending.attachmentCount   = 1;
    colorBlending.pAttachments      = &colorBlendAttachment;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount          = 2;
    pipelineInfo.pStages             = shaderStages;
    pipelineInfo.pVertexInputState   = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState      = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState   = &multisampling;
    pipelineInfo.pColorBlendState    = &colorBlending;
    pipelineInfo.layout              = layout;
    pipelineInfo.renderPass          = renderPass;
    pipelineInfo.subpass             = 0;

    VkPipeline pipeline;
    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create graphics pipeline!");
    }
    return pipeline;
}

// シーンパイプライン: quad.vert + quad.frag → HDRレンダーパス
void Pipeline::createScenePipeline(VkDevice device, VkExtent2D extent) {
    auto vertCode = readFile("shaders/quad.vert.spv");
    auto fragCode = readFile("shaders/quad.frag.spv");

    VkShaderModule vertModule = createShaderModule(device, vertCode);
    VkShaderModule fragModule = createShaderModule(device, fragCode);

    m_scenePipeline = buildGraphicsPipeline(device, vertModule, fragModule,
                                             extent, m_pipelineLayout, m_hdrRenderPass);

    vkDestroyShaderModule(device, fragModule, nullptr);
    vkDestroyShaderModule(device, vertModule, nullptr);
    std::cout << "Scene pipeline created (quad.frag -> HDR buffer)" << std::endl;
}

// 色度図パイプライン: quad.vert + chromaticity.frag → HDRレンダーパス
void Pipeline::createChromaticityPipeline(VkDevice device, VkExtent2D extent) {
    auto vertCode = readFile("shaders/quad.vert.spv");
    auto fragCode = readFile("shaders/chromaticity.frag.spv");

    VkShaderModule vertModule = createShaderModule(device, vertCode);
    VkShaderModule fragModule = createShaderModule(device, fragCode);

    m_chromaticityPipeline = buildGraphicsPipeline(device, vertModule, fragModule,
                                                    extent, m_pipelineLayout, m_hdrRenderPass);

    vkDestroyShaderModule(device, fragModule, nullptr);
    vkDestroyShaderModule(device, vertModule, nullptr);
    std::cout << "Chromaticity pipeline created (chromaticity.frag -> HDR buffer)" << std::endl;
}

// トーンマッピングパイプライン: quad.vert + tonemap.frag → トーンマッピングレンダーパス
void Pipeline::createTonemapPipeline(VkDevice device, VkExtent2D extent) {
    auto vertCode = readFile("shaders/quad.vert.spv");
    auto fragCode = readFile("shaders/tonemap.frag.spv");

    VkShaderModule vertModule = createShaderModule(device, vertCode);
    VkShaderModule fragModule = createShaderModule(device, fragCode);

    m_tonemapPipeline = buildGraphicsPipeline(device, vertModule, fragModule,
                                               extent, m_pipelineLayout, m_tonemapRenderPass);

    vkDestroyShaderModule(device, fragModule, nullptr);
    vkDestroyShaderModule(device, vertModule, nullptr);
    std::cout << "Tonemap pipeline created (tonemap.frag -> swapchain)" << std::endl;
}
