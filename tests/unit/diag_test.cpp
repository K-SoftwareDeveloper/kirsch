#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
#include "diag/render.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

using Catch::Matchers::ContainsSubstring;
using kirsch::diag::Code;
using kirsch::diag::Diagnostic;
using kirsch::diag::DiagnosticEngine;
using kirsch::diag::display_width;
using kirsch::diag::render;
using kirsch::diag::RenderOptions;
using kirsch::diag::Severity;
using kirsch::diag::SubMessage;
using kirsch::source::FileId;
using kirsch::source::LoadError;
using kirsch::source::SourceManager;
using kirsch::source::Span;

namespace {

FileId add(SourceManager& sm, const char* path, const char* text) {
    const auto id = sm.add_file(path, text);
    REQUIRE(id.has_value());
    return *id;
}

// text の中で needle が最初に現れる位置から length バイト（省略すると needle 全体）の範囲。
Span find(const SourceManager& sm, FileId file, std::string_view needle,
          std::size_t length = std::string_view::npos) {
    const std::size_t pos = sm.file(file).text().find(needle);
    REQUIRE(pos != std::string_view::npos);
    return {
        .file = file,
        .begin = static_cast<std::uint32_t>(pos),
        .end = static_cast<std::uint32_t>(pos + std::min(length, needle.size())),
    };
}

Span at(FileId file, std::uint32_t begin, std::uint32_t end) {
    return {.file = file, .begin = begin, .end = end};
}

} // namespace

// ---------------------------------------------------------------------------
// エラーコード
// ---------------------------------------------------------------------------

TEST_CASE("エラーコードは E か W に 4 桁の数字が続き、重複しない", "[diag]") {
    std::set<std::string_view> seen;
    for (const auto& info : kirsch::diag::all_codes()) {
        INFO(info.id);
        REQUIRE(info.id.size() == 5);
        CHECK((info.id.front() == 'E' || info.id.front() == 'W'));
        for (const char c : info.id.substr(1)) {
            CHECK(std::isdigit(static_cast<unsigned char>(c)) != 0);
        }
        CHECK_FALSE(info.summary.empty());
        CHECK(seen.insert(info.id).second);
        CHECK(&kirsch::diag::code_info(info.code) == &info);
    }
    CHECK(kirsch::diag::code_id(Code::CannotReadFile) == "E0001");
    CHECK(kirsch::diag::code_id(Code::InvalidUtf8) == "E0002");
}

// ---------------------------------------------------------------------------
// Diagnostic / DiagnosticEngine
// ---------------------------------------------------------------------------

TEST_CASE("診断を続けて組み立てる", "[diag]") {
    const Span a = at(FileId{0}, 1, 2);
    const Span b = at(FileId{0}, 3, 4);

    const Diagnostic d = Diagnostic::warning(Code::InvalidUtf8, "msg")
                             .secondary(b, "second")
                             .primary(a, "first")
                             .note("n")
                             .help("h");
    CHECK(d.severity == Severity::Warning);
    CHECK(d.code == Code::InvalidUtf8);
    CHECK(d.message == "msg");
    REQUIRE(d.labels.size() == 2);
    CHECK_FALSE(d.labels.at(0).primary);
    REQUIRE(d.primary_label() != nullptr);
    CHECK(d.primary_label()->span == a);
    CHECK(d.primary_label()->message == "first");
    REQUIRE(d.children.size() == 2);
    CHECK(d.children.at(0).kind == SubMessage::Kind::Note);
    CHECK(d.children.at(1).kind == SubMessage::Kind::Help);
    CHECK(d.children.at(1).text == "h");

    // 変数に対しても呼べる
    Diagnostic e = Diagnostic::error(Code::CannotReadFile, "x");
    e.primary(a).note("n");
    CHECK(e.labels.size() == 1);
    CHECK(e.labels.at(0).message.empty());
    CHECK(e.children.size() == 1);

    CHECK(Diagnostic::error(Code::CannotReadFile, "x").primary_label() == nullptr);
}

