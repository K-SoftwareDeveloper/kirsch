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
    CodeInfo{
        .code = Code::UnexpectedCharacter,
        .id = "E0100",
        .summary = "ソースコードに使えない文字がある",
    },
    CodeInfo{
        .code = Code::UnterminatedBlockComment,
        .id = "E0101",
        .summary = "ブロックコメント `/* */` が閉じていない",
    },
    CodeInfo{
        .code = Code::UnterminatedString,
        .id = "E0102",
        .summary = "文字列リテラルが閉じていない",
    },
    CodeInfo{
        .code = Code::InvalidEscape,
        .id = "E0103",
        .summary = "文字列リテラルのエスケープが正しくない",
    },
    CodeInfo{
        .code = Code::InvalidNumber,
        .id = "E0104",
        .summary = "数値リテラルの書き方が正しくない",
    },
    CodeInfo{
        .code = Code::InvalidNumericSuffix,
        .id = "E0105",
        .summary = "数値リテラルの型サフィックスが正しくない",
    },
    CodeInfo{
        .code = Code::NumberTooLarge,
        .id = "E0106",
        .summary = "数値リテラルの値が大きすぎる",
    },
    CodeInfo{
        .code = Code::UnsupportedLiteral,
        .id = "E0107",
        .summary = "まだ対応していないリテラル",
    },
    CodeInfo{
        .code = Code::ExpectedToken,
        .id = "E0200",
        .summary = "必要な記号・識別子がない（`;` や `)` の書き忘れなど）",
    },
    CodeInfo{
        .code = Code::ExpectedExpression,
        .id = "E0201",
        .summary = "式が必要なところに式がない",
    },
    CodeInfo{
        .code = Code::ExpectedType,
        .id = "E0202",
        .summary = "型が必要なところに型がない",
    },
    CodeInfo{
        .code = Code::ExpectedDeclaration,
        .id = "E0203",
        .summary = "ファイルのトップレベルに宣言以外のものがある",
    },
    CodeInfo{
        .code = Code::UnsupportedSyntax,
        .id = "E0204",
        .summary = "まだ対応していない構文",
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
