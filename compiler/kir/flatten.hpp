#pragma once

// 式の中の SeqExpr（式として書いた match）を文に展開する。
//
// C++ の式の中には文を書けないので、SeqExpr を含む文の前に、SeqExpr の文と、それより先に
// 評価する式（の値を入れた一時変数）を置き、SeqExpr をその値（の変数）に置き換える。評価の順は
// 変わらない。`&&` / `||` / `??` / `?.` の右側にある SeqExpr は、if で包んで右側を評価するとき
// だけ実行する。展開した後の Module には SeqExpr が残らない。

#include "kir/kir.hpp"

#include <cstdint>
#include <vector>

namespace kirsch::kir {

// 式の子の評価のされ方。
enum class SlotRole : std::uint8_t {
    // 値として評価する。
    Value,
    // 書き換える場所（代入先・ref 引数・メソッドを呼ぶ値など）。
    Place,
    // 値として評価するが、受け取る側は値を借りるだけ（const ref 引数）。
    Borrow,
    // 条件付きで評価する（`&&` / `||` の右辺、`??` の右辺、`?.` の右側）。
    Lazy,
};

// 式の子（の式を指すポインタ。置き換えられる）と、その評価のされ方。
struct ExprSlot {
    Expr** expr;
    SlotRole role;
};

// 式 e の子を評価する順に返す。ラムダの本体は含まない。
[[nodiscard]] std::vector<ExprSlot> expr_slots(Expr& e);

// module の関数の本体にある SeqExpr を展開する。関数の Local には一時変数が加わる。
void flatten(Module& module);

} // namespace kirsch::kir
