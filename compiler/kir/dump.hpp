#pragma once

// KIR を S 式風の文字列にする（AST → KIR の変換のテストとデバッグ用）。
//
// 式は 1 行に、文と関数は子を 1 段下げた行に書く。例:
//
//   (module
//     (fn i32 add ((i32 a#0) (i32 b#1))
//       (block
//         (return (+:i32 a#0 b#1)))))
//
// 書き方:
//   ローカル変数  名前#番号（番号は Local::index()）
//   式            42:i32  -128:i8  true  "a\n"  x#0  (-:i32 x#0)  (!:bool b#1)
//                 (+:i32 a#0 b#1)  (<:bool a#0 b#1)  (pre++:i32 x#0)  (post--:i32 x#0)
//                 (=:i32 x#0 1:i32)  (+=:i32 x#0 1:i32)  (call:i32 f a#0)  (println:void x#0)
//                 演算と呼び出しには `:型` を付ける。
//   文            (block ...)  (expr e)  (let i32 x#0)  (let i32 x#0 e)  (if c then else)
//                 (loop cond step body)  (return)  (return e)  (break)  (continue)
//                 if の then / else、loop の本体は次の行に書く。省略された部分は `_`。
//   関数          (fn 戻り値の型 名前 (引数...) 本体)
//
// 書き方はテストの期待値に使うので、変えるときはテストも合わせて直す。

#include "kir/kir.hpp"

#include <string>

namespace kirsch::kir {

[[nodiscard]] std::string dump(const Module& module);
[[nodiscard]] std::string dump(const Function& function);
[[nodiscard]] std::string dump(const Stmt& stmt);
[[nodiscard]] std::string dump(const Expr& expr);

} // namespace kirsch::kir
