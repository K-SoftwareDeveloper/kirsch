// gfx.vulkan が使う C のヘッダ。volk（Vulkan のローダー）と GLFW をこの順に読み込み、GLFW の
// Vulkan の surface を作る関数を宣言する（GLFW のヘッダは、先に Vulkan のヘッダを読み込んで
// いなければこの関数を宣言しないため）。
#pragma once

#include <volk.h>

#include <GLFW/glfw3.h>

#ifdef __cplusplus
extern "C" {
#endif

VkResult glfwCreateWindowSurface(VkInstance instance, GLFWwindow* window,
                                 const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);

#ifdef __cplusplus
}
#endif
