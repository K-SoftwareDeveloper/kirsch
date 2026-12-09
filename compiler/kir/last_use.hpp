#pragma once

// 変数の「最後の使用」の解析（docs/spec.md §5.4）。
//
// 関数（とラムダの本体）ごとに、KIR の文から制御フローグラフを作り、変数の生存区間を求める。
// 値を受け取る位置（変数の初期化・代入の右辺・値で受ける引数・リテラルの要素など）にある
// 変数の参照で、その後で変数を使わないものに LocalRefExpr::set_move() で印を付ける。
// コード生成は、印の付いた参照の値をコピーせずに移す（std::move）。
//
// 値を移しても見た目の動きが変わらないものだけを対象にする:
//   - 移すとコピーが減る型（文字列・コレクションなど）で、class のオブジェクトを（間接的にも）
//     持ちえない型。class を持つ値を移すと、デストラクタの走る時点が変わりうるので移さない。
//   - 書き換えられる（const でない）ローカル変数と、値で受けた引数。ref 引数は移さない。
//   - 同じ式（文）の中で 2 回以上使う変数は移さない（C++ の引数の評価順は決まっていないので）。
//   - defer の本体で使う変数、`[ref x]` でキャプチャした変数、ラムダの中から見たキャプチャした
//     変数は移さない。

#include "kir/kir.hpp"

namespace kirsch::kir {

// module のすべての関数で、最後の使用に印を付ける。flatten() の後に呼ぶこと。
void mark_last_uses(Module& module);

// 型 type の値を移すとコピーが減り、しかも移しても見た目の動きが変わらないなら true
// （値で受ける引数を C++ で const にしないかどうかにも使う）。
[[nodiscard]] bool is_movable_type(const Module& module, Type type);

// 型 type の値をコピーできるなら true（unique struct と、その List はコピーできない）。
[[nodiscard]] bool is_copyable(Type type);

} // namespace kirsch::kir
