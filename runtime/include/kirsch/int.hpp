// 整数の演算（docs/spec.md §4.1）。
//
// 生成コードは、オーバーフローしうる整数の演算を C++ の演算子ではなくここの関数で行う。
// 理由は 2 つ。
//
//   1. オーバーフローの扱いを kirsch の仕様に合わせるため。デバッグビルドでは検出して
//      panic し、リリースビルドでは 2 の補数でラップアラウンドする。C++ の符号付き整数の
//      オーバーフローは未定義動作なので、そのまま演算子を使うわけにはいかない。
//   2. 型を保つため。C++ では i8 / u16 などの演算は int に格上げされるが、kirsch では
//      i8 + i8 は i8。ここの関数は必ず引数と同じ型を返す。
//
// ## どちらの動作になるか
//
// マクロ KIRSCH_OVERFLOW_CHECKS が 1 なら検出する（デバッグ）、0 ならラップアラウンドする
// （リリース）。定義されていなければ、NDEBUG がなければ 1、あれば 0。
//
// 検出の有無を切り替えたコードを 1 つのプログラムに混ぜても壊れないように（ODR 違反に
// ならないように）、関数は設定ごとに別のインライン名前空間に置く。
//
// ## 検出の有無にかかわらず panic するもの
//
//   - 0 での割り算・余り
//
// ## 検出するとき panic し、しないときの結果
//
//   - 加算・減算・乗算・符号反転のオーバーフロー            → ラップアラウンドした値
//   - 符号付きの最小値 / -1                                → 最小値
//   - 符号付きの最小値 % -1                                → 0
//   - シフト量が負か、左辺のビット数以上                   → シフト量の下位ビットだけを使う
//     （i32 なら amount & 31）
//
// 左シフトで値がはみ出すこと自体（`1 << 31` など）はオーバーフローとして扱わない（ビット操作と
// して書かれることが多いため）。符号付きの右シフトは算術シフト（符号を保つ）。
//
// panic のメッセージに出す位置は、呼び出し元の std::source_location（kirsch/panic.hpp）。
#pragma once

#include "kirsch/lang.hpp"
#include "kirsch/panic.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

#ifndef KIRSCH_OVERFLOW_CHECKS
#if defined(NDEBUG)
#define KIRSCH_OVERFLOW_CHECKS 0
#else
#define KIRSCH_OVERFLOW_CHECKS 1
#endif
#endif

#if KIRSCH_OVERFLOW_CHECKS
#define KIRSCH_RT_INT_NAMESPACE checked
#else
#define KIRSCH_RT_INT_NAMESPACE wrapping
#endif

