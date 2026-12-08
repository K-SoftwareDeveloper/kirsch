#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "lexer/literal.hpp"
#include "lexer/token.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_tostring.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using kirsch::diag::Code;
using kirsch::diag::DiagnosticEngine;
using kirsch::lexer::decode_float_literal;
using kirsch::lexer::decode_integer_literal;
using kirsch::lexer::decode_string_literal;
using kirsch::lexer::NumericSuffix;
using kirsch::lexer::Token;
using kirsch::lexer::TokenKind;
using kirsch::source::SourceManager;

// 失敗したときに TokenKind を読める形で表示する
template <>
struct Catch::StringMaker<TokenKind> {
    static std::string convert(TokenKind kind) {
        return std::string{kirsch::lexer::token_kind_description(kind)};
    }
};

template <>
struct Catch::StringMaker<Code> {
    static std::string convert(Code code) { return std::string{kirsch::diag::code_id(code)}; }
};

namespace {

// text を字句解析した結果。tokens の最後の Eof は取り除いてある。
struct Lexed {
    SourceManager sm;
    DiagnosticEngine diags;
    std::vector<Token> tokens;
    std::string_view text;

    [[nodiscard]] std::vector<TokenKind> kinds() const {
        std::vector<TokenKind> result;
        result.reserve(tokens.size());
        for (const auto& t : tokens) {
            result.push_back(t.kind);
        }
        return result;
    }

    [[nodiscard]] std::vector<std::string_view> spellings() const {
        std::vector<std::string_view> result;
        result.reserve(tokens.size());
        for (const auto& t : tokens) {
            result.push_back(text.substr(t.span.begin, t.span.size()));
        }
        return result;
    }

    [[nodiscard]] std::vector<Code> codes() const {
        std::vector<Code> result;
        result.reserve(diags.diagnostics().size());
        for (const auto& d : diags.diagnostics()) {
            result.push_back(d.code);
        }
        return result;
    }
};

// SourceManager を持つので、コピーせず unique_ptr で返す
std::unique_ptr<Lexed> lex(std::string text) {
    auto result = std::make_unique<Lexed>();
    const auto id = result->sm.add_file("test.ks", std::move(text));
    REQUIRE(id.has_value());
    const auto& file = result->sm.file(*id);
    result->text = file.text();
    result->tokens = kirsch::lexer::tokenize(file, result->diags);
    REQUIRE(!result->tokens.empty());
    REQUIRE(result->tokens.back().is(TokenKind::Eof));
    CHECK(result->tokens.back().span.begin == file.size());
    result->tokens.pop_back();
    return result;
}

// 1 つのトークンになり、エラーが出ないこと
Token lex_single(std::string text, TokenKind expected) {
    const auto l = lex(text);
    INFO(text);
    CHECK(l->codes().empty());
    REQUIRE(l->tokens.size() == 1);
    CHECK(l->tokens.at(0).kind == expected);
    CHECK(l->spellings().at(0) == text);
    return l->tokens.at(0);
}

// エラー code が 1 つだけ出て、全体が Error トークン 1 つになること
void expect_single_error(std::string text, Code code) {
    const auto l = lex(text);
    INFO(text);
    CHECK(l->codes() == std::vector{code});
    REQUIRE(l->tokens.size() == 1);
    CHECK(l->tokens.at(0).kind == TokenKind::Error);
    CHECK(l->spellings().at(0) == text);
}

} // namespace

// ---------------------------------------------------------------------------
// 全体
// ---------------------------------------------------------------------------

TEST_CASE("空のファイルは Eof だけ", "[lexer]") {
    const auto l = lex("");
    CHECK(l->tokens.empty());
    CHECK(l->diags.diagnostics().empty());
}

TEST_CASE("Eof の後も Eof を返し続ける", "[lexer]") {
    SourceManager sm;
    DiagnosticEngine diags;
    const auto id = sm.add_file("t.ks", "x");
    REQUIRE(id.has_value());
    kirsch::lexer::Lexer lexer{sm.file(*id), diags};
    CHECK(lexer.next().is(TokenKind::Identifier));
    CHECK(lexer.next().is(TokenKind::Eof));
    CHECK(lexer.next().is(TokenKind::Eof));
}

