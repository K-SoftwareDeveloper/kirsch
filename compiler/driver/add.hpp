#pragma once

// `kirsch add`（docs/spec.md §11、§11.2）。kirsch.toml に依存を 1 つ加える。
//
//   kirsch add mathlib --git https://github.com/foo/mathlib [--tag v1.0 | --rev ... | --branch ...]
//   kirsch add util --path ../util
//   kirsch add --cpp fmt [--version 12.2.1] [--features a,b]
//
// kirsch.toml は書き換えず、`[dependencies]` / `[cpp.dependencies]` の表の終わりに 1 行足す
// （コメントや並びはそのまま。表がなければファイルの終わりに作る）。足した後の kirsch.toml を
// 読み直して確かめてから書く。
//
// `--cpp` で `--version` を書かなければ、vcpkg（vcpkg.hpp）があればそのベースライン（kirsch.lock
// にあればそれ、なければ vcpkg の先頭のコミット）でのライブラリの版を書く。vcpkg がまだなければ
// `"*"`（版を決めない）を書く。vcpkg があれば、ライブラリが vcpkg にあることも確かめる。
//
// kirsch パッケージのバージョンだけの指定（`kirsch add json`）は、パッケージの置き場所が
// できるまで使えない（E0010）。

#include "diag/diagnostic.hpp"
#include "source/source_manager.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::driver {

struct AddRequest {
    std::string name;
    // C/C++ ライブラリ（vcpkg）なら true。
    bool cpp = false;
    // kirsch パッケージの取得元（git か path のどちらか）。
    std::string git;
    std::string rev;
    std::string tag;
    std::string branch;
    std::string path;
    // C/C++ ライブラリの版と機能。
    std::string version;
    std::vector<std::string> features;
};

// root（kirsch.toml のあるディレクトリ）の kirsch.toml に依存を加える。成功したら加えた行
// （`fmt = "12.2.1"`）を返す。誤りは diagnostics に報告して nullopt（kirsch.toml は書き換えない）。
[[nodiscard]] std::optional<std::string> add_dependency(const std::filesystem::path& root,
                                                        const AddRequest& request,
                                                        source::SourceManager& sources,
                                                        diag::DiagnosticEngine& diagnostics);

// TOML のテキスト text の表 `[section]` の最後のキーの後ろに line を加えたテキスト。表がなければ
// テキストの終わりに表を作る。
[[nodiscard]] std::string insert_into_section(std::string_view text, std::string_view section,
                                              std::string_view line);

} // namespace kirsch::driver
