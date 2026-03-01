#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vector>

class VulkanContext;

// Vulkanスワップチェーンを管理する: 画面に表示されるイメージのキュー。
// サーフェスフォーマット/プレゼントモードの選択、イメージ作成、イメージビューを担当する。
class SwapChain {
public:
    // 最適なフォーマット、プレゼントモード、エクステントを選択してスワップチェーンを作成する。イメージビューも作成する。
    void create(VulkanContext& context, GLFWwindow* window);
    // 全イメージビューとスワップチェーンを破棄する。
    void cleanup(VkDevice device);

    VkSwapchainKHR getSwapChain() const { return m_swapChain; }
    VkFormat getImageFormat() const { return m_imageFormat; }
    VkExtent2D getExtent() const { return m_extent; }
    const std::vector<VkImageView>& getImageViews() const { return m_imageViews; }
    size_t getImageCount() const { return m_images.size(); }

private:
    // サーフェスの能力、サポートされるフォーマット、サポートされるプレゼントモード。
    struct SwapChainSupportDetails {
        VkSurfaceCapabilitiesKHR capabilities;
        std::vector<VkSurfaceFormatKHR> formats;
        std::vector<VkPresentModeKHR> presentModes;
    };

    // 物理デバイスにスワップチェーンサポートの詳細（能力、フォーマット、プレゼントモード）を問い合わせる。
    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device, VkSurfaceKHR surface);
    // 最適なサーフェスフォーマットを選択する。B8G8R8A8_SRGB + SRGB_NONLINEAR色空間を優先する。
    VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats);
    // 最適なプレゼントモードを選択する。MAILBOX（トリプルバッファリング）を優先し、FIFO（垂直同期）にフォールバックする。
    VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes);
    // スワップエクステント（解像度）を決定する。ウィンドウのフレームバッファサイズを使用し、能力範囲にクランプする。
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window);
    // 各スワップチェーンイメージに対してVkImageViewを作成する（レンダーターゲットとして使用するために必要）。
    void createImageViews(VkDevice device);

    VkSwapchainKHR m_swapChain = VK_NULL_HANDLE;
    std::vector<VkImage> m_images;
    std::vector<VkImageView> m_imageViews;
    VkFormat m_imageFormat;
    VkExtent2D m_extent;
};
