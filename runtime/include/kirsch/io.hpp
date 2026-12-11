// 標準出力への書き出し（docs/spec.md §12 の std.io の一部）。
//
// 組み込み関数 print / println。整数・浮動小数・bool・char・文字列を受け取る。
#pragma once

#include "kirsch/convert.hpp"
#include "kirsch/format.hpp"
#include "kirsch/int.hpp"
#include "kirsch/string.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <string_view>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>

// <windows.h> を含めずに使う（宣言は <windows.h> のものと同じ型）
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int code_page);
#endif

namespace kirsch::rt {

namespace detail {

#if defined(_WIN32)
// Windows では、標準出力・標準エラー出力の改行を \r\n に変えないようにし（Linux・macOS と同じ
// バイト列を書く）、コンソールの文字コードを UTF-8 にする。プログラムの始めに一度だけ走る
inline const bool kWindowsStdioReady = [] {
    constexpr unsigned int kUtf8 = 65001;
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    SetConsoleOutputCP(kUtf8);
    return true;
}();
#endif

inline void write(std::string_view text) noexcept {
    std::fwrite(text.data(), 1, text.size(), stdout);
}

inline void write_line(std::string_view text) noexcept {
    write(text);
    std::fputc('\n', stdout);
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
    std::array<char, detail::kFloatBufferSize> buffer{};
    detail::write_line(detail::float_text(value, buffer));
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

// print は println と同じ値を受け取り、改行を付けずに書く。
inline void print(std::string_view text) noexcept {
    detail::write(text);
}

inline void print(const String& text) noexcept {
    detail::write(text.view());
}

template <Integer T>
void print(T value) noexcept {
    std::array<char, 24> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    detail::write(
        std::string_view{buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data())});
}

template <Float T>
void print(T value) noexcept {
    std::array<char, detail::kFloatBufferSize> buffer{};
    detail::write(detail::float_text(value, buffer));
}

inline void print(bool value) noexcept {
    detail::write(value ? "true" : "false");
}

inline void print(char32_t value) noexcept {
    std::array<char, 4> buffer{};
    const std::size_t size = detail::encode_utf8(value, buffer.data());
    detail::write(std::string_view{buffer.data(), size});
}

} // namespace kirsch::rt
