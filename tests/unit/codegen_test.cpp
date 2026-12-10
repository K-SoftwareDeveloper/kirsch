// C++ 生成（compiler/codegen/cpp.hpp）。
//
// 生成したコードの形を文字列で確かめるテストと、生成したコードを実際に C++ コンパイラで
// コンパイル・実行して結果を確かめるテストがある。

#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "codegen/cpp.hpp"
#include "diag/diagnostic.hpp"
#include "diag/render.hpp"
#include "kir/kir.hpp"
#include "kir/lower.hpp"
#include "parser/parser.hpp"
#include "sema/sema.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <reproc++/drain.hpp>
#include <reproc++/reproc.hpp>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifndef KIRSCH_TEST_CXX
#error "KIRSCH_TEST_CXX must be defined"
#endif
#ifndef KIRSCH_RT_INCLUDE_DIR
#error "KIRSCH_RT_INCLUDE_DIR must be defined"
#endif

using kirsch::diag::DiagnosticEngine;
using kirsch::source::SourceManager;

namespace ast = kirsch::ast;
namespace codegen = kirsch::codegen;
namespace kir = kirsch::kir;
namespace sema = kirsch::sema;

namespace {

// text を構文解析・意味解析（どちらもエラーがないこと）・KIR への変換をして、C++ を生成する。
std::string generate(std::string text, const codegen::CppOptions& options = {}) {
    SourceManager sm;
    const auto id = sm.add_file("test.kirsch", std::move(text));
    REQUIRE(id.has_value());
    const auto& file = sm.file(*id);
    ast::Arena arena;
    DiagnosticEngine diags;
    const ast::File parsed = kirsch::parser::parse_file(file, arena, diags);
    const sema::Analysis analysis = sema::analyze(parsed, diags);
    std::string rendered;
    for (const auto& d : diags.diagnostics()) {
        rendered += kirsch::diag::render(d, sm);
    }
    INFO(file.text());
    INFO(rendered);
    REQUIRE_FALSE(diags.has_errors());
    const kir::Module module = kir::lower(analysis);
    return codegen::generate_cpp(module, sm, options);
}

// `#line` なしで生成する（文字列で形を確かめるとき用）。
std::string generate_plain(std::string text, bool entry_point = true) {
    const kirsch::codegen::CppOptions options{
        .line_directives = false,
        .entry_point = entry_point,
        .test_entry_point = false,
        .test_modules = {},
    };
    return generate(std::move(text), options);
}

bool contains(const std::string& text, std::string_view part) {
    return text.contains(part);
}

struct RunResult {
    int exit_code = -1;
    std::string out;
    std::string err;
};

RunResult run_process(const std::vector<std::string>& args) {
    reproc::process process;
    reproc::options options;
    options.redirect.in.type = reproc::redirect::discard;
    options.redirect.out.type = reproc::redirect::pipe;
    options.redirect.err.type = reproc::redirect::pipe;
    options.env.behavior = reproc::env::extend;
    options.env.extra = reproc::env{std::vector<std::pair<std::string, std::string>>{
        {"KIRSCH_PANIC", ""},
        // テストを ASan 付きでビルドしていても、ここで作るプログラムには関係ない
        {"ASAN_OPTIONS", ""},
    }};
    REQUIRE_FALSE(process.start(args, options));
    RunResult result;
    REQUIRE_FALSE(
        reproc::drain(process, reproc::sink::string{result.out}, reproc::sink::string{result.err}));
    const auto [status, ec] = process.wait(reproc::infinite);
    REQUIRE_FALSE(ec);
    result.exit_code = status;
    return result;
}

// 1 回の実行の中で使う一時ディレクトリ（テストごとに別の名前）。
std::filesystem::path temp_dir() {
    static std::atomic<int> counter{0};
    std::filesystem::path dir = std::filesystem::temp_directory_path() /
                                ("kirsch-codegen-test-" + std::to_string(::getpid()) + "-" +
                                 std::to_string(counter.fetch_add(1)));
    std::filesystem::create_directories(dir);
    return dir;
}

// kirsch のソースを C++ にしてコンパイルし、実行する。生成したコードは警告をエラーにして
// コンパイルする（生成コードのコンパイルエラー・警告は kirsch のバグ。docs/spec.md §2）。
RunResult compile_and_run(std::string text, bool release = false) {
    const std::string cpp = generate(std::move(text));
    const std::filesystem::path dir = temp_dir();
    const std::filesystem::path source = dir / "main.cpp";
    const std::filesystem::path binary = dir / "main";
    {
        std::ofstream out{source, std::ios::binary};
        out << cpp;
    }
    std::vector<std::string> args{
        KIRSCH_TEST_CXX,
        "-std=c++23",
        "-fno-exceptions",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-Wconversion",
        "-Wsign-conversion",
        "-Werror",
        // panic のメッセージを日本語で確かめる（runtime/include/kirsch/lang.hpp）
        "-DKIRSCH_LANG_JA",
        "-I",
        KIRSCH_RT_INCLUDE_DIR,
        source.string(),
        "-o",
        binary.string(),
    };
    if (release) {
        args.emplace_back("-O2");
        args.emplace_back("-DNDEBUG");
    }
    const RunResult compiled = run_process(args);
    INFO(cpp);
    INFO(compiled.err);
    REQUIRE(compiled.exit_code == 0);
    RunResult result = run_process({binary.string()});
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    return result;
}

} // namespace

