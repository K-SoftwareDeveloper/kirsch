#pragma once

// プロジェクトのビルド（docs/tech-stack.md §4.1）。
//
// 生成した C++（モジュールごとの .hpp / .cpp）を target/ に置き、CMakeLists.txt を生成して
// CMake + Ninja でコンパイル・リンクする。CMake はユーザーからは見えない。
//
//   target/
//     CMakeLists.txt      生成する（ビルドの種類に共通）
//     gen/                生成した C++（main.cpp, geometry/vec.hpp, ...）
//     debug/
//       cmake/            CMake のビルドディレクトリ（-DCMAKE_BUILD_TYPE=Debug）
//       <name>            実行ファイル
//     release/            --release のとき（debug/ と同じ形）
//
// .ks ファイルを直接ビルドするとき（`kirsch build file.ks`）は CMake を使わず、C++ コンパイラを
// 直接呼ぶ（toolchain.hpp の compile_cpp）。
//
// ## CMake に渡すもの
//
//   C++ コンパイラ   Toolchain::cxx。先頭が ccache / sccache なら CMAKE_CXX_COMPILER_LAUNCHER
//   オプション       toolchain.hpp と同じ（-std=c++23 -fno-exceptions、デバッグは -g -O0、
//                    リリースは -O2 -DNDEBUG、環境変数 KIRSCH_CXXFLAGS）
//
// これらが前回と変わったら、CMake のビルドディレクトリを作り直す（CMake はキャッシュした
// コンパイラを変えられないため）。

#include "codegen/cpp.hpp"
#include "diag/diagnostic.hpp"
#include "driver/toolchain.hpp"

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace kirsch::driver {

struct CMakeProject {
    // パッケージの名前（実行ファイルの名前）。
    std::string name;
    // コンパイルする .cpp（target/gen/ からの相対パス）。
    std::vector<std::string> sources;
    // kirsch/runtime.hpp のあるディレクトリ。
    std::filesystem::path runtime_include;
};

// target/CMakeLists.txt の内容。
[[nodiscard]] std::string generate_cmake_lists(const CMakeProject& project);

struct ProjectBuild {
    // プロジェクトのルート（kirsch.toml のあるディレクトリ）。
    std::filesystem::path root;
    std::string name;
    bool release = false;
};

// 実行ファイルのパス（target/debug/<name> か target/release/<name>）。
[[nodiscard]] std::filesystem::path project_output(const ProjectBuild& build);

// files（generate_cpp_files の結果）を target/gen/ に書き、CMake + Ninja でビルドする。
// CMake や Ninja が見つからなければ E0015、ビルドに失敗したら E0016 の診断を返す。
[[nodiscard]] std::expected<void, diag::Diagnostic>
build_project(const ProjectBuild& build, const std::vector<codegen::CppFile>& files,
              const Toolchain& toolchain);

} // namespace kirsch::driver
