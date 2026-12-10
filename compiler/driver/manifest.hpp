#pragma once

// プロジェクトの設定ファイル kirsch.toml（docs/spec.md §11.1）。
//
//   [package]
//   name = "myapp"              # 必須。英小文字・数字・`_`（先頭は英小文字）
//   version = "0.1.0"           # 必須
//   lang = "en"                 # メッセージの言語。"en"（既定）か "ja"（i18n/i18n.hpp）
//
//   [dependencies]              # kirsch パッケージ（§11.1）
//   mathlib = { git = "https://github.com/foo/mathlib", tag = "v1.0" }   # rev / tag / branch
//   util = { path = "../util" }                                         # 手元のディレクトリ
//   json = "1.2"                # バージョンの指定（パッケージの置き場所ができるまで使えない）
//
//   [cpp.dependencies]          # C/C++ ライブラリ（vcpkg。vcpkg.hpp）
//   fmt = "12.2.1"
//
//   [system.dependencies]       # OS のライブラリ（pkg-config で探す。docs/spec.md §11.2）
//   glfw3 = "3.3"               # その版以上。"*" なら版を問わない
//
//   [build]
//   cpp-compiler = "auto"       # "auto" なら clang++ / g++ を探す。ほかはそのコマンド
//
// 知らないキーはエラーにする（書き間違いに気づけるように）。

#include "diag/diagnostic.hpp"
#include "i18n/i18n.hpp"
#include "source/source_manager.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kirsch::driver {

// kirsch パッケージへの依存 1 つ。
struct Dependency {
    std::string name;
    // `json = "1.2"` のバージョンの指定（git / path がなければ）。
    std::string version;
    // git のリポジトリの URL と、取り出す版（どれか 1 つ。なければ既定のブランチの先頭）。
    std::string git;
    std::string rev;
    std::string tag;
    std::string branch;
    // 手元のディレクトリ（kirsch.toml のあるディレクトリからの相対パスでもよい）。
    std::string path;
    // kirsch.toml の中で、この依存を書いた所。
    source::Span span;
};

// C/C++ ライブラリへの依存 1 つ（vcpkg.hpp）。
struct CppDependency {
    std::string name;
    std::string version;
    std::vector<std::string> features;
};

// OS のライブラリへの依存 1 つ（pkg-config のモジュールの名前と、最低の版。"*" なら問わない）。
struct SystemDependency {
    std::string name;
    std::string version;
};

struct Manifest {
    std::string name;
    std::string version;
    // [package] lang。書いていなければ nullopt。
    std::optional<i18n::Language> lang;
    std::vector<Dependency> dependencies;
    std::vector<CppDependency> cpp_dependencies;
    std::vector<SystemDependency> system_dependencies;
    // [build] cpp-compiler。"auto" なら自動で探す。
    std::string cpp_compiler = "auto";
};

// kirsch.toml の中身 file を読む。誤りは diagnostics に報告して nullopt を返す。
[[nodiscard]] std::optional<Manifest> parse_manifest(const source::SourceFile& file,
                                                     diag::DiagnosticEngine& diagnostics);

// kirsch.toml を読み込んで読む（sources に登録する）。読めなければ diagnostics に報告して nullopt。
[[nodiscard]] std::optional<Manifest> load_manifest(const std::filesystem::path& path,
                                                    source::SourceManager& sources,
                                                    diag::DiagnosticEngine& diagnostics);

// kirsch.toml（path）の `[package] lang` だけを読む。ファイルがない、読めない、lang がない・
// 正しくないときは nullopt で、何も報告しない（kirsch.toml の誤りを、その言語で報告できるよう
// に、読む前に言語を決めるのに使う）。
[[nodiscard]] std::optional<i18n::Language>
read_manifest_language(const std::filesystem::path& path);

// プロジェクトの kirsch.toml（project_root にある。なければ nullopt）の lang で、表示する言語を
// 決める（i18n::choose_language）。
void use_project_language(const std::optional<std::filesystem::path>& project_root);

// start（ディレクトリ）から親へ順に kirsch.toml を探し、見つかったディレクトリ（プロジェクトの
// ルート）を返す。なければ nullopt。
[[nodiscard]] std::optional<std::filesystem::path>
find_project_root(const std::filesystem::path& start);

// パッケージの名前として正しければ true（モジュールのパスの先頭にも使うので識別子の形）。
[[nodiscard]] bool is_valid_package_name(std::string_view name);

// git のコミットの名前（16 進数の 40 文字か 64 文字）なら true。kirsch.lock から読んだコミットを
// git に渡す前に確かめる。
[[nodiscard]] bool is_git_commit(std::string_view text);

// git のコマンドの引数に渡してよい値なら true。`-` で始まる値（git がオプションとして読む。
// `--upload-pack=...` でコマンドを実行できてしまう）と、制御文字を含む値は使えない。
[[nodiscard]] bool is_safe_git_argument(std::string_view text);

} // namespace kirsch::driver
