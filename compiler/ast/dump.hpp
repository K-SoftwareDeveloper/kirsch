#pragma once

// AST を S 式風の文字列にする（構文解析のテストとデバッグ用）。
//
// 式と型は 1 行に、文と宣言は子を 1 段下げた行に書く。例:
//
//   (file
//     (fn int add ((int a) (int b))
//       (block
//         (return (+ a b)))))
//
// 書き方:
//   型       int / <error>
//   式       42  10u8  1.5  true  "a\n"  x  (paren x)  (- x)  (post++ x)  (+ a b)
//            (= x 1)  (+= x 1)  (call f a b)  <error>
//   文       (block ...)  (expr e)  (var int x)  (var int x 1)  (if c then else)
//            (while c body)  (for init cond step body)  (return)  (return e)
//            (break)  (continue)
//            if の then / else、while の本体、for の 4 つの部分はそれぞれ次の行に書く。
//            省略された部分（for の各部分、if の else）は `_`。
//   宣言     (fn ret name (params...) body)
//
// 書き方はテストの期待値に使うので、変えるときはテストも合わせて直す。

#include "ast/ast.hpp"

#include <string>

namespace kirsch::ast {

[[nodiscard]] std::string dump(const File& file);
[[nodiscard]] std::string dump(const Decl& decl);
[[nodiscard]] std::string dump(const Stmt& stmt);
[[nodiscard]] std::string dump(const Expr& expr);
[[nodiscard]] std::string dump(const TypeExpr& type);

} // namespace kirsch::ast
