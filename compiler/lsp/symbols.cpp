#include "lsp/symbols.hpp"

#include "ast/ast.hpp"
#include "source/source_manager.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kirsch::lsp {
namespace {

SymbolKind struct_kind(const ast::StructDecl& sd) {
    if (sd.is_interface()) {
        return SymbolKind::Interface;
    }
    return sd.is_class() ? SymbolKind::Class : SymbolKind::Struct;
}

std::string_view slice(std::string_view text, source::Span span) {
    if (span.begin > span.end || span.end > text.size()) {
        return {};
    }
    return text.substr(span.begin, span.size());
}

// 範囲 a と b を両方含む範囲。
source::Span cover(source::Span a, source::Span b) {
    return {.file = a.file, .begin = std::min(a.begin, b.begin), .end = std::max(a.end, b.end)};
}

// `(i32 a, i32 b) -> i32` のような関数の補足。
std::string function_detail(const ast::FunctionDecl& fn, std::string_view text) {
    if (fn.is_constant()) {
        // `extern cpp` の定数は型だけ
        return fn.return_type() != nullptr ? std::string{slice(text, fn.return_type()->span())}
                                           : std::string{};
    }
    std::string params;
    for (const ast::Param& param : fn.params()) {
        if (!params.empty()) {
            params += ", ";
        }
        params += slice(text, param.span);
    }
    std::string detail = "(" + params + ")";
    // コンストラクタ・デストラクタの戻り値の型（void）は書かれていない
    if (fn.function_kind() == ast::FunctionKind::Normal && fn.return_type() != nullptr) {
        detail += " -> ";
        detail += slice(text, fn.return_type()->span());
    }
    return detail;
}

DocumentSymbol function_symbol(const ast::FunctionDecl& fn, std::string_view text, bool is_method) {
    SymbolKind kind = is_method ? SymbolKind::Method : SymbolKind::Function;
    std::string name{fn.name().name};
    switch (fn.function_kind()) {
        case ast::FunctionKind::Constructor:
            kind = SymbolKind::Constructor;
            break;
        case ast::FunctionKind::Destructor:
            kind = SymbolKind::Constructor;
            name = "~" + name;
            break;
        case ast::FunctionKind::Normal:
            if (fn.is_constant()) {
                kind = SymbolKind::Constant;
            }
            break;
    }
    if (const auto op = fn.modifiers().op) {
        name = "operator" + std::string{ast::op_spelling(*op)};
    }
    return {
        .name = std::move(name),
        .detail = function_detail(fn, text),
        .kind = kind,
        .range = cover(fn.span(), fn.name().span),
        .selection = fn.name().span,
        .children = {},
    };
}

} // namespace

std::vector<DocumentSymbol> document_symbols(const ast::File& file, std::string_view text) {
    std::vector<DocumentSymbol> result;
    for (const ast::Decl* decl : file.decls) {
        if (decl == nullptr) {
            continue;
        }
        if (const auto* fn = ast::dyn_cast<ast::FunctionDecl>(decl)) {
            if (!fn->name().name.empty()) {
                result.push_back(function_symbol(*fn, text, false));
            }
        } else if (const auto* sd = ast::dyn_cast<ast::StructDecl>(decl)) {
            if (sd->name().name.empty()) {
                continue;
            }
            DocumentSymbol symbol{
                .name = std::string{sd->name().name},
                .detail = {},
                .kind = struct_kind(*sd),
                .range = cover(sd->span(), sd->name().span),
                .selection = sd->name().span,
                .children = {},
            };
            // フィールドとメソッドを、書かれた順に並べる
            std::vector<DocumentSymbol> members;
            for (const ast::FieldDecl& field : sd->fields()) {
                if (field.name.name.empty()) {
                    continue;
                }
                members.push_back({
                    .name = std::string{field.name.name},
                    .detail = field.type != nullptr ? std::string{slice(text, field.type->span())}
                                                    : std::string{},
                    .kind = SymbolKind::Field,
                    .range = cover(field.span, field.name.span),
                    .selection = field.name.span,
                    .children = {},
                });
            }
            for (const ast::FunctionDecl* method : sd->methods()) {
                if (method != nullptr && !method->name().name.empty()) {
                    members.push_back(function_symbol(*method, text, true));
                }
            }
            std::ranges::sort(members, {}, [](const DocumentSymbol& s) { return s.range.begin; });
            symbol.children = std::move(members);
            result.push_back(std::move(symbol));
        } else if (const auto* ed = ast::dyn_cast<ast::EnumDecl>(decl)) {
            if (ed->name().name.empty()) {
                continue;
            }
            DocumentSymbol symbol{
                .name = std::string{ed->name().name},
                .detail = {},
                .kind = SymbolKind::Enum,
                .range = cover(ed->span(), ed->name().span),
                .selection = ed->name().span,
                .children = {},
            };
            for (const ast::EnumCaseDecl& c : ed->cases()) {
                if (c.name.name.empty()) {
                    continue;
                }
                std::string detail;
                for (const ast::EnumFieldDecl& field : c.fields) {
                    if (!detail.empty()) {
                        detail += ", ";
                    }
                    if (field.type != nullptr) {
                        detail += slice(text, field.type->span());
                    }
                    if (!field.name.name.empty()) {
                        detail += ' ';
                        detail += field.name.name;
                    }
                }
                symbol.children.push_back({
                    .name = std::string{c.name.name},
                    .detail = c.fields.empty() ? std::string{} : "(" + detail + ")",
                    .kind = SymbolKind::EnumMember,
                    .range = cover(c.span, c.name.span),
                    .selection = c.name.span,
                    .children = {},
                });
            }
            result.push_back(std::move(symbol));
        }
    }
    return result;
}

} // namespace kirsch::lsp