// ---------------------------------------------------------------------------
// 生成するコードの形
// ---------------------------------------------------------------------------

TEST_CASE("codegen: functions are declared first and named with prefixes", "[codegen]") {
    const std::string cpp = generate_plain(R"(
int add(int a, int b) { return a + b; }
void main() { println(add(1, 2)); }
)");
    CHECK(contains(cpp, "#include <kirsch/runtime.hpp>"));
    CHECK(contains(cpp, "namespace ks {"));
    // 宣言
    CHECK(contains(cpp, "std::int32_t f_add(std::int32_t v0_a, std::int32_t v1_b);\n"));
    CHECK(contains(cpp, "void f_main();\n"));
    // 定義（引数は読み取り専用）
    CHECK(contains(cpp, "std::int32_t f_add([[maybe_unused]] const std::int32_t v0_a, "
                        "[[maybe_unused]] const std::int32_t v1_b) {"));
    CHECK(contains(cpp, "return ::kirsch::rt::add(v0_a, v1_b);"));
    CHECK(contains(cpp, "::kirsch::rt::println(ks::f_add(std::int32_t{1}, std::int32_t{2}));"));
    // 入口
    CHECK(contains(cpp, "int main() {\n    ks::f_main();\n    return 0;\n}"));
}

TEST_CASE("codegen: enums", "[codegen][enum]") {
    const std::string cpp = generate_plain(R"(
enum Color { Red, Green }
enum Expr { Num(int), Add(Expr l, Expr r), Zero }
void main() { Color c = Color.Green; Expr e = Expr.Add(Expr.Num(1), Expr.Zero); }
)");
    // 値を持たないケースだけの enum は enum class
    CHECK(contains(cpp, "enum class t_Color : std::uint32_t;\n"));
    CHECK(contains(cpp, "enum class t_Color : std::uint32_t {\n    c_Red,\n    c_Green,\n};"));
    CHECK(contains(cpp, "t_Color::c_Green"));
    // 値を持つケースのある enum は、ケースごとの struct の variant
    CHECK(contains(cpp, "struct t_Expr {\n    struct c_Num {\n        std::int32_t f0;\n    };\n"));
    // 自分自身を含む値は箱に入れる
    CHECK(contains(
        cpp, "        ::kirsch::rt::Box<t_Expr> f0;\n        ::kirsch::rt::Box<t_Expr> f1;\n"));
    CHECK(
        contains(cpp, "    struct c_Zero {};\n    std::variant<c_Num, c_Add, c_Zero> value;\n};"));
    CHECK(contains(
        cpp,
        "t_Expr{t_Expr::c_Add{::kirsch::rt::Box<t_Expr>{t_Expr{t_Expr::c_Num{std::int32_t{1}}}}, "
        "::kirsch::rt::Box<t_Expr>{t_Expr{t_Expr::c_Zero{}}}}}"));
}

TEST_CASE("codegen: i32 main returns the exit code", "[codegen]") {
    const std::string cpp = generate_plain("int main() { return 3; }");
    CHECK(contains(cpp, "int main() {\n    return ks::f_main();\n}"));
}

TEST_CASE("codegen: no entry point when disabled", "[codegen]") {
    const std::string cpp = generate_plain("int f() { return 1; }", false);
    CHECK_FALSE(contains(cpp, "int main()"));
}

