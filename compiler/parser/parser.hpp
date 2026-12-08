#pragma once

// 構文解析（docs/tech-stack.md §2.2）。
//
// トークンの列から AST を作る。文と宣言は再帰下降、式は Pratt パーサで読む。
//
// エラーを見つけても止まらず、DiagnosticEngine に報告して読み続ける（1 回のコンパイルで
// 複数のエラーを報告できるように）。読めなかった部分は ErrorExpr / ErrorTypeExpr にするか、
// 宣言ごと読み飛ばす。同じ原因から出るエラーを重ねて報告しないように、次のようにする。
//
//   - 字句のエラー（TokenKind::Error）は報告済みなので、そこで起きた構文のエラーは報告しない。
//     式や型の位置にあれば、それを ErrorExpr / ErrorTypeExpr として読む。
//   - 1 つのトークンについて報告する構文のエラーは 1 つだけ。
//   - 文の途中でエラーになったら、`;` か `}` か次の文の始まり（`if` など）まで読み飛ばす。
//     `(` の中でエラーになったら、対応する `)` まで読み飛ばす（`if (...)` の後ろの本体は読む）。
//   - トップレベルでエラーになったら、次の関数宣言らしいところ（`型 名前 (`）まで読み飛ばす。
//
// 今は M1 の範囲（関数宣言、変数宣言、if / while / C スタイルの for、return / break / continue、
// 式文、四則演算・比較・論理演算・ビット演算・代入・前置 / 後置の ++ --・関数呼び出し）だけを読む。
// 仕様にあってまだ読めない構文（`const` `auto` `struct` など）は E0204 にする。
//
// 演算子の優先順位は C++ と同じ（上ほど強く結び付く）。代入だけが右結合で、ほかは左結合。
//
//   後置       f(x)  x++  x--
//   前置       -x  !x  ~x  ++x  --x
//   乗除       *  /  %
//   加減       +  -
//   シフト     <<  >>
//   大小比較   <  <=  >  >=
//   等価       ==  !=
//   &
//   ^
//   |
//   &&
//   ||
//   代入       =  +=  -=  *=  /=  %=  <<=  >>=  &=  |=  ^=

#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"
#include "lexer/token.hpp"
#include "source/source_manager.hpp"

#include <span>

namespace kirsch::parser {

// file のトークン列 tokens（lexer::tokenize(file) の結果。最後は TokenKind::Eof）を構文解析する。
// ノードは arena に作る。結果は arena と file が生きている間だけ使える。
// エラーがあっても、読めたところまでの AST を返す（エラーの有無は diagnostics で確かめる）。
[[nodiscard]] ast::File parse_file(const source::SourceFile& file,
                                   std::span<const lexer::Token> tokens, ast::Arena& arena,
                                   diag::DiagnosticEngine& diagnostics);

// 字句解析から続けて行う。
[[nodiscard]] ast::File parse_file(const source::SourceFile& file, ast::Arena& arena,
                                   diag::DiagnosticEngine& diagnostics);

} // namespace kirsch::parser
