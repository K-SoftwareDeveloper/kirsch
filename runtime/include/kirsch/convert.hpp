// 明示的な型変換 `i64(x)`（docs/spec.md §4.1）。
//
// 生成コードは数値・文字の型変換をすべて convert<To>(value) で行う。
//
// ## 変換の規則
//
//   整数 → 整数        値が収まればそのまま。収まらなければ、オーバーフローを検出する設定
//                      （kirsch/int.hpp の KIRSCH_OVERFLOW_CHECKS）では panic し、しない設定では
//                      2 の補数で下位ビットを残す（ラップアラウンド）。
//   整数 → 浮動小数    最も近い値に丸める（panic しない）。
//   浮動小数 → 浮動小数  f64 → f32 で収まらない値は ±無限大になる（panic しない。浮動小数の
//                      演算は IEEE 754 に従い、オーバーフローしても panic しないのと同じ）。
//   浮動小数 → 整数    0 に向かって切り捨てる。NaN か範囲外なら、検出する設定では panic し、
//                      しない設定では範囲の端に寄せる（NaN は 0）。
//   char → 整数        Unicode スカラ値（u32 の値）を整数 → 整数と同じ規則で変換する。
//   整数 → char        値が Unicode スカラ値（0〜0xD7FF, 0xE000〜0x10FFFF）でなければ、設定に
//                      かかわらず panic する（char が正しくない値を持たないように）。
//
// char と浮動小数の間、bool とほかの型の間の変換はない（意味解析でエラーにする）。
#pragma once

#include "kirsch/int.hpp"
#include "kirsch/lang.hpp"
#include "kirsch/panic.hpp"

#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <source_location>
#include <type_traits>
#include <utility>

namespace kirsch::rt {

template <typename T>
concept Float = std::same_as<T, float> || std::same_as<T, double>;

inline namespace KIRSCH_RT_INT_NAMESPACE {

namespace convert_detail {

template <Integer To, Integer From>
constexpr To int_to_int(From value, const std::source_location& location) noexcept {
    if (std::in_range<To>(value)) {
        return static_cast<To>(value);
    }
    if constexpr (kOverflowChecks) {
        panic(KIRSCH_MSG("整数の型変換で値が変換先の型に収まらない",
                         "integer conversion: the value does not fit in the target type"),
              location);
    }
    // C++20 から、整数どうしの変換は 2 の補数で下位ビットを残すと決まっている
    return static_cast<To>(value);
}

template <Integer To, Float From>
To float_to_int(From value, const std::source_location& location) noexcept {
    constexpr int kBits = std::numeric_limits<To>::digits; // 符号ビットを除いたビット数
    const From truncated = std::trunc(value);
    // To の範囲は [min, 2^bits)。2 の累乗は浮動小数で正確に表せる
    const From upper = std::ldexp(From{1}, kBits);
    const From lower = std::is_signed_v<To> ? -upper : From{0};
    if (truncated >= lower && truncated < upper) {
        return static_cast<To>(truncated);
    }
    if constexpr (kOverflowChecks) {
        panic(
            KIRSCH_MSG(
                "浮動小数を整数に変換できない（NaN か、変換先の型の範囲外）",
                "cannot convert a float to an integer (NaN, or out of range for the target type)"),
            location);
    }
    if (std::isnan(value)) {
        return To{0};
    }
    return value < From{0} ? std::numeric_limits<To>::min() : std::numeric_limits<To>::max();
}

constexpr bool is_scalar_value(std::uint64_t value) noexcept {
    return value <= 0xD7FF || (value >= 0xE000 && value <= 0x10FFFF);
}

} // namespace convert_detail

template <typename To, typename From>
constexpr To
convert(From value,
        const std::source_location location = std::source_location::current()) noexcept {
    if constexpr (std::same_as<To, From>) {
        return value;
    } else if constexpr (Integer<To> && Integer<From>) {
        return convert_detail::int_to_int<To>(value, location);
    } else if constexpr (Float<To> && Integer<From>) {
        return static_cast<To>(value);
    } else if constexpr (std::same_as<To, float> && std::same_as<From, double>) {
        // 範囲外の double を float に変換するのは未定義動作なので、先に調べる
        if (std::isfinite(value) && std::fabs(value) > double{std::numeric_limits<float>::max()}) {
            return value < 0 ? -std::numeric_limits<float>::infinity()
                             : std::numeric_limits<float>::infinity();
        }
        return static_cast<float>(value);
    } else if constexpr (std::same_as<To, double> && std::same_as<From, float>) {
        return double{value};
    } else if constexpr (Integer<To> && Float<From>) {
        return convert_detail::float_to_int<To>(value, location);
    } else if constexpr (Integer<To> && std::same_as<From, char32_t>) {
        return convert_detail::int_to_int<To>(static_cast<std::uint32_t>(value), location);
    } else if constexpr (std::same_as<To, char32_t> && Integer<From>) {
        bool valid = true;
        if constexpr (std::is_signed_v<From>) {
            valid = value >= From{0};
        }
        if (!valid || !convert_detail::is_scalar_value(static_cast<std::uint64_t>(value))) {
            panic(KIRSCH_MSG("char に変換できない値（Unicode のスカラ値ではない）",
                             "value cannot be converted to char (not a Unicode scalar value)"),
                  location);
        }
        return static_cast<char32_t>(value);
    } else {
        static_assert(false, "kirsch にない型変換");
    }
}

} // namespace KIRSCH_RT_INT_NAMESPACE

} // namespace kirsch::rt
