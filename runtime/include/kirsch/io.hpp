// 標準出力への書き出し（docs/spec.md §12 の std.io の一部）。
//
// M1 では組み込み関数 println だけ。整数と文字列を受け取る。
#pragma once

#include "kirsch/int.hpp"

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

} // namespace detail

// 文字列（UTF-8。NUL 文字を含んでもよい）を改行付きで書く。
inline void println(std::string_view text) noexcept {
    detail::write_line(text);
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

} // namespace kirsch::rt
