// ジェネリックな関数・型（C++ のテンプレート）の中で使う関数。
//
// 型引数 T には、値型（数値・struct など）も参照型（class の Rc<U>）も入る。テンプレートの中では
// どちらかわからないので、メンバの呼び出しと比較はここの関数を通す。
#pragma once

#include "kirsch/rc.hpp"

#include <type_traits>
#include <utility>

namespace kirsch::rt {

namespace detail {

template <typename T>
struct IsRc : std::false_type {};

template <typename U>
struct IsRc<Rc<U>> : std::true_type {};

} // namespace detail

// メソッドを呼ぶ相手のオブジェクト。class（Rc<U>）なら指している U、値型なら値そのもの。
template <typename T>
[[nodiscard]] constexpr decltype(auto) deref(T&& value) noexcept {
    if constexpr (detail::IsRc<std::remove_cvref_t<T>>::value) {
        return *value;
    } else {
        return std::forward<T>(value);
    }
}

// 制約 `Equatable` / `Comparable` の型引数の値の比較（List の contains などでも使う）。
// struct の演算子オーバーロードは `op_eq` / `op_lt` という名前のメンバ関数になるので、それを呼ぶ。
// struct は `operator==` / `operator<` だけを定義していればよいように、ほかの比較はそれらで表す
// （浮動小数などの組み込みの型は、NaN の扱いを変えないように演算子をそのまま使う）。
template <typename T>
[[nodiscard]] constexpr bool eq(const T& a, const T& b) {
    if constexpr (requires { a.op_eq(b); }) {
        return a.op_eq(b);
    } else {
        return a == b;
    }
}

template <typename T>
[[nodiscard]] constexpr bool lt(const T& a, const T& b) {
    if constexpr (requires { a.op_lt(b); }) {
        return a.op_lt(b);
    } else {
        return a < b;
    }
}

template <typename T>
[[nodiscard]] constexpr bool ne(const T& a, const T& b) {
    if constexpr (std::is_arithmetic_v<T>) {
        return a != b;
    } else {
        return !eq(a, b);
    }
}

template <typename T>
[[nodiscard]] constexpr bool gt(const T& a, const T& b) {
    return lt(b, a);
}

template <typename T>
[[nodiscard]] constexpr bool le(const T& a, const T& b) {
    if constexpr (std::is_arithmetic_v<T>) {
        return a <= b;
    } else {
        return !lt(b, a);
    }
}

template <typename T>
[[nodiscard]] constexpr bool ge(const T& a, const T& b) {
    if constexpr (std::is_arithmetic_v<T>) {
        return a >= b;
    } else {
        return !lt(a, b);
    }
}

} // namespace kirsch::rt
