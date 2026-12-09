#pragma once

// LSP のホバー（textDocument/hover。docs/tech-stack.md §5.1）。
//
// カーソルの位置にあるいちばん内側の「名前」か「式」を AST から探し、意味解析の結果から
// 表示する内容（Markdown）を作る。
//
//   - 名前（変数・引数・関数・フィールド・struct / class・enum とそのケース）: 宣言の形
//     （`int add(int a, int b)`、`f64 Vec2.x` など）
//   - それ以外の式: 式の型
//
// `///` のドキュメントコメントを出すのは v0.1 の後。

#include "driver/compile.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace kirsch::lsp {

struct HoverInfo {
    // 表示する内容（Markdown）。
    std::string markdown;
    // ホバーした名前・式の範囲。
    source::Span span;
};

// program の file の offset（バイト）のホバーの内容。何もなければ nullopt。
[[nodiscard]] std::optional<HoverInfo> hover(const driver::ProgramAnalysis& program,
                                             source::FileId file, std::uint32_t offset);

} // namespace kirsch::lsp
