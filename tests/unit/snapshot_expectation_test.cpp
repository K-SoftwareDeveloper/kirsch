#include "snapshot/expectation.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using kirsch::snapshot::check;
using kirsch::snapshot::Expectations;
using kirsch::snapshot::parse_expectations;
using kirsch::snapshot::RunResult;
using kirsch::snapshot::split_lines;

TEST_CASE("split_lines は末尾の改行の有無を区別しない", "[snapshot]") {
    CHECK(split_lines("") == std::vector<std::string>{});
    CHECK(split_lines("a") == std::vector<std::string>{"a"});
    CHECK(split_lines("a\n") == std::vector<std::string>{"a"});
    CHECK(split_lines("a\r\nb\r\n") == std::vector<std::string>{"a", "b"});
    CHECK(split_lines("a\n\nb") == std::vector<std::string>{"a", "", "b"});
}

TEST_CASE("期待値: // expect: を上から順に読み取る", "[snapshot]") {
    const auto result = parse_expectations("println(1); // expect: 1\n"
                                           "// expect: hello world  \n"
                                           "//expect:   indented\n"
                                           "// expect:\n");
    REQUIRE(result.has_value());
    CHECK(result->output == std::vector<std::string>{"1", "hello world", "  indented", ""});
    CHECK(result->error_codes.empty());
}

TEST_CASE("期待値: // expect-error: を読み取る", "[snapshot]") {
    const auto result = parse_expectations("i64 b = a; // expect-error: E0123\n"
                                           "// expect-error:E0456\n");
    REQUIRE(result.has_value());
    CHECK(result->error_codes == std::vector<std::string>{"E0123", "E0456"});
    CHECK(result->output.empty());
}

TEST_CASE("期待値: // expect-warning: を読み取る", "[snapshot]") {
    const auto result = parse_expectations("println(1); // expect: 1\n"
                                           "// expect-warning: W0001\n");
    REQUIRE(result.has_value());
    CHECK(result->output == std::vector<std::string>{"1"});
    CHECK(result->warning_codes == std::vector<std::string>{"W0001"});
    // 警告だけを期待してもよい（出力がないことを期待する）
    CHECK(parse_expectations("// expect-warning: W0001\n").has_value());
    CHECK_FALSE(parse_expectations("// expect-warning:\n").has_value());
    CHECK_FALSE(parse_expectations("// expect-warning W0001\n").has_value());
}

TEST_CASE("check: 警告の比較", "[snapshot]") {
    const Expectations expected{.output = {"1"}, .error_codes = {}, .warning_codes = {"W0001"}};
    CHECK(check(expected, RunResult{.exit_code = 0, .out = "1\n", .err = "warning[W0001]: x\n"})
              .has_value());
    CHECK_FALSE(check(expected, RunResult{.exit_code = 0, .out = "1\n", .err = ""}).has_value());
}

TEST_CASE("期待値の書き方の誤りはエラーになる", "[snapshot]") {
    SECTION("期待値がない") {
        const auto result = parse_expectations("// ただのコメント\nvoid main() {}\n");
        REQUIRE_FALSE(result.has_value());
        CHECK_THAT(result.error(), ContainsSubstring("期待値がない"));
    }
    SECTION("expect と expect-error の混在") {
        const auto result = parse_expectations("// expect: 1\n// expect-error: E0123\n");
        REQUIRE_FALSE(result.has_value());
        CHECK_THAT(result.error(), ContainsSubstring("混ぜられない"));
    }
    SECTION("未知の指示は行番号付きで報告する") {
        const auto result = parse_expectations("// expect: 1\n// expect 2\n");
        REQUIRE_FALSE(result.has_value());
        CHECK_THAT(result.error(), ContainsSubstring("2 行目"));
        CHECK_THAT(result.error(), ContainsSubstring("未知の指示"));
    }
    SECTION("エラーコードがない") {
        const auto result = parse_expectations("// expect-error:\n");
        REQUIRE_FALSE(result.has_value());
    }
    SECTION("1行に複数のエラーコード") {
        const auto result = parse_expectations("// expect-error: E0001 E0002\n");
        REQUIRE_FALSE(result.has_value());
    }
}

TEST_CASE("check: 出力の比較", "[snapshot]") {
    const Expectations expected{.output = {"1", "2"}, .error_codes = {}, .warning_codes = {}};

    CHECK(check(expected, RunResult{.exit_code = 0, .out = "1\n2\n", .err = ""}).has_value());
    CHECK(check(expected, RunResult{.exit_code = 0, .out = "1\n2", .err = ""}).has_value());

    const auto wrong = check(expected, RunResult{.exit_code = 0, .out = "1\n3\n", .err = ""});
    REQUIRE_FALSE(wrong.has_value());
    CHECK_THAT(wrong.error(), ContainsSubstring("2 行目"));

    CHECK_FALSE(check(expected, RunResult{.exit_code = 0, .out = "1\n", .err = ""}).has_value());
    CHECK_FALSE(
        check(expected, RunResult{.exit_code = 0, .out = "1\n2\n3\n", .err = ""}).has_value());
    CHECK_FALSE(check(expected, RunResult{.exit_code = 1, .out = "1\n2\n", .err = ""}).has_value());
}

TEST_CASE("check: エラーコードの比較", "[snapshot]") {
    const Expectations expected{.output = {}, .error_codes = {"E0123"}, .warning_codes = {}};

    CHECK(check(expected, RunResult{.exit_code = 1, .out = "", .err = "error[E0123]: x\n"})
              .has_value());
    // コンパイルが成功したら不合格
    CHECK_FALSE(check(expected, RunResult{.exit_code = 0, .out = "", .err = "error[E0123]: x\n"})
                    .has_value());
    // 単語として一致しなければ不合格
    CHECK_FALSE(check(expected, RunResult{.exit_code = 1, .out = "", .err = "error[E01234]: x\n"})
                    .has_value());
    CHECK_FALSE(check(expected, RunResult{.exit_code = 1, .out = "", .err = "error[XE0123]: x\n"})
                    .has_value());
}

TEST_CASE("expect で始まる普通のコメントは指示とみなさない", "[snapshot]") {
    const auto result = parse_expectations("// expected value is below\n"
                                           "// expectation: none\n" // 書き損じ（コロン付き）
                                           "// expect: 1\n");
    REQUIRE_FALSE(result.has_value());
    CHECK_THAT(result.error(), ContainsSubstring("2 行目"));

    const auto ok = parse_expectations("// expected value is below\n// expect: 1\n");
    REQUIRE(ok.has_value());
    CHECK(ok->output == std::vector<std::string>{"1"});
}
