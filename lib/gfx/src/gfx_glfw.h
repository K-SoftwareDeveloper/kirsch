// gfx.glfw が使う C の小さな関数。GLFW のバージョンの違いと、OpenGL の関数の読み込みをここで
// 吸収する（kirsch の側では unsafe な関数ポインタを扱わなくてよいように）。
#pragma once

// volk と GLFW（と、macOS で libvulkan を探す kirsch_gfx_glfw_prepare_vulkan）
#include "gfx_vulkan_loader.h"

// 窓のシステムを選ぶ（0: GLFW に任せる、1: X11、2: Wayland）。glfwInit の前に呼ぶ。選べた
// （か、任せる）なら 1、この GLFW では選べないなら 0。GLFW_PLATFORM は GLFW 3.4 から。
static inline int kirsch_gfx_glfw_select_platform(int platform) {
#ifdef GLFW_PLATFORM
    switch (platform) {
    case 1:
        if (!glfwPlatformSupported(GLFW_PLATFORM_X11)) {
            return 0;
        }
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
        return 1;
    case 2:
        if (!glfwPlatformSupported(GLFW_PLATFORM_WAYLAND)) {
            return 0;
        }
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
        return 1;
    default:
        glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
        return 1;
    }
#else
    return platform == 0 ? 1 : 0;
#endif
}

// いま使っている窓のシステム（0: わからない、1: X11、2: Wayland、3: その他）。
static inline int kirsch_gfx_glfw_platform(void) {
#ifdef GLFW_PLATFORM
    switch (glfwGetPlatform()) {
    case GLFW_PLATFORM_X11:
        return 1;
    case GLFW_PLATFORM_WAYLAND:
        return 2;
    default:
        return 3;
    }
#else
    return 0;
#endif
}

// 今の OpenGL（ES）の文脈の描く面を 1 色で塗る。glClearColor と glClear は glfwGetProcAddress で
// 読み込む（libGL をリンクしなくてよいように）。文脈がなければ何もしない。
static inline void kirsch_gfx_gl_clear(float r, float g, float b, float a) {
    typedef void (*ClearColorFn)(float, float, float, float);
    typedef void (*ClearFn)(unsigned int);
    if (glfwGetCurrentContext() == NULL) {
        return;
    }
    ClearColorFn clear_color = (ClearColorFn)glfwGetProcAddress("glClearColor");
    ClearFn clear = (ClearFn)glfwGetProcAddress("glClear");
    if (clear_color == NULL || clear == NULL) {
        return;
    }
    clear_color(r, g, b, a);
    clear(0x00004000U); // GL_COLOR_BUFFER_BIT
}
