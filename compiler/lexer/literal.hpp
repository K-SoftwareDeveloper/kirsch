#pragma once

// リテラルのトークンの綴りから値を取り出す。
//
// 字句解析の段階で書き方の検査は済ませてあるので、ここの関数は
// 対応する種類のトークン（TokenKind::IntegerLiteral など）の綴りを渡される前提で動く。
// それ以外の文字列を渡したときの動作は決めていない（assert で止まることがある）。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace kirsch::lexer {

// 数値リテラルの末尾に付ける型（`10u8` の `u8`）。
enum class NumericSuffix : std::uint8_t {
    None,
    I8,
    I16,
    I32,
    I64,
    ISize,
    U8,
    U16,
    U32,
    U64,
    USize,
    F32,
    F64,
};

// "u8" などのサフィックスの綴りから。サフィックスでなければ nullopt（"" は None）。
// `int` などの別名はサフィックスに使えない。
[[nodiscard]] std::optional<NumericSuffix> parse_numeric_suffix(std::string_view text);

[[nodiscard]] std::string_view numeric_suffix_spelling(NumericSuffix suffix);

[[nodiscard]] bool is_float_suffix(NumericSuffix suffix);

struct IntegerLiteralValue {
    std::uint64_t value = 0;
    // F32 / F64 のこともある（`10f32` は浮動小数の値を表す整数リテラル）。
    NumericSuffix suffix = NumericSuffix::None;
};

struct FloatLiteralValue {
    double value = 0.0;
    // None / F32 / F64 のどれか。
    NumericSuffix suffix = NumericSuffix::None;
};

// TokenKind::IntegerLiteral の綴りから。
[[nodiscard]] IntegerLiteralValue decode_integer_literal(std::string_view text);

// TokenKind::FloatLiteral の綴りから。
[[nodiscard]] FloatLiteralValue decode_float_literal(std::string_view text);

// TokenKind::StringLiteral の綴り（前後の `"` を含む）から、エスケープを解いた中身（UTF-8）。
[[nodiscard]] std::string decode_string_literal(std::string_view text);

// TokenKind::CharLiteral の綴り（前後の `'` を含む）から、文字の Unicode スカラ値。
[[nodiscard]] char32_t decode_char_literal(std::string_view text);

} // namespace kirsch::lexer
