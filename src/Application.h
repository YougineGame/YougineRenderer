#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include "VulkanContext.h"
#include "SwapChain.h"
#include "Pipeline.h"
#include <vector>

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
    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void drawFrame();

    GLFWwindow* m_window = nullptr;
    VulkanContext m_vulkanContext;
    SwapChain m_swapChain;
    Pipeline m_pipeline;

    VkCommandPool m_commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> m_commandBuffers;
    std::vector<VkSemaphore> m_imageAvailableSemaphores;
    std::vector<VkSemaphore> m_renderFinishedSemaphores;
    std::vector<VkFence> m_inFlightFences;
    uint32_t m_currentFrame = 0;

    static constexpr int MAX_FRAMES_IN_FLIGHT = 2;
    const uint32_t WIDTH = 800;
    const uint32_t HEIGHT = 600;
};
