#pragma once

// 字句解析の中で使う、文字の分類（lexer/ の内部用）。
// <cctype> はロケールに左右され、負の char を渡すと未定義動作になるので使わない。

#include <optional>

namespace kirsch::lexer {

constexpr bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

constexpr bool is_hex_digit(char c) {
    return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

constexpr bool is_ascii_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

constexpr bool is_identifier_start(char c) {
    return is_ascii_alpha(c) || c == '_';
}

constexpr bool is_identifier_continue(char c) {
    return is_identifier_start(c) || is_digit(c);
}

// 0-9, a-f, A-F の値。c は is_hex_digit() を満たすこと。
constexpr unsigned digit_value(char c) {
    if (is_digit(c)) {
        return static_cast<unsigned>(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<unsigned>(c - 'a' + 10);
    }
    return static_cast<unsigned>(c - 'A' + 10);
}

// `\n` などの 1 文字のエスケープ（`\` の次の文字 c）が表す文字。`\u{...}` は含まない。
// `\{` `\}` は、文字列補間（M2）で `{` `}` そのものを書くためのもの。
constexpr std::optional<char> simple_escape_value(char c) {
    switch (c) {
        case 'n':
            return '\n';
        case 'r':
            return '\r';
        case 't':
            return '\t';
        case '0':
            return '\0';
        case '\\':
        case '"':
        case '\'':
        case '{':
        case '}':
            return c;
        default:
            return std::nullopt;
    }
}

} // namespace kirsch::lexer
