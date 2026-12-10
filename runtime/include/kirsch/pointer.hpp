// 生ポインタの変換 `cast<T>(x)`（docs/spec.md §5.8）。unsafe の中でだけ書ける。
//
//   ポインタ → ポインタ   指す先の型を変える（`*const T` から `*U` にもできる）
//   ポインタ → 整数       アドレスの値
//   整数 → ポインタ       そのアドレスを指すポインタ
#pragma once

#include <cstdint>
#include <type_traits>

namespace kirsch::rt {

template <typename To, typename From>
[[nodiscard]] To ptr_cast(From from) noexcept {
    if constexpr (std::is_pointer_v<To> && std::is_pointer_v<From>) {
        return static_cast<To>(const_cast<void*>(static_cast<const void*>(from)));
    } else if constexpr (std::is_pointer_v<From>) {
        return static_cast<To>(reinterpret_cast<std::uintptr_t>(from));
    } else {
        return reinterpret_cast<To>(static_cast<std::uintptr_t>(from));
    }
}

} // namespace kirsch::rt
