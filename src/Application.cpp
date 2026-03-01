#include "Application.h"
#include <stdexcept>
#include <iostream>
#include <array>
#include <cstring>
#include <cmath>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// float16 → float32 変換
static float f16ToF32(uint16_t h) {
    uint32_t e = (h >> 10) & 0x1F;
    uint32_t m = h & 0x3FF;
    uint32_t s = h >> 15;
    uint32_t f;
    if      (e == 0)    { f = (s << 31) | (m << 13); }
    else if (e == 0x1F) { f = (s << 31) | 0x7F800000u | (m << 13); }
    else                { f = (s << 31) | ((e + 112u) << 23) | (m << 13); }
    float result;
    std::memcpy(&result, &f, sizeof(result));
    return result;
}

// linear → sRGB (IEC 61966-2-1)
static uint8_t linearToSrgb(float v) {
    v = std::fmax(0.0f, std::fmin(1.0f, v));
    float s = (v <= 0.0031308f) ? (v * 12.92f)
                                 : (1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f);
    return static_cast<uint8_t>(s * 255.0f + 0.5f);
}

void Application::run() {
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

// 全Vulkanサブシステムを依存関係順に初期化する。
// Pass1用HDRフレームバッファはパイプライン作成後に作成し、
// トーンマッピング用ディスクリプタはHDRフレームバッファ作成後に作成する。
void Application::initVulkan() {
    m_vulkanContext.initialize(m_window);
    m_swapChain.create(m_vulkanContext, m_window);
    createCommandPool();
    createDescriptorSetLayout();

    // 両レンダーパス・両パイプラインを作成
    m_pipeline.create(m_vulkanContext.getDevice(), m_swapChain.getExtent(),
                      m_swapChain.getImageFormat(), m_descriptorSetLayout);

    // HDRオフスクリーンバッファを作成（シーンパスのレンダーターゲット）
    m_hdrFramebuffer.create(m_vulkanContext.getDevice(), m_vulkanContext.getPhysicalDevice(),
                             m_swapChain.getExtent(), m_pipeline.getHdrRenderPass());

    // スワップチェーンフレームバッファを作成（トーンマッピングパスの出力先）
    m_pipeline.createFramebuffers(m_vulkanContext.getDevice(),
                                  m_swapChain.getImageViews(), m_swapChain.getExtent());

    createVertexBuffer();
    createIndexBuffer();

    m_texture.create(m_vulkanContext.getDevice(), m_vulkanContext.getPhysicalDevice(),
                     m_commandPool, m_vulkanContext.getGraphicsQueue(),
                     "textures/sampleTexture.png");

    // Pass 1 用: シーンテクスチャのディスクリプタ
    createSceneDescriptorPool();
    createSceneDescriptorSets();

    // Pass 2 用: HDRバッファのディスクリプタ（トーンマッピング入力）
    createTonemapDescriptorPool();
    createTonemapDescriptorSets();

    createCommandBuffers();
    createSyncObjects();
}

void Application::initWindow() {
    if (!glfwInit()) {
        throw std::runtime_error("Failed to initialize GLFW");
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    m_window = glfwCreateWindow(WIDTH, HEIGHT, "Yougine Render - HDR", nullptr, nullptr);
    if (!m_window) {
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }

    std::cout << "Window created successfully" << std::endl;
}

void Application::mainLoop() {
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();
        drawFrame();

        if (!m_pngSaved) {
            vkDeviceWaitIdle(m_vulkanContext.getDevice());
            saveHdrFrameAsPng("chromaticity.png");
            m_pngSaved = true;
        }
    }

    vkDeviceWaitIdle(m_vulkanContext.getDevice());
}

void Application::cleanup() {
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkDestroySemaphore(m_vulkanContext.getDevice(), m_renderFinishedSemaphores[i], nullptr);
        vkDestroySemaphore(m_vulkanContext.getDevice(), m_imageAvailableSemaphores[i], nullptr);
        vkDestroyFence(m_vulkanContext.getDevice(), m_inFlightFences[i], nullptr);
    }

    if (m_tonemapDescriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_vulkanContext.getDevice(), m_tonemapDescriptorPool, nullptr);
    }
    if (m_sceneDescriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_vulkanContext.getDevice(), m_sceneDescriptorPool, nullptr);
    }

    if (m_indexBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(m_vulkanContext.getDevice(), m_indexBuffer, nullptr);
        vkFreeMemory(m_vulkanContext.getDevice(), m_indexBufferMemory, nullptr);
    }
    if (m_vertexBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(m_vulkanContext.getDevice(), m_vertexBuffer, nullptr);
        vkFreeMemory(m_vulkanContext.getDevice(), m_vertexBufferMemory, nullptr);
    }

    m_texture.cleanup(m_vulkanContext.getDevice());
    m_hdrFramebuffer.cleanup(m_vulkanContext.getDevice());

    if (m_descriptorSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(m_vulkanContext.getDevice(), m_descriptorSetLayout, nullptr);
    }
    if (m_commandPool != VK_NULL_HANDLE) {
        vkDestroyCommandPool(m_vulkanContext.getDevice(), m_commandPool, nullptr);
    }

    m_pipeline.cleanup(m_vulkanContext.getDevice());
    m_swapChain.cleanup(m_vulkanContext.getDevice());
    m_vulkanContext.cleanup();

    if (m_window) {
        glfwDestroyWindow(m_window);
    }
    glfwTerminate();

    std::cout << "Cleanup completed" << std::endl;
}

