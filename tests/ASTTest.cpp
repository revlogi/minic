#include <type_traits>

#include "minic/frontend/AST.hpp"

namespace {
using namespace minic;
using P = ParsedAst;
using R = ResolvedAst;
using T = TypedAst;

static_assert(std::is_same_v<decltype(P::LVal::name), Name>);
static_assert(std::is_same_v<decltype(P::Call::name), Name>);
static_assert(std::is_same_v<decltype(R::LVal::name), Binding<VarId>>);
static_assert(std::is_same_v<decltype(T::LVal::name), Binding<VarId>>);
static_assert(std::is_same_v<decltype(R::Call::name), Binding<FuncId>>);
static_assert(std::is_same_v<decltype(T::Call::name), Binding<FuncId>>);
static_assert(std::is_same_v<decltype(R::FuncDef::name), Binding<FuncId>>);
static_assert(!std::is_convertible_v<VarId, FuncId>);
static_assert(std::is_same_v<decltype(P::IntLit::value), std::string>);
static_assert(std::is_same_v<decltype(R::IntLit::value), std::string>);
static_assert(std::is_same_v<decltype(T::IntLit::value), std::int32_t>);
static_assert(std::is_same_v<decltype(P::Expr::type), std::monostate>);
static_assert(std::is_same_v<decltype(R::Expr::type), std::monostate>);
static_assert(std::is_same_v<decltype(T::Expr::type), Type>);

static_assert(std::is_same_v<decltype(R::ArrayParam::trailingDims), std::vector<R::Expr>>);
static_assert(std::is_same_v<decltype(T::ArrayParam::trailingDims), std::vector<std::int32_t>>);
static_assert(std::is_same_v<decltype(T::GlobalVar::value_type::dims), std::vector<std::int32_t>>);
static_assert(std::is_same_v<decltype(T::LVal::indices), std::vector<T::Expr>>);
static_assert(std::is_same_v<R::GlobalVar, R::VarDecl>);
static_assert(std::is_same_v<T::GlobalConst, T::ConstDecl>);
static_assert(std::is_same_v<T::ConstDecl, std::vector<T::Def<ConstValue>>>);
static_assert(std::is_same_v<T::GlobalVar, std::vector<T::Def<std::optional<ConstValue>>>>);
static_assert(std::is_same_v<T::VarDecl, std::vector<T::Def<std::optional<T::InitVal>>>>);
}  // namespace

int main() {
    // Instantiate the full recursive tree, not just its field aliases.
    T::Expr literal{{}, T::IntLit{42}, Type::intType()};
    T::FuncDef fn{{}, FuncType::Int, {}, {}, {}};
    fn.body.items.push_back({T::Stmt{{}, T::Return{std::move(literal)}}});
    TypedProgram program;
    program.emplace_back(std::move(fn));
}
