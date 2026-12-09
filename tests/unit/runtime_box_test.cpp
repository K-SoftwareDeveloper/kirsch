// ランタイムの箱 kirsch::rt::Box のテスト。
#include "kirsch/box.hpp"

#include <catch2/catch_test_macros.hpp>

#include <variant>

using kirsch::rt::Box;

namespace {

// 自分自身を箱に入れて含む型（enum Expr { Num(int), Neg(Expr) } の生成コードと同じ形）。
struct Expr {
    struct Num {
        int f0;
    };
    struct Neg {
        Box<Expr> f0;
    };
    std::variant<Num, Neg> value;
};

int eval(const Expr& e) {
    if (const auto* num = std::get_if<Expr::Num>(&e.value)) {
        return num->f0;
    }
    return -eval(std::get<Expr::Neg>(e.value).f0.get());
}

} // namespace

TEST_CASE("箱は中身を共有してコピーする", "[runtime][box]") {
    const Box<int> a{42};
    const Box<int> b = a; // NOLINT(performance-unnecessary-copy-initialization)
    CHECK(a.get() == 42);
    CHECK(&a.get() == &b.get());
}

TEST_CASE("自分自身を箱に入れて含む型", "[runtime][box]") {
    const Expr e{Expr::Neg{Box<Expr>{Expr{Expr::Neg{Box<Expr>{Expr{Expr::Num{5}}}}}}}};
    CHECK(eval(e) == 5);
    const Expr copy = e; // NOLINT(performance-unnecessary-copy-initialization)
    CHECK(eval(copy) == 5);
}
