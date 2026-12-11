// 10 進の浮動小数の読み取り（std::from_chars の double 版の代わり）。
//
// 浮動小数の std::from_chars がない標準ライブラリ（古い libc++。Xcode の Apple Clang など）では
// strtod で読む。ランタイム（str_parse_float）とコンパイラ（浮動小数リテラル）の両方から使う。
#pragma once

#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <string>
#include <string_view>
#include <system_error>

namespace kirsch::rt::detail {

// std::from_chars(first, last, value)（std::chars_format::general）と同じように読む。
inline std::from_chars_result from_chars_double(const char* first, const char* last,
                                                double& value) noexcept {
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    return std::from_chars(first, last, value);
#else
    const std::string_view text{first, static_cast<std::size_t>(last - first)};
    // from_chars と同じく、先頭の空白と + は受け付けない
    if (text.empty() || text.front() == ' ' || text.front() == '\t' || text.front() == '\n' ||
        text.front() == '\r' || text.front() == '\f' || text.front() == '\v' ||
        text.front() == '+') {
        return {first, std::errc::invalid_argument};
    }
    // strtod は 16 進（0x1p3）も読むが、from_chars の general は読まない（`0` で止まる）
    std::string copy{text.substr(0, text.find_first_of("xX"))};
    errno = 0;
    char* end = nullptr;
    const double parsed = std::strtod(copy.c_str(), &end);
    const auto read = static_cast<std::size_t>(end - copy.c_str());
    if (read == 0) {
        return {first, std::errc::invalid_argument};
    }
    if (errno == ERANGE) {
        return {first + read, std::errc::result_out_of_range};
    }
    value = parsed;
    return {first + read, std::errc{}};
#endif
}

} // namespace kirsch::rt::detail