void Application::createCommandPool() {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = m_vulkanContext.getGraphicsQueueFamily();

    if (vkCreateCommandPool(m_vulkanContext.getDevice(), &poolInfo, nullptr, &m_commandPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create command pool!");
    }
    std::cout << "Command pool created" << std::endl;
}

void Application::createCommandBuffers() {
    m_commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool        = m_commandPool;
    allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = static_cast<uint32_t>(m_commandBuffers.size());

    if (vkAllocateCommandBuffers(m_vulkanContext.getDevice(), &allocInfo, m_commandBuffers.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate command buffers!");
    }
    std::cout << "Command buffers allocated" << std::endl;
}

void Application::createSyncObjects() {
    m_imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    m_renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    m_inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if (vkCreateSemaphore(m_vulkanContext.getDevice(), &semaphoreInfo, nullptr, &m_imageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateSemaphore(m_vulkanContext.getDevice(), &semaphoreInfo, nullptr, &m_renderFinishedSemaphores[i]) != VK_SUCCESS ||
            vkCreateFence(m_vulkanContext.getDevice(), &fenceInfo, nullptr, &m_inFlightFences[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create sync objects!");
        }
    }
    std::cout << "Sync objects created" << std::endl;
}

void Application::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                                VkMemoryPropertyFlags properties,
                                VkBuffer& buffer, VkDeviceMemory& memory) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size        = size;
    bufferInfo.usage       = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(m_vulkanContext.getDevice(), &bufferInfo, nullptr, &buffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create buffer!");
    }

    VkMemoryRequirements memReq;
    vkGetBufferMemoryRequirements(m_vulkanContext.getDevice(), buffer, &memReq);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize  = memReq.size;
    allocInfo.memoryTypeIndex = m_vulkanContext.findMemoryType(memReq.memoryTypeBits, properties);

    if (vkAllocateMemory(m_vulkanContext.getDevice(), &allocInfo, nullptr, &memory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate buffer memory!");
    }
    vkBindBufferMemory(m_vulkanContext.getDevice(), buffer, memory, 0);
}

VkCommandBuffer Application::beginSingleTimeCommands() {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool        = m_commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(m_vulkanContext.getDevice(), &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    return commandBuffer;
}

void Application::endSingleTimeCommands(VkCommandBuffer commandBuffer) {
    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers    = &commandBuffer;

    vkQueueSubmit(m_vulkanContext.getGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(m_vulkanContext.getGraphicsQueue());

    vkFreeCommandBuffers(m_vulkanContext.getDevice(), m_commandPool, 1, &commandBuffer);
}

void Application::createVertexBuffer() {
    VkDeviceSize bufferSize = sizeof(QUAD_VERTICES[0]) * QUAD_VERTICES.size();

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingMemory;
    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 stagingBuffer, stagingMemory);

    void* data;
    vkMapMemory(m_vulkanContext.getDevice(), stagingMemory, 0, bufferSize, 0, &data);
    memcpy(data, QUAD_VERTICES.data(), static_cast<size_t>(bufferSize));
    vkUnmapMemory(m_vulkanContext.getDevice(), stagingMemory);

    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                 VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                 m_vertexBuffer, m_vertexBufferMemory);

    VkCommandBuffer cmd = beginSingleTimeCommands();
    VkBufferCopy copyRegion{0, 0, bufferSize};
    vkCmdCopyBuffer(cmd, stagingBuffer, m_vertexBuffer, 1, &copyRegion);
    endSingleTimeCommands(cmd);

    vkDestroyBuffer(m_vulkanContext.getDevice(), stagingBuffer, nullptr);
    vkFreeMemory(m_vulkanContext.getDevice(), stagingMemory, nullptr);

    std::cout << "Vertex buffer created" << std::endl;
}

void Application::createIndexBuffer() {
    VkDeviceSize bufferSize = sizeof(QUAD_INDICES[0]) * QUAD_INDICES.size();

    VkBuffer stagingBuffer;
    VkDeviceMemory stagingMemory;
    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 stagingBuffer, stagingMemory);

    void* data;
    vkMapMemory(m_vulkanContext.getDevice(), stagingMemory, 0, bufferSize, 0, &data);
    memcpy(data, QUAD_INDICES.data(), static_cast<size_t>(bufferSize));
    vkUnmapMemory(m_vulkanContext.getDevice(), stagingMemory);

    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                 VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                 m_indexBuffer, m_indexBufferMemory);

    VkCommandBuffer cmd = beginSingleTimeCommands();
    VkBufferCopy copyRegion{0, 0, bufferSize};
    vkCmdCopyBuffer(cmd, stagingBuffer, m_indexBuffer, 1, &copyRegion);
    endSingleTimeCommands(cmd);

    vkDestroyBuffer(m_vulkanContext.getDevice(), stagingBuffer, nullptr);
    vkFreeMemory(m_vulkanContext.getDevice(), stagingMemory, nullptr);

    std::cout << "Index buffer created" << std::endl;
}

// 両パスで共有するディスクリプタセットレイアウト: binding=0 = combined image sampler
void Application::createDescriptorSetLayout() {
    VkDescriptorSetLayoutBinding samplerBinding{};
    samplerBinding.binding         = 0;
    samplerBinding.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    samplerBinding.descriptorCount = 1;
    samplerBinding.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings    = &samplerBinding;

    if (vkCreateDescriptorSetLayout(m_vulkanContext.getDevice(), &layoutInfo, nullptr,
                                    &m_descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor set layout!");
    }
    std::cout << "Descriptor set layout created" << std::endl;
}

// Pass 1: シーンテクスチャ用のディスクリプタプールを作成する。
void Application::createSceneDescriptorPool() {
    VkDescriptorPoolSize poolSize{};
    poolSize.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes    = &poolSize;
    poolInfo.maxSets       = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);

    if (vkCreateDescriptorPool(m_vulkanContext.getDevice(), &poolInfo, nullptr,
                               &m_sceneDescriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create scene descriptor pool!");
    }
}

// Pass 1: シーンテクスチャ (m_texture) をバインドするディスクリプタセットを作成する。
void Application::createSceneDescriptorSets() {
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, m_descriptorSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool     = m_sceneDescriptorPool;
    allocInfo.descriptorSetCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);
    allocInfo.pSetLayouts        = layouts.data();

    m_sceneDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(m_vulkanContext.getDevice(), &allocInfo,
                                 m_sceneDescriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate scene descriptor sets!");
    }

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfo.imageView   = m_texture.getImageView();
        imageInfo.sampler     = m_texture.getSampler();

        VkWriteDescriptorSet write{};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = m_sceneDescriptorSets[i];
        write.dstBinding      = 0;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.descriptorCount = 1;
        write.pImageInfo      = &imageInfo;

        vkUpdateDescriptorSets(m_vulkanContext.getDevice(), 1, &write, 0, nullptr);
    }
    std::cout << "Scene descriptor sets created (texture)" << std::endl;
}