TEST_CASE("小さなプログラム", "[lexer]") {
    const auto l = lex("int fib(int n) {\n"
                       "    if (n < 2) { return n; }\n"
                       "    return fib(n - 1) + fib(n - 2);\n"
                       "}\n");
    CHECK(l->diags.diagnostics().empty());
    using enum TokenKind;
    CHECK(l->kinds() == std::vector{
                            Identifier,     Identifier,     LParen,    Identifier,     Identifier,
                            RParen,         LBrace,         KwIf,      LParen,         Identifier,
                            Less,           IntegerLiteral, RParen,    LBrace,         KwReturn,
                            Identifier,     Semicolon,      RBrace,    KwReturn,       Identifier,
                            LParen,         Identifier,     Minus,     IntegerLiteral, RParen,
                            Plus,           Identifier,     LParen,    Identifier,     Minus,
                            IntegerLiteral, RParen,         Semicolon, RBrace,
                        });
}

TEST_CASE("トークンの範囲はバイトオフセット", "[lexer]") {
    const auto l = lex("  ab  \"あ\" 12");
    REQUIRE(l->tokens.size() == 3);
    CHECK(l->tokens.at(0).span.begin == 2);
    CHECK(l->tokens.at(0).span.end == 4);
    // "あ" は 3 バイト
    CHECK(l->tokens.at(1).span.begin == 6);
    CHECK(l->tokens.at(1).span.end == 11);
    CHECK(l->tokens.at(2).span.begin == 12);
    CHECK(l->tokens.at(2).span.end == 14);
}

// ---------------------------------------------------------------------------
// 識別子・予約語
// ---------------------------------------------------------------------------

TEST_CASE("識別子", "[lexer]") {
    for (const char* text : {
             "x",
             "_",
             "_foo",
             "Foo123",
             "snake_case",
             "i32",
             "int",
             "bool",
             "println",
             "r",
             "r2",
             "autos",
             "If",
         }) {
        lex_single(text, TokenKind::Identifier);
    }
}

TEST_CASE("予約語", "[lexer]") {
    lex_single("auto", TokenKind::KwAuto);
    lex_single("while", TokenKind::KwWhile);
    lex_single("true", TokenKind::KwTrue);
    lex_single("false", TokenKind::KwFalse);
    lex_single("return", TokenKind::KwReturn);
    lex_single("fn", TokenKind::KwFn);
    lex_single("escaping", TokenKind::KwEscaping);
}

TEST_CASE("すべての予約語が綴りから引ける", "[lexer]") {
    const std::vector<std::string_view> spellings{
        "auto",   "break",    "case",   "class",    "const",     "continue", "default",
        "defer",  "else",     "enum",   "escaping", "extern",    "false",    "fn",
        "for",    "if",       "import", "in",       "interface", "match",    "module",
        "null",   "override", "panic",  "private",  "protected", "public",   "ref",
        "return", "self",     "shared", "static",   "struct",    "super",    "this",
        "true",   "unique",   "unsafe", "virtual",  "weak",      "while",
    };
    for (const auto s : spellings) {
        INFO(s);
        const auto kind = kirsch::lexer::keyword_kind(s).value_or(TokenKind::Error);
        CHECK(kirsch::lexer::is_keyword(kind));
        CHECK(kirsch::lexer::token_kind_spelling(kind) == s);
    }
    CHECK_FALSE(kirsch::lexer::keyword_kind("int").has_value());
    CHECK_FALSE(kirsch::lexer::keyword_kind("While").has_value());
    CHECK_FALSE(kirsch::lexer::is_keyword(TokenKind::Identifier));
    CHECK_FALSE(kirsch::lexer::is_keyword(TokenKind::Plus));
}

