#pragma once

// kirsch パッケージへの依存（docs/spec.md §11.1）。
//
//   [dependencies]
//   mathlib = { git = "https://github.com/foo/mathlib", tag = "v1.0" }   # rev / tag / branch
//   util = { path = "../util" }
//
// 依存するパッケージも kirsch.toml を持つ kirsch のプロジェクトで、その `[package] name` は
// 依存に付けた名前と同じでなければならない（モジュールのパスの先頭になるので）。依存の依存も
// たどる。同じ名前のパッケージを違う取得元から使うことはできない。
//
// ## git
//
// target/deps/<名前>/ に clone して、決めたコミットを取り出す。決めたコミットは kirsch.lock に
// 書き、次からはそのコミットを使う（ネットワークにつながずにビルドできる）。kirsch.toml の
// git / rev / tag / branch を変えたら、コミットを決め直す。取り出したコミットは
// target/deps/<名前>.commit に書いておき、同じなら git を呼ばない。
//
//   rev     そのコミット（短くてもよい）
//   tag     そのタグ
//   branch  そのブランチの先頭
//   なし    既定のブランチの先頭
//
// ## kirsch.lock
//
//   # このファイルは kirsch が作る。手で書き換えない。
//   version = 1
//
//   [cpp]
//   vcpkg-baseline = "1d9c66f58d1222d00311679bc5e7c1ebaa44ed35"   # vcpkg.hpp
//
//   [[package]]
//   name = "mathlib"
//   git = "https://github.com/foo/mathlib"
//   tag = "v1.0"
//   commit = "0123456789abcdef0123456789abcdef01234567"
//
// path の依存は書かない（手元のディレクトリをそのまま使う）。

#include "diag/diagnostic.hpp"
#include "driver/compile.hpp"
#include "driver/manifest.hpp"
#include "source/source_manager.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kirsch::driver {

struct LockedPackage {
    std::string name;
    std::string git;
    std::string rev;
    std::string tag;
    std::string branch;
    std::string commit;
};

struct Lockfile {
    std::vector<LockedPackage> packages;
    // C/C++ ライブラリ（[cpp.dependencies]）の版を決める vcpkg のコミット（vcpkg.hpp）。
    // なければ空。
    std::string vcpkg_baseline;
};

// kirsch.lock の中身 file を読む。誤りは E0017 として diagnostics に報告して nullopt。
[[nodiscard]] std::optional<Lockfile> parse_lockfile(const source::SourceFile& file,
                                                     diag::DiagnosticEngine& diagnostics);

[[nodiscard]] std::string format_lockfile(const Lockfile& lock);

// root（kirsch.toml のあるディレクトリ）の kirsch.lock の vcpkg のベースライン。kirsch.lock が
// ないか、書いていなければ空。kirsch.lock が正しくなければ E0017 の診断を返す。
[[nodiscard]] std::expected<std::string, diag::Diagnostic>
locked_vcpkg_baseline(const std::filesystem::path& root);

// root の kirsch.lock の vcpkg のベースラインを baseline にする（kirsch.lock がなければ作る）。
[[nodiscard]] std::expected<void, diag::Diagnostic>
lock_vcpkg_baseline(const std::filesystem::path& root, const std::string& baseline);

// root（kirsch.toml のあるディレクトリ）のプロジェクトが依存するパッケージをすべて用意して
// （git の依存は取得して）、プログラムを作るパッケージの一覧（先頭が root のパッケージ）を返す。
// kirsch.lock を書き換える。失敗したら E0017 などを diagnostics に報告して nullopt。
[[nodiscard]] std::optional<std::vector<Package>>
resolve_packages(const std::filesystem::path& root, const Manifest& manifest,
                 source::SourceManager& sources, diag::DiagnosticEngine& diagnostics);

} // namespace kirsch::driver
