// tests/cases/cpp_interop.kirsch が使う C++ のヘッダ（`import cpp "cpp_interop.hpp"`）。
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace demo {

// C++ の型（kirsch では値として扱う）
struct Counter {
    int count = 0;
    std::string label;
    static constexpr int limit = 100;

    explicit Counter(std::string l) : label(std::move(l)) {}

    Counter(std::string l, int start) : count(start), label(std::move(l)) {}

    void add(int n) { count += n; }

    [[nodiscard]] std::string describe() const { return label + "=" + std::to_string(count); }

    static Counter named(std::string_view name) { return Counter{std::string{name}}; }

    bool operator==(const Counter& other) const { return count == other.count; }

    Counter operator+(const Counter& other) const {
        return Counter{label + "+" + other.label, count + other.count};
    }
};

inline std::string greet(std::string_view name) {
    return "hello, " + std::string{name};
}

inline const char* version() {
    return "1.2";
}

inline long long twice(long long n) {
    return n * 2;
}

inline void bump(int& n) {
    ++n;
}

inline std::size_t count_bytes(const char* s) {
    std::size_t n = 0;
    while (s[n] != '\0') {
        ++n;
    }
    return n;
}

} // namespace demo
