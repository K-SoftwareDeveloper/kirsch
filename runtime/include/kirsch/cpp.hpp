// C++ との境界（docs/spec.md §9.2）。`extern cpp` で宣言した C++ の関数を呼ぶラッパー
// （生成コードの <モジュール>.bridge.cpp）が使う。
//
//   to_cpp(x)            kirsch の値を C++ の関数に渡す形にする。string は std::string /
//                        std::string_view / const char* のどれとしても渡せるもの（CppString）
//                        にする。`*u8` / `*i8` は char* / unsigned char* / signed char* /
//                        std::byte* / void* のどれとしても渡せるもの（BytePointer）にする
//                        （C の関数の char* に渡せるように）。ほかの値はそのまま渡す。
//   from_cpp<R>(x)       C++ の関数の戻り値を kirsch の型 R にする。string は std::string /
//                        std::string_view / const char*（nullptr なら空）から作る。バイトを
//                        指すポインタどうし（char* → `*u8` など）は変換する。
//   cpp_exception(...)   境界まで飛んできた C++ の例外を panic にする（例外のメッセージを
//                        表示する）。
//
// このヘッダ自体は例外を使わない（-fno-exceptions でもコンパイルできる）。
#pragma once

#include "kirsch/panic.hpp"
#include "kirsch/string.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace kirsch::rt {

// kirsch の string を C++ の関数に渡すときの値。C++ の関数の引数の型に合わせて変わる。
class CppString {
public:
    explicit CppString(std::string_view text) : text_(text) {}

    // NOLINTBEGIN(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)
    operator std::string() const& { return text_; }

    operator std::string() && { return std::move(text_); }

    operator std::string_view() const noexcept { return text_; }

    operator const char*() const noexcept { return text_.c_str(); }
    // NOLINTEND(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)

private:
    std::string text_;
};

// 1 バイトの型（char / unsigned char / signed char / std::byte）なら true。
template <typename T>
inline constexpr bool is_byte_v =
    std::same_as<std::remove_cv_t<T>, char> || std::same_as<std::remove_cv_t<T>, unsigned char> ||
    std::same_as<std::remove_cv_t<T>, signed char> || std::same_as<std::remove_cv_t<T>, std::byte>;

// `*u8` / `*i8`（Const なら `*const u8` / `*const i8`）を C++ の関数に渡すときの値。どの 1 バイトの
// 型のポインタとしても渡せる（const の付け方は元のポインタと同じにして、C++ の const の
// オーバーロード（`strchr(char*)` と `strchr(const char*)`）が曖昧にならないようにする）。
template <bool Const>
class BytePointer {
public:
    using Void = std::conditional_t<Const, const void, void>;

    explicit BytePointer(Void* p) noexcept : p_(p) {}

    // NOLINTBEGIN(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)
    template <typename T>
        requires(is_byte_v<T> && std::is_const_v<T> == Const)
    operator T*() const noexcept {
        return static_cast<T*>(p_);
    }

    operator Void*() const noexcept { return p_; }
    // NOLINTEND(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)

private:
    Void* p_;
};

template <typename T>
inline constexpr bool is_byte_pointer_v =
    std::is_pointer_v<T> && is_byte_v<std::remove_pointer_t<T>>;

template <typename T>
    requires(!std::same_as<std::remove_cvref_t<T>, String> &&
             !std::same_as<std::remove_cvref_t<T>, std::uint8_t*> &&
             !std::same_as<std::remove_cvref_t<T>, const std::uint8_t*> &&
             !std::same_as<std::remove_cvref_t<T>, std::int8_t*> &&
             !std::same_as<std::remove_cvref_t<T>, const std::int8_t*>)
[[nodiscard]] constexpr T&& to_cpp(T&& value) noexcept {
    return std::forward<T>(value);
}

[[nodiscard]] inline CppString to_cpp(const String& value) {
    return CppString{value.view()};
}

[[nodiscard]] inline BytePointer<false> to_cpp(std::uint8_t* p) noexcept {
    return BytePointer<false>{p};
}

[[nodiscard]] inline BytePointer<true> to_cpp(const std::uint8_t* p) noexcept {
    return BytePointer<true>{p};
}

[[nodiscard]] inline BytePointer<false> to_cpp(std::int8_t* p) noexcept {
    return BytePointer<false>{p};
}

[[nodiscard]] inline BytePointer<true> to_cpp(const std::int8_t* p) noexcept {
    return BytePointer<true>{p};
}

template <typename R, typename T>
[[nodiscard]] R from_cpp(T&& value) {
    using From = std::remove_cvref_t<T>;
    if constexpr (std::same_as<R, String>) {
        if constexpr (std::is_pointer_v<From>) {
            return value == nullptr ? String{} : String{std::string_view{value}};
        } else {
            return String{std::string_view{value}};
        }
    } else if constexpr (is_byte_pointer_v<R> && is_byte_pointer_v<From>) {
        // char* → `*u8` など（const を外すことはない: R が const でなければ From も const でない
        // ことは C++ コンパイラが static_cast で確かめる）
        using Void = std::conditional_t<std::is_const_v<std::remove_pointer_t<R>>, const void, void>;
        return static_cast<R>(static_cast<Void*>(value));
    } else if constexpr (std::is_arithmetic_v<R> || std::is_pointer_v<R>) {
        return static_cast<R>(value);
    } else {
        return R(std::forward<T>(value));
    }
}

// C++ の関数 function から例外が飛んできた。what は例外のメッセージ（std::exception でない
// 例外なら nullptr）。location は呼んだ所（.ks の行）。
[[noreturn]] inline void cpp_exception(std::string_view function, const char* what,
                                       std::source_location location) noexcept {
    std::string message = "C++ の関数 `";
    message += function;
    message += "` が例外を投げた";
    if (what != nullptr) {
        message += ": ";
        message += what;
    } else {
        message += "（std::exception ではない例外）";
    }
    panic(message, location);
}

} // namespace kirsch::rt
