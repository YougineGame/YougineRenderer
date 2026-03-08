#include "SwapChain.h"
#include "VulkanContext.h"
#include <stdexcept>
#include <algorithm>
#include <iostream>

// 最適な設定でスワップチェーンを作成する。
// グラフィックスキューとプレゼントキューが同じファミリーの場合はEXCLUSIVE共有モード、
// 異なる場合はCONCURRENTモード（明示的な転送なしにキューファミリー間でイメージを使用可能）を使用する。
void SwapChain::create(VulkanContext& context, GLFWwindow* window) {
    SwapChainSupportDetails swapChainSupport = querySwapChainSupport(
        context.getPhysicalDevice(), context.getSurface());

    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
    VkPresentModeKHR presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);
    VkExtent2D extent = chooseSwapExtent(swapChainSupport.capabilities, window);

    // トリプルバッファリングのために最小数より1枚多くリクエストする
    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
    if (swapChainSupport.capabilities.maxImageCount > 0 &&
        imageCount > swapChainSupport.capabilities.maxImageCount) {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = context.getSurface();
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    uint32_t queueFamilyIndices[] = {
        context.getGraphicsQueueFamily(),
        context.getPresentQueueFamily()
    };

    if (context.getGraphicsQueueFamily() != context.getPresentQueueFamily()) {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.queueFamilyIndexCount = 0;
        createInfo.pQueueFamilyIndices = nullptr;
    }

    createInfo.preTransform = swapChainSupport.capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    if (vkCreateSwapchainKHR(context.getDevice(), &createInfo, nullptr, &m_swapChain) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create swap chain!");
    }

    // スワップチェーンイメージを取得
    vkGetSwapchainImagesKHR(context.getDevice(), m_swapChain, &imageCount, nullptr);
    m_images.resize(imageCount);
    vkGetSwapchainImagesKHR(context.getDevice(), m_swapChain, &imageCount, m_images.data());

    m_imageFormat = surfaceFormat.format;
    m_extent = extent;

    createImageViews(context.getDevice());

    std::cout << "Swap chain created (" << m_images.size() << " images, "
              << extent.width << "x" << extent.height << ")" << std::endl;
}

// 全イメージビューとスワップチェーンを破棄する。イメージはスワップチェーンと共に自動的に破棄される。
void SwapChain::cleanup(VkDevice device) {
    for (auto imageView : m_imageViews) {
        vkDestroyImageView(device, imageView, nullptr);
    }
    m_imageViews.clear();

    if (m_swapChain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device, m_swapChain, nullptr);
        m_swapChain = VK_NULL_HANDLE;
    }

    std::cout << "Swap chain cleaned up" << std::endl;
}

// 物理デバイスにサーフェスの能力、サポートされるフォーマット、プレゼントモードを問い合わせる。
SwapChain::SwapChainSupportDetails SwapChain::querySwapChainSupport(
    VkPhysicalDevice device, VkSurfaceKHR surface) {

    SwapChainSupportDetails details;

    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities);

    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);
    if (formatCount != 0) {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats.data());
    }

    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);
    if (presentModeCount != 0) {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes.data());
    }

    return details;
}

// スワップチェーンに最適なサーフェスフォーマットを選択する。
// B8G8R8A8_SRGBはチャネルあたり8ビットの標準カラーで、知覚的に正しいガンマを提供する。
VkSurfaceFormatKHR SwapChain::chooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats) {

    // 利用可能なフォーマットを全て出力
    std::cout << "Available surface formats (" << availableFormats.size() << "):" << std::endl;
    for (const auto& f : availableFormats) {
        std::cout << "  format=" << f.format << " colorSpace=" << f.colorSpace << std::endl;
    }

    // HDR10 PQ + Rec.2020 (10bit) を優先
    for (const auto& availableFormat : availableFormats) {
        if (availableFormat.format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 &&
            availableFormat.colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT) {
            std::cout << "Surface format: A2B10G10R10_UNORM + HDR10_ST2084 (Rec.2020 PQ)" << std::endl;
            return availableFormat;
        }
    }

    // フォールバック: sRGB
    for (const auto& availableFormat : availableFormats) {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            std::cout << "Surface format: B8G8R8A8_SRGB + SRGB_NONLINEAR (fallback)" << std::endl;
            return availableFormat;
        }
    }

    std::cout << "Surface format: fallback to first available" << std::endl;
    return availableFormats[0];
}

// プレゼンテーションモードを選択する。
// MAILBOX: 低遅延のトリプルバッファリング（ブロックせずキュー内のイメージを置き換える）。
// FIFO: 常に利用可能、垂直同期を提供する（キューが満杯の時ブロックする）。
VkPresentModeKHR SwapChain::chooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availablePresentModes) {

    // 低遅延のためMAILBOX（トリプルバッファリング）を優先
    for (const auto& availablePresentMode : availablePresentModes) {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
            std::cout << "Using Mailbox present mode (triple buffering)" << std::endl;
            return availablePresentMode;
        }
    }

    // FIFOは常に利用可能（垂直同期）
    std::cout << "Using FIFO present mode (vsync)" << std::endl;
    return VK_PRESENT_MODE_FIFO_KHR;
}

// スワップチェーンイメージの解像度を決定する。
// currentExtentがUINT32_MAXの場合、サーフェスサイズは未定義なのでウィンドウから取得する。
// それ以外の場合、サーフェスが既にエクステントを定義しているのでそのまま使用する。
VkExtent2D SwapChain::chooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities, GLFWwindow* window) {

    if (capabilities.currentExtent.width != UINT32_MAX) {
        return capabilities.currentExtent;
    }

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    VkExtent2D actualExtent = {
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height)
    };

    actualExtent.width = std::clamp(actualExtent.width,
        capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
    actualExtent.height = std::clamp(actualExtent.height,
        capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

    return actualExtent;
}

// 各スワップチェーンイメージに対して2Dイメージビューを作成する。
// イメージビューはイメージへのアクセス方法（フォーマット、アスペクト、ミップレベル、配列レイヤー）を定義する。
void SwapChain::createImageViews(VkDevice device) {
    m_imageViews.resize(m_images.size());

    for (size_t i = 0; i < m_images.size(); i++) {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = m_images[i];
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = m_imageFormat;
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        if (vkCreateImageView(device, &createInfo, nullptr, &m_imageViews[i]) != VK_SUCCESS) {
            throw std::runtime_error("Failed to create image view!");
        }
    }

    std::cout << "Image views created (" << m_imageViews.size() << ")" << std::endl;
}
