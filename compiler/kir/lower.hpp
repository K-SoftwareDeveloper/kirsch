#pragma once

// AST → KIR の変換（docs/tech-stack.md §2.3）。
//
// 意味解析の結果（sema::Analysis）を引いて、型と名前の指す先を KIR に書き込む。
// 変換のしかたは kir/kir.hpp の冒頭を参照。
//
// 前提として、構文解析と意味解析がエラーなく終わっていること。エラーがあったときに
// 呼んではいけない（エラーの跡が残っていれば、kirsch のバグとしてプログラムを異常終了する）。

#include "kir/kir.hpp"
#include "sema/sema.hpp"

namespace kirsch::kir {

// 意味解析した ast::File を KIR に変換する。analysis は sema::analyze() の結果で、解析した
// ast::File（とその Arena）がまだ生きていること。
// 返す Module は ast::File・analysis とは独立に使える（span() の指すソースファイルを除く）。
[[nodiscard]] Module lower(const sema::Analysis& analysis);

} // namespace kirsch::kir
