#include "driver/compile.hpp"

#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "codegen/cpp.hpp"
#include "kir/kir.hpp"
#include "kir/lower.hpp"
#include "parser/parser.hpp"
#include "sema/type.hpp"

#include <format>
#include <optional>
#include <string>

namespace kirsch::driver {

void check_entry_point(const sema::Analysis& analysis, const source::SourceFile& file,
                       diag::DiagnosticEngine& diagnostics) {
    const sema::Function* main = analysis.find_function("main");
    if (main == nullptr) {
        diagnostics.report(
            diag::Diagnostic::error(diag::Code::MissingMain,
                                    std::format("{} に main 関数がない", file.path()))
                .help("プログラムは `void main() { ... }` から実行が始まる"));
        return;
    }

    const ast::FunctionDecl& decl = main->decl();
    const sema::Type ret = main->return_type();
    if (!ret.is_void() && ret.kind() != sema::TypeKind::I32) {
        const ast::TypeExpr* type = decl.return_type();
        diagnostics.report(
            diag::Diagnostic::error(diag::Code::InvalidMain,
                                    "main 関数の戻り値の型は void か int でなければならない")
                .primary(type != nullptr ? type->span() : decl.name().span,
                         std::format("戻り値の型が {} になっている", ret.name()))
                .note("int の戻り値はプログラムの終了コードになる"));
    }
    if (!decl.params().empty()) {
        diagnostics.report(
            diag::Diagnostic::error(diag::Code::InvalidMain, "main 関数は引数を受け取れない")
                .primary(decl.params().front().span, "ここで引数を宣言している"));
    }
}

std::optional<std::string> compile_to_cpp(const std::string& path, source::SourceManager& sources,
                                          diag::DiagnosticEngine& diagnostics) {
    const auto id = sources.load_file(path);
    if (!id) {
        diagnostics.report(diag::load_error_diagnostic(id.error()));
        return std::nullopt;
    }
    const source::SourceFile& file = sources.file(*id);

    ast::Arena arena;
    const ast::File parsed = parser::parse_file(file, arena, diagnostics);
    // 構文エラーがあっても意味解析は続ける（構文エラーの跡は意味解析が黙って扱う）。
    // 一度に多くのエラーを報告するため
    const sema::Analysis analysis = sema::analyze(parsed, diagnostics);
    if (diagnostics.has_errors()) {
        return std::nullopt;
    }

    check_entry_point(analysis, file, diagnostics);
    if (diagnostics.has_errors()) {
        return std::nullopt;
    }

    const kir::Module module = kir::lower(analysis);
    return codegen::generate_cpp(module, sources);
}

} // namespace kirsch::driver
