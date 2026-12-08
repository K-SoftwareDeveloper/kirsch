#pragma once

// 意味解析で使う型の表現。
//
// 今は組み込みの数値型・bool・char・void と、println に渡す文字列リテラルだけを表す。
// どの型も種類（TypeKind）だけで決まるので、Type は TypeKind を包んだ小さな値として持ち回る。
// struct などの利用者が定義する型（M2〜）を足すときに、中身を変える。
//
// `int` / `uint` は別名で、それぞれ i32 / u32 と同じ型になる（docs/spec.md §4.1）。
// isize / usize は対象プラットフォーム（今は Linux x86_64 だけ。docs/tech-stack.md §6）に
// 合わせて 64 ビットとして扱う。

#include "lexer/literal.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace kirsch::sema {

enum class TypeKind : std::uint8_t {
    // 型が決められなかった式（エラーは報告済み）。同じ原因でエラーを重ねて出さないために使う。
    Error,
    Void,
    Bool,
    I8,
    I16,
    I32,
    I64,
    ISize,
    U8,
    U16,
    U32,
    U64,
    USize,
    F32,
    F64,
    // Unicode スカラ値（32 ビット）。
    Char,
    // 文字列リテラルの型。M1 では変数や引数の型には書けず、println に渡すことしかできない
    // （COW の string 型は M2 で入る）。
    String,
};

class Type {
public:
    // `return TypeKind::Error;` のように書けるよう、暗黙に変換できるようにしておく
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    constexpr Type(TypeKind kind) : kind_(kind) {}

    [[nodiscard]] constexpr TypeKind kind() const { return kind_; }

    [[nodiscard]] constexpr bool is_error() const { return kind_ == TypeKind::Error; }

    [[nodiscard]] constexpr bool is_void() const { return kind_ == TypeKind::Void; }

    [[nodiscard]] constexpr bool is_bool() const { return kind_ == TypeKind::Bool; }

    [[nodiscard]] bool is_integer() const;

    [[nodiscard]] bool is_signed_integer() const;

    [[nodiscard]] bool is_unsigned_integer() const;

    [[nodiscard]] constexpr bool is_float() const {
        return kind_ == TypeKind::F32 || kind_ == TypeKind::F64;
    }

    // 整数か浮動小数。
    [[nodiscard]] bool is_numeric() const { return is_integer() || is_float(); }

    [[nodiscard]] constexpr bool is_char() const { return kind_ == TypeKind::Char; }

    // 整数型のビット数。整数型でなければ 0。
    [[nodiscard]] unsigned bit_width() const;

    // 整数型の最大値。整数型でなければ 0。
    [[nodiscard]] std::uint64_t max_value() const;

    // 表示用の名前（`i32` など。別名は使わない）。
    [[nodiscard]] std::string_view name() const;

    friend constexpr bool operator==(Type, Type) = default;

private:
    TypeKind kind_;
};

// 型の名前（`int`, `i64`, `f64`, `bool`, `char`, `void` など）から組み込み型を引く。
// 組み込み型の名前でなければ nullopt。まだ対応していない組み込み型（string）も nullopt。
[[nodiscard]] std::optional<Type> builtin_type(std::string_view name);

// 仕様にはあるが、まだ型として書けない組み込み型の名前（`f64`, `string` など）なら true。
[[nodiscard]] bool is_unsupported_builtin_type_name(std::string_view name);

// 数値リテラルのサフィックスが表す整数型。None と浮動小数のサフィックスは nullopt。
[[nodiscard]] std::optional<Type> integer_type_of_suffix(lexer::NumericSuffix suffix);

// 数値リテラルのサフィックスが表す型（整数型か浮動小数型）。None は nullopt。
[[nodiscard]] std::optional<Type> type_of_suffix(lexer::NumericSuffix suffix);

// 浮動小数の値 value が浮動小数型 type で表せる（無限大にならない）なら true。
[[nodiscard]] bool float_fits(double value, Type type);

// 整数リテラルの値 value（negated なら -value）が整数型 type に収まれば true。
[[nodiscard]] bool integer_fits(std::uint64_t value, bool negated, Type type);

} // namespace kirsch::sema
