#include "ast/ast.hpp"

#include <cstdlib>
#include <type_traits>

namespace kirsch::ast {

// Arena はデストラクタを呼ばないので、すべてのノードが trivially destructible であること。
static_assert(std::is_trivially_destructible_v<NamedTypeExpr>);
static_assert(std::is_trivially_destructible_v<ErrorTypeExpr>);
static_assert(std::is_trivially_destructible_v<IntegerLiteralExpr>);
static_assert(std::is_trivially_destructible_v<FloatLiteralExpr>);
static_assert(std::is_trivially_destructible_v<BoolLiteralExpr>);
static_assert(std::is_trivially_destructible_v<StringLiteralExpr>);
static_assert(std::is_trivially_destructible_v<CharLiteralExpr>);
static_assert(std::is_trivially_destructible_v<NameExpr>);
static_assert(std::is_trivially_destructible_v<ParenExpr>);
static_assert(std::is_trivially_destructible_v<UnaryExpr>);
static_assert(std::is_trivially_destructible_v<BinaryExpr>);
static_assert(std::is_trivially_destructible_v<AssignExpr>);
static_assert(std::is_trivially_destructible_v<CallExpr>);
static_assert(std::is_trivially_destructible_v<ErrorExpr>);
static_assert(std::is_trivially_destructible_v<BlockStmt>);
static_assert(std::is_trivially_destructible_v<ExprStmt>);
static_assert(std::is_trivially_destructible_v<VarDeclStmt>);
static_assert(std::is_trivially_destructible_v<IfStmt>);
static_assert(std::is_trivially_destructible_v<WhileStmt>);
static_assert(std::is_trivially_destructible_v<ForStmt>);
static_assert(std::is_trivially_destructible_v<ForInStmt>);
static_assert(std::is_trivially_destructible_v<AutoTypeExpr>);
static_assert(std::is_trivially_destructible_v<OptionalTypeExpr>);
static_assert(std::is_trivially_destructible_v<NullLiteralExpr>);
static_assert(std::is_trivially_destructible_v<DeferStmt>);
static_assert(std::is_trivially_destructible_v<ReturnStmt>);
static_assert(std::is_trivially_destructible_v<BreakStmt>);
static_assert(std::is_trivially_destructible_v<ContinueStmt>);
static_assert(std::is_trivially_destructible_v<FunctionDecl>);
static_assert(std::is_trivially_destructible_v<StructDecl>);
static_assert(std::is_trivially_destructible_v<SuperExpr>);
static_assert(std::is_trivially_destructible_v<MemberExpr>);
static_assert(std::is_trivially_destructible_v<ThisExpr>);
static_assert(std::is_trivially_destructible_v<StructLiteralExpr>);
static_assert(std::is_trivially_destructible_v<RefExpr>);
static_assert(std::is_trivially_destructible_v<TryExpr>);
static_assert(std::is_trivially_destructible_v<MatchExpr>);
static_assert(std::is_trivially_destructible_v<CasePattern>);
static_assert(std::is_trivially_destructible_v<LiteralPattern>);
static_assert(std::is_trivially_destructible_v<ListLiteralExpr>);
static_assert(std::is_trivially_destructible_v<MapLiteralExpr>);
static_assert(std::is_trivially_destructible_v<IndexExpr>);
static_assert(std::is_trivially_destructible_v<GenericTypeExpr>);
static_assert(std::is_trivially_destructible_v<InterpolatedStringExpr>);
static_assert(std::is_trivially_copyable_v<Param>);
static_assert(std::is_trivially_destructible_v<Param>);

std::string_view op_spelling(UnaryOp op) {
    switch (op) {
        case UnaryOp::Neg:
            return "-";
        case UnaryOp::Not:
            return "!";
        case UnaryOp::BitNot:
            return "~";
        case UnaryOp::PreInc:
        case UnaryOp::PostInc:
            return "++";
        case UnaryOp::PreDec:
        case UnaryOp::PostDec:
            return "--";
        case UnaryOp::AddrOf:
            return "&";
        case UnaryOp::Deref:
            return "*";
    }
    std::abort();
}

std::string_view op_spelling(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add:
            return "+";
        case BinaryOp::Sub:
            return "-";
        case BinaryOp::Mul:
            return "*";
        case BinaryOp::Div:
            return "/";
        case BinaryOp::Rem:
            return "%";
        case BinaryOp::Shl:
            return "<<";
        case BinaryOp::Shr:
            return ">>";
        case BinaryOp::BitAnd:
            return "&";
        case BinaryOp::BitOr:
            return "|";
        case BinaryOp::BitXor:
            return "^";
        case BinaryOp::Eq:
            return "==";
        case BinaryOp::Ne:
            return "!=";
        case BinaryOp::Lt:
            return "<";
        case BinaryOp::Le:
            return "<=";
        case BinaryOp::Gt:
            return ">";
        case BinaryOp::Ge:
            return ">=";
        case BinaryOp::LogicalAnd:
            return "&&";
        case BinaryOp::LogicalOr:
            return "||";
        case BinaryOp::Coalesce:
            return "??";
    }
    std::abort();
}

