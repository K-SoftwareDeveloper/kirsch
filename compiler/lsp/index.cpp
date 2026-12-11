#include "lsp/index.hpp"

#include "ast/ast.hpp"
#include "driver/compile.hpp"
#include "sema/sema.hpp"
#include "source/source_manager.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

namespace kirsch::lsp {
namespace {

// `vec.Vec2` の `Vec2`、`~Node` の `Node` のように、名前の最後の部分の範囲。
source::Span last_part(const ast::Identifier& id) {
    std::string_view name = id.name;
    if (const std::size_t dot = name.rfind('.'); dot != std::string_view::npos) {
        name = name.substr(dot + 1);
    }
    source::Span span = id.span;
    if (name.size() <= span.size()) {
        span.begin = span.end - static_cast<std::uint32_t>(name.size());
    }
    return span;
}

std::string_view last_name(std::string_view name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string_view::npos ? name : name.substr(dot + 1);
}

// interface の（基底の interface も含めて）メソッド name。
const sema::Function* interface_method(const sema::Struct& iface, std::string_view name) {
    for (const auto& method : iface.methods()) {
        if (method->name() == name) {
            return method.get();
        }
    }
    for (const sema::Struct* base : iface.interfaces()) {
        if (const sema::Function* found = interface_method(*base, name)) {
            return found;
        }
    }
    return nullptr;
}

// 出現をそろえるための、指す先の代表。
Target canonical(Target target) {
    const auto* const* fn_ptr = std::get_if<const sema::Function*>(&target);
    if (fn_ptr == nullptr || *fn_ptr == nullptr) {
        return target;
    }
    const sema::Function* fn = *fn_ptr;
    if (const sema::Struct* owner = fn->owner();
        owner != nullptr && (fn->is_constructor() || fn->is_destructor())) {
        return owner;
    }
    while (fn->overridden() != nullptr) {
        fn = fn->overridden();
    }
    if (const sema::Struct* owner = fn->owner(); owner != nullptr && !owner->is_interface()) {
        for (const sema::Struct* s = owner; s != nullptr; s = s->base()) {
            for (const sema::Struct* iface : s->interfaces()) {
                if (const sema::Function* found = interface_method(*iface, fn->name())) {
                    return found;
                }
            }
        }
    }
    return fn;
}

std::optional<Target> from_symbol(const sema::Symbol& symbol) {
    return std::visit(
        [](const auto& value) -> std::optional<Target> {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, sema::BuiltinFunction>) {
                return std::nullopt;
            } else {
                if (value == nullptr) {
                    return std::nullopt;
                }
                return Target{value};
            }
        },
        symbol);
}

class Collector {
public:
    Collector(const driver::ProgramAnalysis& program, std::vector<Occurrence>& out)
        : program_(program), analysis_(*program.analysis), out_(out) {}

    void module(std::size_t index) {
        const sema::ModuleInput& input = program_.modules.at(index);
        if (input.file == nullptr) {
            return;
        }
        const auto imports = input.file->imports;
        for (std::size_t i = 0; i < imports.size(); ++i) {
            std::optional<std::uint32_t> target;
            if (i < input.imports.size()) {
                target = input.imports.at(i).module;
            }
            import(imports.subspan(i, 1).front(), target);
        }
        for (const ast::Decl* decl : input.file->decls) {
            this->decl(decl);
        }
    }

private:
    void add(const ast::Identifier& id, std::optional<Target> target, bool is_declaration = false) {
        if (!target || id.name.empty()) {
            return;
        }
        out_.push_back({
            .span = last_part(id),
            .target = canonical(*target),
            .is_declaration = is_declaration,
        });
    }

    void add_symbol(const ast::Identifier& id, const std::optional<sema::Symbol>& symbol) {
        if (symbol) {
            add(id, from_symbol(*symbol));
        }
    }

