// ランタイムの辞書 kirsch::rt::Map と集合 kirsch::rt::Set のテスト。
#include "kirsch/map.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <vector>

using kirsch::rt::List;
using kirsch::rt::Map;
using kirsch::rt::Set;
using kirsch::rt::String;

namespace {

template <typename T>
std::vector<T> items(const List<T>& list) {
    return {list.begin(), list.end()};
}

} // namespace

TEST_CASE("辞書を読み書きする", "[runtime][map]") {
    Map<String, int> m{{String{"b"}, 2}, {String{"a"}, 1}, {String{"b"}, 3}};
    CHECK(m.size() == 2);
    CHECK(m.get(String{"b"}) == 3); // 同じキーは後ろの値
    CHECK(m.find(String{"a"}) == std::optional{1});
    CHECK(m.find(String{"z"}) == std::nullopt);
    m.set(String{"c"}, 30);
    m.at_mut(String{"a"}) += 10;
    CHECK(items(m.keys()) == std::vector{String{"a"}, String{"b"}, String{"c"}});
    CHECK(items(m.values()) == std::vector{11, 3, 30});
    CHECK(m.remove(String{"b"}));
    CHECK_FALSE(m.remove(String{"b"}));
    CHECK_FALSE(m.contains(String{"b"}));
    CHECK(kirsch::rt::len(m) == 2);
    m.clear();
    CHECK(m.empty());
}

TEST_CASE("辞書のコピーは書き換えるまで中身を共有する", "[runtime][map]") {
    const Map<int, int> a{{1, 10}};
    Map<int, int> b = a;
    CHECK(a.shares_buffer_with(b));
    b.set(2, 20);
    CHECK_FALSE(a.shares_buffer_with(b));
    CHECK(a.size() == 1);
    CHECK(b.size() == 2);
    Map<int, int> c = a;
    c.at_mut(1) = 99;
    CHECK(a.get(1) == 10);
    CHECK(c.get(1) == 99);
}

TEST_CASE("集合", "[runtime][set]") {
    Set<int> s{3, 1, 3};
    CHECK(s.size() == 2);
    CHECK(s.insert(2));
    CHECK_FALSE(s.insert(2));
    CHECK(items(s.items()) == std::vector{1, 2, 3});
    Set<int> t = s;
    CHECK(t.shares_buffer_with(s));
    CHECK(t.remove(1));
    CHECK_FALSE(t.remove(1));
    CHECK(s.contains(1));
    CHECK_FALSE(t.contains(1));
    CHECK(kirsch::rt::len(t) == 2);
}
