// 標準出力への書き出し（docs/spec.md §12 の std.io の一部）。
//
// 今は組み込み関数 println だけ。整数・浮動小数・bool・char・文字列を受け取る。
#pragma once

#include "kirsch/convert.hpp"
#include "kirsch/int.hpp"
#include "kirsch/string.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <string_view>

namespace kirsch::rt {

namespace detail {

inline void write_line(std::string_view text) noexcept {
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fputc('\n', stdout);
}

// cp（Unicode スカラ値）を UTF-8 にして out に書き、書いたバイト数を返す。out は 4 バイト以上。
inline std::size_t encode_utf8(char32_t cp, char* out) noexcept {
    const auto byte = [](char32_t v) { return static_cast<char>(static_cast<unsigned char>(v)); };
    if (cp < 0x80) {
        out[0] = byte(cp); // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return 1;
    }
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    if (cp < 0x800) {
        out[0] = byte(0xC0U | (cp >> 6U));
        out[1] = byte(0x80U | (cp & 0x3FU));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = byte(0xE0U | (cp >> 12U));
        out[1] = byte(0x80U | ((cp >> 6U) & 0x3FU));
        out[2] = byte(0x80U | (cp & 0x3FU));
        return 3;
    }
    out[0] = byte(0xF0U | (cp >> 18U));
    out[1] = byte(0x80U | ((cp >> 12U) & 0x3FU));
    out[2] = byte(0x80U | ((cp >> 6U) & 0x3FU));
    out[3] = byte(0x80U | (cp & 0x3FU));
    return 4;
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
}

} // namespace detail

// 文字列（UTF-8。NUL 文字を含んでもよい）を改行付きで書く。
inline void println(std::string_view text) noexcept {
    detail::write_line(text);
}

inline void println(const String& text) noexcept {
    detail::write_line(text.view());
}

// 整数を 10 進で改行付きで書く。i8 / u8 も文字ではなく数として書く。
template <Integer T>
void println(T value) noexcept {
    // 64 ビット整数の最大の桁数（20）+ 符号
    std::array<char, 24> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    detail::write_line(
        std::string_view{buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data())});
}

// 浮動小数を、元の値に戻せる最短の 10 進で書く。整数と見分けられるように、小数点も指数も
// なければ `.0` を付ける（1.0 は `1.0`）。無限大と NaN は `inf` `-inf` `nan`。
template <Float T>
void println(T value) noexcept {
    std::array<char, 64> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size() - 2, value);
    std::string_view text{buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data())};
    if (text.find_first_of(".eEn") == std::string_view::npos) {
        // 末尾に 2 文字分の余裕を残してある
        const auto end = static_cast<std::size_t>(result.ptr - buffer.data());
        buffer.at(end) = '.';
        buffer.at(end + 1) = '0';
        text = std::string_view{buffer.data(), end + 2};
    }
    detail::write_line(text);
}

inline void println(bool value) noexcept {
    detail::write_line(value ? "true" : "false");
}

// 文字を UTF-8 で書く。
inline void println(char32_t value) noexcept {
    std::array<char, 4> buffer{};
    const std::size_t size = detail::encode_utf8(value, buffer.data());
    detail::write_line(std::string_view{buffer.data(), size});
}

} // namespace kirsch::rt