    // `import a.b { X, y };` の X, y。
    void import(const ast::ImportDecl& decl, std::optional<std::uint32_t> module) {
        if (!module) {
            // 行き先を決めていない（パッケージが 1 つ）なら、パスで探す
            for (std::uint32_t i = 0; i < analysis_.module_count(); ++i) {
                const auto& path = analysis_.module_path(i);
                if (path.size() == decl.path.size() &&
                    std::ranges::equal(path, decl.path, {}, {}, &ast::Identifier::name)) {
                    module = i;
                    break;
                }
            }
        }
        if (!module) {
            return;
        }
        for (const ast::Identifier& name : decl.names) {
            add(name, public_decl(*module, name.name));
        }
    }

    std::optional<Target> public_decl(std::uint32_t module, std::string_view name) const {
        for (const auto& fn : analysis_.functions()) {
            if (fn->module() == module && fn->is_public() && fn->name() == name) {
                return Target{fn.get()};
            }
        }
        for (const auto& st : analysis_.structs()) {
            if (st->module() == module && st->is_public() && st->name() == name) {
                return Target{st.get()};
            }
        }
        for (const auto& e : analysis_.enums()) {
            if (e->module() == module && e->is_public() && e->name() == name) {
                return Target{e.get()};
            }
        }
        return std::nullopt;
    }

    const sema::Struct* struct_of(const ast::StructDecl& decl) const {
        for (const auto& st : analysis_.structs()) {
            if (&st->decl() == &decl) {
                return st.get();
            }
        }
        return nullptr;
    }

    const sema::Enum* enum_of(const ast::EnumDecl& decl) const {
        for (const auto& e : analysis_.enums()) {
            if (&e->decl() == &decl) {
                return e.get();
            }
        }
        return nullptr;
    }

    void type(const ast::TypeExpr* type) {
        if (type == nullptr) {
            return;
        }
        if (const auto* named = ast::dyn_cast<ast::NamedTypeExpr>(type)) {
            add_symbol(named->name(), analysis_.type_symbol_of(*type));
        } else if (const auto* generic = ast::dyn_cast<ast::GenericTypeExpr>(type)) {
            add_symbol(generic->name(), analysis_.type_symbol_of(*type));
            for (const ast::TypeExpr* arg : generic->args()) {
                this->type(arg);
            }
        } else if (const auto* optional = ast::dyn_cast<ast::OptionalTypeExpr>(type)) {
            this->type(optional->inner());
        } else if (const auto* fn = ast::dyn_cast<ast::FunctionTypeExpr>(type)) {
            for (const ast::TypeExpr* param : fn->params()) {
                this->type(param);
            }
            this->type(fn->return_type());
        } else if (const auto* tuple = ast::dyn_cast<ast::TupleTypeExpr>(type)) {
            for (const ast::TypeExpr* element : tuple->elements()) {
                this->type(element);
            }
        } else if (const auto* pointer = ast::dyn_cast<ast::PointerTypeExpr>(type)) {
            this->type(pointer->pointee());
        } else if (const auto* array = ast::dyn_cast<ast::ArrayTypeExpr>(type)) {
            this->type(array->element());
        }
    }

    void function(const ast::FunctionDecl& decl) {
        const sema::Function* fn = analysis_.function_of(decl);
        if (fn != nullptr) {
            add(decl.name(), Target{fn}, !fn->is_constructor() && !fn->is_destructor());
        }
        type(decl.return_type());
        const auto params = decl.params();
        for (std::size_t i = 0; i < params.size(); ++i) {
            const ast::Param& param = params.subspan(i, 1).front();
            type(param.type);
            if (fn != nullptr && i < fn->params().size() && fn->params().at(i) != nullptr) {
                add(param.name, Target{fn->params().at(i)}, true);
            }
            expr(param.default_value);
        }
        stmt(decl.body());
    }