TEST_CASE("codegen: names that clash with C++ keywords are prefixed", "[codegen]") {
    const std::string cpp = generate_plain(R"(
int template(int new) { return new; }
void main() { int delete = template(1); }
)");
    CHECK(contains(cpp, "std::int32_t f_template("));
    CHECK(contains(cpp, "const std::int32_t v0_new"));
    CHECK(contains(cpp, "std::int32_t v0_delete = ks::f_template(std::int32_t{1});"));
}

TEST_CASE("codegen: shadowed variables get distinct names", "[codegen]") {
    const std::string cpp = generate_plain(R"(
void main() {
    int x = 1;
    {
        int x = 2;
        println(x);
    }
    println(x);
}
)");
    CHECK(contains(cpp, "std::int32_t v0_x = std::int32_t{1};"));
    CHECK(contains(cpp, "std::int32_t v1_x = std::int32_t{2};"));
    CHECK(contains(cpp, "::kirsch::rt::println(v1_x);"));
    CHECK(contains(cpp, "::kirsch::rt::println(v0_x);"));
}

TEST_CASE("codegen: integer literals carry their type", "[codegen]") {
    const std::string cpp = generate_plain(R"(
void main() {
    i8 a = -128;
    u8 b = 255;
    i64 c = -9223372036854775808;
    i64 d = 3000000000;
    u64 e = 18446744073709551615;
    u32 f = 4294967295;
    bool g = true;
}
)");
    CHECK(contains(cpp, "std::int8_t v0_a = std::int8_t{-128};"));
    CHECK(contains(cpp, "std::uint8_t v1_b = std::uint8_t{255};"));
    CHECK(contains(cpp, "std::int64_t v2_c = std::int64_t{-9223372036854775807LL - 1};"));
    CHECK(contains(cpp, "std::int64_t v3_d = std::int64_t{3000000000LL};"));
    CHECK(contains(cpp, "std::uint64_t v4_e = std::uint64_t{18446744073709551615ULL};"));
    CHECK(contains(cpp, "std::uint32_t v5_f = std::uint32_t{4294967295ULL};"));
    CHECK(contains(cpp, "bool v6_g = true;"));
}

TEST_CASE("codegen: string literals are escaped", "[codegen]") {
    const std::string cpp = generate_plain(R"(void main() { println("a\"b\\c\n\td\0é"); })");
    // é は UTF-8 で 2 バイト（0xC3 0xA9）
    CHECK(contains(cpp, R"(std::string_view{"a\"b\\c\012\011d\000\303\251", 11})"));
}

TEST_CASE("codegen: operators", "[codegen]") {
    const std::string cpp = generate_plain(R"(
void main() {
    int a = 1;
    int b = 2;
    bool c = a < b && !(a == b) || false;
    int d = -a + ~b * (a << 3) % b;
    a += b;
    a <<= 2;
    a++;
    --b;
}
)");
    CHECK(contains(cpp, "bool v2_c = (((v0_a < v1_b) && (!(v0_a == v1_b))) || false);"));
    CHECK(contains(cpp, "std::int32_t v3_d = ::kirsch::rt::add(::kirsch::rt::neg(v0_a), "
                        "::kirsch::rt::rem(::kirsch::rt::mul(::kirsch::rt::bit_not(v1_b), "
                        "::kirsch::rt::shl(v0_a, std::int32_t{3})), v1_b));"));
    CHECK(contains(cpp, "(v0_a = ::kirsch::rt::add(v0_a, v1_b));"));
    CHECK(contains(cpp, "(v0_a = ::kirsch::rt::shl(v0_a, std::int32_t{2}));"));
    CHECK(contains(cpp, "::kirsch::rt::post_inc(v0_a);"));
    CHECK(contains(cpp, "::kirsch::rt::pre_dec(v1_b);"));
}

TEST_CASE("codegen: expression statements discard values explicitly", "[codegen]") {
    const std::string cpp = generate_plain("void main() { int a = 1; a + 1; a == 1; }");
    CHECK(contains(cpp, "static_cast<void>(::kirsch::rt::add(v0_a, std::int32_t{1}));"));
    CHECK(contains(cpp, "static_cast<void>((v0_a == std::int32_t{1}));"));
}

