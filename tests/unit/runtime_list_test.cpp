// ランタイムのリスト kirsch::rt::List のテスト。範囲外の panic は runtime_panic_test.cpp
// で確かめる。
#include "kirsch/list.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

using kirsch::rt::List;
using kirsch::rt::String;

namespace {

std::vector<int> items(const List<int>& list) {
    return {list.begin(), list.end()};
}

} // namespace

TEST_CASE("リストの要素を読み書きする", "[runtime][list]") {
    List<int> xs{1, 2, 3};
    CHECK(xs.size() == 3);
    CHECK(xs.get(0) == 1);
    CHECK(xs.get(std::uint8_t{2}) == 3);
    xs.at_mut(1) = 20;
    xs.push(4);
    CHECK(items(xs) == std::vector{1, 20, 3, 4});
    CHECK(xs.pop() == 4);
    CHECK(xs.contains(20));
    CHECK_FALSE(xs.contains(2));
    xs.clear();
    CHECK(xs.empty());
    CHECK(kirsch::rt::len(xs) == 0);
    xs.push(7);
    CHECK(items(xs) == std::vector{7});
}

TEST_CASE("リストのコピーは書き換えるまでバッファを共有する", "[runtime][list]") {
    const List<int> a{1, 2, 3};
    List<int> b = a;
    CHECK(b.shares_buffer_with(a));
    b.at_mut(0) = 100;
    CHECK_FALSE(b.shares_buffer_with(a));
    CHECK(items(a) == std::vector{1, 2, 3});
    CHECK(items(b) == std::vector{100, 2, 3});

    List<int> c = a;
    c.push(4);
    CHECK(items(a) == std::vector{1, 2, 3});
    CHECK(items(c) == std::vector{1, 2, 3, 4});

    // 共有していなければ複製しない
    const int* before = c.begin();
    c.at_mut(0) = 0;
    CHECK(c.begin() == before);
}

TEST_CASE("リストのリスト", "[runtime][list]") {
    List<List<int>> xss{{1}, {2, 3}};
    const List<List<int>> copy = xss;
    xss.at_mut(1).push(4);
    CHECK(items(xss.get(1)) == std::vector{2, 3, 4});
    CHECK(items(copy.get(1)) == std::vector{2, 3});
}

TEST_CASE("文字列を区切る", "[runtime][list][string]") {
    const List<String> parts =
        kirsch::rt::split(String{std::string_view{"a,,b,"}}, String{std::string_view{","}});
    REQUIRE(parts.size() == 4);
    CHECK(parts.get(0).view() == "a");
    CHECK(parts.get(1).view().empty());
    CHECK(parts.get(2).view() == "b");
    CHECK(parts.get(3).view().empty());
    CHECK(kirsch::rt::contains(String{std::string_view{"hello"}}, String{std::string_view{"ell"}}));
}

TEST_CASE("文字列の文字のリスト", "[runtime][list][string]") {
    const List<char32_t> cs = kirsch::rt::chars(String{std::string_view{"aé字😀"}});
    REQUIRE(cs.size() == 4);
    CHECK(cs.get(0) == U'a');
    CHECK(cs.get(1) == U'é');
    CHECK(cs.get(2) == U'字');
    CHECK(cs.get(3) == U'😀');
    CHECK(kirsch::rt::chars(String{}).size() == 0);
}

TEST_CASE("コピーできない要素のリスト", "[runtime][list]") {
    struct Owned {
        int value = 0;
        Owned() = default;

        explicit Owned(int v) : value(v) {}

        Owned(const Owned&) = delete;
        Owned& operator=(const Owned&) = delete;
        Owned(Owned&&) noexcept = default;
        Owned& operator=(Owned&&) noexcept = default;
        ~Owned() = default;
    };

    Owned first{1};
    List<Owned> list{kirsch::rt::from_values, std::move(first), Owned{2}};
    list.push(Owned{3});
    CHECK(list.size() == 3);
    CHECK(list.get(1).value == 2);
    list.at_mut(0) = Owned{4};
    CHECK(list.pop().value == 3);
    CHECK(list.get(0).value == 4);
    const List<Owned> empty{kirsch::rt::from_values};
    CHECK(empty.empty());
}