// Pass 2: HDRバッファ (m_hdrFramebuffer) 用のディスクリプタプールを作成する。
void Application::createTonemapDescriptorPool() {
    VkDescriptorPoolSize poolSize{};
    poolSize.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes    = &poolSize;
    poolInfo.maxSets       = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);

    if (vkCreateDescriptorPool(m_vulkanContext.getDevice(), &poolInfo, nullptr,
                               &m_tonemapDescriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create tonemap descriptor pool!");
    }
}

// Pass 2: HDRオフスクリーンバッファをバインドするディスクリプタセットを作成する。
// トーンマッピングシェーダーがこのセットでHDR値を読み取る。
void Application::createTonemapDescriptorSets() {
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, m_descriptorSetLayout);

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool     = m_tonemapDescriptorPool;
    allocInfo.descriptorSetCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);
    allocInfo.pSetLayouts        = layouts.data();

    m_tonemapDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(m_vulkanContext.getDevice(), &allocInfo,
                                 m_tonemapDescriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate tonemap descriptor sets!");
    }

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        VkDescriptorImageInfo imageInfo{};
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfo.imageView   = m_hdrFramebuffer.getImageView();
        imageInfo.sampler     = m_hdrFramebuffer.getSampler();

        VkWriteDescriptorSet write{};
        write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet          = m_tonemapDescriptorSets[i];
        write.dstBinding      = 0;
        write.descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.descriptorCount = 1;
        write.pImageInfo      = &imageInfo;

        vkUpdateDescriptorSets(m_vulkanContext.getDevice(), 1, &write, 0, nullptr);
    }
    std::cout << "Tonemap descriptor sets created (HDR buffer)" << std::endl;
}