TEST_CASE("codegen: control flow", "[codegen]") {
    const std::string cpp = generate_plain(R"(
void main() {
    int x;
    if (true) {
        x = 1;
    } else if (false) {
        x = 2;
    } else {
        x = 3;
    }
    while (x < 10) {
        x++;
        if (x == 5) { continue; }
        if (x == 7) { break; }
    }
    for (int i = 0; i < 3; i++) { }
    for (;;) { break; }
}
)");
    CHECK(contains(cpp, "std::int32_t v0_x{};"));
    CHECK(contains(cpp, "    if (true) {\n"
                        "        (v0_x = std::int32_t{1});\n"
                        "    } else if (false) {\n"
                        "        (v0_x = std::int32_t{2});\n"
                        "    } else {\n"
                        "        (v0_x = std::int32_t{3});\n"
                        "    }\n"));
    CHECK(contains(cpp, "while (v0_x < std::int32_t{10}) {"));
    CHECK(contains(cpp, "continue;"));
    CHECK(contains(cpp, "break;"));
    // for の初期化部はループを囲むブロックに置かれる
    CHECK(contains(cpp, "    {\n"
                        "        [[maybe_unused]] std::int32_t v1_i = std::int32_t{0};\n"
                        "        for (; v1_i < std::int32_t{3}; ::kirsch::rt::post_inc(v1_i)) {\n"
                        "        }\n"
                        "    }\n"));
    CHECK(contains(cpp, "for (;;) {"));
}

TEST_CASE("codegen: non-void functions get an unreachable marker when needed", "[codegen]") {
    const std::string cpp = generate_plain(R"(
int f(bool c) {
    if (c) { return 1; } else { return 2; }
}
int g() { return 1; }
void main() { }
)");
    CHECK(contains(cpp,
                   "        return std::int32_t{2};\n    }\n    ::kirsch::rt::unreachable();\n}"));
    CHECK(contains(cpp, "std::int32_t f_g() {\n    return std::int32_t{1};\n}"));
}

TEST_CASE("codegen: evaluation order is kept only where it matters", "[codegen]") {
    const std::string cpp = generate_plain(R"(
int f(int x) { println(x); return x; }
void main() {
    int n = 3;
    int a = n * f(n - 1);
    int b = f(1) + f(2);
    int c = f(f(1));
    int d = (n = 5) + n;
    int e = n * 2 + n * 3;
    println(f(1) - f(2));
}
)");
    // 片方だけが関数を呼ぶ・読むだけ → そのまま
    CHECK(contains(cpp, "std::int32_t v1_a = ::kirsch::rt::mul(v0_n, "
                        "ks::f_f(::kirsch::rt::sub(v0_n, std::int32_t{1})));"));
    CHECK(contains(cpp, "std::int32_t v3_c = ks::f_f(ks::f_f(std::int32_t{1}));"));
    CHECK(contains(cpp, "std::int32_t v5_e = ::kirsch::rt::add(::kirsch::rt::mul(v0_n, "
                        "std::int32_t{2}), ::kirsch::rt::mul(v0_n, std::int32_t{3}));"));
    // 両辺が関数を呼ぶ・片方が書き換えてもう片方が読む → 左辺を先に評価する
    CHECK(contains(cpp, "std::int32_t v2_b = [&] { const auto lhs = ks::f_f(std::int32_t{1}); "
                        "return ::kirsch::rt::add(lhs, ks::f_f(std::int32_t{2})); }();"));
    CHECK(contains(cpp, "std::int32_t v4_d = [&] { const auto lhs = (v0_n = std::int32_t{5}); "
                        "return ::kirsch::rt::add(lhs, v0_n); }();"));
}

TEST_CASE("codegen: call arguments are evaluated left to right", "[codegen]") {
    const std::string cpp = generate_plain(R"(
int f(int x) { println(x); return x; }
int g(int a, int b) { return a - b; }
void main() {
    int n = 1;
    println(g(n, 2));
    println(g(f(1), f(2)));
}
)");
    CHECK(contains(cpp, "ks::f_g(v0_n, std::int32_t{2})"));
    CHECK(contains(cpp, "[&] { auto a0 = ks::f_f(std::int32_t{1}); "
                        "auto a1 = ks::f_f(std::int32_t{2}); "
                        "return ks::f_g(std::move(a0), std::move(a1)); }()"));
}