TEST_CASE("トークンの種類の説明", "[lexer]") {
    CHECK(kirsch::lexer::token_kind_description(TokenKind::KwWhile) == "`while`");
    CHECK(kirsch::lexer::token_kind_description(TokenKind::GreaterGreaterEqual) == "`>>=`");
    CHECK(kirsch::lexer::token_kind_description(TokenKind::Identifier) == "識別子");
    CHECK(kirsch::lexer::token_kind_description(TokenKind::Eof) == "ファイルの終わり");
    CHECK(kirsch::lexer::token_kind_spelling(TokenKind::Identifier).empty());
}

// ---------------------------------------------------------------------------
// 数値リテラル
// ---------------------------------------------------------------------------

TEST_CASE("整数リテラル", "[lexer][number]") {
    const auto check = [](const std::string& text, std::uint64_t value,
                          NumericSuffix suffix = NumericSuffix::None) {
        lex_single(text, TokenKind::IntegerLiteral);
        const auto v = decode_integer_literal(text);
        INFO(text);
        CHECK(v.value == value);
        CHECK(v.suffix == suffix);
    };
    check("0", 0);
    check("42", 42);
    check("1_000_000", 1'000'000);
    check("0xFF", 255);
    check("0Xff", 255);
    check("0xDEAD_BEEF", 0xDEADBEEF);
    check("0b1010", 10);
    check("0B1111_0000", 0xF0);
    check("18446744073709551615", UINT64_MAX);
    check("0xFFFF_FFFF_FFFF_FFFF", UINT64_MAX);
    check("10u8", 10, NumericSuffix::U8);
    check("10i64", 10, NumericSuffix::I64);
    check("10usize", 10, NumericSuffix::USize);
    check("0xFFu8", 255, NumericSuffix::U8);
    check("0b1i32", 1, NumericSuffix::I32);
    // 整数の綴りに浮動小数の型を付けたもの
    check("10f32", 10, NumericSuffix::F32);
    check("0f64", 0, NumericSuffix::F64);
    // 16 進数では f は数字
    check("0x1f32", 0x1F32);
}

TEST_CASE("浮動小数リテラル", "[lexer][number]") {
    const auto check = [](const std::string& text, double value,
                          NumericSuffix suffix = NumericSuffix::None) {
        lex_single(text, TokenKind::FloatLiteral);
        const auto v = decode_float_literal(text);
        INFO(text);
        CHECK(v.value == value);
        CHECK(v.suffix == suffix);
    };
    check("3.14", 3.14);
    check("0.5", 0.5);
    check("1e-9", 1e-9);
    check("1E9", 1e9);
    check("2.5e+3", 2.5e3);
    check("1_000.000_1", 1000.0001);
    check("2.0f32", 2.0, NumericSuffix::F32);
    check("1e3f64", 1e3, NumericSuffix::F64);
}

TEST_CASE("小数点に見えて小数点でない `.`", "[lexer][number]") {
    using enum TokenKind;
    {
        const auto l = lex("0..10");
        CHECK(l->kinds() == std::vector{IntegerLiteral, DotDot, IntegerLiteral});
    }

    {
        const auto l = lex("1.foo");
        CHECK(l->kinds() == std::vector{IntegerLiteral, Dot, Identifier});
    }
    {
        const auto l = lex("1.");
        CHECK(l->kinds() == std::vector{IntegerLiteral, Dot});
    }
    {
        const auto l = lex("1.5.2");
        CHECK(l->kinds() == std::vector{FloatLiteral, Dot, IntegerLiteral});
    }
    CHECK(lex("1.foo")->diags.diagnostics().empty());
}

