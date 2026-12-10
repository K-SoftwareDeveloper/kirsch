// 固定長の配列 `T[N]`（値型。C の配列と同じ並び）。C の構造体の配列のフィールド
// （`float color[4]`）もこの型で読み書きする（kirsch/cpp.hpp の c_field）。
//
// 添字は範囲を確かめる（範囲外なら panic）。初期値を書かなければ、要素はすべて 0 になる。
#pragma once

#include "kirsch/int.hpp"
#include "kirsch/lang.hpp"
#include "kirsch/panic.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <utility>

namespace kirsch::rt {

template <typename T, std::size_t N>
class Array {
public:
    constexpr Array() = default;

    // 要素を順に並べて作る（配列のリテラル `[1, 2, 3]`）。
    template <typename... U>
        requires(sizeof...(U) == N && N > 0)
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,google-explicit-constructor,hicpp-explicit-conversions)
    constexpr Array(U&&... values) : items_{static_cast<T>(std::forward<U>(values))...} {}

    template <Integer I>
    [[nodiscard]] const T& get(I index,
                               std::source_location loc = std::source_location::current()) const {
        return items_[checked_index(index, loc)];
    }

    template <Integer I>
    [[nodiscard]] T& at_mut(I index, std::source_location loc = std::source_location::current()) {
        return items_[checked_index(index, loc)];
    }

    [[nodiscard]] static constexpr std::size_t size() noexcept { return N; }

    [[nodiscard]] const T* as_ptr() const noexcept { return items_.data(); }

    [[nodiscard]] T* as_mut_ptr() noexcept { return items_.data(); }

    [[nodiscard]] const T* begin() const noexcept { return items_.data(); }

    [[nodiscard]] const T* end() const noexcept { return items_.data() + N; }

    [[nodiscard]] friend bool operator==(const Array&, const Array&) = default;

private:
    template <Integer I>
    static std::size_t checked_index(I index, std::source_location loc) {
        if constexpr (std::is_signed_v<I>) {
            if (index < 0) {
                panic(KIRSCH_MSG("配列の添字が負の数", "array index is negative"), loc);
            }
        }
        if (static_cast<std::uint64_t>(index) >= N) {
            panic(KIRSCH_MSG("配列の添字が範囲外", "array index out of range"), loc);
        }
        return static_cast<std::size_t>(index);
    }

    std::array<T, N> items_{};
};

// 配列の要素の数（`a.len`）。
template <typename T, std::size_t N>
[[nodiscard]] constexpr std::int32_t len(const Array<T, N>& /*array*/) noexcept {
    return static_cast<std::int32_t>(N);
}

} // namespace kirsch::rt