    void decl(const ast::Decl* decl) {
        if (decl == nullptr) {
            return;
        }
        if (const auto* fn = ast::dyn_cast<ast::FunctionDecl>(decl)) {
            function(*fn);
        } else if (const auto* sd = ast::dyn_cast<ast::StructDecl>(decl)) {
            const sema::Struct* st = struct_of(*sd);
            if (st != nullptr) {
                add(sd->name(), Target{st}, true);
                for (const ast::Identifier& base : sd->bases()) {
                    const std::string_view name = last_name(base.name);
                    if (st->base() != nullptr && st->base()->name() == name) {
                        add(base, Target{st->base()});
                    }
                    for (const sema::Struct* iface : st->interfaces()) {
                        if (iface->name() == name) {
                            add(base, Target{iface});
                        }
                    }
                }
            }
            for (const ast::FieldDecl& field : sd->fields()) {
                type(field.type);
                if (st != nullptr) {
                    for (const auto* list : {&st->fields(), &st->static_fields()}) {
                        for (const sema::Field* f : *list) {
                            if (&f->decl() == &field) {
                                add(field.name, Target{f}, true);
                            }
                        }
                    }
                }
                expr(field.default_value);
            }
            for (const ast::FunctionDecl* method : sd->methods()) {
                if (method != nullptr) {
                    function(*method);
                }
            }
        } else if (const auto* ed = ast::dyn_cast<ast::EnumDecl>(decl)) {
            const sema::Enum* e = enum_of(*ed);
            if (e != nullptr) {
                add(ed->name(), Target{e}, true);
            }
            for (const ast::EnumCaseDecl& c : ed->cases()) {
                if (e != nullptr) {
                    if (const sema::EnumCase* found = e->find_case(c.name.name)) {
                        add(c.name, Target{found}, true);
                    }
                }
                for (const ast::EnumFieldDecl& field : c.fields) {
                    type(field.type);
                }
            }
        }
    }

    void var_decl(const ast::VarDeclStmt& var, const sema::Variable* fallback = nullptr) {
        type(var.type());
        const sema::Variable* v = analysis_.variable_of(var);
        if (v == nullptr) {
            v = fallback;
        }
        if (v != nullptr) {
            add(var.name(), Target{v}, true);
        }
        expr(var.init());
    }

    void stmt(const ast::Stmt* stmt) {
        if (stmt == nullptr) {
            return;
        }
        if (const auto* block = ast::dyn_cast<ast::BlockStmt>(stmt)) {
            for (const ast::Stmt* s : block->stmts()) {
                this->stmt(s);
            }
        } else if (const auto* es = ast::dyn_cast<ast::ExprStmt>(stmt)) {
            expr(es->expr());
        } else if (const auto* var = ast::dyn_cast<ast::VarDeclStmt>(stmt)) {
            var_decl(*var);
        } else if (const auto* is = ast::dyn_cast<ast::IfStmt>(stmt)) {
            if (is->binding() != nullptr) {
                const auto* binding = analysis_.if_binding_of(*is);
                var_decl(*is->binding(), binding != nullptr ? binding->var : nullptr);
            }
            expr(is->cond());
            this->stmt(is->then_branch());
            this->stmt(is->else_branch());
        } else if (const auto* ws = ast::dyn_cast<ast::WhileStmt>(stmt)) {
            expr(ws->cond());
            this->stmt(ws->body());
        } else if (const auto* fs = ast::dyn_cast<ast::ForStmt>(stmt)) {
            this->stmt(fs->init());
            expr(fs->cond());
            expr(fs->step());
            this->stmt(fs->body());
        } else if (const auto* fi = ast::dyn_cast<ast::ForInStmt>(stmt)) {
            type(fi->type());
            if (const auto* vars = analysis_.for_in_of(*fi)) {
                if (vars->var != nullptr) {
                    add(fi->name(), Target{vars->var}, true);
                }
                if (fi->value_name() && vars->value_var != nullptr) {
                    add(*fi->value_name(), Target{vars->value_var}, true);
                }
            }
            expr(fi->iterable());
            expr(fi->range_end());
            this->stmt(fi->body());
        } else if (const auto* rs = ast::dyn_cast<ast::ReturnStmt>(stmt)) {
            expr(rs->value());
        } else if (const auto* ds = ast::dyn_cast<ast::DeferStmt>(stmt)) {
            this->stmt(ds->body());
        } else if (const auto* us = ast::dyn_cast<ast::UnsafeStmt>(stmt)) {
            this->stmt(us->body());
        }
    }

