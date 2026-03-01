#include "HdrFramebuffer.h"
#include <stdexcept>
#include <iostream>

void HdrFramebuffer::create(VkDevice device, VkPhysicalDevice physicalDevice,
                             VkExtent2D extent, VkRenderPass hdrRenderPass) {
    // (A) HDRイメージを作成: COLOR_ATTACHMENT（書き込み）+ SAMPLED（トーンマッピングパスで読み取り）
    VkImageCreateInfo imageInfo{};
    imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType     = VK_IMAGE_TYPE_2D;
    imageInfo.format        = HDR_FORMAT;
    imageInfo.extent        = {extent.width, extent.height, 1};
    imageInfo.mipLevels     = 1;
    imageInfo.arrayLayers   = 1;
    imageInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling        = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage         = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
                            | VK_IMAGE_USAGE_SAMPLED_BIT
                            | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (vkCreateImage(device, &imageInfo, nullptr, &m_image) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create HDR image!");
    }
    m_extent = extent;

    // (B) デバイスローカルメモリを割り当ててバインド
    VkMemoryRequirements memReq;
    vkGetImageMemoryRequirements(device, m_image, &memReq);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize  = memReq.size;
    allocInfo.memoryTypeIndex = findMemoryType(physicalDevice,
        memReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &m_memory) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate HDR image memory!");
    }
    vkBindImageMemory(device, m_image, m_memory, 0);

    // (C) イメージビューを作成
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image                           = m_image;
    viewInfo.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format                          = HDR_FORMAT;
    viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel   = 0;
    viewInfo.subresourceRange.levelCount     = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount     = 1;

    if (vkCreateImageView(device, &viewInfo, nullptr, &m_imageView) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create HDR image view!");
    }

    // (D) サンプラーを作成（トーンマッピングパスがHDRテクスチャをサンプリングするために使用）
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter    = VK_FILTER_LINEAR;
    samplerInfo.minFilter    = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    if (vkCreateSampler(device, &samplerInfo, nullptr, &m_sampler) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create HDR sampler!");
    }

    // (E) フレームバッファを作成（シーンパスのレンダーターゲット）
    VkImageView attachments[] = {m_imageView};

    VkFramebufferCreateInfo fbInfo{};
    fbInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbInfo.renderPass      = hdrRenderPass;
    fbInfo.attachmentCount = 1;
    fbInfo.pAttachments    = attachments;
    fbInfo.width           = extent.width;
    fbInfo.height          = extent.height;
    fbInfo.layers          = 1;

    if (vkCreateFramebuffer(device, &fbInfo, nullptr, &m_framebuffer) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create HDR framebuffer!");
    }

    std::cout << "HDR framebuffer created (R16G16B16A16_SFLOAT, "
              << extent.width << "x" << extent.height << ")" << std::endl;
}

void HdrFramebuffer::cleanup(VkDevice device) {
    if (m_framebuffer) { vkDestroyFramebuffer(device, m_framebuffer, nullptr); m_framebuffer = VK_NULL_HANDLE; }
    if (m_sampler)     { vkDestroySampler(device, m_sampler, nullptr);          m_sampler     = VK_NULL_HANDLE; }
    if (m_imageView)   { vkDestroyImageView(device, m_imageView, nullptr);      m_imageView   = VK_NULL_HANDLE; }
    if (m_image)       { vkDestroyImage(device, m_image, nullptr);              m_image       = VK_NULL_HANDLE; }
    if (m_memory)      { vkFreeMemory(device, m_memory, nullptr);               m_memory      = VK_NULL_HANDLE; }
}

uint32_t HdrFramebuffer::findMemoryType(VkPhysicalDevice physicalDevice,
                                         uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProps;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);

    for (uint32_t i = 0; i < memProps.memoryTypeCount; i++) {
        if ((typeFilter & (1u << i)) &&
            (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    throw std::runtime_error("Failed to find suitable memory type for HDR image!");
}
