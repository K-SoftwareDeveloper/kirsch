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
#include <new>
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

// kirsch の整数を C++ の関数に渡すときの値。整数としても、C の enum（`VkFormat` など。
// bindgen は C の enum を整数にする）としても渡せる。
template <typename T>
class CInt {
public:
    explicit constexpr CInt(T value) noexcept : value_(value) {}

    // NOLINTBEGIN(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)
    constexpr operator T() const noexcept { return value_; }

    template <typename E>
        requires std::is_enum_v<E>
    constexpr operator E() const noexcept {
        return static_cast<E>(value_);
    }
    // NOLINTEND(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)

private:
    T value_;
};

template <typename T>
inline constexpr bool is_c_int_v =
    std::is_integral_v<T> && !std::same_as<T, bool> && !std::same_as<T, char32_t>;

template <typename T>
    requires is_c_int_v<std::remove_cvref_t<T>>
[[nodiscard]] constexpr CInt<std::remove_cvref_t<T>> to_cpp(T&& value) noexcept {
    return CInt<std::remove_cvref_t<T>>{value};
}

// C の関数ポインタ（kirsch の関数のアドレス）を C++ の関数に渡すときの値。引数の型が C の enum
// などで違っても、呼び出し方（ABI）が同じ関数ポインタとして渡せる。
template <typename F>
class CFunctionPtr {
public:
    explicit CFunctionPtr(F* f) noexcept : f_(f) {}

    // NOLINTBEGIN(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)
    template <typename G>
        requires std::is_function_v<G>
    operator G*() const noexcept {
        // void(*)() を通すと、型の違う関数ポインタへの変換で警告が出ない
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<G*>(reinterpret_cast<void (*)()>(f_));
    }
    // NOLINTEND(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)

private:
    F* f_;
};

template <typename T>
inline constexpr bool is_function_pointer_v =
    std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>;

template <typename T>
    requires is_function_pointer_v<std::remove_cvref_t<T>>
[[nodiscard]] CFunctionPtr<std::remove_pointer_t<std::remove_cvref_t<T>>> to_cpp(T&& f) noexcept {
    return CFunctionPtr<std::remove_pointer_t<std::remove_cvref_t<T>>>{f};
}

template <typename T>
    requires(!is_c_int_v<std::remove_cvref_t<T>> &&
             !is_function_pointer_v<std::remove_cvref_t<T>> &&
             !std::same_as<std::remove_cvref_t<T>, String> &&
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

// `p.read_c_string()`: 0 で終わる C の文字列を読む（null なら空文字列）。
template <typename B>
    requires(sizeof(B) == 1)
[[nodiscard]] inline String read_c_string(const B* p) {
    if (p == nullptr) {
        return String{};
    }
    return String{std::string_view{reinterpret_cast<const char*>(p)}}; // NOLINT
}

// C の構造体（extern cpp の struct）のフィールド field を、kirsch の型 T として読み書きする。
// 型が同じならそのまま。違っても大きさが同じなら（C の enum と整数、`char*` と `*u8`、
// C の配列と kirsch の固定長の配列など）同じ場所を T として指す。
template <typename T, typename F>
[[nodiscard]] constexpr T& c_field(F& field) noexcept {
    if constexpr (std::is_same_v<T, F>) {
        return field;
    } else {
        static_assert(sizeof(T) == sizeof(F) && alignof(T) <= alignof(F),
                      "extern cpp の struct のフィールドの型が C の型と合わない");
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return *std::launder(reinterpret_cast<T*>(&field));
    }
}

template <typename T, typename F>
[[nodiscard]] constexpr const T& c_field(const F& field) noexcept {
    return c_field<T>(const_cast<F&>(field)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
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