    void pattern(const ast::Pattern* pattern) {
        if (pattern == nullptr) {
            return;
        }
        if (const auto* np = ast::dyn_cast<ast::NamePattern>(pattern)) {
            if (const sema::Variable* v = analysis_.pattern_var_of(*np)) {
                add(np->name(), Target{v}, true);
            }
        } else if (const auto* cp = ast::dyn_cast<ast::CasePattern>(pattern)) {
            if (const sema::EnumCase* c = analysis_.pattern_case_of(*cp)) {
                if (cp->enum_name()) {
                    add(*cp->enum_name(), Target{&c->owner()});
                }
                add(cp->name(), Target{c});
            }
            for (const ast::Pattern* arg : cp->args()) {
                this->pattern(arg);
            }
        } else if (const auto* lp = ast::dyn_cast<ast::LiteralPattern>(pattern)) {
            expr(lp->value());
        }
    }

    void expr(const ast::Expr* expr) {
        if (expr == nullptr) {
            return;
        }
        if (const auto* ne = ast::dyn_cast<ast::NameExpr>(expr)) {
            if (const sema::EnumCase* c = analysis_.enum_case_of(*ne)) {
                add(ne->name(), Target{c});
            } else {
                add_symbol(ne->name(), analysis_.symbol_of(*ne));
            }
            for (const ast::TypeExpr* arg : ne->type_args()) {
                type(arg);
            }
        } else if (const auto* me = ast::dyn_cast<ast::MemberExpr>(expr)) {
            this->expr(me->object());
            if (const sema::EnumCase* c = analysis_.enum_case_of(*me)) {
                add(me->member(), Target{c});
            } else if (const auto member = analysis_.member_of(*me)) {
                if (const auto* const* field = std::get_if<const sema::Field*>(&*member)) {
                    add(me->member(), Target{*field});
                } else if (const auto* const* fn = std::get_if<const sema::Function*>(&*member)) {
                    add(me->member(), Target{*fn});
                }
            }
        } else if (const auto* call = ast::dyn_cast<ast::CallExpr>(expr)) {
            this->expr(call->callee());
            if (const sema::EnumCase* c = analysis_.enum_case_of(*call)) {
                if (const auto* callee = ast::dyn_cast<ast::MemberExpr>(call->callee())) {
                    add(callee->member(), Target{c});
                } else if (const auto* named = ast::dyn_cast<ast::NameExpr>(call->callee())) {
                    add(named->name(), Target{c});
                }
            }
            for (const ast::Expr* arg : call->args()) {
                this->expr(arg);
            }
            named_args(*call);
        } else if (const auto* pe = ast::dyn_cast<ast::ParenExpr>(expr)) {
            this->expr(pe->inner());
        } else if (const auto* ue = ast::dyn_cast<ast::UnaryExpr>(expr)) {
            this->expr(ue->operand());
        } else if (const auto* be = ast::dyn_cast<ast::BinaryExpr>(expr)) {
            this->expr(be->lhs());
            this->expr(be->rhs());
        } else if (const auto* ae = ast::dyn_cast<ast::AssignExpr>(expr)) {
            this->expr(ae->target());
            this->expr(ae->value());
        } else if (const auto* is = ast::dyn_cast<ast::InterpolatedStringExpr>(expr)) {
            for (const ast::Interpolation& hole : is->holes()) {
                this->expr(hole.value);
            }
        } else if (const auto* ll = ast::dyn_cast<ast::ListLiteralExpr>(expr)) {
            for (const ast::Expr* e : ll->elements()) {
                this->expr(e);
            }
        } else if (const auto* tl = ast::dyn_cast<ast::TupleLiteralExpr>(expr)) {
            for (const ast::Expr* e : tl->elements()) {
                this->expr(e);
            }
        } else if (const auto* ml = ast::dyn_cast<ast::MapLiteralExpr>(expr)) {
            for (const ast::MapEntry& entry : ml->entries()) {
                this->expr(entry.key);
                this->expr(entry.value);
            }
        } else if (const auto* ie = ast::dyn_cast<ast::IndexExpr>(expr)) {
            this->expr(ie->object());
            this->expr(ie->index());
        } else if (const auto* re = ast::dyn_cast<ast::RefExpr>(expr)) {
            this->expr(re->inner());
        } else if (const auto* te = ast::dyn_cast<ast::TryExpr>(expr)) {
            this->expr(te->operand());
        } else if (const auto* le = ast::dyn_cast<ast::LambdaExpr>(expr)) {
            lambda(*le);
        } else if (const auto* sl = ast::dyn_cast<ast::StructLiteralExpr>(expr)) {
            if (const auto t = analysis_.type_of(*sl)) {
                if (const sema::Struct* st = t->as_struct()) {
                    add(sl->type_name(), Target{st});
                }
            }
            for (const ast::TypeExpr* arg : sl->type_args()) {
                type(arg);
            }
            const auto* fields = analysis_.literal_fields_of(*sl);
            const auto inits = sl->inits();
            for (std::size_t i = 0; i < inits.size(); ++i) {
                const ast::FieldInit& init = inits.subspan(i, 1).front();
                if (fields != nullptr && i < fields->size() && fields->at(i) != nullptr) {
                    add(init.name, Target{fields->at(i)});
                }
                this->expr(init.value);
            }
        } else if (const auto* mx = ast::dyn_cast<ast::MatchExpr>(expr)) {
            this->expr(mx->subject());
            for (const ast::MatchArm& arm : mx->arms()) {
                pattern(arm.pattern);
                this->expr(arm.value);
                stmt(arm.block);
            }
        }
    }