TEST_CASE("codegen: #line directives point at the .kirsch lines", "[codegen]") {
    const std::string cpp = generate(R"(int f() {
    return 1;
}

void main() {
    int x = f();
    println(x);
}
)");
    CHECK(contains(cpp, "#line 1 \"test.kirsch\"\nstd::int32_t f_f() {\n"
                        "#line 2 \"test.kirsch\"\n    return std::int32_t{1};\n"));
    CHECK(contains(cpp, "#line 5 \"test.kirsch\"\nvoid f_main() {\n"));
    CHECK(contains(cpp, "#line 6 \"test.kirsch\"\n    [[maybe_unused]] std::int32_t v0_x"));
    CHECK(contains(cpp, "#line 7 \"test.kirsch\"\n    ::kirsch::rt::println(v0_x);"));
}

// ---------------------------------------------------------------------------
// 生成したコードを実際にコンパイル・実行する
// ---------------------------------------------------------------------------

TEST_CASE("codegen run: FizzBuzz and Fibonacci", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(
int fib(int n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

void main() {
    for (int i = 1; i <= 15; i++) {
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
    println(fib(20));
}
)");
    CHECK(r.exit_code == 0);
    CHECK(r.out ==
          "1\n2\nFizz\n4\nBuzz\nFizz\n7\n8\nFizz\nBuzz\n11\nFizz\n13\n14\nFizzBuzz\n6765\n");
}

TEST_CASE("codegen run: evaluation order is left to right", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(
int f(int x) { println(x); return x; }
int g(int a, int b, int c) { return a * 100 + b * 10 + c; }
void main() {
    println(f(1) - f(2));
    println(g(f(3), f(4), f(5)));
    int n = 1;
    println((n = 5) + n);
    n = 1;
    n += (n = 10);
    println(n);
}
)");
    CHECK(r.exit_code == 0);
    CHECK(r.out == "1\n2\n-1\n3\n4\n5\n345\n10\n11\n");
}

TEST_CASE("codegen run: small integer types keep their type", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(
void main() {
    u8 a = 200;
    u8 b = 55;
    println(a + b);
    i8 c = -128;
    println(c / 2);
    u8 d = ~a;
    println(d);
    i16 e = -1;
    println(e >> 3);
    u64 big = 18446744073709551615;
    println(big);
    i64 small = -9223372036854775808;
    println(small);
}
)");
    CHECK(r.exit_code == 0);
    CHECK(r.out == "255\n-64\n55\n-1\n18446744073709551615\n-9223372036854775808\n");
}

TEST_CASE("codegen run: loops with break and continue", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(
void main() {
    int sum = 0;
    for (int i = 0; i < 10; i++) {
        if (i % 2 == 0) { continue; }
        if (i > 7) { break; }
        sum += i;
    }
    println(sum);
    int n = 0;
    while (true) {
        n++;
        if (n == 4) { break; }
    }
    println(n);
}
)");
    CHECK(r.exit_code == 0);
    CHECK(r.out == "16\n4\n");
}

TEST_CASE("codegen run: i32 main sets the exit code", "[codegen][run]") {
    const RunResult r = compile_and_run("int main() { println(\"bye\"); return 7; }");
    CHECK(r.exit_code == 7);
    CHECK(r.out == "bye\n");
}

TEST_CASE("codegen run: overflow panics at the .kirsch line", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(void main() {
    int x = 2147483647;
    println("before");
    x = x + 1;
    println("after");
}
)");
    CHECK(r.exit_code == 101);
    CHECK(r.out == "before\n");
    CHECK(contains(r.err, "panic: 整数の加算でオーバーフローした\n  --> test.kirsch:4\n"));
}

TEST_CASE("codegen run: overflow wraps in release builds", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(void main() {
    int x = 2147483647;
    x++;
    println(x);
}
)",
                                        true);
    CHECK(r.exit_code == 0);
    CHECK(r.out == "-2147483648\n");
}

TEST_CASE("codegen run: division by zero panics", "[codegen][run]") {
    const RunResult r = compile_and_run(R"(int zero() { return 0; }
void main() {
    println(1 / zero());
}
)");
    CHECK(r.exit_code == 101);
    CHECK(contains(r.err, "panic: 0 で割った\n  --> test.kirsch:3\n"));
}

TEST_CASE("codegen: 最後の使用では値を移す", "[codegen][last-use]") {
    const std::string cpp = generate_plain(R"(
List<string> with(List<string> xs, string x) {
    List<string> out = xs;
    out.push(x);
    return out;
}
void main() {
    List<string> a = [];
    a = with(a, "x");
    List<string> b = a;
    a.push("y");
}
)");
    // 移すとコピーが減る型の引数は const にしない
    CHECK(contains(cpp, "f_with([[maybe_unused]] ::kirsch::rt::List<::kirsch::rt::String> v0_xs, "
                        "[[maybe_unused]] ::kirsch::rt::String v1_x) {"));
    CHECK(contains(cpp, "v2_out = std::move(v0_xs);"));
    CHECK(contains(cpp, "v2_out.push(std::move(v1_x));"));
    CHECK(contains(cpp, "(v0_a = ks::f_with(std::move(v0_a), "));
    // 後で使う変数はコピーする
    CHECK(contains(cpp, "v1_b = v0_a;"));
}

// ---------------------------------------------------------------------------
// モジュールごとのファイル（generate_cpp_files）
// ---------------------------------------------------------------------------

namespace {

struct ModuleSource {
    std::vector<std::string> path;
    std::string text;
};

// 複数のモジュールを解析して、モジュールごとの .hpp / .cpp を生成する。先頭が入口のモジュール。
std::vector<codegen::CppFile> generate_files(const std::vector<ModuleSource>& sources) {
    SourceManager sm;
    ast::Arena arena;
    DiagnosticEngine diags;
    std::deque<ast::File> files;
    std::vector<sema::ModuleInput> modules;
    for (const ModuleSource& source : sources) {
        std::string name = "main";
        if (!source.path.empty()) {
            name = source.path.back();
        }
        const auto id = sm.add_file(name + ".kirsch", source.text);
        REQUIRE(id.has_value());
        files.push_back(kirsch::parser::parse_file(sm.file(*id), arena, diags));
        modules.push_back({.file = &files.back(), .path = source.path, .imports = {}});
    }
    const sema::Analysis analysis = sema::analyze(modules, diags);
    std::string rendered;
    for (const auto& d : diags.diagnostics()) {
        rendered += kirsch::diag::render(d, sm);
    }
    INFO(rendered);
    REQUIRE_FALSE(diags.has_errors());
    const kir::Module module = kir::lower(analysis);
    return codegen::generate_cpp_files(module, sm);
}

// generate_files の結果を 1 つずつ（.cpp ごとに）コンパイルしてリンクし、実行する。
RunResult compile_and_run_files(const std::vector<codegen::CppFile>& files) {
    const std::filesystem::path dir = temp_dir();
    std::vector<std::string> objects;
    for (const codegen::CppFile& file : files) {
        const std::filesystem::path path = dir / file.path;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out{path, std::ios::binary};
        out << file.content;
    }
    for (const codegen::CppFile& file : files) {
        const std::filesystem::path path = dir / file.path;
        if (path.extension() != ".cpp") {
            continue;
        }
        std::filesystem::path object = path;
        object.replace_extension(".o");
        const RunResult compiled = run_process({
            KIRSCH_TEST_CXX,
            "-std=c++23",
            "-fno-exceptions",
            "-Wall",
            "-Wextra",
            "-Wpedantic",
            "-Wconversion",
            "-Wsign-conversion",
            "-Werror",
            "-I",
            KIRSCH_RT_INCLUDE_DIR,
            "-I",
            dir.string(),
            "-c",
            path.string(),
            "-o",
            object.string(),
        });
        INFO(file.path);
        INFO(file.content);
        INFO(compiled.err);
        REQUIRE(compiled.exit_code == 0);
        objects.push_back(object.string());
    }
    const std::filesystem::path binary = dir / "main";
    std::vector<std::string> link{KIRSCH_TEST_CXX};
    link.insert(link.end(), objects.begin(), objects.end());
    link.emplace_back("-o");
    link.emplace_back(binary.string());
    const RunResult linked = run_process(link);
    INFO(linked.err);
    REQUIRE(linked.exit_code == 0);
    RunResult result = run_process({binary.string()});
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    return result;
}

const codegen::CppFile& find_file(const std::vector<codegen::CppFile>& files,
                                  std::string_view path) {
    const auto it = std::ranges::find(files, path, &codegen::CppFile::path);
    REQUIRE(it != files.end());
    return *it;
}

} // namespace

TEST_CASE("codegen files: モジュールごとに .hpp と .cpp を作る", "[codegen][files]") {
    const auto files = generate_files({
        {
            .path = {},
            .text = R"(
import geometry.vec;
void main() {
    println(vec.dot(vec.Vec2{1, 2}, vec.Vec2{3, 4}));
}
)",
        },
        {
            .path = {"geometry", "vec"},
            .text = R"(
public struct Vec2 { int x; int y; }
public int dot(Vec2 a, Vec2 b) => a.x * b.x + a.y * b.y;
public T first<T>(List<T> xs) => xs[0];
)",
        },
    });
    REQUIRE(files.size() == 4);
    CHECK(files.at(0).path == "main.hpp");
    CHECK(files.at(1).path == "main.cpp");
    CHECK(files.at(2).path == "geometry/vec.hpp");
    CHECK(files.at(3).path == "geometry/vec.cpp");

    const std::string& main_hpp = find_file(files, "main.hpp").content;
    CHECK(contains(main_hpp, "#pragma once"));
    CHECK(contains(main_hpp, "#include \"geometry/vec.hpp\""));
    CHECK_FALSE(contains(main_hpp, "Vec2"));
    const std::string& main_cpp = find_file(files, "main.cpp").content;
    CHECK(contains(main_cpp, "#include \"main.hpp\""));
    CHECK(contains(main_cpp, "int main("));

    const std::string& vec_hpp = find_file(files, "geometry/vec.hpp").content;
    CHECK(contains(vec_hpp, "struct t_8geometry3vec_Vec2 {"));
    // テンプレートの定義はヘッダに、ほかの関数の定義はソースに置く
    CHECK(contains(vec_hpp, "f_8geometry3vec_first("));
    CHECK(contains(vec_hpp, "std::int32_t f_8geometry3vec_dot(t_8geometry3vec_Vec2 v0_a, "
                            "t_8geometry3vec_Vec2 v1_b);"));
    const std::string& vec_cpp = find_file(files, "geometry/vec.cpp").content;
    CHECK(contains(vec_cpp, "#include \"geometry/vec.hpp\""));
    CHECK(contains(vec_cpp, "f_8geometry3vec_dot("));
    CHECK_FALSE(contains(vec_cpp, "f_8geometry3vec_first("));
    CHECK_FALSE(contains(vec_cpp, "int main("));
}

