#pragma once

// 名前の出現の索引（LSP の定義へ移動・参照の一覧・リネーム・ハイライト。docs/tech-stack.md §5.1）。
//
// プログラムの AST をすべてたどり、意味解析の結果から「どの名前が、どの宣言を指すか」を集める。
// 宣言の名前そのものも、その宣言を指す出現として入れる（is_declaration）。
//
// 同じものを指す出現をそろえるため、指す先（Target）は次のようにまとめる:
//   - コンストラクタ・デストラクタの名前は、その class を指す（class の名前を変えれば一緒に変わる）
//   - override したメソッドは、いちばん元の基底 class のメソッドを指す。interface のメソッドを
//     実装したメソッドは、その interface のメソッドを指す
//   - `vec.Vec2`（import したモジュールの名前）や `~Node` の出現の範囲は、最後の名前の部分だけ

#include "driver/compile.hpp"
#include "sema/sema.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace kirsch::lsp {

// 名前の指す宣言。
using Target = std::variant<const sema::Variable*, const sema::Function*, const sema::Field*,
                            const sema::Struct*, const sema::Enum*, const sema::EnumCase*>;

struct Occurrence {
    // 名前の範囲（ファイルも含む）。
    source::Span span;
    Target target;
    // 宣言の名前そのものなら true。
    bool is_declaration = false;
};

// 宣言の名前の範囲。
[[nodiscard]] source::Span declaration_span(const Target& target);

// 宣言の名前（`Vec2`、`length` など）。
[[nodiscard]] std::string_view target_name(const Target& target);

// 名前を変えてはいけない宣言（`extern cpp` の関数・型など、C++ の名前とつながっているもの）なら
// true。
[[nodiscard]] bool is_extern_target(const Target& target);

class SymbolIndex {
public:
    // program のすべてのモジュールの出現を集める。program より長く使わないこと。
    explicit SymbolIndex(const driver::ProgramAnalysis& program);

    // 出現のすべて（ファイル・位置の順。同じ範囲・同じ指す先は 1 つだけ）。
    [[nodiscard]] const std::vector<Occurrence>& occurrences() const { return occurrences_; }

    // file の offset（バイト）にある出現。名前の終わりの直後（`count|`）も、その名前とみなす。
    // なければ nullptr。
    [[nodiscard]] const Occurrence* at(source::FileId file, std::uint32_t offset) const;

    // target を指す出現のすべて（宣言を含む。ファイル・位置の順）。
    [[nodiscard]] std::vector<const Occurrence*> references(const Target& target) const;

private:
    std::vector<Occurrence> occurrences_;
};

} // namespace kirsch::lsp
