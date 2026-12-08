#include "kir/lower.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace kirsch::kir {

namespace {

// 前提（意味解析がエラーなく終わっていること）が崩れていた。kirsch のバグなので異常終了する。
[[noreturn]] void bug(std::string_view message) {
    const std::string text =
        "kirsch の内部エラー（AST → KIR の変換）: " + std::string{message} + "\n";
    std::fputs(text.c_str(), stderr);
    std::abort();
}

const ast::Expr* strip_parens(const ast::Expr* expr) {
    while (const auto* paren = ast::dyn_cast<ast::ParenExpr>(expr)) {
        expr = paren->inner();
    }
    return expr;
}

BinaryOp lower_op(ast::BinaryOp op) {
    switch (op) {
        case ast::BinaryOp::Add:
            return BinaryOp::Add;
        case ast::BinaryOp::Sub:
            return BinaryOp::Sub;
        case ast::BinaryOp::Mul:
            return BinaryOp::Mul;
        case ast::BinaryOp::Div:
            return BinaryOp::Div;
        case ast::BinaryOp::Rem:
            return BinaryOp::Rem;
        case ast::BinaryOp::Shl:
            return BinaryOp::Shl;
        case ast::BinaryOp::Shr:
            return BinaryOp::Shr;
        case ast::BinaryOp::BitAnd:
            return BinaryOp::BitAnd;
        case ast::BinaryOp::BitOr:
            return BinaryOp::BitOr;
        case ast::BinaryOp::BitXor:
            return BinaryOp::BitXor;
        case ast::BinaryOp::Eq:
            return BinaryOp::Eq;
        case ast::BinaryOp::Ne:
            return BinaryOp::Ne;
        case ast::BinaryOp::Lt:
            return BinaryOp::Lt;
        case ast::BinaryOp::Le:
            return BinaryOp::Le;
        case ast::BinaryOp::Gt:
            return BinaryOp::Gt;
        case ast::BinaryOp::Ge:
            return BinaryOp::Ge;
        case ast::BinaryOp::LogicalAnd:
            return BinaryOp::LogicalAnd;
        case ast::BinaryOp::LogicalOr:
            return BinaryOp::LogicalOr;
    }
    std::abort();
}

class Lowerer {
public:
    Lowerer(Module& module, const sema::Analysis& analysis)
        : module_(module), analysis_(analysis) {}

    void run() {
        // 関数どうしは互いに呼び合えるので、先にすべての Function を作る
        for (const auto& fn : analysis_.functions()) {
            if (fn->is_duplicate()) {
                bug("同じ名前の関数が 2 つある");
            }
            const Type ret = checked(fn->return_type(), "関数の戻り値");
            auto* kfn = arena().make<Function>(arena().copy(fn->name()), ret, fn->decl().span());
            module_.add_function(kfn);
            functions_.emplace(fn.get(), kfn);
        }
        for (const auto& fn : analysis_.functions()) {
            lower_function(*fn, *functions_.at(fn.get()));
        }
    }

private:
    // Lowerer は lower() の間だけ使う短命なオブジェクトで、コピーも代入もしない
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    Module& module_;
    const sema::Analysis& analysis_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)

    std::unordered_map<const sema::Function*, Function*> functions_;
    // 変換中の関数の Local（sema::Variable::index() の順）。
    std::vector<const Local*> locals_;
    const sema::Function* function_ = nullptr;

    ast::Arena& arena() { return module_.arena(); }

    template <typename T, typename... Args>
    T* make(Args&&... args) {
        return arena().make<T>(std::forward<Args>(args)...);
    }

    static Type checked(Type type, std::string_view what) {
        if (type.is_error()) {
            bug(std::string{what} + "の型が決まっていない");
        }
        return type;
    }

    // -----------------------------------------------------------------------
    // 関数
    // -----------------------------------------------------------------------

    void lower_function(const sema::Function& fn, Function& kfn) {
        function_ = &fn;
        locals_.clear();
        for (const sema::Variable* var : fn.variables()) {
            if (var->name().name.empty()) {
                bug("名前のない変数がある");
            }
            locals_.push_back(make<Local>(arena().copy(var->name().name),
                                          checked(var->type(), "変数"), var->is_param(),
                                          var->index(), var->name().span, var->is_const()));
        }
        kfn.set_locals(arena().copy(locals_), fn.params().size());

        const ast::BlockStmt* body = fn.decl().body();
        if (body == nullptr) {
            bug("関数の本体がない");
        }
        kfn.set_body(lower_block(*body));
        function_ = nullptr;
    }

