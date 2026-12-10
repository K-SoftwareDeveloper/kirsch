#pragma once

// プロジェクトの作成（`kirsch new`。docs/spec.md §11）。
//
//   myapp/
//     kirsch.toml     [package] name = "myapp" / version = "0.1.0"
//     .gitignore      /target/
//     src/
//       main.kirsch       Hello, world!

#include "diag/diagnostic.hpp"

#include <expected>
#include <filesystem>
#include <string_view>

namespace kirsch::driver {

// dir に、パッケージの名前が name のプロジェクトを作る。dir が空でないディレクトリかファイルとして
// すでにあるとき、名前が正しくないとき、書き込めないときは E0012 の診断を返す。
[[nodiscard]] std::expected<void, diag::Diagnostic> create_project(const std::filesystem::path& dir,
                                                                   std::string_view name);

} // namespace kirsch::driver