    // 呼び出した関数・メソッド・コンストラクタ。わからなければ nullptr。
    const sema::Function* callee_of(const ast::CallExpr& call) const {
        if (const auto* ne = ast::dyn_cast<ast::NameExpr>(call.callee())) {
            if (const auto symbol = analysis_.symbol_of(*ne)) {
                if (const auto* const* fn = std::get_if<const sema::Function*>(&*symbol)) {
                    return *fn;
                }
            }
        } else if (const auto* me = ast::dyn_cast<ast::MemberExpr>(call.callee())) {
            if (const auto member = analysis_.member_of(*me)) {
                if (const auto* const* fn = std::get_if<const sema::Function*>(&*member)) {
                    return *fn;
                }
            }
        }
        if (const auto* construction = analysis_.construction_of(call)) {
            return construction->constructor;
        }
        return nullptr;
    }

    // 名前付き引数 `connect(port: 80)` の名前は、その引数を指す。
    void named_args(const ast::CallExpr& call) {
        if (!call.has_named_args()) {
            return;
        }
        const sema::Function* fn = callee_of(call);
        if (fn == nullptr) {
            return;
        }
        for (std::size_t i = 0; i < call.args().size(); ++i) {
            const ast::Identifier* name = call.arg_name(i);
            if (name == nullptr) {
                continue;
            }
            for (const sema::Variable* param : fn->params()) {
                if (param != nullptr && param->name().name == name->name) {
                    add(*name, Target{param});
                    break;
                }
            }
        }
    }