    const Local& local_of(const sema::Variable& var) const {
        if (&var.owner() != function_ || var.index() >= locals_.size()) {
            bug("ほかの関数の変数を参照している");
        }
        return *locals_.at(var.index());
    }

    // -----------------------------------------------------------------------
    // 文
    // -----------------------------------------------------------------------

    BlockStmt* lower_block(const ast::BlockStmt& block) {
        std::vector<Stmt*> stmts;
        stmts.reserve(block.stmts().size());
        for (const ast::Stmt* stmt : block.stmts()) {
            stmts.push_back(lower_stmt(*stmt));
        }
        return make<BlockStmt>(block.span(), arena().copy(stmts));
    }

    // if の枝やループの本体。ブロックでなければ、その文だけを含むブロックで包む。
    BlockStmt* lower_as_block(const ast::Stmt* stmt) {
        if (stmt == nullptr) {
            bug("文がない");
        }
        if (const auto* block = ast::dyn_cast<ast::BlockStmt>(stmt)) {
            return lower_block(*block);
        }
        const std::vector<Stmt*> stmts{lower_stmt(*stmt)};
        return make<BlockStmt>(stmt->span(), arena().copy(stmts));
    }

    Stmt* lower_stmt(const ast::Stmt& stmt) {
        switch (stmt.kind()) {
            case ast::StmtKind::Block:
                return lower_block(*ast::cast<ast::BlockStmt>(&stmt));
            case ast::StmtKind::Expr:
                return make<ExprStmt>(stmt.span(),
                                      lower_expr(*ast::cast<ast::ExprStmt>(&stmt)->expr()));
            case ast::StmtKind::VarDecl:
                return lower_var_decl(*ast::cast<ast::VarDeclStmt>(&stmt));
            case ast::StmtKind::If: {
                const auto& s = *ast::cast<ast::IfStmt>(&stmt);
                Expr* cond = lower_expr(*s.cond());
                BlockStmt* then_branch = lower_as_block(s.then_branch());
                BlockStmt* else_branch =
                    s.else_branch() != nullptr ? lower_as_block(s.else_branch()) : nullptr;
                return make<IfStmt>(stmt.span(), cond, then_branch, else_branch);
            }
            case ast::StmtKind::While: {
                const auto& s = *ast::cast<ast::WhileStmt>(&stmt);
                Expr* cond = lower_expr(*s.cond());
                return make<LoopStmt>(stmt.span(), cond, lower_as_block(s.body()), nullptr);
            }
            case ast::StmtKind::For:
                return lower_for(*ast::cast<ast::ForStmt>(&stmt));
            case ast::StmtKind::Return: {
                const ast::Expr* value = ast::cast<ast::ReturnStmt>(&stmt)->value();
                return make<ReturnStmt>(stmt.span(),
                                        value != nullptr ? lower_expr(*value) : nullptr);
            }
            case ast::StmtKind::Break:
                return make<BreakStmt>(stmt.span());
            case ast::StmtKind::Continue:
                return make<ContinueStmt>(stmt.span());
        }
        std::abort();
    }

    Stmt* lower_var_decl(const ast::VarDeclStmt& stmt) {
        const sema::Variable* var = analysis_.variable_of(stmt);
        if (var == nullptr) {
            bug("変数の宣言に変数が対応していない");
        }
        // 初期化式は変数の宣言より前に変換する（`int x = x;` の右辺は外側の x）
        Expr* init = stmt.init() != nullptr ? lower_expr(*stmt.init()) : nullptr;
        return make<LetStmt>(stmt.span(), local_of(*var), init);
    }

    // `for (init; cond; step) body` → `{ init; loop(cond, step) { body } }`
    Stmt* lower_for(const ast::ForStmt& stmt) {
        Stmt* init = stmt.init() != nullptr ? lower_stmt(*stmt.init()) : nullptr;
        Expr* cond = stmt.cond() != nullptr ? lower_expr(*stmt.cond()) : nullptr;
        Expr* step = stmt.step() != nullptr ? lower_expr(*stmt.step()) : nullptr;
        auto* loop = make<LoopStmt>(stmt.span(), cond, lower_as_block(stmt.body()), step);
        if (init == nullptr) {
            return loop;
        }
        const std::vector<Stmt*> stmts{init, loop};
        return make<BlockStmt>(stmt.span(), arena().copy(stmts));
    }

