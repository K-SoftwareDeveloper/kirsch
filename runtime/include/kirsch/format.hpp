// 値を文字列にする（文字列補間 "{x}" / "{pi:.2}" と println が使う。docs/spec.md §7.4）。
//
// 書式指定のない補間は interpolate() に値をそのまま渡し、println と同じ書き方で文字列にする。
// 書式指定のある補間は、生成するコードで std::format("{:.2}", x) を呼んでから渡す（書式指定は
// コンパイラが検査済み）。そのために std::formatter<String> を定義する。
#pragma once

#include "kirsch/convert.hpp"
#include "kirsch/int.hpp"
#include "kirsch/string.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

namespace kirsch::rt {

namespace detail {

// float_text() に渡すバッファの大きさ。
inline constexpr std::size_t kFloatBufferSize = 64;

// 浮動小数を、元の値に戻せる最短の 10 進で書く。整数と見分けられるように、小数点も指数も
// なければ `.0` を付ける（1.0 は `1.0`）。無限大と NaN は `inf` `-inf` `nan`。
template <Float T>
std::string_view float_text(T value, std::array<char, kFloatBufferSize>& buffer) noexcept {
    // 末尾に `.0` の 2 文字分の余裕を残す
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size() - 2, value);
    const auto end = static_cast<std::size_t>(result.ptr - buffer.data());
    const std::string_view text{buffer.data(), end};
    if (text.find_first_of(".eEn") != std::string_view::npos) {
        return text;
    }
    buffer.at(end) = '.';
    buffer.at(end + 1) = '0';
    return {buffer.data(), end + 2};
}

inline void append(std::string& out, std::string_view text) {
    out += text;
}

inline void append(std::string& out, const String& text) {
    out += text.view();
}

// 書式指定を適用済みの値（std::format の結果）。
inline void append(std::string& out, const std::string& text) {
    out += text;
}

template <Integer T>
void append(std::string& out, T value) {
    std::array<char, 24> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    out.append(buffer.data(), result.ptr);
}

template <Float T>
void append(std::string& out, T value) {
    std::array<char, kFloatBufferSize> buffer{};
    out += float_text(value, buffer);
}

inline void append(std::string& out, bool value) {
    out += value ? "true" : "false";
}

inline void append(std::string& out, char32_t value) {
    std::array<char, 4> buffer{};
    out.append(buffer.data(), encode_utf8(value, buffer.data()));
}

} // namespace detail

// 文字列補間。parts（文字列の部分と値）を順につなぐ。
template <typename... Parts>
[[nodiscard]] String interpolate(const Parts&... parts) {
    std::string out;
    (detail::append(out, parts), ...);
    return String{out};
}

// 文字 1 つの文字列（書式指定のある補間で、文字を std::format に渡すため）。
[[nodiscard]] inline String to_string(char32_t value) {
    std::array<char, 4> buffer{};
    return String{std::string_view{buffer.data(), detail::encode_utf8(value, buffer.data())}};
}

} // namespace kirsch::rt

// std::format("{:>8}", s) のように、String を文字列として書式化する。
template <>
struct std::formatter<kirsch::rt::String> : std::formatter<std::string_view> {
    auto format(const kirsch::rt::String& s, std::format_context& ctx) const {
        return std::formatter<std::string_view>::format(s.view(), ctx);
    }
};