// 2パスのコマンドバッファを記録する。
//
// Pass 1: シーンパス
//   - レンダーパス: HDRレンダーパス → HDRフレームバッファ
//   - パイプライン: 色度図パイプライン (chromaticity.frag)
//   - ディスクリプタ: シーンテクスチャ (バインドは維持するがシェーダー内では未使用)
//
// Pass 2: トーンマッピングパス
//   - レンダーパス: トーンマッピングレンダーパス → スワップチェーンフレームバッファ
//   - パイプライン: トーンマッピングパイプライン (tonemap.frag)
//   - ディスクリプタ: HDRバッファ
void Application::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("Failed to begin recording command buffer!");
    }

    VkClearValue clearBlack = {{{0.0f, 0.0f, 0.0f, 1.0f}}};

    // ---- Pass 1: シーン → HDRバッファ ----
    VkRenderPassBeginInfo hdrPassInfo{};
    hdrPassInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    hdrPassInfo.renderPass        = m_pipeline.getHdrRenderPass();
    hdrPassInfo.framebuffer       = m_hdrFramebuffer.getFramebuffer();
    hdrPassInfo.renderArea.offset = {0, 0};
    hdrPassInfo.renderArea.extent = m_swapChain.getExtent();
    hdrPassInfo.clearValueCount   = 1;
    hdrPassInfo.pClearValues      = &clearBlack;

    vkCmdBeginRenderPass(commandBuffer, &hdrPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline.getChromaticityPipeline());

    VkBuffer vertexBuffers[] = {m_vertexBuffer};
    VkDeviceSize offsets[]   = {0};
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);
    vkCmdBindIndexBuffer(commandBuffer, m_indexBuffer, 0, VK_INDEX_TYPE_UINT16);

    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            m_pipeline.getLayout(), 0, 1,
                            &m_sceneDescriptorSets[m_currentFrame], 0, nullptr);

    vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(QUAD_INDICES.size()), 1, 0, 0, 0);
    vkCmdEndRenderPass(commandBuffer);

    // ---- Pass 2: HDRバッファ → スワップチェーン（トーンマッピング）----
    VkRenderPassBeginInfo tonemapPassInfo{};
    tonemapPassInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    tonemapPassInfo.renderPass        = m_pipeline.getTonemapRenderPass();
    tonemapPassInfo.framebuffer       = m_pipeline.getFramebuffers()[imageIndex];
    tonemapPassInfo.renderArea.offset = {0, 0};
    tonemapPassInfo.renderArea.extent = m_swapChain.getExtent();
    tonemapPassInfo.clearValueCount   = 1;
    tonemapPassInfo.pClearValues      = &clearBlack;

    vkCmdBeginRenderPass(commandBuffer, &tonemapPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline.getTonemapPipeline());

    vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);
    vkCmdBindIndexBuffer(commandBuffer, m_indexBuffer, 0, VK_INDEX_TYPE_UINT16);

    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            m_pipeline.getLayout(), 0, 1,
                            &m_tonemapDescriptorSets[m_currentFrame], 0, nullptr);

    vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(QUAD_INDICES.size()), 1, 0, 0, 0);
    vkCmdEndRenderPass(commandBuffer);

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to record command buffer!");
    }
}

