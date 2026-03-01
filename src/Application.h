#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include "VulkanContext.h"
#include "SwapChain.h"
#include "Pipeline.h"
#include "HdrFramebuffer.h"
#include "Texture.h"
#include "Vertex.h"
#include <vector>

// Vulkanレンダリングのライフサイクル全体を統括するメインアプリケーションクラス。
// 2パスHDRレンダリングを管理する:
//   Pass 1: シーン → HDRオフスクリーンバッファ (R16G16B16A16_SFLOAT)
//   Pass 2: ACESトーンマッピング → スワップチェーン
class Application {
public:
    void run();

private:
    void initWindow();
    void initVulkan();
    void mainLoop();
    void cleanup();

    void createCommandPool();
    void createCommandBuffers();
    void createSyncObjects();

    // 2パスのコマンドバッファを記録する。
    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void drawFrame();

    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties,
                      VkBuffer& buffer, VkDeviceMemory& memory);
    VkCommandBuffer beginSingleTimeCommands();
    void endSingleTimeCommands(VkCommandBuffer commandBuffer);

    void createVertexBuffer();
    void createIndexBuffer();

    // シーンパス・トーンマッピングパス共通のディスクリプタセットレイアウト
    // (binding=0: combined image sampler)
    void createDescriptorSetLayout();

    // Pass 1 用ディスクリプタ: シーンテクスチャ (m_texture)
    void createSceneDescriptorPool();
    void createSceneDescriptorSets();

    // Pass 2 用ディスクリプタ: HDRオフスクリーンバッファ (m_hdrFramebuffer)
    void createTonemapDescriptorPool();
    void createTonemapDescriptorSets();

    // HDRバッファを読み戻して PNG として保存する (初回フレーム後に1回だけ呼ぶ)
    void saveHdrFrameAsPng(const std::string& filename);

    GLFWwindow*    m_window = nullptr;
    VulkanContext  m_vulkanContext;
    SwapChain      m_swapChain;
    Pipeline       m_pipeline;
    HdrFramebuffer m_hdrFramebuffer;   // HDRオフスクリーンバッファ
    Texture        m_texture;

    VkBuffer       m_vertexBuffer       = VK_NULL_HANDLE;
    VkDeviceMemory m_vertexBufferMemory = VK_NULL_HANDLE;
    VkBuffer       m_indexBuffer        = VK_NULL_HANDLE;
    VkDeviceMemory m_indexBufferMemory  = VK_NULL_HANDLE;

    // 共通ディスクリプタセットレイアウト（両パスで共有）
    VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;

    // Pass 1: シーンテクスチャ用ディスクリプタ
    VkDescriptorPool              m_sceneDescriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet>  m_sceneDescriptorSets;

    // Pass 2: HDRバッファ用ディスクリプタ（トーンマッピング）
    VkDescriptorPool              m_tonemapDescriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet>  m_tonemapDescriptorSets;

    VkCommandPool                 m_commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer>  m_commandBuffers;
    std::vector<VkSemaphore>      m_imageAvailableSemaphores;
    std::vector<VkSemaphore>      m_renderFinishedSemaphores;
    std::vector<VkFence>          m_inFlightFences;
    uint32_t                      m_currentFrame = 0;

    bool m_pngSaved = false;

    static constexpr int MAX_FRAMES_IN_FLIGHT = 2;
    const uint32_t WIDTH  = 800;
    const uint32_t HEIGHT = 600;
};
