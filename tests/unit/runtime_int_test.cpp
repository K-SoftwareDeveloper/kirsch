// ランタイムの整数演算（kirsch/int.hpp）。オーバーフローを検出する設定。
// panic する場合は別のプロセスで確かめる（runtime_panic_test.cpp）。

#define KIRSCH_OVERFLOW_CHECKS 1 // NOLINT(cppcoreguidelines-macro-usage)

#include <kirsch/convert.hpp>
#include <kirsch/int.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <type_traits>

namespace rt = kirsch::rt;

namespace {

static_assert(rt::kOverflowChecks);

// 引数と同じ型を返す（int に格上げされない）。
static_assert(std::is_same_v<decltype(rt::add(std::int8_t{}, std::int8_t{})), std::int8_t>);
static_assert(std::is_same_v<decltype(rt::mul(std::uint16_t{}, std::uint16_t{})), std::uint16_t>);
static_assert(std::is_same_v<decltype(rt::shl(std::uint8_t{}, std::int64_t{})), std::uint8_t>);
static_assert(std::is_same_v<decltype(rt::bit_not(std::uint8_t{})), std::uint8_t>);
static_assert(std::is_same_v<decltype(rt::neg(std::int16_t{})), std::int16_t>);

} // namespace

TEST_CASE("runtime int: arithmetic without overflow", "[runtime]") {
    CHECK(rt::add(2, 3) == 5);
    CHECK(rt::sub(2, 3) == -1);
    CHECK(rt::mul(-4, 5) == -20);
    CHECK(rt::add(std::int8_t{100}, std::int8_t{27}) == 127);
    CHECK(rt::sub(std::int8_t{-100}, std::int8_t{28}) == -128);
    CHECK(rt::mul(std::uint16_t{255}, std::uint16_t{257}) == 65535);
    CHECK(rt::neg(std::int8_t{-127}) == 127);
    CHECK(rt::add(std::numeric_limits<std::uint64_t>::max() - 1, std::uint64_t{1}) ==
          std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("runtime int: division truncates toward zero", "[runtime]") {
    CHECK(rt::div(7, 2) == 3);
    CHECK(rt::div(-7, 2) == -3);
    CHECK(rt::rem(7, 2) == 1);
    CHECK(rt::rem(-7, 2) == -1);
    CHECK(rt::rem(7, -2) == 1);
    CHECK(rt::div(std::int8_t{-128}, std::int8_t{2}) == -64);
    CHECK(rt::div(std::numeric_limits<std::int32_t>::min(), 1) ==
          std::numeric_limits<std::int32_t>::min());
}

TEST_CASE("runtime int: shifts", "[runtime]") {
    CHECK(rt::shl(1, 4) == 16);
    CHECK(rt::shl(1, 31) == std::numeric_limits<std::int32_t>::min()); // はみ出しは検出しない
    CHECK(rt::shl(std::uint8_t{0xFF}, 4) == 0xF0);
    CHECK(rt::shl(std::int8_t{1}, std::uint64_t{7}) == -128);
    CHECK(rt::shr(-16, 2) == -4); // 算術シフト
    CHECK(rt::shr(std::int8_t{-128}, 7) == -1);
    CHECK(rt::shr(std::uint8_t{0x80}, std::int8_t{7}) == 1);
    CHECK(rt::shr(std::numeric_limits<std::uint64_t>::max(), 63) == 1);
}

TEST_CASE("runtime int: bit operations", "[runtime]") {
    CHECK(rt::bit_and(0b1100, 0b1010) == 0b1000);
    CHECK(rt::bit_or(0b1100, 0b1010) == 0b1110);
    CHECK(rt::bit_xor(0b1100, 0b1010) == 0b0110);
    CHECK(rt::bit_not(std::uint8_t{0x0F}) == 0xF0);
    CHECK(rt::bit_not(0) == -1);
}

TEST_CASE("runtime int: increment and decrement", "[runtime]") {
    int x = 5;
    CHECK(rt::pre_inc(x) == 6);
    CHECK(x == 6);
    CHECK(rt::post_inc(x) == 6);
    CHECK(x == 7);
    CHECK(rt::pre_dec(x) == 6);
    CHECK(x == 6);
    CHECK(rt::post_dec(x) == 6);
    CHECK(x == 5);

    std::uint8_t small = 254;
    CHECK(rt::pre_inc(small) == 255);
}

TEST_CASE("runtime convert: values that fit", "[runtime]") {
    CHECK(rt::convert<std::int64_t>(std::int32_t{-5}) == -5);
    CHECK(rt::convert<std::uint8_t>(255) == 255);
    CHECK(rt::convert<std::int8_t>(-128) == -128);
    CHECK(rt::convert<double>(3) == 3.0);
    CHECK(rt::convert<std::int32_t>(-2.9) == -2);
    CHECK(rt::convert<std::int32_t>(2.9F) == 2);
    CHECK(rt::convert<std::uint8_t>(255.9) == 255);
    CHECK(rt::convert<std::int64_t>(-9223372036854775808.0) ==
          std::numeric_limits<std::int64_t>::min());
    CHECK(rt::convert<float>(0.5) == 0.5F);
    CHECK(rt::convert<float>(1e300) == std::numeric_limits<float>::infinity());
    CHECK(rt::convert<double>(0.25F) == 0.25);
    CHECK(rt::convert<std::uint32_t>(U'あ') == 0x3042U);
    CHECK(rt::convert<char32_t>(0x41) == U'A');
    CHECK(rt::convert<char32_t>(0x10FFFFU) == U'\U0010FFFF');
}
