cmake_minimum_required(VERSION 3.15)
project(YougineRender VERSION 0.1.0 LANGUAGES CXX)

# C++20標準を使用
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 必要なパッケージを検索
find_package(Vulkan REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

# ソースファイル
set(SOURCES
    src/main.cpp
    src/Application.cpp
    src/VulkanContext.cpp
    src/SwapChain.cpp
    src/Pipeline.cpp
)

set(HEADERS
    src/Application.h
    src/VulkanContext.h
    src/SwapChain.h
    src/Pipeline.h
)

# 実行ファイル
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

# インクルードディレクトリ
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# ライブラリリンク
target_link_libraries(${PROJECT_NAME} PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)

# コンパイラ警告
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# シェーダーサブディレクトリ追加
add_subdirectory(shaders)
