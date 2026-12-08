// ランタイムの kirsch::rt::Defer のテスト。
#include "kirsch/defer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

using kirsch::rt::Defer;

TEST_CASE("Defer はスコープを抜けるときに実行する", "[runtime][defer]") {
    std::string log;
    {
        const Defer first{[&] { log += '1'; }};
        const Defer second{[&] { log += '2'; }};
        log += '0';
    }
    CHECK(log == "021");
}

TEST_CASE("Defer はループの繰り返しごとに実行する", "[runtime][defer]") {
    std::string log;
    for (int i = 0; i < 3; ++i) {
        const Defer d{[&] { log += std::to_string(i); }};
        if (i == 1) {
            continue;
        }
        log += 'x';
    }
    CHECK(log == "x01x2");
}