TEST_CASE("DiagnosticEngine はエラーと警告を数える", "[diag]") {
    DiagnosticEngine engine;
    CHECK_FALSE(engine.has_errors());
    engine.report(Diagnostic::warning(Code::InvalidUtf8, "w"));
    CHECK_FALSE(engine.has_errors());
    engine.report(Diagnostic::error(Code::CannotReadFile, "e1"));
    engine.report(Diagnostic::error(Code::CannotReadFile, "e2"));
    CHECK(engine.has_errors());
    CHECK(engine.error_count() == 2);
    CHECK(engine.warning_count() == 1);
    REQUIRE(engine.diagnostics().size() == 3);
    CHECK(engine.diagnostics().at(0).message == "w");
    CHECK(engine.diagnostics().at(2).message == "e2");
}

TEST_CASE("ファイルを読み込めなかったときの診断", "[diag]") {
    SourceManager sm;
    const auto missing = sm.load_file("/nonexistent/kirsch/no_such_file.kirsch");
    REQUIRE_FALSE(missing.has_value());
    const Diagnostic d = kirsch::diag::load_error_diagnostic(missing.error());
    CHECK(d.severity == Severity::Error);
    CHECK(d.code == Code::CannotReadFile);
    CHECK(d.message == missing.error().message);

    const LoadError bad_utf8{.kind = LoadError::Kind::InvalidUtf8, .message = "bad"};
    CHECK(kirsch::diag::load_error_diagnostic(bad_utf8).code == Code::InvalidUtf8);
    const LoadError too_large{.kind = LoadError::Kind::TooLarge, .message = "big"};
    CHECK(kirsch::diag::load_error_diagnostic(too_large).code == Code::CannotReadFile);
}

// ---------------------------------------------------------------------------
// 表示幅
// ---------------------------------------------------------------------------

TEST_CASE("表示幅", "[diag]") {
    CHECK(display_width("") == 0);
    CHECK(display_width("abc") == 3);
    CHECK(display_width("\t") == 4);
    CHECK(display_width("日本語") == 6);
    CHECK(display_width("ｱ") == 1);              // 半角カナ
    CHECK(display_width("Ａ") == 2);             // 全角英字
    CHECK(display_width("한") == 2);             // ハングル
    CHECK(display_width("😀") == 2);             // 絵文字
    CHECK(display_width("e\xCC\x81") == 1);      // e + 結合用アキュート
    CHECK(display_width("か\xE3\x82\x99") == 2); // か + 結合用濁点
    CHECK(display_width("a\x01z") == 3);         // 制御文字は置き換えて 1 マス
}

// ---------------------------------------------------------------------------
// 表示
// ---------------------------------------------------------------------------

TEST_CASE("主ラベル 1 つ", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "main.kirsch", "void main() {\n    i64 b = a;\n}\n");
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "型が一致しない")
                             .primary(find(sm, f, "a;", 1), "i32 の値を入れられない");
    CHECK(render(d, sm) == "error[E0001]: 型が一致しない\n"
                           " --> main.kirsch:2:13\n"
                           "  |\n"
                           "2 |     i64 b = a;\n"
                           "  |             ^ i32 の値を入れられない\n");
}

TEST_CASE("警告と、説明のない下線", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "w.kirsch", "foo();\n");
    const Diagnostic d = Diagnostic::warning(Code::InvalidUtf8, "戻り値を無視している")
                             .primary(find(sm, f, "foo()"));
    CHECK(render(d, sm) == "warning[E0002]: 戻り値を無視している\n"
                           " --> w.kirsch:1:1\n"
                           "  |\n"
                           "1 | foo();\n"
                           "  | ^^^^^\n");
}

TEST_CASE("副ラベル・note・help", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "main.kirsch",
                         "void main() {\n"
                         "    i32 a = 10;\n"
                         "    i64 b = a;\n"
                         "}\n");
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "型が一致しない")
                             .primary(find(sm, f, "a;", 1), "i32 の値を i64 の変数に入れられない")
                             .secondary(find(sm, f, "i32"), "ここで i32 と宣言している")
                             .note("kirsch は暗黙の型変換をしない")
                             .help("i64(a) と書いて明示的に変換する");
    CHECK(render(d, sm) == "error[E0001]: 型が一致しない\n"
                           " --> main.kirsch:3:13\n"
                           "  |\n"
                           "2 |     i32 a = 10;\n"
                           "  |     --- ここで i32 と宣言している\n"
                           "3 |     i64 b = a;\n"
                           "  |             ^ i32 の値を i64 の変数に入れられない\n"
                           "  |\n"
                           "  = note: kirsch は暗黙の型変換をしない\n"
                           "  = help: i64(a) と書いて明示的に変換する\n");
}