    // -----------------------------------------------------------------------
    // 式
    // -----------------------------------------------------------------------

    Type type_of(const ast::Expr& expr) const {
        const std::optional<Type> type = analysis_.type_of(expr);
        if (!type) {
            bug("式の型が記録されていない");
        }
        return checked(*type, "式");
    }

    // expr を変換する。変換した式の型が、意味解析で決めた型と同じであることも確かめる。
    Expr* lower_expr(const ast::Expr& expr) {
        Expr* result = lower_expr_unchecked(expr);
        if (result->type() != type_of(expr)) {
            bug("変換した式の型が意味解析の結果と違う");
        }
        return result;
    }

    Expr* lower_expr_unchecked(const ast::Expr& expr) {
        switch (expr.kind()) {
            case ast::ExprKind::IntegerLiteral:
                return int_const(expr.span(), type_of(expr),
                                 ast::cast<ast::IntegerLiteralExpr>(&expr)->value(), false);
            case ast::ExprKind::FloatLiteral:
                return float_const(expr.span(), type_of(expr),
                                   ast::cast<ast::FloatLiteralExpr>(&expr)->value());
            case ast::ExprKind::CharLiteral:
                return make<CharConstExpr>(expr.span(),
                                           ast::cast<ast::CharLiteralExpr>(&expr)->value());
            case ast::ExprKind::BoolLiteral:
                return make<BoolConstExpr>(expr.span(),
                                           ast::cast<ast::BoolLiteralExpr>(&expr)->value());
            case ast::ExprKind::StringLiteral:
                return make<StringConstExpr>(
                    expr.span(), arena().copy(ast::cast<ast::StringLiteralExpr>(&expr)->value()));
            case ast::ExprKind::Name:
                return lower_name(*ast::cast<ast::NameExpr>(&expr));
            case ast::ExprKind::Paren:
                return lower_expr(*ast::cast<ast::ParenExpr>(&expr)->inner());
            case ast::ExprKind::Unary:
                return lower_unary(*ast::cast<ast::UnaryExpr>(&expr));
            case ast::ExprKind::Binary: {
                const auto& b = *ast::cast<ast::BinaryExpr>(&expr);
                Expr* lhs = lower_expr(*b.lhs());
                Expr* rhs = lower_expr(*b.rhs());
                return make<BinaryExpr>(expr.span(), type_of(expr), lower_op(b.op()), lhs, rhs);
            }
            case ast::ExprKind::Assign:
                return lower_assign(*ast::cast<ast::AssignExpr>(&expr));
            case ast::ExprKind::Call:
                return lower_call(*ast::cast<ast::CallExpr>(&expr));
            case ast::ExprKind::Error:
                bug("構文エラーの跡が残っている");
        }
        std::abort();
    }

    // 整数リテラルの定数。型が浮動小数なら（`f64 x = 1;`）浮動小数の定数にする。
    Expr* int_const(source::Span span, Type type, std::uint64_t value, bool negated) {
        if (type.is_float()) {
            const auto magnitude = static_cast<double>(value);
            return float_const(span, type, negated ? -magnitude : magnitude);
        }
        return make<IntConstExpr>(span, type, negated ? std::uint64_t{0} - value : value);
    }

    // 浮動小数の定数。f32 なら f32 に丸めた値にする（範囲に収まることは意味解析で確認済み）。
    Expr* float_const(source::Span span, Type type, double value) {
        if (type.kind() == TypeKind::F32) {
            value = static_cast<double>(static_cast<float>(value));
        }
        return make<FloatConstExpr>(span, type, value);
    }

    const sema::Variable& variable_of(const ast::NameExpr& expr) const {
        const std::optional<sema::Symbol> symbol = analysis_.symbol_of(expr);
        if (!symbol) {
            bug("名前が解決されていない");
        }
        const auto* const* var = std::get_if<const sema::Variable*>(&*symbol);
        if (var == nullptr) {
            bug("変数ではない名前を値として使っている");
        }
        return **var;
    }

    Expr* lower_name(const ast::NameExpr& expr) {
        return make<LocalRefExpr>(expr.span(), local_of(variable_of(expr)));
    }

    // 代入先（今は変数だけ）。
    Expr* lower_place(const ast::Expr& expr) {
        const auto* name = ast::dyn_cast<ast::NameExpr>(strip_parens(&expr));
        if (name == nullptr) {
            bug("変数でないものに代入している");
        }
        return lower_name(*name);
    }

