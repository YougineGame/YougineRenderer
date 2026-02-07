#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>

class Pipeline {
public:
    void create(VkDevice device, VkExtent2D extent, VkFormat imageFormat);
    void cleanup(VkDevice device);

    void createFramebuffers(VkDevice device, const std::vector<VkImageView>& imageViews, VkExtent2D extent);
    void cleanupFramebuffers(VkDevice device);

    VkPipeline getPipeline() const { return m_graphicsPipeline; }
    VkPipelineLayout getLayout() const { return m_pipelineLayout; }
    VkRenderPass getRenderPass() const { return m_renderPass; }
    const std::vector<VkFramebuffer>& getFramebuffers() const { return m_framebuffers; }

private:
    static std::vector<char> readFile(const std::string& filename);
    VkShaderModule createShaderModule(VkDevice device, const std::vector<char>& code);
    void createRenderPass(VkDevice device, VkFormat imageFormat);
    void createGraphicsPipeline(VkDevice device, VkExtent2D extent);

    VkRenderPass m_renderPass = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
    VkPipeline m_graphicsPipeline = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> m_framebuffers;
};
