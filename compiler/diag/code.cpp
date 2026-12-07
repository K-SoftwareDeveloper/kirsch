#include "diag/code.hpp"

#include <array>
#include <cstddef>

namespace kirsch::diag {

namespace {

constexpr std::array kCodes{
    CodeInfo{
        .code = Code::CannotReadFile,
        .id = "E0001",
        .summary = "ソースファイルを読み込めない",
    },
    CodeInfo{
        .code = Code::InvalidUtf8,
        .id = "E0002",
        .summary = "ソースファイルが UTF-8 として正しくない",
    },
};

// 表の i 番目が Code の値 i に当たること（code_info() が添字で引くため）
consteval bool table_matches_enum() {
    for (std::size_t i = 0; i < kCodes.size(); ++i) {
        if (static_cast<std::size_t>(kCodes.at(i).code) != i) {
            return false;
        }
    }
    return true;
}

static_assert(table_matches_enum(), "kCodes は Code と同じ順で並べること");

consteval bool ids_are_unique() {
    for (std::size_t i = 0; i < kCodes.size(); ++i) {
        for (std::size_t j = i + 1; j < kCodes.size(); ++j) {
            if (kCodes.at(i).id == kCodes.at(j).id) {
                return false;
            }
        }
    }
    return true;
}

static_assert(ids_are_unique(), "エラーコードの文字列が重複している");

} // namespace

const CodeInfo& code_info(Code code) {
    return kCodes.at(static_cast<std::size_t>(code));
}

std::span<const CodeInfo> all_codes() {
    return kCodes;
}

} // namespace kirsch::diag
