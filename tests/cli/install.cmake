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
set(exe "")
if(CMAKE_HOST_WIN32)
    set(exe ".exe")
endif()
foreach(file bin/kirsch${exe} share/kirsch/runtime/include/kirsch/runtime.hpp
             share/kirsch/lib/gfx/kirsch.toml share/kirsch/lib/gfx/src/glfw.kirsch
             share/kirsch/lib/gfx/src/vulkan.kirsch share/kirsch/lib/gfx/src/raw/vk.kirsch
             share/kirsch/lib/gfx/src/gfx_glfw.h share/kirsch/lib/gfx/src/gfx_vulkan_loader.h
             share/kirsch/triplets/x64-mingw-clang-static.cmake share/kirsch/install.sh)
    if(NOT EXISTS "${prefix}/${file}")
        message(FATAL_ERROR "${file} が入っていない")
    endif()
endforeach()

file(WRITE "${WORK}/hello.kirsch" "void main() {\n    println(\"installed\");\n}\n")
execute_process(
    COMMAND "${prefix}/bin/kirsch" run hello.kirsch
    WORKING_DIRECTORY "${WORK}"
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
)
if(NOT code EQUAL 0 OR NOT out STREQUAL "installed\n")
    message(FATAL_ERROR "入れた kirsch で実行できない（${code}）: ${out}${err}")
endif()

# 入れた kirsch の update は、入れたスクリプト（share/kirsch/install.sh）を使う。最新のリリースは
# 手元のリポジトリ（KIRSCH_REPO）から調べる（ネットワークを使わない）
find_program(git git)
if(git)
    set(repo "${WORK}/repo")
    file(MAKE_DIRECTORY "${repo}")
    set(git_in_repo "${git}" -C "${repo}" -c user.name=kirsch -c user.email=kirsch@example.invalid)
    execute_process(COMMAND ${git_in_repo} init -q COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${git_in_repo} commit -q --allow-empty -m init
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${git_in_repo} tag v99.0.0 COMMAND_ERROR_IS_FATAL ANY)
    execute_process(
        COMMAND ${CMAKE_COMMAND} -E env "KIRSCH_REPO=${repo}" "${prefix}/bin/kirsch" update --check
        WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    if(NOT code EQUAL 0 OR NOT out MATCHES "→ 99\\.0\\.0")
        message(FATAL_ERROR "入れた kirsch の update --check が動かない（${code}）: ${out}${err}")
    endif()
endif()
