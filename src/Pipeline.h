#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>

// 2パスHDRレンダリングのパイプラインを管理する。
//
// Pass 1 (シーンパス):
//   - レンダーパス: m_hdrRenderPass  (フォーマット: R16G16B16A16_SFLOAT)
//   - パイプライン: m_scenePipeline  (quad.vert + quad.frag)
//   - 出力先: HdrFramebuffer（オフスクリーン）
//
// Pass 2 (トーンマッピングパス):
//   - レンダーパス: m_tonemapRenderPass  (フォーマット: スワップチェーンフォーマット)
//   - パイプライン: m_tonemapPipeline    (quad.vert + tonemap.frag)
//   - 出力先: スワップチェーンフレームバッファ
//
// 両パイプラインは同一のディスクリプタセットレイアウト (binding=0: combined image sampler) を共有する。
class Pipeline {
public:
    // 両レンダーパスと両パイプラインを作成する。
    // imageFormat はスワップチェーンのフォーマット（トーンマッピングパス用）。
    void create(VkDevice device, VkExtent2D extent, VkFormat imageFormat,
                VkDescriptorSetLayout descriptorSetLayout);
    // 全リソースを破棄する。
    void cleanup(VkDevice device);

    // トーンマッピングパス用のスワップチェーンフレームバッファを作成する。
    void createFramebuffers(VkDevice device, const std::vector<VkImageView>& imageViews, VkExtent2D extent);
    void cleanupFramebuffers(VkDevice device);

    // Pass 1: シーンパス (→ HDRオフスクリーンバッファ)
    VkRenderPass getHdrRenderPass()         const { return m_hdrRenderPass;         }
    VkPipeline   getScenePipeline()         const { return m_scenePipeline;         }
    VkPipeline   getChromaticityPipeline()  const { return m_chromaticityPipeline;  }

    // Pass 2: トーンマッピングパス (→ スワップチェーン)
    VkRenderPass getTonemapRenderPass() const { return m_tonemapRenderPass; }
    VkPipeline   getTonemapPipeline()   const { return m_tonemapPipeline;   }

    // 両パイプラインで共有するパイプラインレイアウト
    VkPipelineLayout getLayout() const { return m_pipelineLayout; }

    // スワップチェーンフレームバッファ（トーンマッピングパス用）
    const std::vector<VkFramebuffer>& getFramebuffers() const { return m_framebuffers; }

private:
    static std::vector<char> readFile(const std::string& filename);
    VkShaderModule createShaderModule(VkDevice device, const std::vector<char>& code);

    // Pass 1: R16G16B16A16_SFLOATフォーマット、finalLayout=SHADER_READ_ONLY_OPTIMAL
    void createHdrRenderPass(VkDevice device);
    // Pass 2: スワップチェーンフォーマット、finalLayout=PRESENT_SRC_KHR
    void createTonemapRenderPass(VkDevice device, VkFormat swapchainFormat);

    // 両パイプラインで共有するパイプラインレイアウトを作成する。
    void createPipelineLayout(VkDevice device, VkDescriptorSetLayout descriptorSetLayout);
    // quad.vert + quad.frag → HDRレンダーパス
    void createScenePipeline(VkDevice device, VkExtent2D extent);
    // quad.vert + chromaticity.frag → HDRレンダーパス
    void createChromaticityPipeline(VkDevice device, VkExtent2D extent);
    // quad.vert + tonemap.frag → トーンマッピングレンダーパス
    void createTonemapPipeline(VkDevice device, VkExtent2D extent);

    VkRenderPass     m_hdrRenderPass          = VK_NULL_HANDLE;
    VkRenderPass     m_tonemapRenderPass      = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout         = VK_NULL_HANDLE;
    VkPipeline       m_scenePipeline          = VK_NULL_HANDLE;
    VkPipeline       m_chromaticityPipeline   = VK_NULL_HANDLE;
    VkPipeline       m_tonemapPipeline        = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> m_framebuffers;
};