    void lambda(const ast::LambdaExpr& le) {
        const auto* info = analysis_.lambda_of(le);
        const auto params = le.params();
        for (std::size_t i = 0; i < params.size(); ++i) {
            const ast::LambdaParam& param = params.subspan(i, 1).front();
            type(param.type);
            if (info != nullptr && i < info->params.size() && info->params.at(i) != nullptr) {
                add(param.name, Target{info->params.at(i)}, true);
            }
        }
        if (info != nullptr) {
            for (const ast::LambdaCapture& capture : le.captures()) {
                for (const auto& c : info->captures) {
                    if (c.var != nullptr && c.var->name().name == capture.name.name) {
                        add(capture.name, Target{c.var});
                        break;
                    }
                }
            }
        }
        expr(le.body_expr());
        stmt(le.body_block());
    }

    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    const driver::ProgramAnalysis& program_;
    const sema::Analysis& analysis_;
    std::vector<Occurrence>& out_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)
};

// 指す先を比べるための値（同じ宣言なら同じ）。
const void* identity(const Target& target) {
    return std::visit([](const auto* p) -> const void* { return p; }, target);
}

auto sort_key(const Occurrence& o) {
    return std::tuple{o.span.file, o.span.begin, o.span.end, identity(o.target)};
}

} // namespace

source::Span declaration_span(const Target& target) {
    return std::visit(
        [](const auto* p) -> source::Span {
            using T = std::remove_cvref_t<decltype(*p)>;
            if constexpr (std::is_same_v<T, sema::Variable>) {
                return last_part(p->name());
            } else if constexpr (std::is_same_v<T, sema::Field> ||
                                 std::is_same_v<T, sema::EnumCase>) {
                return last_part(p->decl().name);
            } else {
                return last_part(p->decl().name());
            }
        },
        target);
}

std::string_view target_name(const Target& target) {
    return std::visit(
        [](const auto* p) -> std::string_view {
            using T = std::remove_cvref_t<decltype(*p)>;
            if constexpr (std::is_same_v<T, sema::Variable>) {
                return p->name().name;
            } else {
                return p->name();
            }
        },
        target);
}

bool is_extern_target(const Target& target) {
    return std::visit(
        [](const auto* p) -> bool {
            using T = std::remove_cvref_t<decltype(*p)>;
            if constexpr (std::is_same_v<T, sema::Function> || std::is_same_v<T, sema::Struct>) {
                return p->is_extern();
            } else if constexpr (std::is_same_v<T, sema::Field>) {
                return p->owner().is_extern();
            } else {
                // 変数・引数（extern cpp の関数の引数の名前も C++ には出ない）と enum
                return false;
            }
        },
        target);
}

SymbolIndex::SymbolIndex(const driver::ProgramAnalysis& program) {
    if (!program.analysis) {
        return;
    }
    Collector collector{program, occurrences_};
    for (std::size_t i = 0; i < program.modules.size(); ++i) {
        collector.module(i);
    }
    std::ranges::sort(occurrences_, {}, sort_key);
    const auto [first, last] =
        std::ranges::unique(occurrences_, [](const Occurrence& a, const Occurrence& b) {
            return sort_key(a) == sort_key(b);
        });
    occurrences_.erase(first, last);
}

const Occurrence* SymbolIndex::at(source::FileId file, std::uint32_t offset) const {
    const Occurrence* touching = nullptr;
    for (const Occurrence& o : occurrences_) {
        if (o.span.file != file) {
            continue;
        }
        if (o.span.begin <= offset && offset < o.span.end) {
            return &o;
        }
        if (o.span.end == offset && touching == nullptr) {
            touching = &o;
        }
    }
    return touching;
}

std::vector<const Occurrence*> SymbolIndex::references(const Target& target) const {
    const Target wanted = canonical(target);
    std::vector<const Occurrence*> result;
    for (const Occurrence& o : occurrences_) {
        if (identity(o.target) == identity(wanted)) {
            result.push_back(&o);
        }
    }
    return result;
}

} // namespace kirsch::lsp
