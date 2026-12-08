#pragma once

// 字句解析の結果であるトークン（docs/spec.md §3）。
//
// トークンは種類と範囲（Span）だけを持つ。綴りは SourceFile::text() から取り出し、
// リテラルの値は literal.hpp の関数で取り出す。
//
// 予約語・記号を追加するときは、TokenKind に値を足し、token.cpp の kFixedSpellings にも
// 同じ順で 1 行足す。

#include "source/source_manager.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace kirsch::lexer {

enum class TokenKind : std::uint8_t {
    // ファイルの終わり。tokenize() の結果の最後に必ず 1 つ付く。
    Eof,
    // 字句のエラー。エラーはすでに DiagnosticEngine に報告してある。
    // 構文解析はこれを「何かの式（または文）があった」とみなして続けてよい。
    Error,

    // [A-Za-z_][A-Za-z0-9_]* のうち予約語でないもの。型名（i32, int, bool など）も識別子。
    Identifier,
    // 整数リテラル（42, 0xFF, 0b1010, 1_000, 10u8, 10f32 など。小数点も指数もないもの）。
    // この種類のトークンは書き方が正しく、値が u64 に収まることを確認済み。
    IntegerLiteral,
    // 浮動小数リテラル（3.14, 1e-9, 2.0f32 など。小数点か指数があるもの）。
    // この種類のトークンは書き方が正しく、値が f64 で表せることを確認済み。
    FloatLiteral,
    // 文字列リテラル "..."（raw 文字列 r"..."、複数行の文字列 """...""" を含む）。
    // この種類のトークンはエスケープが正しいことを確認済み。
    StringLiteral,
    // 補間のある文字列リテラル `"a{x}b{y:.2}c"` は、次の順のトークンになる:
    //   StringHead `"a{`、x のトークン、StringMiddle `}b{`、y のトークン、FormatSpec `:.2`、
    //   StringTail `}c"`
    // （エスケープが正しくないときもこの種類になる。エラーは報告済み）
    StringHead,
    StringMiddle,
    StringTail,
    // 補間の書式指定 `:.2`（`:` から、閉じの `}` の手前まで）。
    FormatSpec,
    // 文字リテラル 'a'。この種類のトークンは、中身がちょうど 1 つの Unicode スカラ値
    // （エスケープを含む）であることを確認済み。
    CharLiteral,

    // 予約語（docs/spec.md §3）。綴りのアルファベット順。
    KwAuto,      // auto
    KwBreak,     // break
    KwCase,      // case
    KwClass,     // class
    KwConst,     // const
    KwContinue,  // continue
    KwDefault,   // default
    KwDefer,     // defer
    KwElse,      // else
    KwEnum,      // enum
    KwEscaping,  // escaping
    KwExtern,    // extern
    KwFalse,     // false
    KwFn,        // fn
    KwFor,       // for
    KwIf,        // if
    KwImport,    // import
    KwIn,        // in
    KwInterface, // interface
    KwMatch,     // match
    KwModule,    // module
    KwNull,      // null
    KwOverride,  // override
    KwPanic,     // panic
    KwPrivate,   // private
    KwProtected, // protected
    KwPublic,    // public
    KwRef,       // ref
    KwReturn,    // return
    KwSelf,      // self
    KwShared,    // shared
    KwStatic,    // static
    KwStruct,    // struct
    KwSuper,     // super
    KwThis,      // this
    KwTrue,      // true
    KwUnique,    // unique
    KwUnsafe,    // unsafe
    KwVirtual,   // virtual
    KwWeak,      // weak
    KwWhile,     // while

    // 記号。字句解析は最長一致で切り出すので、`List<List<int>>` の `>>` は 1 つのトークンになる。
    // 型引数の閉じ括弧として読むときに 2 つの `>` に分けるのは構文解析の仕事。
    LParen,              // (
    RParen,              // )
    LBrace,              // {
    RBrace,              // }
    LBracket,            // [
    RBracket,            // ]
    Semicolon,           // ;
    Comma,               // ,
    Colon,               // :
    ColonColon,          // ::
    Dot,                 // .
    DotDot,              // ..
    Question,            // ?
    QuestionDot,         // ?.
    QuestionQuestion,    // ??
    FatArrow,            // =>
    Arrow,               // ->
    Equal,               // =
    EqualEqual,          // ==
    Bang,                // !
    BangEqual,           // !=
    Less,                // <
    LessEqual,           // <=
    LessLess,            // <<
    LessLessEqual,       // <<=
    Greater,             // >
    GreaterEqual,        // >=
    GreaterGreater,      // >>
    GreaterGreaterEqual, // >>=
    Plus,                // +
    PlusEqual,           // +=
    PlusPlus,            // ++
    Minus,               // -
    MinusEqual,          // -=
    MinusMinus,          // --
    Star,                // *
    StarEqual,           // *=
    Slash,               // /
    SlashEqual,          // /=
    Percent,             // %
    PercentEqual,        // %=
    Amp,                 // &
    AmpEqual,            // &=
    AmpAmp,              // &&
    Pipe,                // |
    PipeEqual,           // |=
    PipePipe,            // ||
    Caret,               // ^
    CaretEqual,          // ^=
    Tilde,               // ~
};

struct Token {
    TokenKind kind = TokenKind::Eof;
    source::Span span;

    [[nodiscard]] bool is(TokenKind k) const { return kind == k; }
};

// エラーメッセージに出すためのトークンの種類の説明。
// 予約語と記号は "`while`" のように綴りをバッククォートで囲んだもの、
// それ以外は "識別子" のような説明。
[[nodiscard]] std::string_view token_kind_description(TokenKind kind);

// 予約語と記号の綴り。それ以外の種類では空文字列。
[[nodiscard]] std::string_view token_kind_spelling(TokenKind kind);

[[nodiscard]] bool is_keyword(TokenKind kind);

// text が予約語ならその種類。
[[nodiscard]] std::optional<TokenKind> keyword_kind(std::string_view text);

} // namespace kirsch::lexer
