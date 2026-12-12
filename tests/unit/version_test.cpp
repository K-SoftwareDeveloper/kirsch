#include <kirx/version.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

TEST_CASE("kirx::version は CMake のプロジェクトのバージョンと一致する", "[version]") {
    CHECK(kirx::version == std::string_view{KIRX_EXPECTED_VERSION});
}
