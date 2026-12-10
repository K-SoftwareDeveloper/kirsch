#pragma once

// C/C++ ライブラリの取得とビルド（vcpkg。docs/spec.md §11.2、docs/tech-stack.md §4.2）。
//
//   [cpp.dependencies]
//   fmt = "12.2.1"                                       # vcpkg の版（これ以上の版を使う）
//   sdl3 = { version = "3.4.22", features = ["vulkan"] }
//   zlib = "*"                                           # 版を決めない（ベースラインの版）
//
// ## vcpkg の置き場所
//
//   1. 環境変数 VCPKG_ROOT（自分で入れた vcpkg。そのまま使う）
//   2. ~/.kirsch/vcpkg（なければ https://github.com/microsoft/vcpkg を clone して
//      bootstrap-vcpkg.sh で用意する。ユーザーが vcpkg を入れなくてもよい）
//
// ## ベースライン
//
// ライブラリの版は、vcpkg のコミット（ベースライン）で決まる。最初にビルドしたときの vcpkg の
// 先頭のコミットを kirsch.lock の `[cpp] vcpkg-baseline` に書き、次からはそのコミットを使う
// （vcpkg を更新しても版は変わらない。kirsch.lock から消すと決め直す）。手元の vcpkg にその
// コミットがなければ `git fetch` する。
//
// ## ビルド
//
// target/vcpkg.json（vcpkg の manifest）を生成し、CMake の構成で vcpkg のツールチェーン
// （scripts/buildsystems/vcpkg.cmake）を使ってライブラリをビルドする（target/vcpkg_installed/）。
// リンクするターゲットは、ライブラリの usage ファイル（share/<名前>/usage）の
// `find_package(...)` と `target_link_libraries(main PRIVATE ...)` から、なければ CMake の設定
// ファイル（share/<名前>/*Config.cmake）とそのターゲットから決める（cmake_build.cpp）。
// インクルードパスには vcpkg_installed/<triplet>/include を足す。

#include "diag/diagnostic.hpp"
#include "driver/manifest.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::driver {

// プロジェクトのビルドに使う vcpkg。
struct VcpkgSetup {
    // vcpkg のディレクトリ。
    std::filesystem::path root;
    // ライブラリの版を決める vcpkg のコミット。
    std::string baseline;
    // ライブラリの名前（[cpp.dependencies] に書いた順）。
    std::vector<std::string> ports;
    // target/vcpkg.json の中身。
    std::string manifest_json;

    // CMake に渡すツールチェーンファイル。
    [[nodiscard]] std::filesystem::path toolchain_file() const {
        return root / "scripts" / "buildsystems" / "vcpkg.cmake";
    }
};

// vcpkg の置き場所（VCPKG_ROOT か ~/.kirsch/vcpkg）。どちらの環境変数（VCPKG_ROOT・HOME）も
// なければ nullopt。
[[nodiscard]] std::optional<std::filesystem::path> vcpkg_root();

// vcpkg の manifest（vcpkg.json）の中身。
[[nodiscard]] std::string vcpkg_manifest_json(const std::vector<CppDependency>& dependencies,
                                              std::string_view baseline);

// project_root のプロジェクトの [cpp.dependencies] のために vcpkg を用意する（なければ取得して
// bootstrap する。ベースラインを決めて kirsch.lock に書く）。[cpp.dependencies] がなければ
// nullopt。用意できなければ E0020 の診断を返す。時間のかかる処理の前には、標準エラー出力に
// 1 行書く。
[[nodiscard]] std::expected<std::optional<VcpkgSetup>, diag::Diagnostic>
prepare_vcpkg(const std::filesystem::path& project_root, const Manifest& manifest);

// vcpkg の root のベースライン（revision。空なら先頭のコミット）での、ライブラリ port の版
// （versions/baseline.json）。ライブラリがなければ nullopt。
[[nodiscard]] std::optional<std::string> vcpkg_port_version(const std::filesystem::path& root,
                                                            std::string_view revision,
                                                            std::string_view port);

} // namespace kirsch::driver
