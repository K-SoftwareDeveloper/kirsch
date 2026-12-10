#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"
#include "diag/render.hpp"
#include "kir/dump.hpp"
#include "kir/kir.hpp"
#include "kir/lower.hpp"
#include "parser/parser.hpp"
#include "sema/sema.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

using kirsch::diag::DiagnosticEngine;
using kirsch::source::SourceManager;

namespace ast = kirsch::ast;
namespace kir = kirsch::kir;
namespace sema = kirsch::sema;

namespace {

// span の i 番目（範囲外ならテストを失敗させる）。
template <typename T>
T& nth(std::span<T> items, std::size_t i) {
    REQUIRE(i < items.size());
    return items.subspan(i).front();
}

// text を構文解析・意味解析・KIR への変換までした結果。
struct Lowered {
    SourceManager sm;
    ast::Arena arena;
    DiagnosticEngine diags;
    ast::File file;
    sema::Analysis analysis;
    kir::Module module;
    std::string_view text;

    [[nodiscard]] const kir::Function& function(std::string_view name) const {
        const kir::Function* fn = module.find_function(name);
        REQUIRE(fn != nullptr);
        return *fn;
    }

    // name の関数の本体の i 番目の文。
    [[nodiscard]] const kir::Stmt& stmt(std::string_view name, std::size_t i) const {
        return *nth(function(name).body()->stmts(), i);
    }

    // ソース上の範囲の文字列。
    [[nodiscard]] std::string_view text_of(kirsch::source::Span span) const {
        return text.substr(span.begin, span.size());
    }
};

// 構文解析・意味解析（どちらもエラーがないこと）をして、KIR に変換する。
std::unique_ptr<Lowered> lower(std::string text) {
    auto l = std::make_unique<Lowered>();
    const auto id = l->sm.add_file("test.kirsch", std::move(text));
    REQUIRE(id.has_value());
    const auto& file = l->sm.file(*id);
    l->text = file.text();
    l->file = kirsch::parser::parse_file(file, l->arena, l->diags);
    l->analysis = sema::analyze(l->file, l->diags);
    std::string rendered;
    for (const auto& d : l->diags.diagnostics()) {
        rendered += kirsch::diag::render(d, l->sm);
    }
    INFO(l->text);
    INFO(rendered);
    REQUIRE_FALSE(l->diags.has_errors());
    l->module = kir::lower(l->analysis);
    return l;
}

// `void main() { body }` を変換し、main の本体を dump する。
std::string main_body(std::string_view body) {
    auto l = lower("void main() { " + std::string{body} + " }");
    return kir::dump(*l->function("main").body());
}

} // namespace

// ---------------------------------------------------------------------------
// 全体
// ---------------------------------------------------------------------------

