#include "shout.hpp"

#include <cctype>
#include <stdexcept>

namespace {
int count = 0;
} // namespace

std::string shout(const std::string& s) {
    if (s.empty()) {
        throw std::invalid_argument("空の文字列");
    }
    ++count;
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out + "!";
}

int shout_count() {
    return count;
}