TEST_CASE("離れた行の間は 1 行なら見せ、それより多ければ省略する", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "gap.kirsch", "a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\n");
    const auto line = [&](char c) { return find(sm, f, std::string_view{&c, 1}); };
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                             .primary(line('k'), "k")
                             .secondary(line('a'), "a")
                             .secondary(line('c'), "c");
    // 行番号の欄は最も大きい行番号（11）に合わせる
    CHECK(render(d, sm) == "error[E0001]: m\n"
                           "  --> gap.kirsch:11:1\n"
                           "   |\n"
                           " 1 | a\n"
                           "   | - a\n"
                           " 2 | b\n"
                           " 3 | c\n"
                           "   | - c\n"
                           "...\n"
                           "11 | k\n"
                           "   | ^ k\n");
}

TEST_CASE("同じ行の複数のラベル", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "call.kirsch", "    foo(alpha, beta, gamma);\n");

    SECTION("右端の説明は下線の横、残りは下に縦線でつなぐ") {
        const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                                 .secondary(find(sm, f, "alpha"), "1 つ目")
                                 .primary(find(sm, f, "gamma"), "3 つ目")
                                 .secondary(find(sm, f, "beta"), "2 つ目");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> call.kirsch:1:22\n"
                               "  |\n"
                               "1 |     foo(alpha, beta, gamma);\n"
                               "  |         -----  ----  ^^^^^ 3 つ目\n"
                               "  |         |      |\n"
                               "  |         |      2 つ目\n"
                               "  |         1 つ目\n");
    }
    SECTION("重なった範囲は主ラベルの印を優先する") {
        const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                                 .secondary(find(sm, f, "foo(alpha, beta, gamma)"))
                                 .primary(find(sm, f, "beta"), "ここ");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> call.kirsch:1:16\n"
                               "  |\n"
                               "1 |     foo(alpha, beta, gamma);\n"
                               "  |     -----------^^^^-------- ここ\n");
    }
}

TEST_CASE("下線の位置は見た目の幅で合わせる", "[diag]") {
    SourceManager sm;
    SECTION("全角文字") {
        const FileId f = add(sm, "wide.kirsch", "println(\"日本語\", x);\n");
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(find(sm, f, "x"), "ここ");
        // 列（:1:16）はコードポイントで数える
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> wide.kirsch:1:16\n"
                               "  |\n"
                               "1 | println(\"日本語\", x);\n"
                               "  |                   ^ ここ\n");
    }
    SECTION("全角文字そのものに下線を引く") {
        const FileId f = add(sm, "wide.kirsch", "a 日本 b\n");
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(find(sm, f, "日本"));
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> wide.kirsch:1:3\n"
                               "  |\n"
                               "1 | a 日本 b\n"
                               "  |   ^^^^\n");
    }
    SECTION("タブは空白 4 つにする") {
        const FileId f = add(sm, "tab.kirsch", "\tx\t= 1;\n");
        const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m").primary(find(sm, f, "1"));
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> tab.kirsch:1:6\n"
                               "  |\n"
                               "1 |     x    = 1;\n"
                               "  |            ^\n");
    }
}

TEST_CASE("空の範囲", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "semi.kirsch", "i32 x = 1\ni32 y = 2;\n");
    SECTION("行の途中") {
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(at(f, 4, 4), "ここ");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> semi.kirsch:1:5\n"
                               "  |\n"
                               "1 | i32 x = 1\n"
                               "  |     ^ ここ\n");
    }
    SECTION("行末（改行の位置）は最後の文字の次") {
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(at(f, 9, 9), "`;` がない");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> semi.kirsch:1:10\n"
                               "  |\n"
                               "1 | i32 x = 1\n"
                               "  |          ^ `;` がない\n");
    }
    SECTION("ファイルの終わり") {
        const auto end = sm.file(f).size();
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(at(f, end, end), "終わり");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> semi.kirsch:3:1\n"
                               "  |\n"
                               "3 |\n"
                               "  | ^ 終わり\n");
    }
}

