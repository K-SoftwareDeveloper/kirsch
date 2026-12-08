#include "sema/sema.hpp"

#include "diag/code.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace kirsch::sema {

namespace {

using diag::Code;
using diag::Diagnostic;
using source::Span;

// 括弧を外した中身。
const ast::Expr* strip_parens(const ast::Expr* expr) {
    while (const auto* paren = ast::dyn_cast<ast::ParenExpr>(expr)) {
        expr = paren->inner();
    }
    return expr;
}

// サフィックスのない数値リテラルだけでできた式（`1`, `-(2)`, `1 + 2`, `1.5`）なら true。
// こうした式の型は、置かれた場所から決まる。
bool is_untyped_integer(const ast::Expr* expr) {
    expr = strip_parens(expr);
    if (expr == nullptr) {
        return false;
    }
    switch (expr->kind()) {
        case ast::ExprKind::IntegerLiteral:
            return ast::cast<ast::IntegerLiteralExpr>(expr)->suffix() == lexer::NumericSuffix::None;
        case ast::ExprKind::FloatLiteral:
            return ast::cast<ast::FloatLiteralExpr>(expr)->suffix() == lexer::NumericSuffix::None;
        case ast::ExprKind::Unary: {
            const auto* unary = ast::cast<ast::UnaryExpr>(expr);
            return (unary->op() == ast::UnaryOp::Neg || unary->op() == ast::UnaryOp::BitNot) &&
                   is_untyped_integer(unary->operand());
        }
        case ast::ExprKind::Binary: {
            const auto* binary = ast::cast<ast::BinaryExpr>(expr);
            switch (binary->op()) {
                case ast::BinaryOp::Add:
                case ast::BinaryOp::Sub:
                case ast::BinaryOp::Mul:
                case ast::BinaryOp::Div:
                case ast::BinaryOp::Rem:
                case ast::BinaryOp::BitAnd:
                case ast::BinaryOp::BitOr:
                case ast::BinaryOp::BitXor:
                    return is_untyped_integer(binary->lhs()) && is_untyped_integer(binary->rhs());
                case ast::BinaryOp::Shl:
                case ast::BinaryOp::Shr:
                    return is_untyped_integer(binary->lhs());
                default:
                    return false;
            }
        }
        default:
            return false;
    }
}

// 浮動小数リテラルを含む式なら true（is_untyped_integer() の式に使う）。
bool has_float_literal(const ast::Expr* expr) {
    expr = strip_parens(expr);
    if (expr == nullptr) {
        return false;
    }
    switch (expr->kind()) {
        case ast::ExprKind::FloatLiteral:
            return true;
        case ast::ExprKind::Unary:
            return has_float_literal(ast::cast<ast::UnaryExpr>(expr)->operand());
        case ast::ExprKind::Binary: {
            const auto* binary = ast::cast<ast::BinaryExpr>(expr);
            return has_float_literal(binary->lhs()) || has_float_literal(binary->rhs());
        }
        default:
            return false;
    }
}

// 括弧を外すとリテラルの `true` なら true（`while (true)` を無限ループとして扱うため）。
bool is_true_literal(const ast::Expr* expr) {
    const auto* lit = ast::dyn_cast<ast::BoolLiteralExpr>(strip_parens(expr));
    return lit != nullptr && lit->value();
}

std::string quoted(Type type) {
    return std::format("`{}`", type.name());
}

// 変数が「必ず代入済み」かの状態。制御の流れの 1 点での状態を表す。
struct FlowState {
    // Variable::index() ごとに、代入済みなら true。範囲外は未代入として扱う。
    std::vector<bool> assigned;
    // false なら、ここには到達できない（return などの後ろ）。
    bool reachable = true;

    [[nodiscard]] bool is_assigned(std::uint32_t index) const {
        if (!reachable) {
            return true;
        }
        return index < assigned.size() && assigned.at(index);
    }

    void set_assigned(std::uint32_t index, bool value) {
        if (index >= assigned.size()) {
            assigned.resize(index + 1, false);
        }
        assigned.at(index) = value;
    }

    // 2 つの流れが合流した後の状態（どちらから来ても代入済みのものだけが代入済み）。
    [[nodiscard]] static FlowState join(const FlowState& a, const FlowState& b) {
        if (!a.reachable) {
            return b;
        }
        if (!b.reachable) {
            return a;
        }
        FlowState result;
        result.assigned.resize(std::min(a.assigned.size(), b.assigned.size()));
        for (std::size_t i = 0; i < result.assigned.size(); ++i) {
            result.assigned.at(i) = a.assigned.at(i) && b.assigned.at(i);
        }
        return result;
    }

    [[nodiscard]] static FlowState unreachable() {
        FlowState s;
        s.reachable = false;
        return s;
    }
};

// 合流する状態を集める（break / continue の行き先）。まだ何も来ていなければ到達できない。
struct FlowJoin {
    FlowState state = FlowState::unreachable();

    void add(const FlowState& s) { state = FlowState::join(state, s); }
};

} // namespace

// ---------------------------------------------------------------------------
// Analysis
// ---------------------------------------------------------------------------

const Function* Analysis::find_function(std::string_view name) const {
    const auto it = functions_by_name_.find(name);
    return it == functions_by_name_.end() ? nullptr : it->second;
}

const Function* Analysis::function_of(const ast::FunctionDecl& decl) const {
    const auto it = function_decls_.find(&decl);
    return it == function_decls_.end() ? nullptr : it->second;
}

