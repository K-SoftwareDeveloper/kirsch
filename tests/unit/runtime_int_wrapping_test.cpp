// ランタイムの整数演算（kirsch/int.hpp）。オーバーフローを検出しない（リリースビルドの）設定。
// 同じプログラムに検出する設定（runtime_int_test.cpp）が混ざっていても、別のインライン
// 名前空間に入るので互いに影響しないことも、このテストで確かめている。

#define KIRSCH_OVERFLOW_CHECKS 0 // NOLINT(cppcoreguidelines-macro-usage)

#include <kirsch/convert.hpp>
#include <kirsch/int.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>

namespace rt = kirsch::rt;

namespace {

static_assert(!rt::kOverflowChecks);

constexpr auto kI32Max = std::numeric_limits<std::int32_t>::max();
constexpr auto kI32Min = std::numeric_limits<std::int32_t>::min();

} // namespace

TEST_CASE("runtime int (wrapping): overflow wraps around", "[runtime]") {
    CHECK(rt::add(kI32Max, 1) == kI32Min);
    CHECK(rt::sub(kI32Min, 1) == kI32Max);
    CHECK(rt::mul(kI32Max, 2) == -2);
    CHECK(rt::add(std::int8_t{127}, std::int8_t{1}) == -128);
    CHECK(rt::sub(std::uint8_t{0}, std::uint8_t{1}) == 255);
    CHECK(rt::mul(std::uint16_t{65535}, std::uint16_t{65535}) == 1);
    CHECK(rt::neg(kI32Min) == kI32Min);
    CHECK(rt::div(kI32Min, -1) == kI32Min);
    CHECK(rt::rem(kI32Min, -1) == 0);
}

TEST_CASE("runtime int (wrapping): shift amount is masked", "[runtime]") {
    CHECK(rt::shl(1, 33) == 2);
    CHECK(rt::shl(std::uint8_t{1}, 9) == 2);
    CHECK(rt::shr(256, -1) == 0); // -1 & 31 == 31
}

TEST_CASE("runtime int (wrapping): increment wraps around", "[runtime]") {
    std::uint8_t x = 255;
    CHECK(rt::post_inc(x) == 255);
    CHECK(x == 0);
    std::int8_t y = -128;
    CHECK(rt::pre_dec(y) == 127);
}

TEST_CASE("runtime convert (wrapping): out-of-range values wrap or saturate", "[runtime]") {
    CHECK(rt::convert<std::uint8_t>(300) == 44);
    CHECK(rt::convert<std::int8_t>(200) == -56);
    CHECK(rt::convert<std::uint32_t>(-1) == 0xFFFFFFFFU);
    CHECK(rt::convert<std::int32_t>(1e20) == kI32Max);
    CHECK(rt::convert<std::int32_t>(-1e20) == kI32Min);
    CHECK(rt::convert<std::uint8_t>(-1.0) == 0);
    CHECK(rt::convert<std::int32_t>(std::numeric_limits<double>::quiet_NaN()) == 0);
}
