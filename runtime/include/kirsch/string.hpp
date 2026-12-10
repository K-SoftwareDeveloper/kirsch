// 文字列 `string`（docs/spec.md §3、docs/tech-stack.md のランタイムの表）。
//
// - 中身は UTF-8 のバイト列（NUL 文字を含んでもよい）。作った後は変わらない。
// - 短い文字列（kSmallCapacity バイトまで）はヒープを使わず、オブジェクトの中に持つ（SSO）。
// - 長い文字列はヒープのバッファを参照カウントで共有する。コピーは参照カウントを増やすだけ。
//   文字列は変わらないので、共有したバッファを書き換えることはない（Copy-on-Write の「書き込み」が
//   起きるのは、新しい文字列を作るときだけ）。参照カウントはアトミック（docs/spec.md §14.1）。
// - 文字列リテラルは String::literal() で作り、静的な領域をそのまま指す（ヒープを使わない）。
#pragma once

#include "kirsch/lang.hpp"
#include "kirsch/panic.hpp"

#include <array>
#include <atomic>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <source_location>
#include <string_view>
#include <utility>

namespace kirsch::rt {

namespace detail {

// cp（Unicode スカラ値）を UTF-8 にして out に書き、書いたバイト数を返す。out は 4 バイト以上。
inline std::size_t encode_utf8(char32_t cp, char* out) noexcept {
    const auto byte = [](char32_t v) { return static_cast<char>(static_cast<unsigned char>(v)); };
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    if (cp < 0x80) {
        out[0] = byte(cp);
        return 1;
    }
    if (cp < 0x800) {
        out[0] = byte(0xC0U | (cp >> 6U));
        out[1] = byte(0x80U | (cp & 0x3FU));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = byte(0xE0U | (cp >> 12U));
        out[1] = byte(0x80U | ((cp >> 6U) & 0x3FU));
        out[2] = byte(0x80U | (cp & 0x3FU));
        return 3;
    }
    out[0] = byte(0xF0U | (cp >> 18U));
    out[1] = byte(0x80U | ((cp >> 12U) & 0x3FU));
    out[2] = byte(0x80U | ((cp >> 6U) & 0x3FU));
    out[3] = byte(0x80U | (cp & 0x3FU));
    return 4;
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
}

} // namespace detail

class String {
public:
    // ヒープを使わずに持てる最大のバイト数。
    static constexpr std::size_t kSmallCapacity = 15;

    // 空文字列。
    String() noexcept = default;

    // text をコピーして持つ。
    explicit String(std::string_view text) : size_(text.size()) {
        if (text.size() <= kSmallCapacity) {
            std::memcpy(small_.data(), text.data(), text.size());
            return;
        }
        char* data = allocate(text.size());
        std::memcpy(data, text.data(), text.size());
        ptr_ = data;
    }

    // 文字列リテラル（プログラムの終わりまで残る領域）を、コピーせずに指す。
    [[nodiscard]] static String literal(std::string_view text) noexcept {
        String s;
        s.ptr_ = text.data();
        s.size_ = text.size();
        return s;
    }

    String(const String& other) noexcept
        : ptr_(other.ptr_), block_(other.block_), size_(other.size_), small_(other.small_) {
        retain();
    }

    String(String&& other) noexcept
        : ptr_(std::exchange(other.ptr_, nullptr)), block_(std::exchange(other.block_, nullptr)),
          size_(std::exchange(other.size_, 0)), small_(other.small_) {}

    String& operator=(const String& other) noexcept {
        if (this != &other) {
            String copy{other};
            swap(copy);
        }
        return *this;
    }

    String& operator=(String&& other) noexcept {
        if (this != &other) {
            String moved{std::move(other)};
            swap(moved);
        }
        return *this;
    }

    ~String() { release(); }

    [[nodiscard]] std::string_view view() const noexcept {
        return {ptr_ != nullptr ? ptr_ : small_.data(), size_};
    }

    // バイト数（文字数ではない）。
    [[nodiscard]] std::size_t size() const noexcept { return size_; }

    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    // ヒープを使わずに持っているなら true（テスト用）。
    [[nodiscard]] bool is_small() const noexcept { return ptr_ == nullptr; }

    // other とヒープのバッファを共有しているなら true（テスト用）。
    [[nodiscard]] bool shares_buffer_with(const String& other) const noexcept {
        return block_ != nullptr && block_ == other.block_;
    }

    void swap(String& other) noexcept {
        std::swap(ptr_, other.ptr_);
        std::swap(block_, other.block_);
        std::swap(size_, other.size_);
        std::swap(small_, other.small_);
    }

    friend String operator+(const String& a, const String& b) {
        if (a.empty()) {
            return b;
        }
        if (b.empty()) {
            return a;
        }
        return concat(a.view(), b.view());
    }

    friend bool operator==(const String& a, const String& b) noexcept {
        return a.view() == b.view();
    }

    // バイト列の辞書順（UTF-8 ならコードポイントの順と同じ）。
    friend std::strong_ordering operator<=>(const String& a, const String& b) noexcept {
        return a.view() <=> b.view();
    }

    // a と b をつないだ文字列。
    [[nodiscard]] static String concat(std::string_view a, std::string_view b) {
        if (a.size() > std::numeric_limits<std::size_t>::max() / 2 ||
            b.size() > std::numeric_limits<std::size_t>::max() / 2) {
            panic(KIRSCH_MSG("文字列が長すぎる", "string is too long"));
        }
        String s;
        s.size_ = a.size() + b.size();
        char* data = s.size_ <= kSmallCapacity ? s.small_.data() : s.allocate(s.size_);
        std::memcpy(data, a.data(), a.size());
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        std::memcpy(data + a.size(), b.data(), b.size());
        if (data != s.small_.data()) {
            s.ptr_ = data;
        }
        return s;
    }

private:
    // ヒープのバッファの先頭。この直後に文字列のバイト列が続く。
    struct Block {
        std::atomic<std::size_t> refs{1};
    };

    // size バイトのバッファを確保して block_ に入れ、バイト列を書く場所を返す。
    char* allocate(std::size_t size) {
        if (size > std::numeric_limits<std::size_t>::max() - sizeof(Block)) {
            panic(KIRSCH_MSG("文字列が長すぎる", "string is too long"));
        }
        void* memory = ::operator new(sizeof(Block) + size);
        block_ = new (memory) Block{};
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return reinterpret_cast<char*>(block_ + 1);
    }

    void retain() const noexcept {
        if (block_ != nullptr) {
            block_->refs.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void release() noexcept {
        if (block_ != nullptr && block_->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            block_->~Block();
            ::operator delete(block_);
        }
        block_ = nullptr;
    }

    // ヒープのバッファか文字列リテラルを指す。短い文字列なら nullptr で、small_ に持つ。
    const char* ptr_ = nullptr;
    // ヒープのバッファ。短い文字列と文字列リテラルなら nullptr。
    Block* block_ = nullptr;
    std::size_t size_ = 0;
    std::array<char, kSmallCapacity> small_{};
};

// 文字列のバイト数（`s.len`）。i32 に収まらなければ panic。
[[nodiscard]] inline std::int32_t len(const String& s,
                                      std::source_location loc = std::source_location::current()) {
    if (s.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        panic(KIRSCH_MSG("長さが int に収まらない", "length does not fit in int"), loc);
    }
    return static_cast<std::int32_t>(s.size());
}

} // namespace kirsch::rt