std::string_view op_spelling(OverloadableOp op) {
    switch (op) {
        case OverloadableOp::Add:
            return "+";
        case OverloadableOp::Sub:
            return "-";
        case OverloadableOp::Mul:
            return "*";
        case OverloadableOp::Div:
            return "/";
        case OverloadableOp::Rem:
            return "%";
        case OverloadableOp::Eq:
            return "==";
        case OverloadableOp::Ne:
            return "!=";
        case OverloadableOp::Lt:
            return "<";
        case OverloadableOp::Le:
            return "<=";
        case OverloadableOp::Gt:
            return ">";
        case OverloadableOp::Ge:
            return ">=";
    }
    std::abort();
}

std::string_view op_spelling(AssignOp op) {
    switch (op) {
        case AssignOp::Assign:
            return "=";
        case AssignOp::AddAssign:
            return "+=";
        case AssignOp::SubAssign:
            return "-=";
        case AssignOp::MulAssign:
            return "*=";
        case AssignOp::DivAssign:
            return "/=";
        case AssignOp::RemAssign:
            return "%=";
        case AssignOp::ShlAssign:
            return "<<=";
        case AssignOp::ShrAssign:
            return ">>=";
        case AssignOp::AndAssign:
            return "&=";
        case AssignOp::OrAssign:
            return "|=";
        case AssignOp::XorAssign:
            return "^=";
    }
    std::abort();
}

bool is_postfix(UnaryOp op) {
    return op == UnaryOp::PostInc || op == UnaryOp::PostDec;
}

bool is_comparison(BinaryOp op) {
    switch (op) {
        case BinaryOp::Eq:
        case BinaryOp::Ne:
        case BinaryOp::Lt:
        case BinaryOp::Le:
        case BinaryOp::Gt:
        case BinaryOp::Ge:
            return true;
        default:
            return false;
    }
}

BinaryOp compound_binary_op(AssignOp op) {
    switch (op) {
        case AssignOp::Assign:
            break;
        case AssignOp::AddAssign:
            return BinaryOp::Add;
        case AssignOp::SubAssign:
            return BinaryOp::Sub;
        case AssignOp::MulAssign:
            return BinaryOp::Mul;
        case AssignOp::DivAssign:
            return BinaryOp::Div;
        case AssignOp::RemAssign:
            return BinaryOp::Rem;
        case AssignOp::ShlAssign:
            return BinaryOp::Shl;
        case AssignOp::ShrAssign:
            return BinaryOp::Shr;
        case AssignOp::AndAssign:
            return BinaryOp::BitAnd;
        case AssignOp::OrAssign:
            return BinaryOp::BitOr;
        case AssignOp::XorAssign:
            return BinaryOp::BitXor;
    }
    std::abort(); // 前提条件の違反（AssignOp::Assign を渡した）
}

} // namespace kirsch::ast
