#pragma once

// LSP の補完（textDocument/completion。docs/tech-stack.md §5.1）。
//
//   - `.` の後: 左の値の型のメンバ（フィールド・メソッド・組み込みの型のメンバ・標準ライブラリの
//     メソッド）。左が型の名前なら static メンバか enum のケース、import したモジュールの別名なら
//     その公開された名前
//   - それ以外: その位置で使える名前（ローカル変数・引数、メソッドの中なら自身のメンバ、
//     モジュールのトップレベルの宣言、import した名前とモジュール）、組み込みの型、キーワード
//
// 候補の絞り込み（入力中の名前との照合）はクライアントに任せる。

#include "driver/compile.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::lsp {

// LSP の CompletionItemKind のうち使うもの。
enum class CompletionKind : std::uint8_t {
    Method = 2,
    Function = 3,
    Field = 5,
    Variable = 6,
    Class = 7,
    Interface = 8,
    Module = 9,
    Property = 10,
    Enum = 13,
    Keyword = 14,
    EnumMember = 20,
    Constant = 21,
    Struct = 22,
};

struct CompletionItem {
    std::string label;
    CompletionKind kind = CompletionKind::Variable;
    // 型や引数などの補足。
    std::string detail;
};

// program の file（text はその内容）の offset（バイト）での補完の候補。
[[nodiscard]] std::vector<CompletionItem> complete(const driver::ProgramAnalysis& program,
                                                   source::FileId file, std::string_view text,
                                                   std::uint32_t offset);

} // namespace kirsch::lsp