std::optional<Type> Analysis::type_of(const ast::Expr& expr) const {
    const auto it = expr_types_.find(&expr);
    if (it == expr_types_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::optional<Symbol> Analysis::symbol_of(const ast::NameExpr& expr) const {
    const auto it = symbols_.find(&expr);
    if (it == symbols_.end()) {
        return std::nullopt;
    }
    return it->second;
}

const Variable* Analysis::variable_of(const ast::VarDeclStmt& stmt) const {
    const auto it = var_decls_.find(&stmt);
    return it == var_decls_.end() ? nullptr : it->second;
}

std::optional<Type> Analysis::conversion_of(const ast::CallExpr& expr) const {
    const auto it = conversions_.find(&expr);
    if (it == conversions_.end()) {
        return std::nullopt;
    }
    return it->second;
}

// ---------------------------------------------------------------------------
// Analyzer
// ---------------------------------------------------------------------------

class Analyzer {
public:
    Analyzer(Analysis& result, diag::DiagnosticEngine& diagnostics)
        : result_(result), diagnostics_(diagnostics) {}

    void run(const ast::File& file) {
        scopes_.emplace_back(); // 組み込み関数
        scopes_.back().emplace("println", Entry{.symbol = BuiltinFunction::Println, .span = {}});
        scopes_.emplace_back(); // トップレベル

        for (const ast::Decl* decl : file.decls) {
            if (const auto* fn = ast::dyn_cast<ast::FunctionDecl>(decl)) {
                declare_function(*fn);
            }
        }
        for (const auto& fn : result_.functions_) {
            check_function(*fn);
        }
    }

private:
    struct Entry {
        Symbol symbol;
        // 宣言したところの名前（組み込み関数は空）。
        Span span;
    };

    using Scope = std::unordered_map<std::string_view, Entry>;

    // ループの中にいる間の、break / continue の行き先の状態。
    struct Loop {
        FlowJoin breaks;
        FlowJoin continues;
    };

    // Analyzer は analyze() の間だけ使う短命なオブジェクトで、コピーも代入もしない
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    Analysis& result_;
    diag::DiagnosticEngine& diagnostics_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)

    std::vector<Scope> scopes_;
    // 検査中の関数。
    Function* function_ = nullptr;
    FlowState flow_;
    std::vector<Loop> loops_;
    // 未初期化のエラーを報告済みの変数（同じ変数について何度も報告しない）。
    std::vector<const Variable*> reported_uninitialized_;

    void report(Diagnostic diagnostic) { diagnostics_.report(std::move(diagnostic)); }

    // -----------------------------------------------------------------------
    // スコープ
    // -----------------------------------------------------------------------

    const Entry* lookup(std::string_view name) const {
        for (const Scope& scope : scopes_ | std::views::reverse) {
            if (const auto found = scope.find(name); found != scope.end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    // 一番内側のスコープに name を登録する。同じスコープにすでにあれば報告して false。
    bool declare(const ast::Identifier& name, Symbol symbol, std::string_view what) {
        auto& scope = scopes_.back();
        if (const auto found = scope.find(name.name); found != scope.end()) {
            report(Diagnostic::error(Code::DuplicateDefinition,
                                     std::format("{} `{}` はすでに宣言されている", what, name.name))
                       .primary(name.span, "同じ名前をもう一度宣言している")
                       .secondary(found->second.span, "最初の宣言はここ"));
            return false;
        }
        scope.emplace(name.name, Entry{.symbol = symbol, .span = name.span});
        return true;
    }

    // -----------------------------------------------------------------------
    // 型の書き方
    // -----------------------------------------------------------------------

    Type resolve_type(const ast::TypeExpr* type) {
        const auto* named = ast::dyn_cast<ast::NamedTypeExpr>(type);
        if (named == nullptr) {
            return TypeKind::Error; // 構文エラー（報告済み）
        }
        const std::string_view name = named->name().name;
        if (const std::optional<Type> builtin = builtin_type(name)) {
            return *builtin;
        }
        if (is_unsupported_builtin_type_name(name)) {
            report(Diagnostic::error(Code::UnsupportedFeature,
                                     std::format("型 `{}` にはまだ対応していない", name))
                       .primary(named->span())
                       .note("今使えるのは整数型（`int`, `i64`, `u8` など）と `bool`、`void`"));
            return TypeKind::Error;
        }
        report(Diagnostic::error(Code::UnknownType, std::format("型 `{}` が見つからない", name))
                   .primary(named->span(), "この名前の型はない"));
        return TypeKind::Error;
    }

    // -----------------------------------------------------------------------
    // 関数
    // -----------------------------------------------------------------------

    Variable& new_variable(Variable::Kind kind, const ast::Identifier& name, Type type) {
        const auto index = static_cast<std::uint32_t>(function_->variables_.size());
        auto& var = *result_.variables_.emplace_back(
            std::make_unique<Variable>(kind, name, type, *function_, index));
        function_->variables_.push_back(&var);
        return var;
    }

    // 戻り値と引数の型を決めて、トップレベルのスコープに登録する。
    void declare_function(const ast::FunctionDecl& decl) {
        auto& fn = *result_.functions_.emplace_back(std::make_unique<Function>(decl));
        result_.function_decls_.emplace(&decl, &fn);
        function_ = &fn;

        fn.return_type_ = resolve_type(decl.return_type());
        for (const ast::Param& param : decl.params()) {
            Type type = resolve_type(param.type);
            if (type.is_void()) {
                report(Diagnostic::error(Code::InvalidVoidType, "引数の型に `void` は使えない")
                           .primary(param.type->span()));
                type = TypeKind::Error;
            }
            fn.params_.push_back(&new_variable(Variable::Kind::Param, param.name, type));
        }

        if (!decl.name().name.empty()) {
            if (declare(decl.name(), &fn, "関数")) {
                result_.functions_by_name_.emplace(decl.name().name, &fn);
            } else {
                fn.is_duplicate_ = true;
            }
        }
        function_ = nullptr;
    }

    void check_function(Function& fn) {
        function_ = &fn;
        flow_ = FlowState{};
        loops_.clear();

        // 引数と本体の一番外側は同じスコープ（C++ と同じく、本体で引数と同じ名前を宣言できない）
        scopes_.emplace_back();
        for (const Variable* param : fn.params_) {
            if (!param->name().name.empty()) {
                declare(param->name(), param, "引数");
            }
            flow_.set_assigned(param->index(), true);
        }
        if (const ast::BlockStmt* body = fn.decl().body()) {
            check_block_stmts(*body);
            if (flow_.reachable && !fn.return_type_.is_void() && !fn.return_type_.is_error()) {
                const Span end{
                    .file = body->span().file,
                    .begin = body->span().end - std::min(body->span().size(), 1U),
                    .end = body->span().end,
                };
                report(Diagnostic::error(
                           Code::MissingReturn,
                           std::format("関数 `{}` が値を返さずに終わることがある", fn.name()))
                           .primary(end, "`return` せずにここに達する")
                           .secondary(fn.decl().return_type()->span(),
                                      std::format("戻り値の型は {}", quoted(fn.return_type_))));
            }
        }
        scopes_.pop_back();
        function_ = nullptr;
    }

    // -----------------------------------------------------------------------
    // 文
    // -----------------------------------------------------------------------

    void check_stmt(const ast::Stmt* stmt) {
        if (stmt == nullptr) {
            return;
        }
        switch (stmt->kind()) {
            case ast::StmtKind::Block:
                scopes_.emplace_back();
                check_block_stmts(*ast::cast<ast::BlockStmt>(stmt));
                scopes_.pop_back();
                return;
            case ast::StmtKind::Expr:
                check_expr(ast::cast<ast::ExprStmt>(stmt)->expr(), std::nullopt);
                return;
            case ast::StmtKind::VarDecl:
                check_var_decl(*ast::cast<ast::VarDeclStmt>(stmt));
                return;
            case ast::StmtKind::If:
                check_if(*ast::cast<ast::IfStmt>(stmt));
                return;
            case ast::StmtKind::While:
                check_while(*ast::cast<ast::WhileStmt>(stmt));
                return;
            case ast::StmtKind::For:
                check_for(*ast::cast<ast::ForStmt>(stmt));
                return;
            case ast::StmtKind::Return:
                check_return(*ast::cast<ast::ReturnStmt>(stmt));
                return;
            case ast::StmtKind::Break:
            case ast::StmtKind::Continue:
                check_jump(*stmt);
                return;
        }
    }

    // ブロックの中の文を、今のスコープのまま検査する。
    void check_block_stmts(const ast::BlockStmt& block) {
        for (const ast::Stmt* stmt : block.stmts()) {
            check_stmt(stmt);
        }
    }

    // ループなどの本体。ブロックなら、今のスコープのまま中の文を検査する。
    void check_body_in_current_scope(const ast::Stmt* body) {
        if (const auto* block = ast::dyn_cast<ast::BlockStmt>(body)) {
            check_block_stmts(*block);
        } else {
            check_stmt(body);
        }
    }

    void check_var_decl(const ast::VarDeclStmt& stmt) {
        Type type = resolve_type(stmt.type());
        if (type.is_void()) {
            report(Diagnostic::error(Code::InvalidVoidType, "変数の型に `void` は使えない")
                       .primary(stmt.type()->span()));
            type = TypeKind::Error;
        }
        // 初期化式は、変数を登録する前に検査する（`int x = x;` の右辺は外側の x）
        if (stmt.init() != nullptr) {
            const Type init = check_expr(stmt.init(), type);
            require_type(stmt.init(), init, type, stmt.type()->span());
        }

        Variable& var = new_variable(Variable::Kind::Local, stmt.name(), type);
        var.is_const_ = stmt.is_const();
        result_.var_decls_.emplace(&stmt, &var);
        if (stmt.is_const() && stmt.init() == nullptr) {
            report(
                Diagnostic::error(Code::ConstWithoutInitializer,
                                  std::format("const 変数 `{}` に初期値がない", stmt.name().name))
                    .primary(stmt.span(), "初期値が必要")
                    .note("const 変数は後から代入できないので、宣言のときに値を決める"));
        }
        flow_.set_assigned(var.index(), stmt.init() != nullptr || !flow_.reachable);
        if (!stmt.name().name.empty()) {
            declare(stmt.name(), &var, "変数");
        }
    }

    void check_condition(const ast::Expr* cond) {
        const Type type = check_expr(cond, Type{TypeKind::Bool});
        if (!type.is_error() && !type.is_bool()) {
            report(Diagnostic::error(Code::TypeMismatch, "条件は `bool` でなければならない")
                       .primary(cond->span(), std::format("この式の型は {}", quoted(type)))
                       .note("整数を条件にはできない（暗黙の型変換はしない）")
                       .help("`x != 0` のように比較を書く"));
        }
    }

    void check_if(const ast::IfStmt& stmt) {
        check_condition(stmt.cond());
        const FlowState after_cond = flow_;

        scopes_.emplace_back();
        check_stmt(stmt.then_branch());
        scopes_.pop_back();
        const FlowState after_then = std::exchange(flow_, after_cond);

        if (stmt.else_branch() != nullptr) {
            scopes_.emplace_back();
            check_stmt(stmt.else_branch());
            scopes_.pop_back();
        }
        flow_ = FlowState::join(after_then, flow_);
    }

    // ループの本体を検査する。終わった後の flow_ は、本体の終わりと continue の合流。
    Loop check_loop_body(const ast::Stmt* body, bool share_scope) {
        loops_.emplace_back();
        if (share_scope) {
            check_body_in_current_scope(body);
        } else {
            scopes_.emplace_back();
            check_body_in_current_scope(body);
            scopes_.pop_back();
        }
        Loop loop = std::move(loops_.back());
        loops_.pop_back();
        flow_ = FlowState::join(flow_, loop.continues.state);
        return loop;
    }

    // ループの後の状態。条件が偽になって抜けるか（infinite でなければ）、break で抜ける。
    void finish_loop(const FlowState& after_cond, const Loop& loop, bool infinite) {
        flow_ = infinite ? loop.breaks.state : FlowState::join(after_cond, loop.breaks.state);
    }

    void check_while(const ast::WhileStmt& stmt) {
        check_condition(stmt.cond());
        const FlowState after_cond = flow_;
        const Loop loop = check_loop_body(stmt.body(), false);
        finish_loop(after_cond, loop, is_true_literal(stmt.cond()));
    }

    void check_for(const ast::ForStmt& stmt) {
        // 初期化部と本体の一番外側は同じスコープ（C++ と同じ）
        scopes_.emplace_back();
        check_stmt(stmt.init());
        if (stmt.cond() != nullptr) {
            check_condition(stmt.cond());
        }
        const FlowState after_cond = flow_;
        const Loop loop = check_loop_body(stmt.body(), true);
        if (stmt.step() != nullptr) {
            check_expr(stmt.step(), std::nullopt);
        }
        finish_loop(after_cond, loop, stmt.cond() == nullptr || is_true_literal(stmt.cond()));
        scopes_.pop_back();
    }

    void check_return(const ast::ReturnStmt& stmt) {
        const Type ret = function_->return_type_;
        const ast::TypeExpr* ret_expr = function_->decl().return_type();
        if (stmt.value() == nullptr) {
            if (!ret.is_void() && !ret.is_error()) {
                report(
                    Diagnostic::error(Code::InvalidReturn, "`return` に値がない")
                        .primary(stmt.span(), std::format("{} の値を返す必要がある", quoted(ret)))
                        .secondary(ret_expr->span(), "戻り値の型はここで決めている"));
            }
        } else if (ret.is_void()) {
            check_expr(stmt.value(), std::nullopt);
            report(Diagnostic::error(Code::InvalidReturn, "戻り値が `void` の関数で値を返している")
                       .primary(stmt.value()->span(), "この値は返せない")
                       .secondary(ret_expr->span(), "戻り値の型はここで決めている"));
        } else {
            const Type value = check_expr(stmt.value(), ret);
            require_type(stmt.value(), value, ret, ret_expr->span());
        }
        flow_ = FlowState::unreachable();
    }

    void check_jump(const ast::Stmt& stmt) {
        const bool is_break = stmt.kind() == ast::StmtKind::Break;
        if (loops_.empty()) {
            report(Diagnostic::error(Code::JumpOutsideLoop,
                                     std::format("`{}` はループの中でしか使えない",
                                                 is_break ? "break" : "continue"))
                       .primary(stmt.span()));
        } else if (is_break) {
            loops_.back().breaks.add(flow_);
        } else {
            loops_.back().continues.add(flow_);
        }
        flow_ = FlowState::unreachable();
    }

    // -----------------------------------------------------------------------
    // 式
    // -----------------------------------------------------------------------

    // actual が expected と違えば報告する。declared は期待される型を書いたところ（あれば）。
    void require_type(const ast::Expr* expr, Type actual, Type expected,
                      std::optional<Span> declared) {
        if (actual.is_error() || expected.is_error() || actual == expected) {
            return;
        }
        auto d = Diagnostic::error(Code::TypeMismatch, "型が一致しない")
                     .primary(expr->span(), std::format("{} が必要だが、この式の型は {}",
                                                        quoted(expected), quoted(actual)));
        if (declared) {
            d.secondary(*declared, std::format("ここで {} と決めている", quoted(expected)));
        }
        if (actual.is_numeric() && expected.is_numeric()) {
            d.note("数値型どうしでも暗黙の型変換はしない");
            d.help(std::format("変換するなら `{}(...)` と書く", expected.name()));
        }
        report(std::move(d));
    }

    Type record(const ast::Expr* expr, Type type) {
        result_.expr_types_.insert_or_assign(expr, type);
        return type;
    }

    // expr の型を決めて返す。hint は置かれた場所から期待される型で、整数リテラルの型を決める
    // ためだけに使う（hint と違う型になっても、ここでは報告しない。呼んだ側が require_type する）。
    Type check_expr(const ast::Expr* expr, std::optional<Type> hint) {
        if (expr == nullptr) {
            return TypeKind::Error;
        }
        if (hint && !hint->is_numeric()) {
            hint.reset();
        }
        switch (expr->kind()) {
            case ast::ExprKind::IntegerLiteral:
                return check_integer_literal(*ast::cast<ast::IntegerLiteralExpr>(expr), hint,
                                             false);
            case ast::ExprKind::FloatLiteral:
                return check_float_literal(*ast::cast<ast::FloatLiteralExpr>(expr), hint, false);
            case ast::ExprKind::CharLiteral:
                return record(expr, TypeKind::Char);
            case ast::ExprKind::BoolLiteral:
                return record(expr, TypeKind::Bool);
            case ast::ExprKind::StringLiteral:
                return record(expr, TypeKind::String);
            case ast::ExprKind::Name:
                return check_name(*ast::cast<ast::NameExpr>(expr));
            case ast::ExprKind::Paren:
                return record(expr, check_expr(ast::cast<ast::ParenExpr>(expr)->inner(), hint));
            case ast::ExprKind::Unary:
                return check_unary(*ast::cast<ast::UnaryExpr>(expr), hint);
            case ast::ExprKind::Binary:
                return check_binary(*ast::cast<ast::BinaryExpr>(expr), hint);
            case ast::ExprKind::Assign:
                return check_assign(*ast::cast<ast::AssignExpr>(expr));
            case ast::ExprKind::Call:
                return check_call(*ast::cast<ast::CallExpr>(expr));
            case ast::ExprKind::Error:
                return record(expr, TypeKind::Error);
        }
        return record(expr, TypeKind::Error);
    }

    // 整数リテラルの型（サフィックス → 期待される型 → i32 の順に決める）。期待される型が
    // 浮動小数なら、その浮動小数型になる（`f64 x = 1;` はよい）。
    static Type integer_literal_type(const ast::IntegerLiteralExpr& lit, std::optional<Type> hint) {
        return type_of_suffix(lit.suffix()).value_or(hint.value_or(TypeKind::I32));
    }

    // 浮動小数リテラルの型（サフィックス → 期待される浮動小数型 → f64 の順に決める）。
    static Type float_literal_type(const ast::FloatLiteralExpr& lit, std::optional<Type> hint) {
        if (const std::optional<Type> suffix = type_of_suffix(lit.suffix())) {
            return *suffix;
        }
        return hint && hint->is_float() ? *hint : Type{TypeKind::F64};
    }

    // negated は、単項の `-` の直下のリテラルかどうか（範囲の検査には影響しない）。
    Type check_float_literal(const ast::FloatLiteralExpr& lit, std::optional<Type> hint,
                             bool negated) {
        const Type type = float_literal_type(lit, hint);
        if (!float_fits(lit.value(), type)) {
            report(Diagnostic::error(
                       Code::FloatOutOfRange,
                       std::format("浮動小数リテラルの値が {} の範囲に収まらない", quoted(type)))
                       .primary(lit.span(),
                                std::format("{}{} は {} で表せない（無限大になる）",
                                            negated ? "-" : "", lit.value(), quoted(type))));
        }
        return record(&lit, type);
    }

    // negated なら、単項の `-` の直下のリテラルとして負の値で範囲を検査する。
    Type check_integer_literal(const ast::IntegerLiteralExpr& lit, std::optional<Type> hint,
                               bool negated) {
        const Type type = integer_literal_type(lit, hint);
        if (type.is_float()) {
            // 整数リテラルの値（u64 に収まる）は、f32 / f64 では必ず有限の値になる
            return record(&lit, type);
        }
        if (!integer_fits(lit.value(), negated, type)) {
            auto d =
                Diagnostic::error(
                    Code::IntegerOutOfRange,
                    std::format("整数リテラルの値が {} の範囲に収まらない", quoted(type)))
                    .primary(lit.span(), std::format("{}{} は {} に入らない", negated ? "-" : "",
                                                     lit.value(), quoted(type)));
            if (lit.suffix() == lexer::NumericSuffix::None && !hint) {
                d.help("型を決める場所がなければ `i32` になる。`10i64` "
                       "のようにサフィックスで型を書ける");
            }
            report(std::move(d));
        }
        return record(&lit, type);
    }

    Type check_name(const ast::NameExpr& expr) {
        const Entry* entry = lookup(expr.name().name);
        if (entry == nullptr) {
            report_undefined(expr);
            return record(&expr, TypeKind::Error);
        }
        result_.symbols_.insert_or_assign(&expr, entry->symbol);
        if (const auto* const* var = std::get_if<const Variable*>(&entry->symbol)) {
            check_read(expr, **var);
            return record(&expr, (*var)->type());
        }
        report(Diagnostic::error(Code::FunctionAsValue,
                                 std::format("関数 `{}` は値として使えない", expr.name().name))
                   .primary(expr.span(), "関数を値として使っている")
                   .help(std::format("呼び出すなら `{}(...)` と書く", expr.name().name)));
        return record(&expr, TypeKind::Error);
    }

    void report_undefined(const ast::NameExpr& expr) {
        report(Diagnostic::error(Code::UndefinedName,
                                 std::format("`{}` が見つからない", expr.name().name))
                   .primary(expr.span(), "この名前の変数・関数は宣言されていない"));
    }

    // 変数を読む。代入済みでなければ報告する。
    void check_read(const ast::NameExpr& expr, const Variable& var) {
        if (&var.owner() != function_ || flow_.is_assigned(var.index())) {
            return;
        }
        if (std::ranges::find(reported_uninitialized_, &var) == reported_uninitialized_.end()) {
            reported_uninitialized_.push_back(&var);
            report(Diagnostic::error(
                       Code::UninitializedVariable,
                       std::format("変数 `{}` を代入する前に読んでいる", var.name().name))
                       .primary(expr.span(), "ここでは値が入っていないことがある")
                       .secondary(var.name().span, "初期値なしで宣言している")
                       .help("宣言のときに初期値を書くか、読む前に必ず代入する"));
        }
        // 同じ流れの上で、続けて同じエラーを出さない
        flow_.set_assigned(var.index(), true);
    }

    // 代入先として使う式を調べ、書き換える変数を返す。代入できなければ報告して nullptr。
    // reads が true なら（複合代入・++ / --）、今の値も読む。
    const Variable* check_place(const ast::Expr* target, bool reads) {
        const ast::Expr* inner = strip_parens(target);
        const auto* name = ast::dyn_cast<ast::NameExpr>(inner);
        if (name == nullptr) {
            const Type type = check_expr(target, std::nullopt);
            if (!type.is_error()) {
                report(Diagnostic::error(Code::InvalidAssignmentTarget, "この式には代入できない")
                           .primary(target->span(), "代入できるのは変数だけ"));
            }
            return nullptr;
        }
        const Entry* entry = lookup(name->name().name);
        if (entry == nullptr) {
            report_undefined(*name);
            record(target, TypeKind::Error);
            return nullptr;
        }
        result_.symbols_.insert_or_assign(name, entry->symbol);
        const auto* const* var = std::get_if<const Variable*>(&entry->symbol);
        if (var == nullptr) {
            report(Diagnostic::error(Code::InvalidAssignmentTarget,
                                     std::format("関数 `{}` には代入できない", name->name().name))
                       .primary(name->span(), "代入できるのは変数だけ"));
            record(target, TypeKind::Error);
            return nullptr;
        }
        for (const ast::Expr* e = target; e != nullptr;) {
            record(e, (*var)->type());
            const auto* paren = ast::dyn_cast<ast::ParenExpr>(e);
            e = paren != nullptr ? paren->inner() : nullptr;
        }
        if (reads) {
            check_read(*name, **var);
        }
        if ((*var)->is_const()) {
            report(Diagnostic::error(
                       Code::AssignToReadOnly,
                       std::format("const 変数 `{}` は書き換えられない", (*var)->name().name))
                       .primary(name->span(), "const 変数を書き換えている")
                       .secondary((*var)->name().span, "ここで const として宣言している")
                       .help("書き換えたいなら、宣言から `const` を外す"));
        } else if ((*var)->is_param()) {
            report(
                Diagnostic::error(Code::AssignToReadOnly,
                                  std::format("引数 `{}` は書き換えられない", (*var)->name().name))
                    .primary(name->span(), "読み取り専用の引数を書き換えている")
                    .secondary((*var)->name().span, "ここで引数として宣言している")
                    .note("`ref` の付かない引数は読み取り専用")
                    .help("書き換えたいなら、ローカル変数にコピーしてから使う"));
        }
        return *var;
    }

    Type check_unary(const ast::UnaryExpr& expr, std::optional<Type> hint) {
        const ast::UnaryOp op = expr.op();
        switch (op) {
            case ast::UnaryOp::PreInc:
            case ast::UnaryOp::PreDec:
            case ast::UnaryOp::PostInc:
            case ast::UnaryOp::PostDec: {
                const Variable* var = check_place(expr.operand(), true);
                if (var == nullptr) {
                    return record(&expr, TypeKind::Error);
                }
                const Type type = var->type();
                if (!type.is_error() && !type.is_integer()) {
                    report_invalid_operand(expr.operand(), ast::op_spelling(op), type);
                    return record(&expr, TypeKind::Error);
                }
                return record(&expr, type);
            }
            case ast::UnaryOp::Neg: {
                Type type = TypeKind::Error;
                const ast::Expr* stripped = strip_parens(expr.operand());
                if (const auto* lit = ast::dyn_cast<ast::IntegerLiteralExpr>(stripped)) {
                    // 符号なしの型になるなら、範囲ではなく `-` を使ったことを報告する
                    const bool negated = !integer_literal_type(*lit, hint).is_unsigned_integer();
                    type = check_integer_literal(*lit, hint, negated);
                } else if (const auto* flit = ast::dyn_cast<ast::FloatLiteralExpr>(stripped)) {
                    type = check_float_literal(*flit, hint, true);
                } else {
                    type = check_expr(expr.operand(), hint);
                }
                if (stripped != expr.operand()) {
                    for (const ast::Expr* e = expr.operand(); e != stripped;) {
                        record(e, type);
                        e = ast::cast<ast::ParenExpr>(e)->inner();
                    }
                }
                if (type.is_error()) {
                    return record(&expr, TypeKind::Error);
                }
                if (!type.is_signed_integer() && !type.is_float()) {
                    auto d =
                        Diagnostic::error(Code::InvalidOperandType,
                                          std::format("単項の `-` は {} に使えない", quoted(type)))
                            .primary(expr.operand()->span(),
                                     std::format("この式の型は {}", quoted(type)));
                    if (type.is_unsigned_integer()) {
                        d.note("単項の `-` は符号付きの整数型と浮動小数型にだけ使える");
                    }
                    report(std::move(d));
                    return record(&expr, TypeKind::Error);
                }
                return record(&expr, type);
            }
            case ast::UnaryOp::Not: {
                const Type type = check_expr(expr.operand(), std::nullopt);
                if (!type.is_error() && !type.is_bool()) {
                    report_invalid_operand(expr.operand(), "!", type);
                    return record(&expr, TypeKind::Error);
                }
                return record(&expr, type);
            }
            case ast::UnaryOp::BitNot: {
                const Type type = check_expr(expr.operand(), hint);
                if (!type.is_error() && !type.is_integer()) {
                    report_invalid_operand(expr.operand(), "~", type);
                    return record(&expr, TypeKind::Error);
                }
                return record(&expr, type);
            }
        }
        return record(&expr, TypeKind::Error);
    }

    // 浮動小数にも使える二項演算なら true（+ - * / だけ。% とビット演算は整数だけ）。
    static bool allows_float(ast::BinaryOp op) {
        switch (op) {
            case ast::BinaryOp::Add:
            case ast::BinaryOp::Sub:
            case ast::BinaryOp::Mul:
            case ast::BinaryOp::Div:
                return true;
            default:
                return false;
        }
    }

    void report_invalid_operand(const ast::Expr* operand, std::string_view op, Type type) {
        report(Diagnostic::error(Code::InvalidOperandType,
                                 std::format("`{}` は {} に使えない", op, quoted(type)))
                   .primary(operand->span(), std::format("この式の型は {}", quoted(type))));
    }

    // 二項演算の両辺の型を決める。片方だけがサフィックスのない整数リテラルなら、
    // もう一方を先に調べて、その型をリテラルの型にする。
    std::pair<Type, Type> check_operands(const ast::Expr* lhs, const ast::Expr* rhs,
                                         std::optional<Type> hint) {
        if (is_untyped_integer(lhs) && is_untyped_integer(rhs) &&
            (has_float_literal(lhs) || has_float_literal(rhs)) && !(hint && hint->is_float())) {
            // `1 + 2.5` は両辺とも f64 にする
            hint = Type{TypeKind::F64};
        }
        if (is_untyped_integer(lhs) && !is_untyped_integer(rhs)) {
            // リテラルだけの式は変数を読み書きしないので、先に右辺を調べても結果は変わらない
            const Type r = check_expr(rhs, hint);
            const Type l = check_expr(lhs, r.is_numeric() ? std::optional<Type>{r} : hint);
            return {l, r};
        }
        const Type l = check_expr(lhs, hint);
        const Type r = check_expr(rhs, l.is_numeric() ? std::optional<Type>{l} : hint);
        return {l, r};
    }

    // 両辺の型が同じでなければ報告して false。
    bool require_same(const ast::BinaryExpr& expr, Type l, Type r) {
        if (l == r) {
            return true;
        }
        report(Diagnostic::error(Code::TypeMismatch,
                                 std::format("`{}` の両辺の型が違う", ast::op_spelling(expr.op())))
                   .primary(expr.rhs()->span(), std::format("この式の型は {}", quoted(r)))
                   .secondary(expr.lhs()->span(), std::format("この式の型は {}", quoted(l)))
                   .note("暗黙の型変換はしないので、両辺を同じ型にする"));
        return false;
    }

    Type check_binary(const ast::BinaryExpr& expr, std::optional<Type> hint) {
        const ast::BinaryOp op = expr.op();
        const std::string_view spelling = ast::op_spelling(op);
        switch (op) {
            case ast::BinaryOp::LogicalAnd:
            case ast::BinaryOp::LogicalOr: {
                const Type l = check_expr(expr.lhs(), std::nullopt);
                // 右辺は評価されないことがあるので、右辺の中での代入は後に残さない
                const FlowState after_lhs = flow_;
                const Type r = check_expr(expr.rhs(), std::nullopt);
                flow_ = FlowState::join(after_lhs, flow_);
                bool ok = !l.is_error() && !r.is_error();
                if (!l.is_error() && !l.is_bool()) {
                    report_invalid_operand(expr.lhs(), spelling, l);
                    ok = false;
                }
                if (!r.is_error() && !r.is_bool()) {
                    report_invalid_operand(expr.rhs(), spelling, r);
                    ok = false;
                }
                return record(&expr, ok ? TypeKind::Bool : TypeKind::Error);
            }
            case ast::BinaryOp::Shl:
            case ast::BinaryOp::Shr: {
                // 右辺（シフトする量）はどの整数型でもよい
                const Type l = check_expr(expr.lhs(), hint);
                const Type r = check_expr(expr.rhs(), std::nullopt);
                bool ok = !l.is_error() && !r.is_error();
                if (!l.is_error() && !l.is_integer()) {
                    report_invalid_operand(expr.lhs(), spelling, l);
                    ok = false;
                }
                if (!r.is_error() && !r.is_integer()) {
                    report_invalid_operand(expr.rhs(), spelling, r);
                    ok = false;
                }
                return record(&expr, ok ? l : Type{TypeKind::Error});
            }
            case ast::BinaryOp::Eq:
            case ast::BinaryOp::Ne:
            case ast::BinaryOp::Lt:
            case ast::BinaryOp::Le:
            case ast::BinaryOp::Gt:
            case ast::BinaryOp::Ge: {
                const auto [l, r] = check_operands(expr.lhs(), expr.rhs(), std::nullopt);
                if (l.is_error() || r.is_error()) {
                    return record(&expr, TypeKind::Error);
                }
                const bool equality = op == ast::BinaryOp::Eq || op == ast::BinaryOp::Ne;
                const auto usable = [&](Type t) {
                    return t.is_numeric() || t.is_char() || (equality && t.is_bool());
                };
                bool ok = true;
                if (!usable(l)) {
                    report_invalid_operand(expr.lhs(), spelling, l);
                    ok = false;
                }
                if (!usable(r)) {
                    report_invalid_operand(expr.rhs(), spelling, r);
                    ok = false;
                }
                if (ok && !require_same(expr, l, r)) {
                    ok = false;
                }
                return record(&expr, ok ? TypeKind::Bool : TypeKind::Error);
            }
            case ast::BinaryOp::Add:
            case ast::BinaryOp::Sub:
            case ast::BinaryOp::Mul:
            case ast::BinaryOp::Div:
            case ast::BinaryOp::Rem:
            case ast::BinaryOp::BitAnd:
            case ast::BinaryOp::BitOr:
            case ast::BinaryOp::BitXor: {
                const auto [l, r] = check_operands(expr.lhs(), expr.rhs(), hint);
                if (l.is_error() || r.is_error()) {
                    return record(&expr, TypeKind::Error);
                }
                const bool float_ok = allows_float(op);
                const auto usable = [&](Type t) {
                    return t.is_integer() || (float_ok && t.is_float());
                };
                bool ok = true;
                if (!usable(l)) {
                    report_invalid_operand(expr.lhs(), spelling, l);
                    ok = false;
                }
                if (!usable(r)) {
                    report_invalid_operand(expr.rhs(), spelling, r);
                    ok = false;
                }
                if (ok && !require_same(expr, l, r)) {
                    ok = false;
                }
                return record(&expr, ok ? l : Type{TypeKind::Error});
            }
        }
        return record(&expr, TypeKind::Error);
    }

    Type check_assign(const ast::AssignExpr& expr) {
        const ast::AssignOp op = expr.op();
        if (op == ast::AssignOp::Assign) {
            // 右辺を先に評価してから代入する（`x = x + 1` の右辺の x は代入前の値）。
            // 右辺の型のヒントにするため、代入先の変数の型だけは先に引いておく。
            const Type value = check_expr(expr.value(), peek_place_type(expr.target()));
            const Variable* var = check_place(expr.target(), false);
            if (var == nullptr) {
                return record(&expr, TypeKind::Error);
            }
            require_type(expr.value(), value, var->type(), var->name().span);
            flow_.set_assigned(var->index(), true);
            return record(&expr, var->type());
        }

        const Variable* var = check_place(expr.target(), true);
        const bool is_shift = op == ast::AssignOp::ShlAssign || op == ast::AssignOp::ShrAssign;
        const std::optional<Type> target =
            var != nullptr ? std::optional<Type>{var->type()} : std::nullopt;
        const Type value = check_expr(expr.value(), is_shift ? std::nullopt : target);
        if (var == nullptr || var->type().is_error()) {
            return record(&expr, TypeKind::Error);
        }
        const Type type = var->type();
        if (!type.is_integer() && !(type.is_float() && allows_float(ast::compound_binary_op(op)))) {
            report_invalid_operand(expr.target(), ast::op_spelling(op), type);
            return record(&expr, TypeKind::Error);
        }
        if (is_shift) {
            if (!value.is_error() && !value.is_integer()) {
                report_invalid_operand(expr.value(), ast::op_spelling(op), value);
            }
        } else {
            require_type(expr.value(), value, type, var->name().span);
        }
        return record(&expr, type);
    }

    // 代入先が変数の名前なら、その型（報告はしない。整数リテラルの型を決めるためだけに使う）。
    std::optional<Type> peek_place_type(const ast::Expr* target) const {
        const auto* name = ast::dyn_cast<ast::NameExpr>(strip_parens(target));
        if (name == nullptr) {
            return std::nullopt;
        }
        const Entry* entry = lookup(name->name().name);
        if (entry == nullptr) {
            return std::nullopt;
        }
        if (const auto* const* var = std::get_if<const Variable*>(&entry->symbol)) {
            return (*var)->type();
        }
        return std::nullopt;
    }

    // 引数を、期待される型なしで調べる（呼び出す関数がわからないとき）。
    void check_args_without_types(const ast::CallExpr& expr) {
        for (const ast::Expr* arg : expr.args()) {
            check_expr(arg, std::nullopt);
        }
    }

    Type check_call(const ast::CallExpr& expr) {
        const auto* callee = ast::dyn_cast<ast::NameExpr>(strip_parens(expr.callee()));
        if (callee == nullptr) {
            const Type type = check_expr(expr.callee(), std::nullopt);
            if (!type.is_error()) {
                report(Diagnostic::error(Code::NotCallable, "この式は呼び出せない")
                           .primary(expr.callee()->span(), "呼び出せるのは関数だけ"));
            }
            check_args_without_types(expr);
            return record(&expr, TypeKind::Error);
        }

        const Entry* entry = lookup(callee->name().name);
        if (entry == nullptr) {
            if (const std::optional<Type> target = builtin_type(callee->name().name)) {
                return check_conversion(expr, *target);
            }
            report_undefined(*callee);
            check_args_without_types(expr);
            return record(&expr, TypeKind::Error);
        }
        result_.symbols_.insert_or_assign(callee, entry->symbol);

        if (const auto* const* var = std::get_if<const Variable*>(&entry->symbol)) {
            report(Diagnostic::error(Code::NotCallable,
                                     std::format("変数 `{}` は呼び出せない", callee->name().name))
                       .primary(callee->span(), "関数ではない")
                       .secondary((*var)->name().span, "ここで変数として宣言している"));
            check_args_without_types(expr);
            return record(&expr, TypeKind::Error);
        }
        if (std::holds_alternative<BuiltinFunction>(entry->symbol)) {
            return check_println(expr);
        }
        return check_function_call(expr, *std::get<const Function*>(entry->symbol));
    }

    bool check_arg_count(const ast::CallExpr& expr, std::string_view name, std::size_t expected,
                         std::optional<Span> declared) {
        const std::size_t actual = expr.args().size();
        if (actual == expected) {
            return true;
        }
        auto d =
            Diagnostic::error(
                Code::ArgumentCountMismatch,
                std::format("`{}` の引数は {} 個だが、{} 個渡している", name, expected, actual))
                .primary(expr.span(),
                         std::format("引数が {}", actual < expected ? "足りない" : "多すぎる"));
        if (declared) {
            d.secondary(*declared, "関数はここで宣言している");
        }
        report(std::move(d));
        return false;
    }

    Type check_function_call(const ast::CallExpr& expr, const Function& fn) {
        const std::vector<const Variable*>& params = fn.params();
        const std::span<const ast::Param> decl_params = fn.decl().params();
        check_arg_count(expr, fn.name(), params.size(), fn.decl().name().span);
        std::size_t i = 0;
        for (const ast::Expr* arg : expr.args()) {
            if (i >= params.size()) {
                check_expr(arg, std::nullopt);
            } else {
                const Type param_type = params.at(i)->type();
                const Type type = check_expr(arg, param_type);
                require_type(arg, type, param_type, decl_params.subspan(i, 1).front().type->span());
            }
            ++i;
        }
        return record(&expr, fn.return_type());
    }

    // 型変換 `T(x)`。数値型どうし、char と整数型の間で変換できる。
    Type check_conversion(const ast::CallExpr& expr, Type target) {
        result_.conversions_.insert_or_assign(&expr, target);
        const std::string_view name =
            ast::cast<ast::NameExpr>(strip_parens(expr.callee()))->name().name;
        if (!check_arg_count(expr, name, 1, std::nullopt)) {
            check_args_without_types(expr);
            return record(&expr, TypeKind::Error);
        }
        const ast::Expr* arg = expr.args().front();
        // `u8(300)` のリテラルは u8 として範囲を検査する
        const Type from = check_expr(arg, target);
        if (from.is_error()) {
            return record(&expr, TypeKind::Error);
        }
        const bool ok = from == target || (from.is_numeric() && target.is_numeric()) ||
                        (from.is_char() && target.is_integer()) ||
                        (from.is_integer() && target.is_char());
        if (!ok) {
            auto d = Diagnostic::error(
                         Code::InvalidConversion,
                         std::format("{} は {} に変換できない", quoted(from), quoted(target)))
                         .primary(arg->span(), std::format("この式の型は {}", quoted(from)))
                         .note("変換できるのは数値型どうしと、`char` と整数型の間だけ");
            if (from.is_bool() && target.is_numeric()) {
                d.help("`b ? 1 : 0` のように条件で書き分ける");
            }
            report(std::move(d));
            return record(&expr, TypeKind::Error);
        }
        return record(&expr, target);
    }

    Type check_println(const ast::CallExpr& expr) {
        const bool count_ok = check_arg_count(expr, "println", 1, std::nullopt);
        for (const ast::Expr* arg : expr.args()) {
            const Type type = check_expr(arg, std::nullopt);
            if (count_ok && !type.is_error() && !type.is_numeric() && !type.is_bool() &&
                !type.is_char() && type.kind() != TypeKind::String) {
                report(
                    Diagnostic::error(Code::InvalidOperandType,
                                      std::format("`println` に {} の値は渡せない", quoted(type)))
                        .primary(arg->span(), std::format("この式の型は {}", quoted(type)))
                        .note("`println` に渡せるのは数値・`bool`・`char`・文字列リテラルだけ"));
            }
        }
        return record(&expr, TypeKind::Void);
    }
};

Analysis analyze(const ast::File& file, diag::DiagnosticEngine& diagnostics) {
    Analysis result;
    Analyzer{result, diagnostics}.run(file);
    return result;
}

} // namespace kirsch::sema