TEST_CASE("FizzBuzz とフィボナッチ数", "[kir]") {
    auto l = lower(R"(
int fib(int n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

void main() {
    for (int i = 1; i <= 100; i++) {
        if (i % 15 == 0) {
            println("FizzBuzz");
        } else if (i % 3 == 0) {
            println("Fizz");
        } else if (i % 5 == 0) {
            println("Buzz");
        } else {
            println(i);
        }
    }
    println(fib(10));
}
)");
    CHECK(kir::dump(l->module) == R"((module
  (fn i32 fib ((i32 n#0))
    (block
      (if (<:bool n#0 2:i32)
        (block
          (return n#0))
        _)
      (return (+:i32 (call:i32 fib (-:i32 n#0 1:i32)) (call:i32 fib (-:i32 n#0 2:i32))))))
  (fn void main ()
    (block
      (block
        (let i32 i#0 1:i32)
        (loop (<=:bool i#0 100:i32) (post++:i32 i#0)
          (block
            (if (==:bool (%:i32 i#0 15:i32) 0:i32)
              (block
                (expr (println:void "FizzBuzz")))
              (block
                (if (==:bool (%:i32 i#0 3:i32) 0:i32)
                  (block
                    (expr (println:void "Fizz")))
                  (block
                    (if (==:bool (%:i32 i#0 5:i32) 0:i32)
                      (block
                        (expr (println:void "Buzz")))
                      (block
                        (expr (println:void i#0)))))))))))
      (expr (println:void (call:i32 fib 10:i32)))))))");
}

TEST_CASE("空のファイル", "[kir]") {
    auto l = lower("");
    CHECK(l->module.functions().empty());
    CHECK(kir::dump(l->module) == "(module)");
}

TEST_CASE("関数・引数・ローカル変数", "[kir]") {
    auto l = lower(R"(
i64 f(i64 a, bool b) {
    i64 x = a;
    {
        i64 x = 2;
    }
    return x;
}
)");
    const kir::Function& f = l->function("f");
    CHECK(f.name() == "f");
    CHECK(f.return_type() == kir::Type{kir::TypeKind::I64});
    REQUIRE(f.params().size() == 2);
    REQUIRE(f.locals().size() == 4);
    CHECK(nth(f.params(), 0) == nth(f.locals(), 0));
    CHECK(nth(f.params(), 1) == nth(f.locals(), 1));

    const kir::Local& a = *nth(f.locals(), 0);
    CHECK(a.name() == "a");
    CHECK(a.is_param());
    CHECK(a.type() == kir::Type{kir::TypeKind::I64});
    CHECK(l->text_of(a.span()) == "a");

    const kir::Local& b = *nth(f.locals(), 1);
    CHECK(b.type() == kir::Type{kir::TypeKind::Bool});

    // 同じ名前の変数は別の Local（番号で区別する）
    const kir::Local& x_outer = *nth(f.locals(), 2);
    const kir::Local& x_inner = *nth(f.locals(), 3);
    CHECK(x_outer.name() == "x");
    CHECK(x_inner.name() == "x");
    CHECK_FALSE(x_outer.is_param());
    for (std::size_t i = 0; i < f.locals().size(); ++i) {
        CHECK(nth(f.locals(), i)->index() == i);
    }

    CHECK(kir::dump(f) == R"((fn i64 f ((i64 a#0) (bool b#1))
  (block
    (let i64 x#2 a#0)
    (block
      (let i64 x#3 2:i64))
    (return x#2))))");
}

TEST_CASE("宣言より前の関数を呼べる", "[kir]") {
    auto l = lower(R"(
void main() { println(twice(3)); }
int twice(int x) { return x * 2; }
)");
    const auto& stmt = *kir::cast<kir::ExprStmt>(&l->stmt("main", 0));
    const auto& println = *kir::cast<kir::BuiltinCallExpr>(stmt.expr());
    CHECK(println.builtin() == kir::Builtin::Println);
    CHECK(println.type() == kir::Type{kir::TypeKind::Void});
    REQUIRE(println.args().size() == 1);
    const auto& call = *kir::cast<kir::CallExpr>(nth(println.args(), 0));
    CHECK(&call.callee() == &l->function("twice"));
    CHECK(call.type() == kir::Type{kir::TypeKind::I32});
}

TEST_CASE("Module は AST と意味解析の結果より長く使える", "[kir]") {
    kir::Module module;
    {
        auto l = lower(R"(void main() { int x = 1; println("hi"); println(x); })");
        module = std::move(l->module);
    }
    // 名前と文字列は Module の Arena にコピーしてある
    CHECK(kir::dump(module) == R"((module
  (fn void main ()
    (block
      (let i32 x#0 1:i32)
      (expr (println:void "hi"))
      (expr (println:void x#0))))))");
}

// ---------------------------------------------------------------------------
// 式
// ---------------------------------------------------------------------------

TEST_CASE("整数リテラルは意味解析で決めた型の定数になる", "[kir]") {
    CHECK(main_body("i64 a = 1 + 2; u8 b = 10u8; int c = 3;") == R"((block
  (let i64 a#0 (+:i64 1:i64 2:i64))
  (let u8 b#1 10:u8)
  (let i32 c#2 3:i32)))");
}

TEST_CASE("単項の - が付いたリテラルは 1 つの負の定数になる", "[kir]") {
    auto l = lower(R"(void main() {
    i8 a = -128;
    i64 b = -9223372036854775808;
    int c = -(5);
    int d = -c;
})");
    const auto init = [&](std::size_t i) {
        return kir::cast<kir::LetStmt>(&l->stmt("main", i))->init();
    };

    const auto* a = kir::cast<kir::IntConstExpr>(init(0));
    CHECK(a->type() == kir::Type{kir::TypeKind::I8});
    CHECK(a->signed_value() == -128);
    CHECK(a->is_negative());
    CHECK(l->text_of(a->span()) == "-128");

    const auto* b = kir::cast<kir::IntConstExpr>(init(1));
    CHECK(b->signed_value() == std::numeric_limits<std::int64_t>::min());

    // 括弧を挟んでもよい
    const auto* c = kir::cast<kir::IntConstExpr>(init(2));
    CHECK(c->signed_value() == -5);
    CHECK(l->text_of(c->span()) == "-(5)");

    // リテラルでなければ単項演算のまま
    const auto* d = kir::cast<kir::UnaryExpr>(init(3));
    CHECK(d->op() == kir::UnaryOp::Neg);

    CHECK(kir::dump(*l->function("main").body()) == R"((block
  (let i8 a#0 -128:i8)
  (let i64 b#1 -9223372036854775808:i64)
  (let i32 c#2 -5:i32)
  (let i32 d#3 (-:i32 c#2))))");
}

TEST_CASE("符号なしの大きな定数", "[kir]") {
    auto l = lower("void main() { u64 x = 18446744073709551615; }");
    const auto* c =
        kir::cast<kir::IntConstExpr>(kir::cast<kir::LetStmt>(&l->stmt("main", 0))->init());
    CHECK(c->unsigned_value() == std::numeric_limits<std::uint64_t>::max());
    CHECK_FALSE(c->is_negative());
    CHECK(kir::dump(*c) == "18446744073709551615:u64");
}

TEST_CASE("括弧はなくなる", "[kir]") {
    CHECK(main_body("int a = ((1 + 2)) * 3; bool b = !(true);") == R"((block
  (let i32 a#0 (*:i32 (+:i32 1:i32 2:i32) 3:i32))
  (let bool b#1 (!:bool true))))");
}

TEST_CASE("演算子", "[kir]") {
    CHECK(main_body("int a = 1; i64 s = 1; bool b = a < 2 && !(a == 3) || false;"
                    "int c = ~a & 0xFF | a ^ 1; i64 t = s << a; int r = a % 7 / 2;") ==
          R"((block
  (let i32 a#0 1:i32)
  (let i64 s#1 1:i64)
  (let bool b#2 (||:bool (&&:bool (<:bool a#0 2:i32) (!:bool (==:bool a#0 3:i32))) false))
  (let i32 c#3 (|:i32 (&:i32 (~:i32 a#0) 255:i32) (^:i32 a#0 1:i32)))
  (let i64 t#4 (<<:i64 s#1 a#0))
  (let i32 r#5 (/:i32 (%:i32 a#0 7:i32) 2:i32))))");
}

TEST_CASE("代入・複合代入・++ / --", "[kir]") {
    auto l = lower(R"(void main() {
    int x = 0;
    x = 5;
    (x) += 2;
    x <<= 1u8;
    ++x;
    x--;
    int y = x = 3;
})");
    CHECK(kir::dump(*l->function("main").body()) == R"((block
  (let i32 x#0 0:i32)
  (expr (=:i32 x#0 5:i32))
  (expr (+=:i32 x#0 2:i32))
  (expr (<<=:i32 x#0 1:u8))
  (expr (pre++:i32 x#0))
  (expr (post--:i32 x#0))
  (let i32 y#1 (=:i32 x#0 3:i32))))");

    const auto* compound =
        kir::cast<kir::CompoundAssignExpr>(kir::cast<kir::ExprStmt>(&l->stmt("main", 2))->expr());
    CHECK(compound->op() == kir::BinaryOp::Add);
    CHECK(kir::isa<kir::LocalRefExpr>(*compound->target()));

    const auto* inc =
        kir::cast<kir::IncDecExpr>(kir::cast<kir::ExprStmt>(&l->stmt("main", 4))->expr());
    CHECK(inc->is_increment());
    CHECK(inc->is_prefix());
}

TEST_CASE("文字列の定数", "[kir]") {
    CHECK(main_body(R"(println("a\tb\n\"c\"");)") == R"((block
  (expr (println:void "a\tb\n\"c\""))))");
}

// ---------------------------------------------------------------------------
// 文
// ---------------------------------------------------------------------------

TEST_CASE("if の枝はブロックにそろえる", "[kir]") {
    CHECK(main_body("int x; bool b = true; if (b) x = 1; else if (!b) x = 2; else { x = 3; }") ==
          R"((block
  (let i32 x#0)
  (let bool b#1 true)
  (if b#1
    (block
      (expr (=:i32 x#0 1:i32)))
    (block
      (if (!:bool b#1)
        (block
          (expr (=:i32 x#0 2:i32)))
        (block
          (expr (=:i32 x#0 3:i32))))))))");
}

TEST_CASE("while はループになる", "[kir]") {
    CHECK(main_body("int i = 0; while (i < 10) i++; while (true) { break; }") == R"((block
  (let i32 i#0 0:i32)
  (loop (<:bool i#0 10:i32) _
    (block
      (expr (post++:i32 i#0))))
  (loop true _
    (block
      (break)))))");
}

TEST_CASE("for はループになり、初期化部はループを囲むブロックに置く", "[kir]") {
    CHECK(main_body("int i; for (i = 0; i < 3; ) { continue; } for (;;) return;"
                    "for (int j = 0; ; j += 2) {}") == R"((block
  (let i32 i#0)
  (block
    (expr (=:i32 i#0 0:i32))
    (loop (<:bool i#0 3:i32) _
      (block
        (continue))))
  (loop _ _
    (block
      (return)))
  (block
    (let i32 j#1 0:i32)
    (loop _ (+=:i32 j#1 2:i32)
      (block)))))");
}

TEST_CASE("return", "[kir]") {
    auto l = lower("int f() { return 1; } void g() { return; }");
    const auto* r = kir::cast<kir::ReturnStmt>(&l->stmt("f", 0));
    REQUIRE(r->value() != nullptr);
    CHECK(r->value()->type() == kir::Type{kir::TypeKind::I32});
    CHECK(kir::cast<kir::ReturnStmt>(&l->stmt("g", 0))->value() == nullptr);
}

TEST_CASE("初期化式の中の同じ名前は外側の変数を指す", "[kir]") {
    CHECK(main_body("int x = 1; { int x = x + 1; println(x); }") == R"((block
  (let i32 x#0 1:i32)
  (block
    (let i32 x#1 (+:i32 x#0 1:i32))
    (expr (println:void x#1)))))");
}

TEST_CASE("ノードはソース上の範囲を持つ", "[kir]") {
    auto l = lower("void main() {\n    int x = 1 + 2;\n    while (x > 0) x--;\n}");
    const auto& let = *kir::cast<kir::LetStmt>(&l->stmt("main", 0));
    CHECK(l->text_of(let.span()) == "int x = 1 + 2;");
    CHECK(l->text_of(let.init()->span()) == "1 + 2");

    const auto& loop = *kir::cast<kir::LoopStmt>(&l->stmt("main", 1));
    CHECK(l->text_of(loop.span()) == "while (x > 0) x--;");
    // 包んだブロックは、元の文の範囲
    CHECK(l->text_of(loop.body()->span()) == "x--;");

    CHECK(l->text_of(l->function("main").span()).starts_with("void main()"));
}

TEST_CASE("match は if の連なりになり、式の途中の match は前に展開する", "[kir][match]") {
    auto l = lower("enum Shape { Circle(f64 r), Empty } "
                   "f64 g(f64 x) { return x; } "
                   "f64 area(Shape s) { return g(1.0) + match (s) { Circle(r) => r, _ => 0.0 }; }");
    // g(1.0) は match より先に評価するので、一時変数に入れておく。最後の腕は調べない
    CHECK(kir::dump(*l->function("area").body()) ==
          "(block\n"
          "  (let f64 tmp#4 (call:f64 g 1.0:f64))\n"
          "  (let Shape match#1 s#0)\n"
          "  (let f64 match#3)\n"
          "  (if (is-case 0:bool match#1)\n"
          "    (block\n"
          "      (let const f64 r#2 (case-field 0 0:f64 match#1))\n"
          "      (expr (=:f64 match#3 r#2)))\n"
          "    (block\n"
          "      (expr (=:f64 match#3 0.0:f64))))\n"
          "  (return (+:f64 tmp#4 match#3)))");
}

TEST_CASE("ジェネリックな関数の呼び出しは型引数を持つ", "[kir][generics]") {
    auto l = lower("T id<T>(T x) => x; struct Box<T> { T v; T get() const => v; } "
                   "i64 f(Box<i64> b) { return id(b.get()); }");
    // 型引数の値と、ジェネリックな型のメンバの型（T を置き換えたもの）
    CHECK(kir::dump(*l->function("f").body()) ==
          "(block\n"
          "  (return (call:i64 id<i64> (method:i64 Box.get b#0))))");
    REQUIRE(l->function("id").type_params().size() == 1);
    CHECK(l->function("id").type_params().front().is_param());
}

TEST_CASE("ラムダと関数型の値の呼び出し", "[kir][lambda]") {
    auto l = lower("int f(int n) { fn(int) -> int g = (x) => x + n; return g(1); }");
    CHECK(kir::dump(*l->function("f").body()) ==
          "(block\n"
          "  (let fn(i32) -> i32 g#2 (lambda:fn(i32) -> i32 (x#1) [n#0]\n"
          "    (block\n"
          "      (return (+:i32 x#1 n#0)))))\n"
          "  (return (invoke:i32 g#2 1:i32)))");
}

TEST_CASE("最後の使用で値を移す", "[kir][last-use]") {
    const std::string g = "void g(List<int> v) {} void g2(List<int> a, List<int> b) {} ";
    // 後で使わない変数は移す
    auto a = lower(g + "void f() { List<int> a = [1]; List<int> b = a; g(b); }");
    CHECK(kir::dump(*a->function("f").body()) == "(block\n"
                                                 "  (let List<i32> a#0 (list:List<i32> 1:i32))\n"
                                                 "  (let List<i32> b#1 (move a#0))\n"
                                                 "  (expr (call:void g (move b#1))))");
    // 後で使う変数は移さない
    auto b = lower(g + "void f() { List<int> a = [1]; List<int> b = a; g(a); g(b); }");
    CHECK(kir::dump(*b->function("f").body()) == "(block\n"
                                                 "  (let List<i32> a#0 (list:List<i32> 1:i32))\n"
                                                 "  (let List<i32> b#1 a#0)\n"
                                                 "  (expr (call:void g (move a#0)))\n"
                                                 "  (expr (call:void g (move b#1))))");
    // ループの中では、次の周回で使う
    auto c = lower(g + "void f(bool c) { List<int> a = [1]; while (c) { g(a); } }");
    CHECK(kir::dump(*c->function("f").body()).find("move") == std::string::npos);
    // 同じ式の中で 2 回使う変数・数値・class・ref 引数は移さない
    auto d = lower(g + "class C {} void k(C c) {} "
                       "void f(ref List<int> r) { List<int> a = [1]; g2(a, a); int n = 1; "
                       "int m = n; C x = C(); k(x); g(r); }");
    CHECK(kir::dump(*d->function("f").body()).find("move") == std::string::npos);
    // 代入の右辺で使って、同じ文で値を入れ直す
    auto e = lower("List<int> t(List<int> v) => v; "
                   "void f() { List<int> a = [1]; a = t(a); a.push(1); }");
    CHECK(kir::dump(*e->function("f").body())
              .find("(=:List<i32> a#0 (call:List<i32> t (move a#0)))") != std::string::npos);
    // defer で使う変数、ref でキャプチャした変数は移さない
    auto f = lower(g + "void f() { List<int> a = [1]; defer g(a); g(a); }");
    CHECK(kir::dump(*f->function("f").body()).find("move") == std::string::npos);
    auto h = lower(g + "void each(fn() f) { f(); } "
                       "void f() { List<int> a = [1]; g(a); each([ref a]() { a.push(1); }); }");
    CHECK(kir::dump(*h->function("f").body()).find("move") == std::string::npos);
    // if の片方の枝だけで使う
    auto i = lower(g + "void f(bool c) { List<int> a = [1]; if (c) { g(a); } else { g(a); } }");
    CHECK(kir::dump(*i->function("f").body()).find("(call:void g (move a#1))") !=
          std::string::npos);
}
