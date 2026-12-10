#include "lexer/token.hpp"

#include "i18n/i18n.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

namespace kirsch::lexer {

namespace {

struct FixedSpelling {
    TokenKind kind;
    std::string_view spelling;
};

// 綴りが決まっているトークン（予約語と記号）。TokenKind と同じ順に並べる。
constexpr std::array kFixedSpellings{
    FixedSpelling{.kind = TokenKind::KwAuto, .spelling = "auto"},
    FixedSpelling{.kind = TokenKind::KwBreak, .spelling = "break"},
    FixedSpelling{.kind = TokenKind::KwCase, .spelling = "case"},
    FixedSpelling{.kind = TokenKind::KwClass, .spelling = "class"},
    FixedSpelling{.kind = TokenKind::KwConst, .spelling = "const"},
    FixedSpelling{.kind = TokenKind::KwContinue, .spelling = "continue"},
    FixedSpelling{.kind = TokenKind::KwDefault, .spelling = "default"},
    FixedSpelling{.kind = TokenKind::KwDefer, .spelling = "defer"},
    FixedSpelling{.kind = TokenKind::KwElse, .spelling = "else"},
    FixedSpelling{.kind = TokenKind::KwEnum, .spelling = "enum"},
    FixedSpelling{.kind = TokenKind::KwEscaping, .spelling = "escaping"},
    FixedSpelling{.kind = TokenKind::KwExtern, .spelling = "extern"},
    FixedSpelling{.kind = TokenKind::KwFalse, .spelling = "false"},
    FixedSpelling{.kind = TokenKind::KwFn, .spelling = "fn"},
    FixedSpelling{.kind = TokenKind::KwFor, .spelling = "for"},
    FixedSpelling{.kind = TokenKind::KwIf, .spelling = "if"},
    FixedSpelling{.kind = TokenKind::KwImport, .spelling = "import"},
    FixedSpelling{.kind = TokenKind::KwIn, .spelling = "in"},
    FixedSpelling{.kind = TokenKind::KwInterface, .spelling = "interface"},
    FixedSpelling{.kind = TokenKind::KwMatch, .spelling = "match"},
    FixedSpelling{.kind = TokenKind::KwNull, .spelling = "null"},
    FixedSpelling{.kind = TokenKind::KwOverride, .spelling = "override"},
    FixedSpelling{.kind = TokenKind::KwPanic, .spelling = "panic"},
    FixedSpelling{.kind = TokenKind::KwPrivate, .spelling = "private"},
    FixedSpelling{.kind = TokenKind::KwProtected, .spelling = "protected"},
    FixedSpelling{.kind = TokenKind::KwPublic, .spelling = "public"},
    FixedSpelling{.kind = TokenKind::KwRef, .spelling = "ref"},
    FixedSpelling{.kind = TokenKind::KwReturn, .spelling = "return"},
    FixedSpelling{.kind = TokenKind::KwSelf, .spelling = "self"},
    FixedSpelling{.kind = TokenKind::KwShared, .spelling = "shared"},
    FixedSpelling{.kind = TokenKind::KwStatic, .spelling = "static"},
    FixedSpelling{.kind = TokenKind::KwStruct, .spelling = "struct"},
    FixedSpelling{.kind = TokenKind::KwSuper, .spelling = "super"},
    FixedSpelling{.kind = TokenKind::KwThis, .spelling = "this"},
    FixedSpelling{.kind = TokenKind::KwTrue, .spelling = "true"},
    FixedSpelling{.kind = TokenKind::KwUnique, .spelling = "unique"},
    FixedSpelling{.kind = TokenKind::KwUnsafe, .spelling = "unsafe"},
    FixedSpelling{.kind = TokenKind::KwVirtual, .spelling = "virtual"},
    FixedSpelling{.kind = TokenKind::KwWeak, .spelling = "weak"},
    FixedSpelling{.kind = TokenKind::KwWhile, .spelling = "while"},
    FixedSpelling{.kind = TokenKind::LParen, .spelling = "("},
    FixedSpelling{.kind = TokenKind::RParen, .spelling = ")"},
    FixedSpelling{.kind = TokenKind::LBrace, .spelling = "{"},
    FixedSpelling{.kind = TokenKind::RBrace, .spelling = "}"},
    FixedSpelling{.kind = TokenKind::LBracket, .spelling = "["},
    FixedSpelling{.kind = TokenKind::RBracket, .spelling = "]"},
    FixedSpelling{.kind = TokenKind::Semicolon, .spelling = ";"},
    FixedSpelling{.kind = TokenKind::Comma, .spelling = ","},
    FixedSpelling{.kind = TokenKind::Colon, .spelling = ":"},
    FixedSpelling{.kind = TokenKind::ColonColon, .spelling = "::"},
    FixedSpelling{.kind = TokenKind::Dot, .spelling = "."},
    FixedSpelling{.kind = TokenKind::DotDot, .spelling = ".."},
    FixedSpelling{.kind = TokenKind::Question, .spelling = "?"},
    FixedSpelling{.kind = TokenKind::QuestionDot, .spelling = "?."},
    FixedSpelling{.kind = TokenKind::QuestionQuestion, .spelling = "??"},
    FixedSpelling{.kind = TokenKind::FatArrow, .spelling = "=>"},
    FixedSpelling{.kind = TokenKind::Arrow, .spelling = "->"},
    FixedSpelling{.kind = TokenKind::Equal, .spelling = "="},
    FixedSpelling{.kind = TokenKind::EqualEqual, .spelling = "=="},
    FixedSpelling{.kind = TokenKind::Bang, .spelling = "!"},
    FixedSpelling{.kind = TokenKind::BangEqual, .spelling = "!="},
    FixedSpelling{.kind = TokenKind::Less, .spelling = "<"},
    FixedSpelling{.kind = TokenKind::LessEqual, .spelling = "<="},
    FixedSpelling{.kind = TokenKind::LessLess, .spelling = "<<"},
    FixedSpelling{.kind = TokenKind::LessLessEqual, .spelling = "<<="},
    FixedSpelling{.kind = TokenKind::Greater, .spelling = ">"},
    FixedSpelling{.kind = TokenKind::GreaterEqual, .spelling = ">="},
    FixedSpelling{.kind = TokenKind::GreaterGreater, .spelling = ">>"},
    FixedSpelling{.kind = TokenKind::GreaterGreaterEqual, .spelling = ">>="},
    FixedSpelling{.kind = TokenKind::Plus, .spelling = "+"},
    FixedSpelling{.kind = TokenKind::PlusEqual, .spelling = "+="},
    FixedSpelling{.kind = TokenKind::PlusPlus, .spelling = "++"},
    FixedSpelling{.kind = TokenKind::Minus, .spelling = "-"},
    FixedSpelling{.kind = TokenKind::MinusEqual, .spelling = "-="},
    FixedSpelling{.kind = TokenKind::MinusMinus, .spelling = "--"},
    FixedSpelling{.kind = TokenKind::Star, .spelling = "*"},
    FixedSpelling{.kind = TokenKind::StarEqual, .spelling = "*="},
    FixedSpelling{.kind = TokenKind::Slash, .spelling = "/"},
    FixedSpelling{.kind = TokenKind::SlashEqual, .spelling = "/="},
    FixedSpelling{.kind = TokenKind::Percent, .spelling = "%"},
    FixedSpelling{.kind = TokenKind::PercentEqual, .spelling = "%="},
    FixedSpelling{.kind = TokenKind::Amp, .spelling = "&"},
    FixedSpelling{.kind = TokenKind::AmpEqual, .spelling = "&="},
    FixedSpelling{.kind = TokenKind::AmpAmp, .spelling = "&&"},
    FixedSpelling{.kind = TokenKind::Pipe, .spelling = "|"},
    FixedSpelling{.kind = TokenKind::PipeEqual, .spelling = "|="},
    FixedSpelling{.kind = TokenKind::PipePipe, .spelling = "||"},
    FixedSpelling{.kind = TokenKind::Caret, .spelling = "^"},
    FixedSpelling{.kind = TokenKind::CaretEqual, .spelling = "^="},
    FixedSpelling{.kind = TokenKind::Tilde, .spelling = "~"},
};

constexpr auto kFirstFixed = static_cast<std::size_t>(TokenKind::KwAuto);

// 予約語の部分。keyword_kind() で二分探索する。
constexpr std::size_t kKeywordCount =
    static_cast<std::size_t>(TokenKind::KwWhile) - kFirstFixed + 1;

constexpr std::span<const FixedSpelling> keywords() {
    return std::span{kFixedSpellings}.first(kKeywordCount);
}

// 表の i 番目が TokenKind の値 kFirstFixed + i に当たり、最後の記号で終わること
consteval bool table_matches_enum() {
    for (std::size_t i = 0; i < kFixedSpellings.size(); ++i) {
        if (static_cast<std::size_t>(kFixedSpellings.at(i).kind) != kFirstFixed + i) {
            return false;
        }
    }
    return kFixedSpellings.back().kind == TokenKind::Tilde;
}

static_assert(table_matches_enum(), "kFixedSpellings は TokenKind と同じ順で並べること");
static_assert(std::ranges::is_sorted(keywords(), {}, &FixedSpelling::spelling),
              "予約語は綴りのアルファベット順に並べること");

} // namespace

std::string_view token_kind_spelling(TokenKind kind) {
    const auto index = static_cast<std::size_t>(kind);
    if (index < kFirstFixed) {
        return {};
    }
    return kFixedSpellings.at(index - kFirstFixed).spelling;
}

std::string_view token_kind_description(TokenKind kind) {
    switch (kind) {
        case TokenKind::Eof:
            return i18n::tr("ファイルの終わり");
        case TokenKind::Error:
            return i18n::tr("正しくない字句");
        case TokenKind::Identifier:
            return i18n::tr("識別子");
        case TokenKind::IntegerLiteral:
            return i18n::tr("整数リテラル");
        case TokenKind::FloatLiteral:
            return i18n::tr("浮動小数リテラル");
        case TokenKind::StringLiteral:
            return i18n::tr("文字列リテラル");
        case TokenKind::StringHead:
            return i18n::tr("文字列リテラルの始まり");
        case TokenKind::StringMiddle:
        case TokenKind::StringTail:
            return i18n::tr("文字列補間の `}`");
        case TokenKind::FormatSpec:
            return i18n::tr("書式指定");
        case TokenKind::CharLiteral:
            return i18n::tr("文字リテラル");
        default:
            break;
    }
    // 予約語と記号は "`while`" のように綴りを囲む。表から作っておく。
    static const auto descriptions = [] {
        std::array<std::string, kFixedSpellings.size()> result;
        for (std::size_t i = 0; i < kFixedSpellings.size(); ++i) {
            result.at(i) = "`" + std::string{kFixedSpellings.at(i).spelling} + "`";
        }
        return result;
    }();
    return descriptions.at(static_cast<std::size_t>(kind) - kFirstFixed);
}

bool is_keyword(TokenKind kind) {
    const auto index = static_cast<std::size_t>(kind);
    return index >= kFirstFixed && index < kFirstFixed + kKeywordCount;
}

std::optional<TokenKind> keyword_kind(std::string_view text) {
    const auto kws = keywords();
    const auto it = std::ranges::lower_bound(kws, text, {}, &FixedSpelling::spelling);
    if (it != kws.end() && it->spelling == text) {
        return it->kind;
    }
    return std::nullopt;
}

} // namespace kirsch::lexer
