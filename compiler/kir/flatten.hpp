#pragma once

// 式の中の SeqExpr（式として書いた match）を文に展開する。
//
// C++ の式の中には文を書けないので、SeqExpr を含む文の前に、SeqExpr の文と、それより先に
// 評価する式（の値を入れた一時変数）を置き、SeqExpr をその値（の変数）に置き換える。評価の順は
// 変わらない。`&&` / `||` / `??` / `?.` の右側にある SeqExpr は、if で包んで右側を評価するとき
// だけ実行する。展開した後の Module には SeqExpr が残らない。

#include "kir/kir.hpp"

namespace kirsch::kir {

// module の関数の本体にある SeqExpr を展開する。関数の Local には一時変数が加わる。
void flatten(Module& module);

} // namespace kirsch::kir