TEST_CASE("数値リテラルの誤り", "[lexer][number]") {
    expect_single_error("0x", Code::InvalidNumber);
    expect_single_error("0b", Code::InvalidNumber);
    expect_single_error("0x_", Code::InvalidNumber);
    expect_single_error("0b102", Code::InvalidNumber);
    expect_single_error("1_", Code::InvalidNumber);
    expect_single_error("1__0", Code::InvalidNumber);
    expect_single_error("0x_FF", Code::InvalidNumber);
    expect_single_error("1_u8", Code::InvalidNumber);
    expect_single_error("1.5e_3", Code::InvalidNumber);
    expect_single_error("1.5_", Code::InvalidNumber);
    expect_single_error("007", Code::InvalidNumber);
    expect_single_error("00.5", Code::InvalidNumber);
    expect_single_error("1e", Code::InvalidNumber);
    expect_single_error("1.5e", Code::InvalidNumber);
    expect_single_error("1ex", Code::InvalidNumber);
}

TEST_CASE("型サフィックスの誤り", "[lexer][number]") {
    expect_single_error("10abc", Code::InvalidNumericSuffix);
    expect_single_error("10int", Code::InvalidNumericSuffix);
    expect_single_error("10u", Code::InvalidNumericSuffix);
    expect_single_error("10u128", Code::InvalidNumericSuffix);
    expect_single_error("1.5i32", Code::InvalidNumericSuffix);
    expect_single_error("1e3u8", Code::InvalidNumericSuffix);
    expect_single_error("0b1f32", Code::InvalidNumericSuffix);
    expect_single_error("0xFFg", Code::InvalidNumericSuffix);
}

TEST_CASE("大きすぎる数値リテラル", "[lexer][number]") {
    expect_single_error("18446744073709551616", Code::NumberTooLarge);
    expect_single_error("99999999999999999999999", Code::NumberTooLarge);
    expect_single_error("0x1_0000_0000_0000_0000", Code::NumberTooLarge);
    expect_single_error("0b1" + std::string(64, '0'), Code::NumberTooLarge);
    expect_single_error("1e999", Code::NumberTooLarge);
    lex_single("0b1" + std::string(63, '0'), TokenKind::IntegerLiteral);
}

// ---------------------------------------------------------------------------
// 文字列リテラル
// ---------------------------------------------------------------------------

