# vcpkg の triplet: Windows（MSYS2 の MinGW-w64）で、ライブラリを Clang と lld でビルドする
# （docs/tech-stack.md §6.1）。vcpkg の x64-mingw-static は GCC でビルドするので、Windows の既定の
# Clang でビルドしたコードと混ざらないようにする。
#
# kirsch 自身のビルド（CMakeLists.txt）と、kirsch が作るプログラムの [cpp.dependencies]
# （compiler/driver/cmake_build.cpp）が、Clang を使うときに VCPKG_OVERLAY_TRIPLETS で使う。
# kirsch と一緒に share/kirsch/triplets に入れる。
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_ENV_PASSTHROUGH_UNTRACKED PATH)
set(VCPKG_CMAKE_SYSTEM_NAME MinGW)

# vcpkg の MinGW のツールチェーン（scripts/toolchains/mingw.cmake）は x86_64-w64-mingw32-gcc を
# 探すが、先にコンパイラを決めておけばそれを使う（CMake 以外でビルドするポートも、vcpkg はこの
# 設定から読んだコンパイラを使う）
set(VCPKG_CMAKE_CONFIGURE_OPTIONS
    -DCMAKE_C_COMPILER=clang
    -DCMAKE_CXX_COMPILER=clang++
)
set(VCPKG_LINKER_FLAGS -fuse-ld=lld)
