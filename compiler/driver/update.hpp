#pragma once

// kirsch の更新（`kirsch update`。docs/spec.md §11.5）。
//
// 中身は install.sh（セットアップのスクリプト）に任せる。kirsch はそれを探して
// `sh install.sh --update --prefix <入れた場所> --current <今の版>` と呼ぶだけ。スクリプトは、
// 最新のリリースを調べ、足りない・古い道具（C++ コンパイラ・CMake など）を入れ、vcpkg を新しく
// し、新しい版があればソースを取得してビルドし、同じ場所に入れ直す。
//
// ## スクリプトの探し方
//
//   1. kirsch の実行ファイルから見た ../share/kirsch/install.sh（インストールした場合）
//   2. kirsch をビルドしたソースツリーの install.sh（開発中。--check だけ使える）

#include "diag/diagnostic.hpp"

#include <expected>
#include <string>

namespace kirsch::driver {

struct UpdateRequest {
    // 何も入れず、更新があるか・足りないものがあるかだけ表示する
    bool check = false;
    // 確かめずにパッケージを入れる
    bool yes = false;
    // 同じ版でもビルドし直す
    bool force = false;
    // 入れる版（v0.3.0、main など）。空なら最新のリリース
    std::string version;
};

// 更新する。スクリプトの終了コード（0 なら成功）を返す。スクリプトが見つからないとき、
// インストールしていない kirsch で --check 以外を頼まれたとき、スクリプトを始められないときは
// E0022 の診断を返す。
[[nodiscard]] std::expected<int, diag::Diagnostic> run_update(const UpdateRequest& request);

} // namespace kirsch::driver
