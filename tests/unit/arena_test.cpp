#include "ast/arena.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using kirsch::ast::Arena;

namespace {

bool is_aligned(const void* p, std::size_t align) {
    return reinterpret_cast<std::uintptr_t>(p) % align == 0;
}

struct Point {
    int x = 0;
    int y = 0;

    Point(int px, int py) : x(px), y(py) {}
};

struct alignas(16) Wide {
    std::array<std::byte, 16> data{};
};

} // namespace

TEST_CASE("Arena::make はコンストラクタに引数を渡して作る", "[arena]") {
    Arena arena;
    const auto* p = arena.make<Point>(3, 4);
    REQUIRE(p != nullptr);
    CHECK(p->x == 3);
    CHECK(p->y == 4);
    CHECK(arena.bytes_allocated() == sizeof(Point));
}

TEST_CASE("Arena の確保は型の揃えを守る", "[arena]") {
    Arena arena;
    // char を挟んで、次の確保の位置をずらしてから確かめる
    for (int i = 0; i < 100; ++i) {
        (void)arena.allocate(1, 1);
        CHECK(is_aligned(arena.make<Wide>(), alignof(Wide)));
        (void)arena.allocate(3, 1);
        CHECK(is_aligned(arena.make<std::uint64_t>(std::uint64_t{7}), alignof(std::uint64_t)));
    }
}

TEST_CASE("Arena で作ったものは後の確保で上書きされない", "[arena]") {
    Arena arena;
    std::vector<int*> values;
    // ブロックを何個もまたぐ量を確保する
    constexpr int kCount = 100'000;
    values.reserve(kCount);
    for (int i = 0; i < kCount; ++i) {
        values.push_back(arena.make<int>(i));
    }
    CHECK(arena.block_count() > 1);
    int expected = 0;
    for (const int* v : values) {
        REQUIRE(*v == expected);
        ++expected;
    }
}

TEST_CASE("Arena はブロックより大きな確保もできる", "[arena]") {
    Arena arena;
    (void)arena.make<int>(1);
    const std::size_t blocks_before = arena.block_count();

    constexpr std::size_t kLarge = Arena::kBlockSize * 2;
    const std::span<std::byte> big{static_cast<std::byte*>(arena.allocate(kLarge, 1)), kLarge};
    big.front() = std::byte{1};
    big.back() = std::byte{2};
    CHECK(arena.block_count() == blocks_before + 1);

    // 大きな確保の後も、今のブロックの残りが続けて使われる
    const int* small = arena.make<int>(2);
    CHECK(arena.block_count() == blocks_before + 1);
    CHECK(*small == 2);
    CHECK(big.front() == std::byte{1});
    CHECK(big.back() == std::byte{2});
}

TEST_CASE("Arena::copy は span の中身をコピーする", "[arena]") {
    Arena arena;
    std::vector<int> source{1, 2, 3};
    const std::span<int> copied = arena.copy(source);
    source.assign({9, 9, 9});

    CHECK(std::vector<int>(copied.begin(), copied.end()) == std::vector<int>{1, 2, 3});

    const std::vector<int> empty;
    CHECK(arena.copy(empty).empty());
}

TEST_CASE("Arena::copy は文字列をコピーする", "[arena]") {
    Arena arena;
    std::string source = "kirsch";
    const std::string_view copied = arena.copy(std::string_view{source});
    source = "changed";

    CHECK(copied == "kirsch");
    CHECK(arena.copy(std::string_view{}).empty());
}