TEST_CASE("codegen files run: 分けたファイルをコンパイルして実行する", "[codegen][files][run]") {
    const auto files = generate_files({
        {
            .path = {},
            .text = R"(
import shapes.base;
import shapes.stack { Stack };
import util;

void main() {
    Stack<base.Shape> s = Stack<base.Shape>{[]};
    s.push(base.Circle(2.0));
    s.push(base.Rect{2.0, 3.0});
    while (!s.is_empty()) {
        if (base.Shape top = s.pop()) {
            println("{top.name()} {top.area()}");
        }
    }
    println(util.second<int>(1, 42));
    util.Counter c = util.Counter();
    c.bump();
    c.bump();
    println(c.n);
    println(util.Counter.created);
    println(base.Kind.Round == base.kind_of(true));
}
)",
        },
        {
            .path = {"shapes", "base"},
            .text = R"(
public interface Shape {
    double area() const;
    string name() const;
};

public class Circle : Shape {
    public double r;
    public Circle(double r) {
        this.r = r;
    }
    public double area() const => 3.0 * r * r;
    public string name() const => "circle";
};

public struct Rect : Shape {
    double w;
    double h;
    double area() const => w * h;
    string name() const => "rect";
};

public enum Kind { Round, Square }

public Kind kind_of(bool round) {
    if (round) {
        return Kind.Round;
    }
    return Kind.Square;
}
)",
        },
        {
            .path = {"shapes", "stack"},
            .text = R"(
public struct Stack<T> {
    List<T> items;
    void push(T value) {
        items.push(value);
    }
    T? pop() {
        if (items.len == 0) {
            return null;
        }
        return items.pop();
    }
    bool is_empty() const => items.len == 0;
}
)",
        },
        {
            .path = {"util"},
            .text = R"(
public T second<T>(T a, T b) => b;

public class Counter {
    public static int created = 0;
    public int n = 0;
    public Counter() {
        created++;
    }
    public void bump() {
        n++;
    }
}
)",
        },
    });
    const RunResult result = compile_and_run_files(files);
    INFO(result.err);
    CHECK(result.exit_code == 0);
    CHECK(result.out == "rect 6.0\ncircle 12.0\n42\n2\n1\ntrue\n");
}
