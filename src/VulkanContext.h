#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vector>
#include <optional>

// Vulkanの中核インフラを管理する: インスタンス、デバッグメッセンジャー、サーフェス、
// 物理デバイス、論理デバイス、キュー（グラフィックス＋プレゼント）。
class VulkanContext {
public:
    // 全Vulkanオブジェクトを順番に初期化する: インスタンス -> デバッグメッセンジャー -> サーフェス -> 物理デバイス -> 論理デバイス
    void initialize(GLFWwindow* window);
    // 全Vulkanオブジェクトを作成の逆順で破棄する。
    void cleanup();

    VkInstance getInstance() const { return m_instance; }
    VkSurfaceKHR getSurface() const { return m_surface; }
    VkPhysicalDevice getPhysicalDevice() const { return m_physicalDevice; }
    VkDevice getDevice() const { return m_device; }
    VkQueue getGraphicsQueue() const { return m_graphicsQueue; }
    VkQueue getPresentQueue() const { return m_presentQueue; }
    uint32_t getGraphicsQueueFamily() const { return m_graphicsQueueFamily; }
    uint32_t getPresentQueueFamily() const { return m_presentQueueFamily; }

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;

private:
    // アプリケーション情報、必要な拡張、バリデーションレイヤーを含むVkInstanceを作成する。
    void createInstance();
    // バリデーションレイヤーメッセージ用のデバッグメッセンジャーコールバックを設定する。
    void setupDebugMessenger();
    // GLFWウィンドウからプレゼンテーション用のVulkanサーフェスを作成する。
    void createSurface(GLFWwindow* window);
    // GPUを列挙し、必要なキューファミリーと拡張をサポートする最初の適切なものを選択する。
    void pickPhysicalDevice();
    // グラフィックスキューとプレゼントキューを持つ論理デバイスを作成する。
    void createLogicalDevice();

    // 要求されたバリデーションレイヤーがこのシステムで利用可能かチェックする。
    bool checkValidationLayerSupport();
    // 必要なインスタンス拡張を返す: GLFWサーフェス拡張 + デバッグユーティリティ（バリデーション有効時）。
    std::vector<const char*> getRequiredExtensions();
    // 物理デバイスが必要なキューファミリーとデバイス拡張をサポートするかチェックする。
    bool isDeviceSuitable(VkPhysicalDevice device);

    // グラフィックスとプレゼンテーションをサポートするキューファミリーのインデックスを保持する。
    struct QueueFamilyIndices {
        std::optional<uint32_t> graphicsFamily;
        std::optional<uint32_t> presentFamily;
        bool isComplete() { return graphicsFamily.has_value() && presentFamily.has_value(); }
    };
    // 指定デバイスのグラフィックス操作とプレゼンテーションをサポートするキューファミリーを検索する。
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

    VkInstance m_instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VkQueue m_graphicsQueue = VK_NULL_HANDLE;
    VkQueue m_presentQueue = VK_NULL_HANDLE;
    uint32_t m_graphicsQueueFamily = 0;
    uint32_t m_presentQueueFamily = 0;

#ifdef NDEBUG
    const bool m_enableValidationLayers = false;
#else
    const bool m_enableValidationLayers = true;
#endif

    const std::vector<const char*> m_validationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };

    const std::vector<const char*> m_deviceExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };
};
