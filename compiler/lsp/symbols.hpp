#pragma once

// LSP のドキュメントシンボル（textDocument/documentSymbol。docs/tech-stack.md §5.1）。
//
// ファイルのトップレベルの宣言（関数・struct / class / interface・enum）を、中のメンバ
// （フィールド・メソッド・enum のケース）を子にした木で返す。AST だけから作る（意味解析の
// 結果は使わない）ので、意味のエラーがあっても出る。

#include "ast/ast.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace kirsch::lsp {

// LSP の SymbolKind のうち使うもの。
enum class SymbolKind : std::uint8_t {
    Class = 5,
    Method = 6,
    Field = 8,
    Constructor = 9,
    Enum = 10,
    Interface = 11,
    Function = 12,
    Constant = 14,
    EnumMember = 22,
    Struct = 23,
};

struct DocumentSymbol {
    std::string name;
    // 名前の横に出す補足（関数の引数と戻り値の型、フィールドの型など）。
    std::string detail;
    SymbolKind kind = SymbolKind::Function;
    // 宣言全体の範囲。
    source::Span range;
    // 名前の範囲（range の中）。
    source::Span selection;
    std::vector<DocumentSymbol> children;
};

// file（text はそのファイルの内容）のシンボル（書かれた順）。
[[nodiscard]] std::vector<DocumentSymbol> document_symbols(const ast::File& file,
                                                           std::string_view text);

} // namespace kirsch::lsp