    Expr* lower_unary(const ast::UnaryExpr& expr) {
        switch (expr.op()) {
            case ast::UnaryOp::Neg: {
                // `-128` は 1 つの定数にする（128 そのものは i8 に収まらないことがあるため）
                const ast::Expr* stripped = strip_parens(expr.operand());
                if (const auto* lit = ast::dyn_cast<ast::IntegerLiteralExpr>(stripped)) {
                    return int_const(expr.span(), type_of(expr), lit->value(), true);
                }
                if (const auto* lit = ast::dyn_cast<ast::FloatLiteralExpr>(stripped)) {
                    return float_const(expr.span(), type_of(expr), -lit->value());
                }
                return make<UnaryExpr>(expr.span(), UnaryOp::Neg, lower_expr(*expr.operand()));
            }
            case ast::UnaryOp::Not:
                return make<UnaryExpr>(expr.span(), UnaryOp::Not, lower_expr(*expr.operand()));
            case ast::UnaryOp::BitNot:
                return make<UnaryExpr>(expr.span(), UnaryOp::BitNot, lower_expr(*expr.operand()));
            case ast::UnaryOp::PreInc:
                return make<IncDecExpr>(expr.span(), true, true, lower_place(*expr.operand()));
            case ast::UnaryOp::PreDec:
                return make<IncDecExpr>(expr.span(), false, true, lower_place(*expr.operand()));
            case ast::UnaryOp::PostInc:
                return make<IncDecExpr>(expr.span(), true, false, lower_place(*expr.operand()));
            case ast::UnaryOp::PostDec:
                return make<IncDecExpr>(expr.span(), false, false, lower_place(*expr.operand()));
        }
        std::abort();
    }

    Expr* lower_assign(const ast::AssignExpr& expr) {
        if (expr.op() == ast::AssignOp::Assign) {
            // 右辺を先に評価する（意味解析と同じ順）
            Expr* value = lower_expr(*expr.value());
            Expr* target = lower_place(*expr.target());
            return make<AssignExpr>(expr.span(), target, value);
        }
        Expr* target = lower_place(*expr.target());
        Expr* value = lower_expr(*expr.value());
        return make<CompoundAssignExpr>(expr.span(), lower_op(ast::compound_binary_op(expr.op())),
                                        target, value);
    }

    std::span<Expr*> lower_args(const ast::CallExpr& expr) {
        std::vector<Expr*> args;
        args.reserve(expr.args().size());
        for (const ast::Expr* arg : expr.args()) {
            args.push_back(lower_expr(*arg));
        }
        return arena().copy(args);
    }

    Expr* lower_call(const ast::CallExpr& expr) {
        if (const std::optional<Type> target = analysis_.conversion_of(expr)) {
            if (expr.args().size() != 1) {
                bug("型変換の引数が 1 つではない");
            }
            return make<ConvertExpr>(expr.span(), checked(*target, "型変換"),
                                     lower_expr(*expr.args().front()));
        }
        const auto* callee = ast::dyn_cast<ast::NameExpr>(strip_parens(expr.callee()));
        if (callee == nullptr) {
            bug("名前でないものを呼び出している");
        }
        const std::optional<sema::Symbol> symbol = analysis_.symbol_of(*callee);
        if (!symbol) {
            bug("呼び出す関数の名前が解決されていない");
        }
        if (const auto* builtin = std::get_if<sema::BuiltinFunction>(&*symbol)) {
            // BuiltinFunction が増えたときに書き漏れを警告させるため、switch で書く
            switch (*builtin) { // NOLINT(readability-trivial-switch)
                case sema::BuiltinFunction::Println:
                    return make<BuiltinCallExpr>(expr.span(), type_of(expr), Builtin::Println,
                                                 lower_args(expr));
            }
            std::abort();
        }
        const auto* const* fn = std::get_if<const sema::Function*>(&*symbol);
        if (fn == nullptr) {
            bug("変数を呼び出している");
        }
        const auto it = functions_.find(*fn);
        if (it == functions_.end()) {
            bug("呼び出す関数が見つからない");
        }
        if (expr.args().size() != (*fn)->params().size()) {
            bug("引数の数が合わない");
        }
        return make<CallExpr>(expr.span(), *it->second, lower_args(expr));
    }
};

} // namespace

Module lower(const sema::Analysis& analysis) {
    Module module;
    Lowerer{module, analysis}.run();
    return module;
}

} // namespace kirsch::kir
