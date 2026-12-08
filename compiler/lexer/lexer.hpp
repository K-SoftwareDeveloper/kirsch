#pragma once

// 字句解析（docs/spec.md §3）。
//
// ソースファイルの内容をトークンの列に切り分ける。空白とコメントは読み飛ばす。
// エラーを見つけても止まらず、DiagnosticEngine に報告して TokenKind::Error のトークンを返し、
// その先を続けて読む（1 回のコンパイルで複数のエラーを報告できるように）。
//
// 対応しているもの:
//   - 識別子と予約語
//   - 数値リテラル: 10 進・16 進（0x）・2 進（0b）の整数、浮動小数（3.14, 1e-9）、
//     `_` 区切り（数字と数字の間にだけ書ける）、型サフィックス（10u8, 2.0f32）
//   - 文字列リテラル "..."（エスケープ \n \r \t \0 \\ \" \' \{ \} \u{XXXX}）、
//     補間 "x = {x}"・書式指定 "{pi:.2}"（StringHead / StringMiddle / StringTail / FormatSpec の
//     トークンに分ける）、raw 文字列 r"..."（エスケープも補間もない）、複数行 """..."""
//   - 文字リテラル 'a'（エスケープは文字列と同じ。中身はちょうど 1 文字）
//   - 記号（token.hpp の KIRSCH_PUNCTUATORS）
//   - コメント: `// 行`、`/* ブロック */`（入れ子にできる）、`/// ドキュメント`
//     （ドキュメントコメントも今は普通のコメントとして読み飛ばす）

#include "diag/diagnostic.hpp"
#include "lexer/token.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace kirsch::lexer {

class Lexer {
public:
    // file と diagnostics は Lexer より長く生きること。
    Lexer(const source::SourceFile& file, diag::DiagnosticEngine& diagnostics);

    // 次のトークン。ファイルの終わりに達した後は、何度呼んでも TokenKind::Eof を返す。
    [[nodiscard]] Token next();

private:
    void skip_whitespace_and_comments();
    void skip_block_comment();

    [[nodiscard]] Token lex_identifier_or_keyword();
    [[nodiscard]] Token lex_number();
    [[nodiscard]] Token lex_string();
    // 文字列の中身を、閉じの引用符か補間の `{` まで読む。token_begin はトークンの始まり
    // （開きの引用符か、補間の閉じの `}`）、string_begin は文字列リテラル全体の始まり。
    [[nodiscard]] Token lex_string_rest(std::uint32_t token_begin, std::uint32_t string_begin,
                                        bool multiline, bool raw, bool first);
    [[nodiscard]] Token lex_format_spec();
    [[nodiscard]] Token lex_char_literal();
    [[nodiscard]] Token lex_punctuator();
    [[nodiscard]] Token lex_unexpected_characters();

    // 文字列中のエスケープ（pos_ は `\` を指す）を読む。正しければ true。
    bool lex_escape();

    // 数値リテラルの数字の並び（`_` を含む）を検査する。正しければ true。
    // base_name は "16進数" などのエラーメッセージ用。
    bool check_digits(std::uint32_t begin, std::uint32_t end, std::string_view base_name);

    [[nodiscard]] bool at_end() const { return pos_ >= text_.size(); }

    // pos_ + offset の文字。範囲外なら '\0'。
    [[nodiscard]] char peek(std::uint32_t offset = 0) const {
        const std::uint64_t i = std::uint64_t{pos_} + offset;
        return i < text_.size() ? text_.at(i) : '\0';
    }

    // pos_ から始まる 1 文字（UTF-8）のバイト数。
    [[nodiscard]] std::uint32_t char_length_at(std::uint32_t offset) const;

    [[nodiscard]] source::Span span(std::uint32_t begin, std::uint32_t end) const {
        return {.file = file_, .begin = begin, .end = end};
    }

    [[nodiscard]] Token make(TokenKind kind, std::uint32_t begin) const {
        return {.kind = kind, .span = span(begin, pos_)};
    }

    source::FileId file_;
    std::string_view text_;
    // Lexer は字句解析の間だけ使う短命なオブジェクトで、コピーも代入もしない
    diag::DiagnosticEngine&
        diagnostics_; // NOLINT(cppcoreguidelines-avoid-const-or-ref-data-members)
    std::uint32_t pos_ = 0;

    // 読んでいる途中の文字列補間 `{...}`（内側のものが後ろ）。
    struct Interpolation {
        // 文字列リテラル全体の始まり。
        std::uint32_t string_begin = 0;
        bool multiline = false;
        // 補間の中の、閉じていない `(` `[` `{` の数。
        std::uint32_t depth = 0;
    };

    std::vector<Interpolation> interpolations_;
};

// file 全体を字句解析する。結果の最後は必ず TokenKind::Eof。
[[nodiscard]] std::vector<Token> tokenize(const source::SourceFile& file,
                                          diag::DiagnosticEngine& diagnostics);

} // namespace kirsch::lexer
