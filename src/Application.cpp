#include "Application.h"
#include <stdexcept>
#include <iostream>

void Application::run() {
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

void Application::initVulkan() {
    m_vulkanContext.initialize(m_window);
    m_swapChain.create(m_vulkanContext, m_window);
}

void Application::initWindow() {
    // Initialize GLFW
    if (!glfwInit()) {
        throw std::runtime_error("Failed to initialize GLFW");
    }

    // Don't create OpenGL context
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    // Disable window resize for now
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    // Create window
    m_window = glfwCreateWindow(WIDTH, HEIGHT, "Yougine Render - Vulkan", nullptr, nullptr);
    if (!m_window) {
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }

    std::cout << "Window created successfully" << std::endl;
}

void Application::mainLoop() {
    // Main loop
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();
    }
}

void Application::cleanup() {
    // Cleanup swap chain first
    m_swapChain.cleanup(m_vulkanContext.getDevice());

    // Cleanup Vulkan
    m_vulkanContext.cleanup();

    // Destroy GLFW window
    if (m_window) {
        glfwDestroyWindow(m_window);
    }

    // Terminate GLFW
    glfwTerminate();

    std::cout << "Cleanup completed" << std::endl;
}
