// リスト `List<T>`（docs/spec.md §5.2、docs/tech-stack.md のランタイムの表）。
//
// - 値型として振る舞う。コピーは要素のバッファを共有するだけで、書き換えるときに、ほかと共有して
//   いれば先に複製する（Copy-on-Write）。共有の数は std::shared_ptr のアトミックな参照カウント。
// - 添字が範囲外なら panic。
// - 今は std::vector を包むだけ（性能は後で改善する。docs/tech-stack.md）。
#pragma once

#include "kirsch/generic.hpp"
#include "kirsch/int.hpp"
#include "kirsch/panic.hpp"
#include "kirsch/string.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <source_location>
#include <string_view>
#include <utility>
#include <vector>

namespace kirsch::rt {

template <typename T>
class List {
public:
    List() = default;

    List(std::initializer_list<T> items)
        : data_(items.size() == 0 ? nullptr : std::make_shared<std::vector<T>>(items)) {}

    [[nodiscard]] std::size_t size() const noexcept { return data_ ? data_->size() : 0; }

    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    // i 番目の要素を読む。範囲外なら panic。
    template <Integer I>
    [[nodiscard]] const T& get(I index,
                               std::source_location loc = std::source_location::current()) const {
        // 添字は checked_index で確かめてある
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        return (*data_)[checked_index(index, loc)];
    }

    // i 番目の要素を書き換えるための参照。範囲外なら panic。ほかと共有していれば先に複製する。
    // 返した参照は、このリストを次に書き換えるまで有効。
    template <Integer I>
    [[nodiscard]] T& at_mut(I index, std::source_location loc = std::source_location::current()) {
        const std::size_t i = checked_index(index, loc);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        return mutable_data()[i];
    }

    void push(T value) { mutable_data().push_back(std::move(value)); }

    // 最後の要素を取り除いて返す。空なら panic。
    T pop(std::source_location loc = std::source_location::current()) {
        if (empty()) {
            panic("空のリストから pop しようとした", loc);
        }
        std::vector<T>& items = mutable_data();
        T value = std::move(items.back());
        items.pop_back();
        return value;
    }

    void clear() noexcept { data_.reset(); }

    [[nodiscard]] bool contains(const T& value) const {
        return data_ && std::ranges::any_of(*data_, [&](const T& item) { return eq(item, value); });
    }

    // 範囲 for で要素を読む（読む間に書き換えても、読んでいるバッファは変わらない）。
    [[nodiscard]] const T* begin() const noexcept { return data_ ? data_->data() : nullptr; }

    [[nodiscard]] const T* end() const noexcept {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return data_ ? data_->data() + data_->size() : nullptr;
    }

    // other と要素のバッファを共有しているなら true（テスト用）。
    [[nodiscard]] bool shares_buffer_with(const List& other) const noexcept {
        return data_ != nullptr && data_ == other.data_;
    }

private:
    template <Integer I>
    std::size_t checked_index(I index, std::source_location loc) const {
        if constexpr (std::is_signed_v<I>) {
            if (index < 0) {
                panic("リストの添字が負の数", loc);
            }
        }
        if (static_cast<std::uint64_t>(index) >= size()) {
            panic("リストの添字が範囲外", loc);
        }
        return static_cast<std::size_t>(index);
    }

    // 書き換えるためのバッファ。ほかと共有していれば複製する。
    std::vector<T>& mutable_data() {
        if (!data_) {
            data_ = std::make_shared<std::vector<T>>();
        } else if (data_.use_count() > 1) {
            data_ = std::make_shared<std::vector<T>>(*data_);
        }
        return *data_;
    }

    std::shared_ptr<std::vector<T>> data_;
};

// リストの要素の数（`xs.len`）。i32 に収まらなければ panic。
template <typename T>
[[nodiscard]] std::int32_t len(const List<T>& list,
                               std::source_location loc = std::source_location::current()) {
    if (list.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        panic("長さが int に収まらない", loc);
    }
    return static_cast<std::int32_t>(list.size());
}

// s を sep で区切った部分のリスト（`s.split(sep)`）。sep が空なら panic。
// 区切りが続くところや前後は空文字列になる（`"a,,b".split(",")` は ["a", "", "b"]）。
[[nodiscard]] inline List<String>
split(const String& s, const String& sep,
      std::source_location loc = std::source_location::current()) {
    if (sep.empty()) {
        panic("split の区切りが空文字列", loc);
    }
    List<String> parts;
    const std::string_view text = s.view();
    std::size_t start = 0;
    while (true) {
        const std::size_t found = text.find(sep.view(), start);
        if (found == std::string_view::npos) {
            parts.push(String{text.substr(start)});
            return parts;
        }
        parts.push(String{text.substr(start, found - start)});
        start = found + sep.size();
    }
}

// s の文字（Unicode スカラ値）のリスト（`s.chars()`）。s は正しい UTF-8 であること
// （kirsch の文字列は常にそう）。
[[nodiscard]] inline List<char32_t> chars(const String& s) {
    List<char32_t> result;
    const std::string_view text = s.view();
    std::size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text.at(i));
        std::size_t length = 1;
        char32_t cp = lead;
        if (lead >= 0xF0) {
            length = 4;
            cp = lead & 0x07U;
        } else if (lead >= 0xE0) {
            length = 3;
            cp = lead & 0x0FU;
        } else if (lead >= 0xC0) {
            length = 2;
            cp = lead & 0x1FU;
        }
        for (std::size_t k = 1; k < length && i + k < text.size(); ++k) {
            cp = (cp << 6U) | (static_cast<unsigned char>(text.at(i + k)) & 0x3FU);
        }
        result.push(cp);
        i += length;
    }
    return result;
}

// s が part を含むなら true（`s.contains(part)`）。
[[nodiscard]] inline bool contains(const String& s, const String& part) noexcept {
    return s.view().contains(part.view());
}

} // namespace kirsch::rt
