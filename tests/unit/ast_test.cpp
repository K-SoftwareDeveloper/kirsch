#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "ast/dump.hpp"
#include "lexer/literal.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

using namespace kirsch::ast; // NOLINT(google-build-using-namespace)
using kirsch::lexer::NumericSuffix;
using kirsch::source::Span;

namespace {

// テストでは位置を気にしないので、すべて同じ範囲にする
constexpr Span kSpan{};

Identifier ident(std::string_view name) {
    return {.name = name, .span = kSpan};
}

// テスト用に AST を組み立てる小さな補助
class Builder {
public:
    Arena arena;

    TypeExpr* type(std::string_view name) { return arena.make<NamedTypeExpr>(ident(name)); }

    Expr* integer(std::uint64_t value, NumericSuffix suffix = NumericSuffix::None) {
        return arena.make<IntegerLiteralExpr>(kSpan, value, suffix);
    }

    Expr* name(std::string_view n) { return arena.make<NameExpr>(ident(n)); }

    Expr* binary(BinaryOp op, Expr* lhs, Expr* rhs) {
        return arena.make<BinaryExpr>(kSpan, op, lhs, rhs);
    }

    Expr* call(Expr* callee, const std::vector<Expr*>& args) {
        return arena.make<CallExpr>(kSpan, callee, arena.copy(args));
    }

    Stmt* expr_stmt(Expr* e) { return arena.make<ExprStmt>(kSpan, e); }

    BlockStmt* block(const std::vector<Stmt*>& stmts) {
        return arena.make<BlockStmt>(kSpan, arena.copy(stmts));
    }
};

} // namespace

TEST_CASE("isa / dyn_cast / cast はノードの種類で判定する", "[ast]") {
    Builder b;
    Expr* lit = b.integer(42);
    const Expr* const_lit = lit;

    CHECK(isa<IntegerLiteralExpr>(*lit));
    CHECK_FALSE(isa<NameExpr>(*lit));

    CHECK(dyn_cast<IntegerLiteralExpr>(lit) != nullptr);
    CHECK(dyn_cast<NameExpr>(lit) == nullptr);
    CHECK(dyn_cast<IntegerLiteralExpr>(static_cast<Expr*>(nullptr)) == nullptr);

    // const のポインタからは const のポインタが返る
    const IntegerLiteralExpr* as_int = cast<IntegerLiteralExpr>(const_lit);
    CHECK(as_int->value() == 42);
}

TEST_CASE("演算子の綴りと分類", "[ast]") {
    CHECK(op_spelling(BinaryOp::Add) == "+");
    CHECK(op_spelling(BinaryOp::LogicalOr) == "||");
    CHECK(op_spelling(UnaryOp::PostInc) == "++");
    CHECK(op_spelling(AssignOp::ShlAssign) == "<<=");

    CHECK(is_postfix(UnaryOp::PostDec));
    CHECK_FALSE(is_postfix(UnaryOp::PreDec));

    CHECK(is_comparison(BinaryOp::Le));
    CHECK_FALSE(is_comparison(BinaryOp::LogicalAnd));

    CHECK(compound_binary_op(AssignOp::AddAssign) == BinaryOp::Add);
    CHECK(compound_binary_op(AssignOp::XorAssign) == BinaryOp::BitXor);
}

TEST_CASE("dump: 式は 1 行に書く", "[ast][dump]") {
    Builder b;
    Arena& a = b.arena;

    CHECK(dump(*b.integer(10, NumericSuffix::U8)) == "10u8");
    CHECK(dump(*a.make<FloatLiteralExpr>(kSpan, 1.0, NumericSuffix::None)) == "1.0");
    CHECK(dump(*a.make<FloatLiteralExpr>(kSpan, 2.5, NumericSuffix::F32)) == "2.5f32");
    CHECK(dump(*a.make<BoolLiteralExpr>(kSpan, true)) == "true");
    CHECK(dump(*a.make<StringLiteralExpr>(kSpan, a.copy(std::string_view{"a\"\\\n\x01"}))) ==
          R"("a\"\\\n\u{1}")");
    CHECK(dump(*a.make<ErrorExpr>(kSpan)) == "<error>");

    Expr* x = b.name("x");
    CHECK(dump(*a.make<UnaryExpr>(kSpan, UnaryOp::Neg, x)) == "(- x)");
    CHECK(dump(*a.make<UnaryExpr>(kSpan, UnaryOp::PreInc, x)) == "(pre++ x)");
    CHECK(dump(*a.make<UnaryExpr>(kSpan, UnaryOp::PostDec, x)) == "(post-- x)");
    CHECK(dump(*a.make<ParenExpr>(kSpan, x)) == "(paren x)");
    CHECK(dump(*a.make<AssignExpr>(kSpan, AssignOp::AddAssign, x, b.integer(1))) == "(+= x 1)");

    Expr* sum = b.binary(BinaryOp::Add, b.integer(1), b.binary(BinaryOp::Mul, x, b.integer(2)));
    CHECK(dump(*sum) == "(+ 1 (* x 2))");
    CHECK(dump(*b.call(b.name("println"), {sum, x})) == "(call println (+ 1 (* x 2)) x)");
    CHECK(dump(*b.call(b.name("f"), {})) == "(call f)");
}

