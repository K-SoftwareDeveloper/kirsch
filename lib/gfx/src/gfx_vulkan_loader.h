// Vulkan のローダー（libvulkan）を読み込む。gfx.glfw と gfx.vulkan の両方が使う。
//
// volk（vcpkg）は libvulkan を決まった名前で探す。macOS の Homebrew（Apple Silicon）の
// libvulkan は /opt/homebrew/lib にあり、その名前では見つからない（/opt/homebrew/lib は
// dlopen の既定の探す場所にない）ので、ここで探して volk に渡す。GLFW も同じ理由で libvulkan
// を見つけられないので、GLFW 3.4 以上なら、見つけたものを glfwInitVulkanLoader で渡す。
#pragma once

#include <GLFW/glfw3.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <volk.h>

#if defined(__APPLE__)
#include <dlfcn.h>
#include <stdio.h>
#endif

#if defined(__APPLE__) &&                                                                          \
    (GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 4))
#define KIRSCH_GFX_GLFW_VULKAN_LOADER 1
// GLFW は、先に Vulkan のヘッダを読み込んでいたときだけこの関数を宣言する（GLFW のヘッダが先に
// 読み込まれていてもよいように、同じ形でもう一度宣言する）
#ifdef __cplusplus
extern "C" {
#endif
void glfwInitVulkanLoader(PFN_vkGetInstanceProcAddr loader);
#ifdef __cplusplus
}
#endif
#endif

// volk を初期化する（libvulkan を読み込む）。読み込めたら 1、なければ 0。何度呼んでもよい。
static inline int kirsch_gfx_vulkan_load(void) {
    if (vkGetInstanceProcAddr != NULL) {
        return 1;
    }
    if (volkInitialize() == VK_SUCCESS) {
        return 1;
    }
#if defined(__APPLE__)
    // Vulkan SDK（LunarG）を入れて VULKAN_SDK を設定していれば、その lib
    const char* sdk = getenv("VULKAN_SDK");
    if (sdk != NULL && sdk[0] != '\0') {
        char path[1024];
        snprintf(path, sizeof path, "%s/lib/libvulkan.1.dylib", sdk);
        void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (handle != NULL) {
            void* proc = dlsym(handle, "vkGetInstanceProcAddr");
            if (proc != NULL) {
                volkInitializeCustom((PFN_vkGetInstanceProcAddr)proc);
                return 1;
            }
        }
    }
    // Homebrew（Apple Silicon・Intel）の vulkan-loader と、ローダーなしの MoltenVK
    static const char* const candidates[] = {
        "/opt/homebrew/lib/libvulkan.1.dylib",
        "/usr/local/lib/libvulkan.1.dylib",
        "/opt/homebrew/lib/libMoltenVK.dylib",
        "/usr/local/lib/libMoltenVK.dylib",
    };
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; ++i) {
        void* handle = dlopen(candidates[i], RTLD_NOW | RTLD_LOCAL);
        if (handle == NULL) {
            continue;
        }
        void* proc = dlsym(handle, "vkGetInstanceProcAddr");
        if (proc != NULL) {
            volkInitializeCustom((PFN_vkGetInstanceProcAddr)proc);
            return 1;
        }
    }
#endif
    return 0;
}

// glfwInit の前に呼ぶ。macOS では、見つけた libvulkan を GLFW にも使わせる（GLFW 3.4 以上）。
// ほかの OS では何もしない（GLFW が自分で libvulkan を探す）。
static inline void kirsch_gfx_glfw_prepare_vulkan(void) {
#if defined(KIRSCH_GFX_GLFW_VULKAN_LOADER)
    if (kirsch_gfx_vulkan_load()) {
        glfwInitVulkanLoader(vkGetInstanceProcAddr);
    }
#endif
}

// インスタンスの拡張 name が使えれば 1（kirsch_gfx_vulkan_load の後に呼ぶ）。
static inline int kirsch_gfx_vulkan_has_instance_extension(const char* name) {
    uint32_t count = 0;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, NULL) != VK_SUCCESS || count == 0) {
        return 0;
    }
    VkExtensionProperties* props =
        (VkExtensionProperties*)calloc(count, sizeof(VkExtensionProperties));
    if (props == NULL) {
        return 0;
    }
    int found = 0;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, props) == VK_SUCCESS) {
        for (uint32_t i = 0; i < count; ++i) {
            if (strcmp(props[i].extensionName, name) == 0) {
                found = 1;
                break;
            }
        }
    }
    free(props);
    return found;
}

// GPU の拡張 name が使えれば 1。
static inline int kirsch_gfx_vulkan_has_device_extension(VkPhysicalDevice device,
                                                         const char* name) {
    uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, NULL) != VK_SUCCESS ||
        count == 0) {
        return 0;
    }
    VkExtensionProperties* props =
        (VkExtensionProperties*)calloc(count, sizeof(VkExtensionProperties));
    if (props == NULL) {
        return 0;
    }
    int found = 0;
    if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, props) == VK_SUCCESS) {
        for (uint32_t i = 0; i < count; ++i) {
            if (strcmp(props[i].extensionName, name) == 0) {
                found = 1;
                break;
            }
        }
    }
    free(props);
    return found;
}