TEST_CASE("複数行にまたがる範囲", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "multi.kirsch",
                         "void main() {\n"
                         "    if (x) {\n"
                         "        y();\n"
                         "    }\n"
                         "}\n");
    SECTION("最初と最後の行に下線を引き、説明は最後の行に付ける") {
        const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                                 .primary(find(sm, f, "if (x) {\n        y();\n    }"), "この if");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> multi.kirsch:2:5\n"
                               "  |\n"
                               "2 |     if (x) {\n"
                               "  |     ^^^^^^^^\n"
                               "3 |         y();\n"
                               "4 |     }\n"
                               "  |     ^ この if\n");
    }
    SECTION("改行で終わる範囲は、その改行の行で終わる") {
        const Diagnostic d =
            Diagnostic::error(Code::CannotReadFile, "m").primary(find(sm, f, "y();\n"), "ここ");
        CHECK(render(d, sm) == "error[E0001]: m\n"
                               " --> multi.kirsch:3:9\n"
                               "  |\n"
                               "3 |         y();\n"
                               "  |         ^^^^ ここ\n");
    }
}

TEST_CASE("ラベルのない診断はソースを出さない", "[diag]") {
    const SourceManager sm;
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "ファイルを開けない: a.kirsch")
                             .note("1 行目\n2 行目")
                             .help("パスを確かめる");
    CHECK(render(d, sm) == "error[E0001]: ファイルを開けない: a.kirsch\n"
                           " = note: 1 行目\n"
                           "         2 行目\n"
                           " = help: パスを確かめる\n");
}

TEST_CASE("別のファイルのラベルは ::: で分けて出す", "[diag]") {
    SourceManager sm;
    const FileId lib = add(sm, "lib.kirsch", "i32 f() {}\n");
    const FileId main = add(sm, "main.kirsch", "\n\ni64 x = f();\n");
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                             .secondary(find(sm, lib, "i32"), "ここで宣言")
                             .primary(find(sm, main, "f()"), "ここ");
    CHECK(render(d, sm) == "error[E0001]: m\n"
                           " --> main.kirsch:3:9\n"
                           "  |\n"
                           "3 | i64 x = f();\n"
                           "  |         ^^^ ここ\n"
                           " ::: lib.kirsch:1:1\n"
                           "  |\n"
                           "1 | i32 f() {}\n"
                           "  | --- ここで宣言\n");
}

TEST_CASE("制御文字と双方向テキストの制御文字は置き換えて表示する", "[diag]") {
    SourceManager sm;
    // U+202E (RIGHT-TO-LEFT OVERRIDE) と ESC
    const FileId f = add(sm, "bidi.kirsch", "s = \"\xE2\x80\xAE\x1b[2Jx\";\n");
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m").primary(find(sm, f, "x"));
    CHECK(render(d, sm) == "error[E0001]: m\n"
                           " --> bidi.kirsch:1:11\n"
                           "  |\n"
                           "1 | s = \"\xEF\xBF\xBD\xEF\xBF\xBD[2Jx\";\n"
                           "  |           ^\n");
}

TEST_CASE("色を付ける", "[diag]") {
    SourceManager sm;
    const FileId f = add(sm, "c.kirsch", "x y\n");
    const Diagnostic d = Diagnostic::error(Code::CannotReadFile, "m")
                             .primary(find(sm, f, "x"), "p")
                             .secondary(find(sm, f, "y"), "s")
                             .help("h");
    const std::string colored = render(d, sm, RenderOptions{.color = true});
    CHECK_THAT(colored, ContainsSubstring("\x1b[1;31merror[E0001]\x1b[0m"));
    CHECK_THAT(colored, ContainsSubstring("\x1b[1m: m\x1b[0m"));
    CHECK_THAT(colored, ContainsSubstring("\x1b[1;31m^\x1b[0m"));
    CHECK_THAT(colored, ContainsSubstring("\x1b[1;34m-\x1b[0m"));
    CHECK_THAT(colored, ContainsSubstring("\x1b[1;34m1 |\x1b[0m"));

    const std::string plain = render(d, sm);
    CHECK(plain.find('\x1b') == std::string::npos);
}
