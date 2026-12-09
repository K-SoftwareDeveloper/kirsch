#include "snapshot/expectation.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::snapshot {

namespace {

constexpr std::string_view kExpectPrefix = "expect:";
constexpr std::string_view kExpectErrorPrefix = "expect-error:";
constexpr std::string_view kExpectWarningPrefix = "expect-warning:";

bool is_blank(char c) {
    return c == ' ' || c == '\t';
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (is_blank(s.front()) || s.front() == '\r')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (is_blank(s.back()) || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

bool is_word_char(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

// `text` の中に `word` が単語として（前後が英数字・'_' でない位置に）現れるか。
// E0123 を探すとき E01234 に一致しないようにする。
bool contains_word(std::string_view text, std::string_view word) {
    std::size_t pos = text.find(word);
    while (pos != std::string_view::npos) {
        const bool starts = pos == 0 || !is_word_char(text.at(pos - 1));
        const std::size_t end = pos + word.size();
        const bool ends = end == text.size() || !is_word_char(text.at(end));
        if (starts && ends) {
            return true;
        }
        pos = text.find(word, pos + 1);
    }
    return false;
}

// `//` の後ろが指示の書き損じらしいか。次のどちらかなら書き損じとみなす。
//   - `expect` で始まる語の直後にコロンがある（`expect-eror:`, `expects:` など）
//   - 語が `expect` か `expect-error` ちょうどで、コロンがない（`expect 42` など）
// `// expected value ...` のような普通のコメントは書き損じとみなさない。
bool is_misspelled_directive(std::string_view rest) {
    if (!rest.starts_with("expect")) {
        return false;
    }
    const std::size_t word_end =
        std::min(rest.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-"),
                 rest.size());
    const std::string_view word = rest.substr(0, word_end);
    const std::string_view after = rest.substr(word_end);
    if (after.starts_with(':')) {
        return true;
    }
    return (word == "expect" || word == "expect-error" || word == "expect-warning") &&
           (after.empty() || is_blank(after.front()));
}

enum class DirectiveKind : std::uint8_t { Expect, ExpectError, ExpectWarning };

struct Directive {
    DirectiveKind kind;
    std::string value;
};

// 1行から指示を探す。指示がなければ nullopt、書き方が誤っていればエラーを返す。
std::expected<std::optional<Directive>, std::string> parse_line(std::string_view line) {
    std::size_t pos = line.find("//");
    while (pos != std::string_view::npos) {
        std::string_view rest = line.substr(pos + 2);
        while (!rest.empty() && is_blank(rest.front())) {
            rest.remove_prefix(1);
        }

        const bool is_error = rest.starts_with(kExpectErrorPrefix);
        if (is_error || rest.starts_with(kExpectWarningPrefix)) {
            const std::string_view prefix = is_error ? kExpectErrorPrefix : kExpectWarningPrefix;
            const std::string_view code = trim(rest.substr(prefix.size()));
            if (code.empty()) {
                return std::unexpected{std::format("{} のあとにコードがない", prefix)};
            }
            if (std::ranges::any_of(code, is_blank)) {
                return std::unexpected{
                    std::format("{} に書けるコードは1行に1つだけ（\"{}\"）", prefix, code)};
            }
            return Directive{
                .kind = is_error ? DirectiveKind::ExpectError : DirectiveKind::ExpectWarning,
                .value = std::string{code},
            };
        }

        if (rest.starts_with(kExpectPrefix)) {
            // コロンの直後の空白1つは区切りとして読み飛ばす。それ以降の先頭の空白は
            // 出力の一部として残す（字下げされた出力を書けるように）。
            std::string_view text = rest.substr(kExpectPrefix.size());
            if (!text.empty() && text.front() == ' ') {
                text.remove_prefix(1);
            }
            while (!text.empty() && (is_blank(text.back()) || text.back() == '\r')) {
                text.remove_suffix(1);
            }
            return Directive{.kind = DirectiveKind::Expect, .value = std::string{text}};
        }

        // `// expect 42` や `// expect-eror: ...` のような書き損じを見逃さない
        if (is_misspelled_directive(rest)) {
            return std::unexpected{std::format("未知の指示 \"{}\"（使えるのは \"// expect:\"、"
                                               "\"// expect-error:\"、\"// expect-warning:\"）",
                                               trim(rest))};
        }

        pos = line.find("//", pos + 2);
    }
    return std::nullopt;
}

std::string format_lines(const std::vector<std::string>& lines) {
    if (lines.empty()) {
        return "    （出力なし）\n";
    }
    std::string result;
    std::size_t number = 0;
    for (const std::string& line : lines) {
        result += std::format("    {:>3} | {}\n", ++number, line);
    }
    return result;
}

std::string indent(std::string_view text) {
    if (trim(text).empty()) {
        return "    （出力なし）\n";
    }
    std::string result;
    for (const std::string& line : split_lines(text)) {
        result += "    ";
        result += line;
        result += '\n';
    }
    return result;
}

} // namespace

std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> lines;
    while (!text.empty()) {
        const std::size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        lines.emplace_back(line);
        if (newline == std::string_view::npos) {
            break;
        }
        text.remove_prefix(newline + 1);
    }
    return lines;
}

std::expected<Expectations, std::string> parse_expectations(std::string_view source) {
    Expectations result;
    std::size_t line_number = 0;
    for (const std::string& line : split_lines(source)) {
        ++line_number;
        auto directive = parse_line(line);
        if (!directive) {
            return std::unexpected{std::format("{} 行目: {}", line_number, directive.error())};
        }
        if (!directive->has_value()) {
            continue;
        }
        Directive& d = **directive;
        switch (d.kind) {
            case DirectiveKind::Expect:
                result.output.push_back(std::move(d.value));
                break;
            case DirectiveKind::ExpectError:
                result.error_codes.push_back(std::move(d.value));
                break;
            case DirectiveKind::ExpectWarning:
                result.warning_codes.push_back(std::move(d.value));
                break;
        }
    }

    if (!result.output.empty() && !result.error_codes.empty()) {
        return std::unexpected{
            std::string{"\"// expect:\" と \"// expect-error:\" は同じファイルに混ぜられない"}};
    }
    if (result.output.empty() && result.error_codes.empty() && result.warning_codes.empty()) {
        return std::unexpected{
            std::string{"期待値がない（\"// expect:\" か \"// expect-error:\" を1つ以上書く）"}};
    }
    return result;
}

namespace {

// codes のうち、標準エラー出力に現れないもの。
std::vector<std::string_view> missing_codes(const std::vector<std::string>& codes,
                                            std::string_view err) {
    std::vector<std::string_view> missing;
    for (const std::string& code : codes) {
        if (!contains_word(err, code)) {
            missing.emplace_back(code);
        }
    }
    return missing;
}

std::string join_codes(const std::vector<std::string_view>& codes) {
    std::string list;
    for (const std::string_view code : codes) {
        list += list.empty() ? "" : ", ";
        list += code;
    }
    return list;
}

} // namespace

std::expected<void, std::string> check(const Expectations& expected, const RunResult& actual) {
    if (const auto missing = missing_codes(expected.warning_codes, actual.err); !missing.empty()) {
        return std::unexpected{std::format(
            "期待した警告が標準エラー出力にない: {}\n標準エラー出力（終了コード {}）:\n{}",
            join_codes(missing), actual.exit_code, indent(actual.err))};
    }
    if (!expected.error_codes.empty()) {
        if (actual.exit_code == 0) {
            return std::unexpected{
                std::format("コンパイルエラーを期待したが、成功した（終了コード 0）\n標準出力:\n{}",
                            indent(actual.out))};
        }
        if (const auto missing = missing_codes(expected.error_codes, actual.err);
            !missing.empty()) {
            return std::unexpected{std::format(
                "期待したエラーが標準エラー出力にない: {}\n標準エラー出力（終了コード {}）:\n{}",
                join_codes(missing), actual.exit_code, indent(actual.err))};
        }
        return {};
    }

    if (actual.exit_code != 0) {
        return std::unexpected{
            std::format("終了コードが 0 でない: {}\n標準エラー出力:\n{}標準出力:\n{}",
                        actual.exit_code, indent(actual.err), indent(actual.out))};
    }

    const std::vector<std::string> lines = split_lines(actual.out);
    if (lines == expected.output) {
        return {};
    }

    const auto [exp_it, act_it] = std::ranges::mismatch(expected.output, lines);
    const auto first_diff = static_cast<std::size_t>(exp_it - expected.output.begin()) + 1;
    return std::unexpected{std::format(
        "標準出力が期待値と違う（最初の違いは {} 行目）\n期待した出力:\n{}実際の出力:\n{}",
        first_diff, format_lines(expected.output), format_lines(lines))};
}

} // namespace kirsch::snapshot
