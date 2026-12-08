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
#include <vector>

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

// 文字列リテラルの書き方。
struct StringDelimiters {
    // raw 文字列 `r"..."`（エスケープも補間もない）なら true。
    bool raw = false;
    // 複数行の文字列 `"""..."""` なら true。
    bool multiline = false;
};

// 文字列リテラルの最初のトークン（StringLiteral か StringHead）の綴りから、書き方。
[[nodiscard]] StringDelimiters string_delimiters(std::string_view first);

// 文字列リテラルのトークン（StringLiteral / StringHead / StringMiddle / StringTail）の綴りから、
// 区切り（`r`、引用符、補間の `{` `}`）を除いた中身。エスケープは解かない。
[[nodiscard]] std::string_view string_body(std::string_view text, StringDelimiters d);

// 中身のエスケープを解く（raw ならそのまま）。正しくないエスケープ（字句解析で報告済み）は
// 読み飛ばす。
[[nodiscard]] std::string decode_string_body(std::string_view body, bool raw);

// 複数行の文字列の中身（補間で区切られた部分の並び。エスケープは解く前）から、
//   - 開きの `"""` の直後の改行
//   - 閉じの `"""` が行の先頭（空白だけの後ろ）にあれば、その直前の改行と空白
// を除き、閉じの `"""` の前の空白と同じだけのインデントを各行の先頭から取り除く。
// 改行は `\n` にそろえる。
[[nodiscard]] std::vector<std::string>
strip_multiline_indent(const std::vector<std::string_view>& bodies);

// TokenKind::CharLiteral の綴り（前後の `'` を含む）から、文字の Unicode スカラ値。
[[nodiscard]] char32_t decode_char_literal(std::string_view text);

} // namespace kirsch::lexer
