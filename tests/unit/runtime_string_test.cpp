// ランタイムの文字列 kirsch::rt::String のテスト。
#include "kirsch/string.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <utility>

using kirsch::rt::String;

namespace {

// SSO に収まらない長さの文字列。
std::string long_text() {
    return std::string(40, 'x'); // NOLINT(modernize-return-braced-init-list): {} だと 2 文字になる
}

} // namespace

TEST_CASE("短い文字列はヒープを使わない", "[runtime][string]") {
    const String empty;
    CHECK(empty.view().empty());
    CHECK(empty.is_small());

    const String s{std::string_view{"hello"}};
    CHECK(s.view() == "hello");
    CHECK(s.is_small());

    const String full{std::string(String::kSmallCapacity, 'a')};
    CHECK(full.is_small());
    const String over{std::string(String::kSmallCapacity + 1, 'a')};
    CHECK_FALSE(over.is_small());
}

TEST_CASE("長い文字列のコピーはバッファを共有する", "[runtime][string]") {
    const std::string text = long_text();
    const String a{text};
    String b = a;
    CHECK(b.view() == text);
    CHECK(b.shares_buffer_with(a));

    String c;
    c = b;
    CHECK(c.shares_buffer_with(a));

    String d = std::move(c);
    CHECK(d.shares_buffer_with(a));
    CHECK(c.view().empty()); // NOLINT(bugprone-use-after-move,hicpp-invalid-access-moved)

    b = String{std::string_view{"short"}};
    CHECK(b.view() == "short");
    CHECK(a.view() == text);
    CHECK(d.view() == text);
}

TEST_CASE("文字列リテラルはコピーしない", "[runtime][string]") {
    static constexpr std::string_view kText = "a literal that is longer than the small buffer";
    const String s = String::literal(kText);
    CHECK(s.view().data() == kText.data());
    const String t = s; // NOLINT(performance-unnecessary-copy-initialization)
    CHECK(t.view().data() == kText.data());
}

TEST_CASE("NUL 文字を含められる", "[runtime][string]") {
    const String s{std::string_view{"a\0b", 3}};
    CHECK(s.size() == 3);
    CHECK(s.view() == std::string_view{"a\0b", 3});
}

TEST_CASE("連結と比較", "[runtime][string]") {
    const String a{std::string_view{"foo"}};
    const String b{std::string_view{"bar"}};
    CHECK((a + b).view() == "foobar");
    CHECK((a + String{}).view() == "foo");
    CHECK((String{} + b).view() == "bar");
    const std::string text = long_text();
    const String long_a{text};
    CHECK((long_a + String{}).shares_buffer_with(long_a));
    CHECK((long_a + a).view() == text + "foo");
    CHECK((a + long_a).size() == text.size() + 3);

    CHECK(a == String{std::string_view{"foo"}});
    CHECK(a != b);
    CHECK(b < a);
    CHECK(String{} < a);
    CHECK(String::literal("foo") == a);
}

TEST_CASE("自分自身への代入", "[runtime][string]") {
    const std::string text = long_text();
    String s{text};
    const String& alias = s;
    s = alias;
    CHECK(s.view() == text);
    s = s + s;
    CHECK(s.size() == text.size() * 2);
}

TEST_CASE("len は i32 で返す", "[runtime][string]") {
    CHECK(kirsch::rt::len(String{std::string_view{"héllo"}}) == 6);
}
