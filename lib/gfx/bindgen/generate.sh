#!/bin/sh
# gfx の生の層（src/raw/*.kirsch）を kirsch bindgen で作り直す。
#
#   lib/gfx/bindgen/generate.sh <kirsch> <Vulkan のヘッダのあるディレクトリ>
#
# Vulkan のヘッダは、vcpkg の vulkan-headers（gfx を使うプロジェクトの
# target/vcpkg_installed/x64-linux/include）を使う。GLFW は OS のヘッダを使う。
set -eu
kirsch=$1
vulkan_include=$2
here=$(cd "$(dirname "$0")" && pwd)
"$kirsch" bindgen "<GLFW/glfw3.h>" --prefix glfw --allow "$here/glfw.txt" \
    -o "$here/../src/raw/glfw.kirsch"
"$kirsch" bindgen "<vulkan/vulkan.h>" --prefix vk --allow "$here/vk.txt" \
    --clang-arg "-I$vulkan_include" --import "<volk.h>" \
    -o "$here/../src/raw/vk.kirsch"
