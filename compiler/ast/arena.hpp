#pragma once

// AST 用のアリーナアロケータ（docs/tech-stack.md §2.2）。
//
// AST のノードはコンパイル中ずっと生きるので、1 つずつ解放せず、Arena が破棄されるときに
// まとめて解放する。確保は大きなブロックの先頭から順に切り出すだけなので速い。
//
// Arena はデストラクタを呼ばない。そのため、ここで作れるのはデストラクタが何もしない型
// （std::is_trivially_destructible_v を満たす型）だけに限る。可変長の子ノードの列は
// std::span、名前などの文字列は std::string_view で持ち、中身もこの Arena に置く。

#include <cstddef>
#include <memory>
#include <new>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace kirsch::ast {

class Arena {
public:
    // 1 つのブロックの大きさ。これより大きい確保は専用のブロックを作る。
    static constexpr std::size_t kBlockSize = std::size_t{64} * 1024;
    // 揃えられる境界の最大。std::max_align_t の境界は OS で違う（arm64 の macOS は 8）ので、
    // 16 バイト（SIMD の型など）は必ず揃えられるようにする。
    static constexpr std::size_t kMaxAlign =
        alignof(std::max_align_t) > 16 ? alignof(std::max_align_t) : 16;

    Arena() = default;
    ~Arena() = default;

    // 確保したメモリを指すポインタが無効にならないように、コピーもムーブもしない。
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    Arena(Arena&&) = delete;
    Arena& operator=(Arena&&) = delete;

    // size バイトを align の境界に揃えて確保する。align は 2 のべき乗で、
    // kMaxAlign 以下であること（満たさなければプログラムを異常終了する）。
    // size が 0 でも有効な（他と重複しうる）ポインタを返す。中身は初期化しない。
    [[nodiscard]] void* allocate(std::size_t size, std::size_t align);

    // T を作る。
    template <typename T, typename... Args>
    [[nodiscard]] T* make(Args&&... args) {
        static_assert(std::is_trivially_destructible_v<T>,
                      "Arena はデストラクタを呼ばないので、T は trivially destructible であること");
        void* p = allocate(sizeof(T), alignof(T));
        return ::new (p) T(std::forward<Args>(args)...);
    }

    // items をこの Arena にコピーし、そのコピーを指す span を返す。
    template <typename T>
    [[nodiscard]] std::span<T> copy(std::span<const T> items) {
        static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>,
                      "Arena にコピーできるのは trivially copyable な型だけ");
        if (items.empty()) {
            return {};
        }
        auto* p = static_cast<T*>(allocate(items.size_bytes(), alignof(T)));
        std::uninitialized_copy(items.begin(), items.end(), p);
        return {p, items.size()};
    }

    // std::vector から（構文解析で子ノードを集めてから Arena に移すときに使う）。
    template <typename T>
    [[nodiscard]] std::span<T> copy(const std::vector<T>& items) {
        return copy(std::span<const T>{items});
    }

    // text をこの Arena にコピーし、そのコピーを指す string_view を返す。
    [[nodiscard]] std::string_view copy(std::string_view text);

    // これまでに確保したバイト数の合計（揃えのための隙間は含まない）。
    [[nodiscard]] std::size_t bytes_allocated() const { return bytes_allocated_; }

    // OS から確保したブロックの数。
    [[nodiscard]] std::size_t block_count() const { return blocks_.size(); }

private:
    // size バイト以上の新しいブロックを用意し、cur_ / end_ をそこに向ける。
    void add_block(std::size_t size);

    struct BlockDeleter {
        void operator()(std::byte* p) const { ::operator delete(p, std::align_val_t{kMaxAlign}); }
    };

    using Block = std::unique_ptr<std::byte, BlockDeleter>;

    // size バイトのブロックを OS から確保する。
    [[nodiscard]] static Block new_block(std::size_t size);

    std::vector<Block> blocks_;
    // 今のブロックの未使用部分 [cur_, end_)。
    std::byte* cur_ = nullptr;
    std::byte* end_ = nullptr;
    std::size_t bytes_allocated_ = 0;
};

} // namespace kirsch::ast
