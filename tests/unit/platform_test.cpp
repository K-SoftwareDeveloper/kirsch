// OS ごとに違う処理（compiler/platform/platform.hpp）と、浮動小数の読み取り
// （runtime/include/kirsch/parse_float.hpp）。どの OS でも同じ結果になることを確かめる。

#include "platform/platform.hpp"

#include <kirsch/parse_float.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace platform = kirsch::platform;

TEST_CASE("platform: 実行ファイルのパス", "[platform]") {
    const std::optional<std::filesystem::path> self = platform::executable_path();
    REQUIRE(self.has_value());
    CHECK(self->is_absolute());
    std::error_code ec;
    CHECK(std::filesystem::is_regular_file(*self, ec));
    CHECK(platform::is_executable(*self));
}

TEST_CASE("platform: PATH からプログラムを探す", "[platform]") {
    // テストを動かしている CMake（ctest）と同じ所に cmake がある
    const std::optional<std::filesystem::path> cmake = platform::find_program("cmake");
    REQUIRE(cmake.has_value());
    CHECK(platform::is_executable(*cmake));
    // パスで渡せば、そのファイルを調べる
    CHECK(platform::find_program(cmake->string()).has_value());
    CHECK_FALSE(platform::find_program("kirsch-no-such-program").has_value());
    CHECK_FALSE(platform::find_program("").has_value());
}

TEST_CASE("platform: 一時ディレクトリ", "[platform]") {
    const auto first = platform::make_temp_dir("kirsch-test-");
    const auto second = platform::make_temp_dir("kirsch-test-");
    REQUIRE(first.has_value());
    REQUIRE(second.has_value());
    CHECK(*first != *second);
    std::error_code ec;
    CHECK(std::filesystem::is_directory(*first, ec));
    CHECK(first->filename().string().starts_with("kirsch-test-"));
    std::filesystem::remove_all(*first, ec);
    std::filesystem::remove_all(*second, ec);
}

TEST_CASE("platform: 環境変数を上書きして子プロセスに渡すもの", "[platform]") {
    platform::set_env("KIRSCH_TEST_ENV_A", "親");
    platform::set_env("KIRSCH_TEST_ENV_B", "b");
    const auto all = platform::environment_with({{"KIRSCH_TEST_ENV_A", "上書き"}});
    const auto count = [&](std::string_view name) {
        return std::ranges::count_if(all, [&](const auto& entry) { return entry.first == name; });
    };
    const auto value = [&](std::string_view name) {
        const auto it =
            std::ranges::find_if(all, [&](const auto& entry) { return entry.first == name; });
        return it == all.end() ? std::string{} : it->second;
    };
    CHECK(count("KIRSCH_TEST_ENV_A") == 1);
    CHECK(value("KIRSCH_TEST_ENV_A") == "上書き");
    CHECK(value("KIRSCH_TEST_ENV_B") == "b");
    platform::set_env("KIRSCH_TEST_ENV_A", nullptr);
    platform::set_env("KIRSCH_TEST_ENV_B", nullptr);
}

TEST_CASE("platform: 終了状態とシグナル", "[platform]") {
    CHECK_FALSE(platform::terminating_signal(0).has_value());
    CHECK_FALSE(platform::terminating_signal(101).has_value());
    if constexpr (platform::kOs != platform::Os::Windows) {
        // reproc は SIGABRT（6）で止まったプロセスを 255 + 6 で返す
        CHECK(platform::terminating_signal(255 + 6) == 6);
    }
}

TEST_CASE("platform: 共有ライブラリが見つからない", "[platform]") {
    CHECK_FALSE(platform::SharedLibrary::open("libkirsch-no-such-library").has_value());
}

TEST_CASE("parse_float: from_chars と同じように読む", "[platform]") {
    const auto parse = [](std::string_view text) -> std::optional<double> {
        double value = 0;
        const char* end = text.data() + text.size();
        const auto [ptr, ec] = kirsch::rt::detail::from_chars_double(text.data(), end, value);
        if (ec != std::errc{} || ptr != end) {
            return std::nullopt;
        }
        return value;
    };
    CHECK(parse("1.5") == 1.5);
    CHECK(parse("-2") == -2.0);
    CHECK(parse("1e3") == 1000.0);
    CHECK(parse(".5") == 0.5);
    CHECK_FALSE(parse("").has_value());
    CHECK_FALSE(parse("+1").has_value());
    CHECK_FALSE(parse(" 1").has_value());
    CHECK_FALSE(parse("1.5x").has_value());
    // 16 進は読まない（`0` で止まる）
    CHECK_FALSE(parse("0x10").has_value());
    CHECK_FALSE(parse("1e999").has_value());
}
