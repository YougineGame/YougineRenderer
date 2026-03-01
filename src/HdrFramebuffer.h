#pragma once

#include <vulkan/vulkan.h>

// HDRオフスクリーンレンダーターゲットを管理する。
// R16G16B16A16_SFLOATフォーマットのイメージ・イメージビュー・サンプラー・フレームバッファを保持し、
// シーンパスのレンダーターゲットかつトーンマッピングパスのテクスチャ入力として機能する。
class HdrFramebuffer {
public:
    static constexpr VkFormat HDR_FORMAT = VK_FORMAT_R16G16B16A16_SFLOAT;

    // HDRイメージ・イメージビュー・サンプラー・フレームバッファを作成する。
    // hdrRenderPassはシーンパスのレンダーパスで、フレームバッファの互換性確認に使用される。
    void create(VkDevice device, VkPhysicalDevice physicalDevice,
                VkExtent2D extent, VkRenderPass hdrRenderPass);

    // 全リソースを作成の逆順で破棄する。
    void cleanup(VkDevice device);

    VkImage      getImage()       const { return m_image;       }
    VkExtent2D   getExtent()      const { return m_extent;      }
    VkImageView  getImageView()   const { return m_imageView;   }
    VkSampler    getSampler()     const { return m_sampler;     }
    VkFramebuffer getFramebuffer() const { return m_framebuffer; }

private:
    uint32_t findMemoryType(VkPhysicalDevice physicalDevice,
                            uint32_t typeFilter, VkMemoryPropertyFlags properties);

    VkImage        m_image       = VK_NULL_HANDLE;
    VkDeviceMemory m_memory      = VK_NULL_HANDLE;
    VkImageView    m_imageView   = VK_NULL_HANDLE;
    VkSampler      m_sampler     = VK_NULL_HANDLE;
    VkFramebuffer  m_framebuffer = VK_NULL_HANDLE;
    VkExtent2D     m_extent      = {0, 0};
};