TEST_CASE("文字列リテラル", "[lexer][string]") {
    const auto check = [](const std::string& text, std::string_view value) {
        lex_single(text, TokenKind::StringLiteral);
        INFO(text);
        CHECK(decode_string_literal(text) == value);
    };
    check(R"("")", "");
    check(R"("hello")", "hello");
    check(R"("こんにちは")", "こんにちは");
    check(R"("a\nb\tc\rd")", "a\nb\tc\rd");
    check(R"("\\ \" \'")", R"(\ " ')");
    check(R"("\{x\}")", "{x}");
    check(R"("a\0b")", std::string_view{"a\0b", 3});
    check(R"("\u{41}")", "A");
    check(R"("\u{3042}")", "あ");
    check(R"("\u{1F600}")", "\xF0\x9F\x98\x80");
    check(R"("\u{10FFFF}")", "\xF4\x8F\xBF\xBF");
    check(R"("// not a comment")", "// not a comment");
}

TEST_CASE("文字列が閉じていない", "[lexer][string]") {
    {
        const auto l = lex("\"abc");
        CHECK(l->codes() == std::vector{Code::UnterminatedString});
        CHECK(l->kinds() == std::vector{TokenKind::Error});
    }
    {
        // 行末で止まり、次の行は普通に読む
        const auto l = lex("\"abc\nx");
        CHECK(l->codes() == std::vector{Code::UnterminatedString});
        CHECK(l->kinds() == std::vector{TokenKind::Error, TokenKind::Identifier});
        CHECK(l->spellings().at(0) == "\"abc");
    }
    {
        const auto l = lex("\"abc\r\nx");
        CHECK(l->kinds() == std::vector{TokenKind::Error, TokenKind::Identifier});
        CHECK(l->spellings().at(0) == "\"abc");
    }
    {
        // 最後の `\"` は閉じの引用符ではない
        const auto l = lex(R"("abc\")");
        CHECK(l->codes() == std::vector{Code::UnterminatedString});
    }
}

TEST_CASE("正しくないエスケープ", "[lexer][string]") {
    expect_single_error(R"("\q")", Code::InvalidEscape);
    expect_single_error(R"("\あ")", Code::InvalidEscape);
    expect_single_error(R"("\x41")", Code::InvalidEscape);
    expect_single_error(R"("\u41")", Code::InvalidEscape);
    expect_single_error(R"("\u{}")", Code::InvalidEscape);
    expect_single_error(R"("\u{1234567}")", Code::InvalidEscape);
    expect_single_error(R"("\u{41")", Code::InvalidEscape);
    expect_single_error(R"("\u{D800}")", Code::InvalidEscape);
    expect_single_error(R"("\u{110000}")", Code::InvalidEscape);

    // 1 つの文字列に複数あれば、それぞれ報告する
    const auto l = lex(R"("\q\w" x)");
    CHECK(l->codes() == std::vector{Code::InvalidEscape, Code::InvalidEscape});
    CHECK(l->kinds() == std::vector{TokenKind::Error, TokenKind::Identifier});
}

TEST_CASE("文字列補間のトークン", "[lexer][string]") {
    using enum TokenKind;
    {
        const auto l = lex(R"("a{x}b{f(y):.2}c")");
        CHECK(l->codes().empty());
        CHECK(l->kinds() == std::vector{StringHead, Identifier, StringMiddle, Identifier, LParen,
                                        Identifier, RParen, FormatSpec, StringTail});
    }

    {
        // 補間の中の括弧・文字列リテラル
        const auto l = lex(R"("{V{}.x} {"{n}"} {a[0]}" + 1)");
        CHECK(l->codes().empty());
        CHECK(l->kinds() == std::vector{StringHead, Identifier, LBrace, RBrace, Dot, Identifier,
                                        StringMiddle, StringHead, Identifier, StringTail,
                                        StringMiddle, Identifier, LBracket, IntegerLiteral,
                                        RBracket, StringTail, Plus, IntegerLiteral});
    }
    expect_single_error(R"("}")", Code::UnsupportedLiteral);
    CHECK(lex(R"("{x)")->codes() == std::vector{Code::UnterminatedString});
    CHECK(lex(R"("{x:.2" + 1)")->codes() == std::vector{Code::InvalidFormatSpec});
}

TEST_CASE("raw 文字列と複数行の文字列", "[lexer][string]") {
    using enum TokenKind;
    const auto l = lex("r\"C:\\path\\{x}\" \"\"\"\nline1\n  \"q\"\n\"\"\" r\"\"\"a\"\"\"");
    CHECK(l->codes().empty());
    CHECK(l->kinds() == std::vector{StringLiteral, StringLiteral, StringLiteral});
    expect_single_error("\"\"\"abc", Code::UnterminatedString);
    expect_single_error("\"abc", Code::UnterminatedString);
}

TEST_CASE("複数行の文字列のインデントを取り除く", "[lexer][string]") {
    using kirsch::lexer::strip_multiline_indent;
    using Bodies = std::vector<std::string_view>;
    using Result = std::vector<std::string>;
    CHECK(strip_multiline_indent(Bodies{"\n    a\n      b\n    "}) == Result{"a\n  b"});
    CHECK(strip_multiline_indent(Bodies{"one line"}) == Result{"one line"});
    CHECK(strip_multiline_indent(Bodies{"\r\n  a\r\n  "}) == Result{"a"});
    // 補間で区切られた部分: 補間の後ろは行の続きなのでインデントを取らない
    CHECK(strip_multiline_indent(Bodies{"\n  x = ", "  !\n  y\n  "}) == Result{"x = ", "  !\ny"});
    CHECK(strip_multiline_indent(Bodies{"\n    "}) == Result{""});
}

TEST_CASE("文字リテラル", "[lexer][char]") {
    using enum TokenKind;
    for (const std::string_view text :
         {"'a'", R"('\'')", R"('\n')", "'あ'", R"('\u{1F600}')", "'{'"}) {
        INFO(text);
        const auto l = lex(std::string{text});
        CHECK(l->codes().empty());
        CHECK(l->kinds() == std::vector{CharLiteral});
    }
    CHECK(kirsch::lexer::decode_char_literal("'a'") == U'a');
    CHECK(kirsch::lexer::decode_char_literal(R"('\'')") == U'\'');
    CHECK(kirsch::lexer::decode_char_literal(R"('\n')") == U'\n');
    CHECK(kirsch::lexer::decode_char_literal("'あ'") == U'あ');
    CHECK(kirsch::lexer::decode_char_literal("'é'") == U'é');
    CHECK(kirsch::lexer::decode_char_literal(R"('\u{1F600}')") == U'\U0001F600');

    expect_single_error("''", Code::InvalidCharLiteral);
    expect_single_error("'ab'", Code::InvalidCharLiteral);
    expect_single_error("'a", Code::UnterminatedString);
    expect_single_error(R"('\q')", Code::InvalidEscape);
}

// ---------------------------------------------------------------------------
// 記号
// ---------------------------------------------------------------------------

TEST_CASE("すべての記号", "[lexer]") {
    using enum TokenKind;
    const std::vector<std::pair<std::string_view, TokenKind>> cases{
        {"(", LParen},
        {")", RParen},
        {"{", LBrace},
        {"}", RBrace},
        {"[", LBracket},
        {"]", RBracket},
        {";", Semicolon},
        {",", Comma},
        {":", Colon},
        {"::", ColonColon},
        {".", Dot},
        {"..", DotDot},
        {"?", Question},
        {"?.", QuestionDot},
        {"??", QuestionQuestion},
        {"=>", FatArrow},
        {"->", Arrow},
        {"=", Equal},
        {"==", EqualEqual},
        {"!", Bang},
        {"!=", BangEqual},
        {"<", Less},
        {"<=", LessEqual},
        {"<<", LessLess},
        {"<<=", LessLessEqual},
        {">", Greater},
        {">=", GreaterEqual},
        {">>", GreaterGreater},
        {">>=", GreaterGreaterEqual},
        {"+", Plus},
        {"+=", PlusEqual},
        {"++", PlusPlus},
        {"-", Minus},
        {"-=", MinusEqual},
        {"--", MinusMinus},
        {"*", Star},
        {"*=", StarEqual},
        {"/", Slash},
        {"/=", SlashEqual},
        {"%", Percent},
        {"%=", PercentEqual},
        {"&", Amp},
        {"&=", AmpEqual},
        {"&&", AmpAmp},
        {"|", Pipe},
        {"|=", PipeEqual},
        {"||", PipePipe},
        {"^", Caret},
        {"^=", CaretEqual},
        {"~", Tilde},
    };
    for (const auto& [text, kind] : cases) {
        lex_single(std::string{text}, kind);
        CHECK(kirsch::lexer::token_kind_spelling(kind) == text);
    }
}

TEST_CASE("記号は最長一致で切り出す", "[lexer]") {
    using enum TokenKind;
    CHECK(lex("a+++b")->kinds() == std::vector{Identifier, PlusPlus, Plus, Identifier});
    CHECK(lex("x>>=1")->kinds() == std::vector{Identifier, GreaterGreaterEqual, IntegerLiteral});
    CHECK(lex("List<List<int>>")->kinds() ==
          std::vector{Identifier, Less, Identifier, Less, Identifier, GreaterGreater});
    CHECK(lex("a?.b??c")->kinds() ==
          std::vector{Identifier, QuestionDot, Identifier, QuestionQuestion, Identifier});
    CHECK(lex("...")->kinds() == std::vector{DotDot, Dot});
    CHECK(lex("a=-1")->kinds() == std::vector{Identifier, Equal, Minus, IntegerLiteral});
    CHECK(lex("a = = b")->kinds() == std::vector{Identifier, Equal, Equal, Identifier});
}

// ---------------------------------------------------------------------------
// コメントと空白
// ---------------------------------------------------------------------------

TEST_CASE("コメントは読み飛ばす", "[lexer][comment]") {
    using enum TokenKind;
    CHECK(lex("a // comment\nb")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a /// doc comment\nb")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a // no newline at end")->kinds() == std::vector{Identifier});
    CHECK(lex("a /* block */ b")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a /* multi\nline */ b")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a/**/b")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a /* /* nested */ still comment */ b")->kinds() ==
          std::vector{Identifier, Identifier});
    CHECK(lex("a /* // */ b")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a // /* \nb")->kinds() == std::vector{Identifier, Identifier});
    CHECK(lex("a / b")->kinds() == std::vector{Identifier, Slash, Identifier});
    CHECK(lex("// 日本語のコメント\n")->kinds().empty());
    CHECK(lex(" \t\r\n ")->kinds().empty());
}

TEST_CASE("ブロックコメントが閉じていない", "[lexer][comment]") {
    {
        const auto l = lex("a /* abc");
        CHECK(l->codes() == std::vector{Code::UnterminatedBlockComment});
        CHECK(l->kinds() == std::vector{TokenKind::Identifier});
        const auto* label = l->diags.diagnostics().at(0).primary_label();
        REQUIRE(label != nullptr);
        CHECK(label->span.begin == 2);
        CHECK(label->span.end == 4);
    }
    {
        const auto l = lex("/* /* inner */");
        CHECK(l->codes() == std::vector{Code::UnterminatedBlockComment});
        // 入れ子についての補足が付く
        CHECK(l->diags.diagnostics().at(0).children.size() == 1);
    }
}

// ---------------------------------------------------------------------------
// 使えない文字
// ---------------------------------------------------------------------------

TEST_CASE("使えない文字", "[lexer]") {
    {
        const auto l = lex("a $ b");
        CHECK(l->codes() == std::vector{Code::UnexpectedCharacter});
        CHECK(l->kinds() ==
              std::vector{TokenKind::Identifier, TokenKind::Error, TokenKind::Identifier});
        CHECK_THAT(l->diags.diagnostics().at(0).message, ContainsSubstring("`$`"));
    }
    {
        // 続けて現れた使えない文字は 1 つのエラーにまとめる
        const auto l = lex("int 変数名 = 1;");
        CHECK(l->codes() == std::vector{Code::UnexpectedCharacter});
        CHECK(l->spellings().at(1) == "変数名");
        using enum TokenKind;
        CHECK(l->kinds() == std::vector{Identifier, Error, Equal, IntegerLiteral, Semicolon});
    }
    {
        // 全角スペースには直し方を出す
        const auto l = lex("a\u3000b");
        CHECK(l->codes() == std::vector{Code::UnexpectedCharacter});
        REQUIRE(l->diags.diagnostics().at(0).children.size() == 1);
        CHECK_THAT(l->diags.diagnostics().at(0).children.at(0).text,
                   ContainsSubstring("全角スペース"));
    }
    {
        // 制御文字はメッセージにそのまま書かない
        const auto l = lex(std::string{"a\x01"});
        CHECK(l->codes() == std::vector{Code::UnexpectedCharacter});
        CHECK_THAT(l->diags.diagnostics().at(0).message, ContainsSubstring("U+0001"));
    }
    {
        const auto l = lex("@ # ` \\");
        CHECK(l->codes().size() == 4);
    }
}

TEST_CASE("エラーの後も読み続けて複数のエラーを報告する", "[lexer]") {
    const auto l = lex("int x = 0b2 + \"\\q\" + 10abc $\nint y = 1;");
    CHECK(l->codes() == std::vector{Code::InvalidNumber, Code::InvalidEscape,
                                    Code::InvalidNumericSuffix, Code::UnexpectedCharacter});
    using enum TokenKind;
    CHECK(l->kinds() == std::vector{Identifier, Identifier, Equal, Error, Plus, Error, Plus, Error,
                                    Error, Identifier, Identifier, Equal, IntegerLiteral,
                                    Semicolon});
}
