#!/bin/sh
# gfx の生の層（src/raw/*.kirx）を kirx bindgen で作り直す。
#
#   lib/gfx/bindgen/generate.sh <kirx> <Vulkan のヘッダのあるディレクトリ>
#
# Vulkan のヘッダは、vcpkg の vulkan-headers（gfx を使うプロジェクトの
# target/vcpkg_installed/x64-linux/include）を使う。Vulkan の仕様の XML（vk.xml）は、同じ
# vulkan-headers の share/vulkan/registry/vk.xml を使う（sType のデフォルト値・省略できる引数・
# List のラッパーを生成する）。GLFW は OS のヘッダを使う。
set -eu
kirx=$1
vulkan_include=$2
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"$kirx" bindgen "<GLFW/glfw3.h>" --prefix glfw --allow "$here/glfw.txt" \
    -o "$work/glfw.kirx"
"$kirx" bindgen "<vulkan/vulkan.h>" --prefix vk --allow "$here/vk.txt" \
    --clang-arg "-I$vulkan_include" --import "<volk.h>" \
    --vk-xml "$vulkan_include/../share/vulkan/registry/vk.xml" \
    -o "$work/vk.kirx"

# bindgen can omit declarations it cannot express. Detect missing entries
# before replacing the checked-in bindings.
while IFS= read -r name; do
    case "$name" in ''|'#'*) continue ;; esac
    if ! grep -Eq "^[[:space:]]+public .+ ${name}([(;]| \\{)" "$work/vk.kirx"; then
        printf 'Missing Vulkan declaration: %s\n' "$name" >&2
        exit 1
    fi
done < "$here/vk.txt"
cp "$work/glfw.kirx" "$work/vk.kirx" "$here/../src/raw/"
