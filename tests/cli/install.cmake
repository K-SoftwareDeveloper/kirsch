# `cmake --install` で入れた kirsch が動くことを確かめる（docs/guide/getting-started.md §1）。
#
#   cmake -DBUILD_DIR=<kirsch のビルドディレクトリ> -DWORK=<作業ディレクトリ> -P install.cmake

cmake_minimum_required(VERSION 3.25)

if(NOT BUILD_DIR OR NOT WORK)
    message(FATAL_ERROR "BUILD_DIR と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(prefix "${WORK}/prefix")

execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${prefix}"
    RESULT_VARIABLE code
    OUTPUT_QUIET
    ERROR_VARIABLE err
)
if(NOT code EQUAL 0)
    message(FATAL_ERROR "cmake --install に失敗した: ${err}")
endif()
foreach(file bin/kirsch share/kirsch/runtime/include/kirsch/runtime.hpp
             share/kirsch/lib/gfx/kirsch.toml share/kirsch/lib/gfx/src/glfw.ks
             share/kirsch/lib/gfx/src/vulkan.ks share/kirsch/lib/gfx/src/raw/vk.ks)
    if(NOT EXISTS "${prefix}/${file}")
        message(FATAL_ERROR "${file} が入っていない")
    endif()
endforeach()

file(WRITE "${WORK}/hello.ks" "void main() {\n    println(\"installed\");\n}\n")
execute_process(
    COMMAND "${prefix}/bin/kirsch" run hello.ks
    WORKING_DIRECTORY "${WORK}"
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
)
if(NOT code EQUAL 0 OR NOT out STREQUAL "installed\n")
    message(FATAL_ERROR "入れた kirsch で実行できない（${code}）: ${out}${err}")
endif()
