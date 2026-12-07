#include <kirsch/version.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

TEST_CASE("kirsch::version は CMake のプロジェクトのバージョンと一致する", "[version]") {
    CHECK(kirsch::version == std::string_view{KIRSCH_EXPECTED_VERSION});
}
