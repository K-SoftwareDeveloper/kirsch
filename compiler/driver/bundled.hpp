#pragma once

// kirsch に同梱するライブラリ（docs/spec.md §11.4）。
//
// 同梱のライブラリは、kirsch と一緒に置く kirsch のパッケージ（`<同梱の置き場所>/<名前>/` に
// kirsch.toml と src/）。プロジェクトのモジュールが `import gfx.glfw;` のようにパッケージの名前で
// import すると、kirsch.toml に書かなくても依存に加える。そのパッケージの [cpp.dependencies]
// （vcpkg のライブラリ）と src/ の C++ のソースも、自動で使う。
//
// ## 置き場所
//
//   1. 環境変数 KIRSCH_LIB_DIR
//   2. kirsch の実行ファイルから見た ../share/kirsch/lib（インストールした場合）
//   3. kirsch をビルドしたソースツリーの lib（開発中）

#include "diag/diagnostic.hpp"
#include "driver/compile.hpp"
#include "driver/manifest.hpp"
#include "source/source_manager.hpp"

#include <filesystem>
#include <optional>
#include <vector>

namespace kirsch::driver {

// 同梱のライブラリの置き場所。見つからなければ nullopt。
[[nodiscard]] std::optional<std::filesystem::path> bundled_dir();

// name が同梱のライブラリの名前なら、そのパッケージのディレクトリ。
[[nodiscard]] std::optional<std::filesystem::path> bundled_package(std::string_view name);

// packages（resolve_packages の結果。先頭が入口のパッケージ）のモジュールが import する同梱の
// ライブラリを packages に加え、その [cpp.dependencies] / [system.dependencies] を
// cpp_dependencies / system_dependencies に加える（同じ名前のものは加えない）。kirsch.toml の誤りは
// diagnostics に報告して false。
[[nodiscard]] bool add_bundled_packages(std::vector<Package>& packages,
                                        std::vector<CppDependency>& cpp_dependencies,
                                        std::vector<SystemDependency>& system_dependencies,
                                        source::SourceManager& sources,
                                        diag::DiagnosticEngine& diagnostics);

} // namespace kirsch::driver
