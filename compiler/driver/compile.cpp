#include "driver/compile.hpp"

#include "ast/arena.hpp"
#include "ast/ast.hpp"
#include "codegen/cpp.hpp"
#include "kir/kir.hpp"
#include "kir/lower.hpp"
#include "parser/parser.hpp"
#include "sema/type.hpp"

#include <deque>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <vector>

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
    const std::filesystem::path file{path};
    return compile_program(file, file.parent_path(), sources, diagnostics);
}

namespace {

// compile_program と compile_program_files の本体。KIR まで作って generate に渡す。
template <typename Generate>
auto compile_with(const std::filesystem::path& root_file, const std::filesystem::path& src_dir,
                  source::SourceManager& sources, diag::DiagnosticEngine& diagnostics,
                  Generate generate) -> std::optional<decltype(generate(kir::Module{}))> {
    ast::Arena arena;
    // ast::File は ModuleInput から指すので、場所の変わらない deque に置く
    std::deque<ast::File> files;
    std::vector<sema::ModuleInput> modules;
    std::set<std::string> seen;

    const auto load = [&](const std::filesystem::path& path) -> const ast::File* {
        const auto id = sources.load_file(path.string());
        if (!id) {
            diagnostics.report(diag::load_error_diagnostic(id.error()));
            return nullptr;
        }
        // 構文エラーがあっても意味解析は続ける（構文エラーの跡は意味解析が黙って扱う）。
        // 一度に多くのエラーを報告するため
        return &files.emplace_back(parser::parse_file(sources.file(*id), arena, diagnostics));
    };

    const ast::File* root = load(root_file);
    if (root == nullptr) {
        return std::nullopt;
    }
    const source::SourceFile& file = sources.file(root->file);
    modules.push_back({.file = root, .path = {}});
    std::error_code ec;
    const std::filesystem::path root_canonical = std::filesystem::weakly_canonical(root_file, ec);
    // import をたどって、届くモジュールを読む（modules に足しながら先頭から順に見る）
    for (std::size_t i = 0; i < modules.size(); ++i) {
        for (const ast::ImportDecl& import : modules.at(i).file->imports) {
            if (import.path.empty()) {
                continue;
            }
            std::vector<std::string> path;
            std::filesystem::path module_file = src_dir;
            for (const ast::Identifier& part : import.path) {
                path.emplace_back(part.name);
                module_file /= std::string{part.name};
            }
            module_file += ".ks";
            std::string key;
            for (const std::string& part : path) {
                key += key.empty() ? "" : ".";
                key += part;
            }
            if (!seen.insert(key).second) {
                continue;
            }
            if (!std::filesystem::is_regular_file(module_file, ec)) {
                continue; // 意味解析が E0013 を報告する
            }
            if (std::filesystem::weakly_canonical(module_file, ec) == root_canonical) {
                diagnostics.report(
                    diag::Diagnostic::error(
                        diag::Code::ImportCycle,
                        std::format("入口のモジュール `{}` は import できない", key))
                        .primary(import.path_span)
                        .note("入口のモジュールは、ほかのすべてのモジュールを import する側"));
                continue;
            }
            if (const ast::File* loaded = load(module_file)) {
                modules.push_back({.file = loaded, .path = std::move(path)});
            }
        }
    }

    const sema::Analysis analysis = sema::analyze(modules, diagnostics);
    if (diagnostics.has_errors()) {
        return std::nullopt;
    }

    check_entry_point(analysis, file, diagnostics);
    if (diagnostics.has_errors()) {
        return std::nullopt;
    }

    const kir::Module module = kir::lower(analysis);
    return generate(module);
}

} // namespace

std::optional<std::string> compile_program(const std::filesystem::path& root_file,
                                           const std::filesystem::path& src_dir,
                                           source::SourceManager& sources,
                                           diag::DiagnosticEngine& diagnostics) {
    return compile_with(root_file, src_dir, sources, diagnostics, [&](const kir::Module& module) {
        return codegen::generate_cpp(module, sources);
    });
}

std::optional<std::vector<codegen::CppFile>>
compile_program_files(const std::filesystem::path& root_file, const std::filesystem::path& src_dir,
                      source::SourceManager& sources, diag::DiagnosticEngine& diagnostics) {
    return compile_with(root_file, src_dir, sources, diagnostics, [&](const kir::Module& module) {
        return codegen::generate_cpp_files(module, sources);
    });
}

} // namespace kirsch::driver
