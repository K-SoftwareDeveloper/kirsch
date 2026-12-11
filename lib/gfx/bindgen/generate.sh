#!/bin/sh
# gfx の生の層（src/raw/*.kirsch）を kirsch bindgen で作り直す。
#
#   lib/gfx/bindgen/generate.sh <kirsch> <Vulkan のヘッダのあるディレクトリ>
#
# Vulkan のヘッダは、vcpkg の vulkan-headers（gfx を使うプロジェクトの
# target/vcpkg_installed/x64-linux/include）を使う。Vulkan の仕様の XML（vk.xml）は、同じ
# vulkan-headers の share/vulkan/registry/vk.xml を使う（sType のデフォルト値・省略できる引数・
# List のラッパーを生成する）。GLFW は OS のヘッダを使う。
set -eu
kirsch=$1
vulkan_include=$2
here=$(cd "$(dirname "$0")" && pwd)
"$kirsch" bindgen "<GLFW/glfw3.h>" --prefix glfw --allow "$here/glfw.txt" \
    -o "$here/../src/raw/glfw.kirsch"
"$kirsch" bindgen "<vulkan/vulkan.h>" --prefix vk --allow "$here/vk.txt" \
    --clang-arg "-I$vulkan_include" --import "<volk.h>" \
    --vk-xml "$vulkan_include/../share/vulkan/registry/vk.xml" \
    -o "$here/../src/raw/vk.kirsch"
