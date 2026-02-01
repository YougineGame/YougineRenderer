#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

class Application {
public:
    void run();

private:
    void initWindow();
    void mainLoop();
    void cleanup();

    GLFWwindow* m_window = nullptr;
    const uint32_t WIDTH = 800;
    const uint32_t HEIGHT = 600;
};
