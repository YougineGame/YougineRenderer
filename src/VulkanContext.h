#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

class VulkanContext {
public:
    void initialize(GLFWwindow* window);
    void cleanup();

private:
    // Vulkan objects will be added here
};
