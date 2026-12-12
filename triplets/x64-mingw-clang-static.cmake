# vcpkg の triplet: Windows（MSYS2 の MinGW-w64）で、ライブラリを Clang と lld でビルドする
# （docs/tech-stack.md §6.1）。vcpkg の x64-mingw-static は GCC でビルドするので、Windows の既定の
# Clang でビルドしたコードと混ざらないようにする。
#
# kirx 自身のビルド（CMakeLists.txt）と、kirx が作るプログラムの [cpp.dependencies]
# （compiler/driver/cmake_build.cpp）が、Clang を使うときに VCPKG_OVERLAY_TRIPLETS で使う。
# kirx と一緒に share/kirx/triplets に入れる。
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_ENV_PASSTHROUGH_UNTRACKED PATH)
set(VCPKG_CMAKE_SYSTEM_NAME MinGW)

# vcpkg の MinGW のツールチェーン（scripts/toolchains/mingw.cmake）は x86_64-w64-mingw32-gcc を
# 探すが、先にコンパイラを決めておけばそれを使う（CMake 以外でビルドするポートも、vcpkg はこの
# 設定から読んだコンパイラを使う）。名前だけだとビルドディレクトリからの相対パスと見なされるので、
# PATH から探したフルパスで渡す
find_program(Z_KIRX_CLANG NAMES clang)
find_program(Z_KIRX_CLANGXX NAMES clang++)
if(NOT Z_KIRX_CLANG OR NOT Z_KIRX_CLANGXX)
    message(FATAL_ERROR "x64-mingw-clang-static: clang / clang++ not found in PATH")
endif()
set(VCPKG_CMAKE_CONFIGURE_OPTIONS
    "-DCMAKE_C_COMPILER=${Z_KIRX_CLANG}"
    "-DCMAKE_CXX_COMPILER=${Z_KIRX_CLANGXX}"
)
set(VCPKG_LINKER_FLAGS -fuse-ld=lld)
