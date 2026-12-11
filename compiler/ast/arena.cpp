#include "ast/arena.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

namespace kirsch::ast {

namespace {

// p を align（2 のべき乗）の境界まで進めるのに必要なバイト数。
std::size_t padding_for(const std::byte* p, std::size_t align) {
    const auto addr = reinterpret_cast<std::uintptr_t>(p);
    return static_cast<std::size_t>((align - (addr & (align - 1))) & (align - 1));
}

} // namespace

void* Arena::allocate(std::size_t size, std::size_t align) {
    if (align == 0 || (align & (align - 1)) != 0 || align > kMaxAlign) {
        std::abort(); // 前提条件の違反
    }

    std::size_t padding = padding_for(cur_, align);
    if (cur_ == nullptr || size + padding > static_cast<std::size_t>(end_ - cur_)) {
        // 大きな確保は専用のブロックにする。今のブロックの残りを無駄にしないように、
        // 専用のブロックを作った後も cur_ / end_ は今のブロックのままにする。
        if (size > kBlockSize / 4 && cur_ != nullptr) {
            blocks_.push_back(new_block(size));
            bytes_allocated_ += size;
            return blocks_.back().get();
        }
        add_block(size > kBlockSize ? size : kBlockSize);
        padding = 0; // ブロックは kMaxAlign の境界に揃っている
    }

    std::byte* p = cur_ + padding;
    cur_ = p + size;
    bytes_allocated_ += size;
    return p;
}

std::string_view Arena::copy(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    auto* p = static_cast<char*>(allocate(text.size(), alignof(char)));
    std::memcpy(p, text.data(), text.size());
    return {p, text.size()};
}

Arena::Block Arena::new_block(std::size_t size) {
    return Block{static_cast<std::byte*>(::operator new(size, std::align_val_t{kMaxAlign}))};
}

void Arena::add_block(std::size_t size) {
    blocks_.push_back(new_block(size));
    cur_ = blocks_.back().get();
    end_ = cur_ + size;
}

} // namespace kirsch::ast