namespace kirsch::rt {

// kirsch の整数型に当たる C++ の型（bool と文字型は除く。kirsch の char は char32_t）。
template <typename T>
concept Integer = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char> &&
                  !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
                  !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

// kirsch の isize / usize は 64 ビット（docs/tech-stack.md §6 の対象は Linux x86_64 だけ）。
static_assert(sizeof(std::ptrdiff_t) == 8 && sizeof(std::size_t) == 8);

inline namespace KIRSCH_RT_INT_NAMESPACE {

// オーバーフローを検出する設定なら true。
inline constexpr bool kOverflowChecks = KIRSCH_OVERFLOW_CHECKS != 0;

namespace int_detail {

// T の演算を格上げなしで（または格上げしても未定義動作にならずに）行うための符号なしの型。
// int より小さい型は unsigned で計算する（unsigned short どうしの乗算は int に格上げされて
// オーバーフローしうるため）。
template <Integer T>
using Unsigned =
    std::conditional_t<(sizeof(T) < sizeof(unsigned)), unsigned, std::make_unsigned_t<T>>;

// overflowed なら、検出する設定のときだけ panic する。
inline void check_overflow([[maybe_unused]] bool overflowed,
                           [[maybe_unused]] std::string_view message,
                           [[maybe_unused]] const std::source_location& location) noexcept {
    if constexpr (kOverflowChecks) {
        if (overflowed) [[unlikely]] {
            panic(message, location);
        }
    }
}

// シフト量を検査して、実際にシフトするビット数を返す。
template <Integer T, Integer A>
unsigned shift_amount(A amount, std::string_view message,
                      const std::source_location& location) noexcept {
    constexpr unsigned kBits = std::numeric_limits<std::make_unsigned_t<T>>::digits;
    const bool out_of_range = std::cmp_less(amount, 0) || std::cmp_greater_equal(amount, kBits);
    check_overflow(out_of_range, message, location);
    // 範囲内ならそのまま、範囲外（ラップアラウンドする設定）なら下位ビットだけを使う
    return static_cast<unsigned>(static_cast<std::make_unsigned_t<A>>(amount)) & (kBits - 1);
}

} // namespace int_detail

template <Integer T>
[[nodiscard]] T
add(T a, T b, const std::source_location location = std::source_location::current()) noexcept {
    T result{};
    int_detail::check_overflow(
        __builtin_add_overflow(a, b, &result),
        KIRSCH_MSG("整数の加算でオーバーフローした", "integer addition overflowed"), location);
    return result;
}

template <Integer T>
[[nodiscard]] T
sub(T a, T b, const std::source_location location = std::source_location::current()) noexcept {
    T result{};
    int_detail::check_overflow(
        __builtin_sub_overflow(a, b, &result),
        KIRSCH_MSG("整数の減算でオーバーフローした", "integer subtraction overflowed"), location);
    return result;
}

template <Integer T>
[[nodiscard]] T
mul(T a, T b, const std::source_location location = std::source_location::current()) noexcept {
    T result{};
    int_detail::check_overflow(
        __builtin_mul_overflow(a, b, &result),
        KIRSCH_MSG("整数の乗算でオーバーフローした", "integer multiplication overflowed"),
        location);
    return result;
}

template <Integer T>
[[nodiscard]] T
div(T a, T b, const std::source_location location = std::source_location::current()) noexcept {
    if (b == 0) [[unlikely]] {
        panic(KIRSCH_MSG("0 で割った", "division by zero"), location);
    }
    if constexpr (std::is_signed_v<T>) {
        if (a == std::numeric_limits<T>::min() && b == -1) [[unlikely]] {
            int_detail::check_overflow(
                true, KIRSCH_MSG("整数の除算でオーバーフローした", "integer division overflowed"),
                location);
            return a;
        }
    }
    return static_cast<T>(a / b);
}

template <Integer T>
[[nodiscard]] T
rem(T a, T b, const std::source_location location = std::source_location::current()) noexcept {
    if (b == 0) [[unlikely]] {
        panic(KIRSCH_MSG("0 で割った余りを求めた", "remainder by zero"), location);
    }
    if constexpr (std::is_signed_v<T>) {
        if (a == std::numeric_limits<T>::min() && b == -1) [[unlikely]] {
            int_detail::check_overflow(
                true, KIRSCH_MSG("整数の剰余でオーバーフローした", "integer remainder overflowed"),
                location);
            return T{0};
        }
    }
    return static_cast<T>(a % b);
}

// 符号反転（符号付きの型だけ）。
template <Integer T>
    requires std::is_signed_v<T>
[[nodiscard]] T
neg(T a, const std::source_location location = std::source_location::current()) noexcept {
    T result{};
    int_detail::check_overflow(
        __builtin_sub_overflow(T{0}, a, &result),
        KIRSCH_MSG("整数の符号反転でオーバーフローした", "integer negation overflowed"), location);
    return result;
}

// 左シフト。amount は T と違う整数型でもよい。
template <Integer T, Integer A>
[[nodiscard]] T
shl(T a, A amount, const std::source_location location = std::source_location::current()) noexcept {
    const unsigned n = int_detail::shift_amount<T>(
        amount,
        KIRSCH_MSG("シフト量が範囲外（0 以上、型のビット数未満）",
                   "shift amount out of range (must be at least 0 and less than the bit width)"),
        location);
    return static_cast<T>(static_cast<int_detail::Unsigned<T>>(a) << n);
}

// 右シフト（符号付きの型は算術シフト）。amount は T と違う整数型でもよい。
template <Integer T, Integer A>
[[nodiscard]] T
shr(T a, A amount, const std::source_location location = std::source_location::current()) noexcept {
    const unsigned n = int_detail::shift_amount<T>(
        amount,
        KIRSCH_MSG("シフト量が範囲外（0 以上、型のビット数未満）",
                   "shift amount out of range (must be at least 0 and less than the bit width)"),
        location);
    // 符号付きの右シフトは C++20 から算術シフトと決まっている。わざと符号付きのままシフトする
    return static_cast<T>(a >> n); // NOLINT(bugprone-signed-bitwise)
}

template <Integer T>
[[nodiscard]] T bit_and(T a, T b) noexcept {
    using U = int_detail::Unsigned<T>;
    return static_cast<T>(static_cast<U>(a) & static_cast<U>(b));
}

template <Integer T>
[[nodiscard]] T bit_or(T a, T b) noexcept {
    using U = int_detail::Unsigned<T>;
    return static_cast<T>(static_cast<U>(a) | static_cast<U>(b));
}

template <Integer T>
[[nodiscard]] T bit_xor(T a, T b) noexcept {
    using U = int_detail::Unsigned<T>;
    return static_cast<T>(static_cast<U>(a) ^ static_cast<U>(b));
}

template <Integer T>
[[nodiscard]] T bit_not(T a) noexcept {
    return static_cast<T>(~static_cast<int_detail::Unsigned<T>>(a));
}

// `++x`。書き換えた後の値を返す。
template <Integer T>
T pre_inc(T& x, const std::source_location location = std::source_location::current()) noexcept {
    x = add(x, T{1}, location);
    return x;
}

// `--x`。書き換えた後の値を返す。
template <Integer T>
T pre_dec(T& x, const std::source_location location = std::source_location::current()) noexcept {
    x = sub(x, T{1}, location);
    return x;
}

// `x++`。書き換える前の値を返す。
template <Integer T>
T post_inc(T& x, const std::source_location location = std::source_location::current()) noexcept {
    const T old = x;
    x = add(x, T{1}, location);
    return old;
}

// `x--`。書き換える前の値を返す。
template <Integer T>
T post_dec(T& x, const std::source_location location = std::source_location::current()) noexcept {
    const T old = x;
    x = sub(x, T{1}, location);
    return old;
}

} // namespace KIRSCH_RT_INT_NAMESPACE

} // namespace kirsch::rt
