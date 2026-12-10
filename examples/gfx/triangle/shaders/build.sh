#!/bin/sh
# シェーダ（GLSL）を SPIR-V にコンパイルする。glslc（shaderc。Vulkan SDK などに入っている）が要る。
# コンパイルした .spv もリポジトリに入れてあるので、シェーダを書き換えたときだけ走らせる。
set -eu
cd "$(dirname "$0")"
glslc triangle.vert -o triangle.vert.spv
glslc triangle.frag -o triangle.frag.spv
