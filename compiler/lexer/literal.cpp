#include "lexer/literal.hpp"

#include "lexer/char_class.hpp"

#include <kirsch/parse_float.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <system_error>
#include <utility>
#include <vector>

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
    const auto result = kirsch::rt::detail::from_chars_double(
        cleaned.data(), cleaned.data() + cleaned.size(), value);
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

StringDelimiters string_delimiters(std::string_view first) {
    StringDelimiters d;
    if (first.starts_with('r')) {
        d.raw = true;
        first.remove_prefix(1);
    }
    d.multiline = first.starts_with(R"(""")");
    return d;
}

std::string_view string_body(std::string_view text, StringDelimiters d) {
    const std::size_t quotes = d.multiline ? 3 : 1;
    if (text.starts_with('}')) {
        text.remove_prefix(1);
    } else {
        if (d.raw) {
            text.remove_prefix(1);
        }
        text.remove_prefix(std::min(quotes, text.size()));
    }
    if (text.ends_with('{')) {
        text.remove_suffix(1);
    } else {
        text.remove_suffix(std::min(quotes, text.size()));
    }
    return text;
}

std::string decode_string_body(std::string_view body, bool raw) {
    if (raw) {
        return std::string{body};
    }
    return decode_escaped(body);
}

namespace {

// 改行（`\n` か `\r\n`）なら、そのバイト数。改行でなければ 0。
std::size_t newline_length(std::string_view text, std::size_t i) {
    if (i < text.size() && text.at(i) == '\n') {
        return 1;
    }
    if (i + 1 < text.size() && text.at(i) == '\r' && text.at(i + 1) == '\n') {
        return 2;
    }
    return 0;
}

bool is_indent_char(char c) {
    return c == ' ' || c == '\t';
}

} // namespace

std::vector<std::string> strip_multiline_indent(const std::vector<std::string_view>& bodies) {
    std::vector<std::string> result(bodies.begin(), bodies.end());
    if (result.empty()) {
        return result;
    }
    // 開きの `"""` の直後の改行は中身に含めない
    if (const std::size_t n = newline_length(result.front(), 0); n > 0) {
        result.front().erase(0, n);
    }
    // 閉じの `"""` の行が空白だけなら、その空白がインデント。直前の改行とともに取り除く
    std::string indent;
    std::string& last = result.back();
    std::size_t line_start = last.size();
    while (line_start > 0 && is_indent_char(last.at(line_start - 1))) {
        --line_start;
    }
    const bool closing_on_own_line =
        (line_start > 0 && last.at(line_start - 1) == '\n') ||
        (result.size() == 1 && line_start == 0 && bodies.front().starts_with('\n'));
    if (closing_on_own_line) {
        indent = last.substr(line_start);
        std::size_t cut = line_start;
        if (cut > 0 && last.at(cut - 1) == '\n') {
            --cut;
            if (cut > 0 && last.at(cut - 1) == '\r') {
                --cut;
            }
        }
        last.erase(cut);
    }
    // 各行の先頭から、インデントと同じだけの空白を取り除く。改行は `\n` にそろえる
    bool at_line_start = true;
    for (std::string& body : result) {
        std::string out;
        out.reserve(body.size());
        std::size_t i = 0;
        while (i < body.size()) {
            if (at_line_start) {
                std::size_t k = 0;
                while (k < indent.size() && i + k < body.size() && body.at(i + k) == indent.at(k)) {
                    ++k;
                }
                i += k;
                at_line_start = false;
                continue;
            }
            if (const std::size_t n = newline_length(body, i); n > 0) {
                out.push_back('\n');
                i += n;
                at_line_start = true;
                continue;
            }
            out.push_back(body.at(i));
            ++i;
        }
        body = std::move(out);
        // 補間の後ろは同じ行の続き
        at_line_start = false;
    }
    return result;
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
    // 正しくないエスケープ（字句解析で報告済み）は読み飛ばす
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
        if (i + 1 >= body.size()) {
            break;
        }
        const char escaped = body.at(i + 1);
        if (escaped == 'u') {
            // \u{1F600}
            const std::size_t close = body.find('}', i);
            if (i + 2 >= body.size() || body.at(i + 2) != '{' || close == std::string_view::npos) {
                i += 2;
                continue;
            }
            char32_t cp = 0;
            bool ok = close > i + 3 && close - (i + 3) <= 6;
            for (std::size_t j = i + 3; j < close && ok; ++j) {
                ok = is_hex_digit(body.at(j));
                cp = (cp * 16) + static_cast<char32_t>(digit_value(body.at(j)));
            }
            if (ok && cp <= 0x10FFFF && (cp < 0xD800 || cp > 0xDFFF)) {
                append_utf8(out, cp);
            }
            i = close + 1;
            continue;
        }
        if (const auto value = simple_escape_value(escaped)) {
            out.push_back(*value);
        }
        i += 2;
    }
    return out;
}

} // namespace

} // namespace kirsch::lexer