TEST_CASE("dump: 文は子を 1 段下げて書く", "[ast][dump]") {
    Builder b;
    Arena& a = b.arena;

    // for (int i = 0; i < 10; i++) { if (i == 5) { break; } else { continue; } }
    Stmt* init = a.make<VarDeclStmt>(kSpan, false, b.type("int"), ident("i"), b.integer(0));
    Expr* cond = b.binary(BinaryOp::Lt, b.name("i"), b.integer(10));
    Expr* step = a.make<UnaryExpr>(kSpan, UnaryOp::PostInc, b.name("i"));
    Stmt* if_stmt =
        a.make<IfStmt>(kSpan, b.binary(BinaryOp::Eq, b.name("i"), b.integer(5)),
                       b.block({a.make<BreakStmt>(kSpan)}), b.block({a.make<ContinueStmt>(kSpan)}));
    const Stmt* for_stmt = a.make<ForStmt>(kSpan, init, cond, step, b.block({if_stmt}));

    CHECK(dump(*for_stmt) == "(for\n"
                             "  (var int i 0)\n"
                             "  (< i 10)\n"
                             "  (post++ i)\n"
                             "  (block\n"
                             "    (if (== i 5)\n"
                             "      (block\n"
                             "        (break))\n"
                             "      (block\n"
                             "        (continue)))))");

    // for (;;) {}
    CHECK(dump(*a.make<ForStmt>(kSpan, nullptr, nullptr, nullptr, b.block({}))) == "(for\n"
                                                                                   "  _\n"
                                                                                   "  _\n"
                                                                                   "  _\n"
                                                                                   "  (block))");

    const Stmt* while_stmt = a.make<WhileStmt>(kSpan, a.make<BoolLiteralExpr>(kSpan, true),
                                               b.block({a.make<ReturnStmt>(kSpan, nullptr)}));
    CHECK(dump(*while_stmt) == "(while true\n"
                               "  (block\n"
                               "    (return)))");

    const Stmt* if_no_else =
        a.make<IfStmt>(kSpan, b.name("c"), b.expr_stmt(b.call(b.name("f"), {})), nullptr);
    CHECK(dump(*if_no_else) == "(if c\n"
                               "  (expr (call f))\n"
                               "  _)");

    CHECK(dump(*a.make<VarDeclStmt>(kSpan, false, b.type("bool"), ident("ok"), nullptr)) ==
          "(var bool ok)");
}

TEST_CASE("dump: ファイルと関数", "[ast][dump]") {
    Builder b;
    Arena& a = b.arena;

    // int add(int a, int b) { return a + b; }
    const std::vector<Param> params{
        {.type = b.type("int"), .name = ident("a"), .span = kSpan},
        {.type = b.type("int"), .name = ident("b"), .span = kSpan},
    };
    Decl* add = a.make<FunctionDecl>(
        kSpan, b.type("int"), ident("add"), a.copy(params),
        b.block({a.make<ReturnStmt>(kSpan, b.binary(BinaryOp::Add, b.name("a"), b.name("b")))}));

    // void main() { println(add(1, 2)); }
    Expr* add_call = b.call(b.name("add"), {b.integer(1), b.integer(2)});
    Stmt* print = b.expr_stmt(b.call(b.name("println"), {add_call}));
    Decl* main_fn = a.make<FunctionDecl>(kSpan, b.type("void"), ident("main"), std::span<Param>{},
                                         b.block({print}));

    const std::vector<Decl*> decls{add, main_fn};
    const File file{.file = {}, .imports = {}, .cpp_includes = {}, .decls = a.copy(decls)};

    CHECK(dump(file) == "(file\n"
                        "  (fn int add ((int a) (int b))\n"
                        "    (block\n"
                        "      (return (+ a b))))\n"
                        "  (fn void main ()\n"
                        "    (block\n"
                        "      (expr (call println (call add 1 2))))))");

    CHECK(dump(File{}) == "(file)");
    CHECK(dump(*a.make<ErrorTypeExpr>(kSpan)) == "<error>");
}