void Application::drawFrame() {
    vkWaitForFences(m_vulkanContext.getDevice(), 1, &m_inFlightFences[m_currentFrame], VK_TRUE, UINT64_MAX);
    vkResetFences(m_vulkanContext.getDevice(), 1, &m_inFlightFences[m_currentFrame]);

    uint32_t imageIndex;
    vkAcquireNextImageKHR(m_vulkanContext.getDevice(), m_swapChain.getSwapChain(),
        UINT64_MAX, m_imageAvailableSemaphores[m_currentFrame], VK_NULL_HANDLE, &imageIndex);

    vkResetCommandBuffer(m_commandBuffers[m_currentFrame], 0);
    recordCommandBuffer(m_commandBuffers[m_currentFrame], imageIndex);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[]      = {m_imageAvailableSemaphores[m_currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    submitInfo.waitSemaphoreCount     = 1;
    submitInfo.pWaitSemaphores        = waitSemaphores;
    submitInfo.pWaitDstStageMask      = waitStages;
    submitInfo.commandBufferCount     = 1;
    submitInfo.pCommandBuffers        = &m_commandBuffers[m_currentFrame];

    VkSemaphore signalSemaphores[]  = {m_renderFinishedSemaphores[m_currentFrame]};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores    = signalSemaphores;

    if (vkQueueSubmit(m_vulkanContext.getGraphicsQueue(), 1, &submitInfo, m_inFlightFences[m_currentFrame]) != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit draw command buffer!");
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores    = signalSemaphores;

    VkSwapchainKHR swapChains[] = {m_swapChain.getSwapChain()};
    presentInfo.swapchainCount  = 1;
    presentInfo.pSwapchains     = swapChains;
    presentInfo.pImageIndices   = &imageIndex;

    vkQueuePresentKHR(m_vulkanContext.getPresentQueue(), &presentInfo);

    m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

// HDRオフスクリーンバッファ (R16G16B16A16_SFLOAT) をリードバックし、
// sRGB ガンマ変換を施して PNG として保存する。
// vkDeviceWaitIdle 後に呼ぶこと（GPU 完了保証のため）。
void Application::saveHdrFrameAsPng(const std::string& filename) {
    VkDevice device   = m_vulkanContext.getDevice();
    VkExtent2D extent = m_hdrFramebuffer.getExtent();
    uint32_t   w      = extent.width;
    uint32_t   h      = extent.height;

    // R16G16B16A16_SFLOAT: 4ch × uint16_t
    VkDeviceSize bufSize = static_cast<VkDeviceSize>(w) * h * 4 * sizeof(uint16_t);

    VkBuffer       stagingBuf;
    VkDeviceMemory stagingMem;
    createBuffer(bufSize,
                 VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 stagingBuf, stagingMem);

    VkCommandBuffer cmd = beginSingleTimeCommands();

    // SHADER_READ_ONLY_OPTIMAL → TRANSFER_SRC_OPTIMAL
    VkImageMemoryBarrier barrier{};
    barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.newLayout           = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image               = m_hdrFramebuffer.getImage();
    barrier.subresourceRange    = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    barrier.srcAccessMask       = VK_ACCESS_SHADER_READ_BIT;
    barrier.dstAccessMask       = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Image → buffer コピー
    VkBufferImageCopy region{};
    region.bufferOffset                    = 0;
    region.bufferRowLength                 = 0;
    region.bufferImageHeight               = 0;
    region.imageSubresource               = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageOffset                     = {0, 0, 0};
    region.imageExtent                     = {w, h, 1};
    vkCmdCopyImageToBuffer(cmd, m_hdrFramebuffer.getImage(),
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           stagingBuf, 1, &region);

    // TRANSFER_SRC_OPTIMAL → SHADER_READ_ONLY_OPTIMAL (元に戻す)
    barrier.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);

    endSingleTimeCommands(cmd);

    // float16 → uint8 sRGB 変換
    void* mapped;
    vkMapMemory(device, stagingMem, 0, bufSize, 0, &mapped);
    const uint16_t* src = static_cast<const uint16_t*>(mapped);

    std::vector<uint8_t> pixels(w * h * 4);
    for (uint32_t i = 0; i < w * h * 4; i++) {
        pixels[i] = linearToSrgb(f16ToF32(src[i]));
    }
    vkUnmapMemory(device, stagingMem);

    stbi_write_png(filename.c_str(), static_cast<int>(w), static_cast<int>(h),
                   4, pixels.data(), static_cast<int>(w * 4));

    vkDestroyBuffer(device, stagingBuf, nullptr);
    vkFreeMemory(device, stagingMem, nullptr);

    std::cout << "PNG saved: " << filename
              << " (" << w << "x" << h << ")" << std::endl;
}
