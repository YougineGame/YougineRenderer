#pragma once

#include <vulkan/vulkan.h>
#include <string>

// 2Dテクスチャを管理する: VkImage, VkDeviceMemory, VkImageView, VkSampler。
// stb_imageで画像ファイルを読み込み、ステージングバッファ経由でGPUへアップロードする。
class Texture {
public:
    // 画像ファイルを読み込み、GPUへアップロードしてサンプラーを作成する。
    void create(VkDevice device, VkPhysicalDevice physicalDevice,
                VkCommandPool commandPool, VkQueue graphicsQueue,
                const std::string& filePath);

    // Vulkanリソースを逆順で破棄する。
    void cleanup(VkDevice device);

    VkImageView getImageView() const { return m_imageView; }
    VkSampler getSampler() const { return m_sampler; }

private:
    // 一時的なコマンドバッファを開始する（転送操作用）。
    VkCommandBuffer beginSingleTimeCommands(VkDevice device, VkCommandPool commandPool);
    // コマンドバッファを終了してサブミットし、完了を待機してから解放する。
    void endSingleTimeCommands(VkDevice device, VkCommandPool commandPool,
                               VkQueue graphicsQueue, VkCommandBuffer commandBuffer);

    // 汎用バッファ作成ヘルパー（ステージング・頂点・インデックスバッファ共用）。
    void createBuffer(VkDevice device, VkPhysicalDevice physicalDevice,
                      VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties,
                      VkBuffer& buffer, VkDeviceMemory& memory);

    // メモリタイプを検索するヘルパー（VulkanContextと同じロジック）。
    uint32_t findMemoryType(VkPhysicalDevice physicalDevice,
                            uint32_t typeFilter, VkMemoryPropertyFlags properties);

    // パイプラインバリアでイメージレイアウトを遷移させる。
    void transitionImageLayout(VkCommandBuffer commandBuffer, VkImage image,
                               VkImageLayout oldLayout, VkImageLayout newLayout);

    // ステージングバッファからVkImageへデータをコピーする。
    void copyBufferToImage(VkCommandBuffer commandBuffer, VkBuffer buffer,
                           VkImage image, uint32_t width, uint32_t height);

    VkImage m_image = VK_NULL_HANDLE;
    VkDeviceMemory m_imageMemory = VK_NULL_HANDLE;
    VkImageView m_imageView = VK_NULL_HANDLE;
    VkSampler m_sampler = VK_NULL_HANDLE;
};
