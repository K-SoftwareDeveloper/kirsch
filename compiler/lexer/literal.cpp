#include "lexer/literal.hpp"

#include "lexer/char_class.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <system_error>
#include <utility>

namespace kirsch::lexer {

namespace {

struct SuffixEntry {
    std::string_view spelling;
    NumericSuffix suffix;
};

constexpr std::array kSuffixes{
    SuffixEntry{.spelling = "i8", .suffix = NumericSuffix::I8},
    SuffixEntry{.spelling = "i16", .suffix = NumericSuffix::I16},
    SuffixEntry{.spelling = "i32", .suffix = NumericSuffix::I32},
    SuffixEntry{.spelling = "i64", .suffix = NumericSuffix::I64},
    SuffixEntry{.spelling = "isize", .suffix = NumericSuffix::ISize},
    SuffixEntry{.spelling = "u8", .suffix = NumericSuffix::U8},
    SuffixEntry{.spelling = "u16", .suffix = NumericSuffix::U16},
    SuffixEntry{.spelling = "u32", .suffix = NumericSuffix::U32},
    SuffixEntry{.spelling = "u64", .suffix = NumericSuffix::U64},
    SuffixEntry{.spelling = "usize", .suffix = NumericSuffix::USize},
    SuffixEntry{.spelling = "f32", .suffix = NumericSuffix::F32},
    SuffixEntry{.spelling = "f64", .suffix = NumericSuffix::F64},
};

// 前提条件の違反（字句解析が検査済みのはずの綴りが正しくない）
[[noreturn]] void precondition_violated() {
    std::abort();
}

// 10 進数のリテラルで、数字の部分に含まれる文字か（i は text の中の位置）。
// サフィックスは e で始まらないので、e は指数として読んでよい。
bool is_decimal_body_char(std::string_view text, std::size_t i) {
    const char c = text.at(i);
    if (is_digit(c) || c == '_' || c == '.' || c == 'e' || c == 'E') {
        return true;
    }
    return (c == '+' || c == '-') && i > 0 && (text.at(i - 1) == 'e' || text.at(i - 1) == 'E');
}

// 数値リテラルを、数字の部分（0x / 0b を含む）とサフィックスに分ける。
// 16 進数では a〜f が数字なので、サフィックスは i か u で始まるものだけ。
std::pair<std::string_view, std::string_view> split_suffix(std::string_view text, unsigned base) {
    std::size_t i = base == 10 ? 0 : 2;
    while (i < text.size()) {
        const char c = text.at(i);
        bool body = false;
        if (base == 16) {
            body = is_hex_digit(c) || c == '_';
        } else if (base == 2) {
            body = is_digit(c) || c == '_';
        } else {
            body = is_decimal_body_char(text, i);
        }
        if (!body) {
            break;
        }
        ++i;
    }
    return {text.substr(0, i), text.substr(i)};
}

NumericSuffix checked_suffix(std::string_view text) {
    const auto suffix = parse_numeric_suffix(text);
    if (!suffix) {
        precondition_violated();
    }
    return *suffix;
}

void append_utf8(std::string& out, char32_t cp) {
    const auto u = static_cast<std::uint32_t>(cp);
    if (u < 0x80U) {
        out.push_back(static_cast<char>(u));
    } else if (u < 0x800U) {
        out.push_back(static_cast<char>(0xC0U | (u >> 6U)));
        out.push_back(static_cast<char>(0x80U | (u & 0x3FU)));
    } else if (u < 0x10000U) {
        out.push_back(static_cast<char>(0xE0U | (u >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((u >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (u & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (u >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((u >> 12U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((u >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (u & 0x3FU)));
    }
}

} // namespace

std::optional<NumericSuffix> parse_numeric_suffix(std::string_view text) {
    if (text.empty()) {
        return NumericSuffix::None;
    }
    for (const auto& entry : kSuffixes) {
        if (entry.spelling == text) {
            return entry.suffix;
        }
    }
    return std::nullopt;
}

std::string_view numeric_suffix_spelling(NumericSuffix suffix) {
    for (const auto& entry : kSuffixes) {
        if (entry.suffix == suffix) {
            return entry.spelling;
        }
    }
    return {};
}

bool is_float_suffix(NumericSuffix suffix) {
    return suffix == NumericSuffix::F32 || suffix == NumericSuffix::F64;
}

IntegerLiteralValue decode_integer_literal(std::string_view text) {
    unsigned base = 10;
    if (text.starts_with("0x") || text.starts_with("0X")) {
        base = 16;
    } else if (text.starts_with("0b") || text.starts_with("0B")) {
        base = 2;
    }
    const auto [body, suffix_text] = split_suffix(text, base);

    std::uint64_t value = 0;
    for (const char c : body.substr(base == 10 ? 0 : 2)) {
        if (c != '_') {
            value = (value * base) + digit_value(c);
        }
    }
    return {.value = value, .suffix = checked_suffix(suffix_text)};
}

FloatLiteralValue decode_float_literal(std::string_view text) {
    const auto [body, suffix_text] = split_suffix(text, 10);

    std::string cleaned;
    cleaned.reserve(body.size());
    for (const char c : body) {
        if (c != '_') {
            cleaned.push_back(c);
        }
    }
    double value = 0.0;
    const auto result = std::from_chars(cleaned.data(), cleaned.data() + cleaned.size(), value);
    if (result.ec != std::errc{}) {
        precondition_violated();
    }
    return {.value = value, .suffix = checked_suffix(suffix_text)};
}

namespace {

// 引用符の内側の、エスケープを解いた中身（UTF-8）。
std::string decode_escaped(std::string_view body);

} // namespace

std::string decode_string_literal(std::string_view text) {
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') {
        precondition_violated();
    }
    return decode_escaped(text.substr(1, text.size() - 2));
}

char32_t decode_char_literal(std::string_view text) {
    if (text.size() < 3 || text.front() != '\'' || text.back() != '\'') {
        precondition_violated();
    }
    const std::string bytes = decode_escaped(text.substr(1, text.size() - 2));
    // 字句解析で 1 文字だけと確かめてあるので、先頭の 1 文字を UTF-8 として読む
    const auto byte = [&](std::size_t i) {
        return static_cast<char32_t>(static_cast<unsigned char>(bytes.at(i)));
    };
    const char32_t b0 = byte(0);
    if (b0 < 0x80) {
        return b0;
    }
    if (b0 < 0xE0) {
        return ((b0 & 0x1FU) << 6U) | (byte(1) & 0x3FU);
    }
    if (b0 < 0xF0) {
        return ((b0 & 0x0FU) << 12U) | ((byte(1) & 0x3FU) << 6U) | (byte(2) & 0x3FU);
    }
    return ((b0 & 0x07U) << 18U) | ((byte(1) & 0x3FU) << 12U) | ((byte(2) & 0x3FU) << 6U) |
           (byte(3) & 0x3FU);
}

namespace {

std::string decode_escaped(std::string_view body) {

    std::string out;
    out.reserve(body.size());
    std::size_t i = 0;
    while (i < body.size()) {
        const char c = body.at(i);
        if (c != '\\') {
            out.push_back(c);
            ++i;
            continue;
        }
        const char escaped = body.at(i + 1);
        if (escaped == 'u') {
            // \u{1F600}
            i += 3;
            char32_t cp = 0;
            while (body.at(i) != '}') {
                cp = (cp * 16) + static_cast<char32_t>(digit_value(body.at(i)));
                ++i;
            }
            append_utf8(out, cp);
            ++i;
            continue;
        }
        const auto value = simple_escape_value(escaped);
        if (!value) {
            precondition_violated();
        }
        out.push_back(*value);
        i += 2;
    }
    return out;
}

} // namespace

} // namespace kirsch::lexer
