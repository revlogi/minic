#include "minic/frontend/TypeChecker.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace minic {
namespace {
using R = ResolvedAst;
using T = TypedAst;
using Int = std::int32_t;

// Keep the magnitude unsigned until a directly enclosing minus has been handled.
Int literal(const R::IntLit& lit, SourceLocation loc, bool negative = false) {
    std::string_view digits = lit.value;
    int base = 10;
    if (digits.substr(0, 2) == "0x" || digits.substr(0, 2) == "0X") {
        digits.remove_prefix(2);
        base = 16;
    } else if (digits.front() == '0') {
        base = 8;
    }
    std::uint32_t value;
    const auto end = digits.data() + digits.size();
    auto result = std::from_chars(digits.data(), end, value, base);
    constexpr std::uint32_t max = std::numeric_limits<Int>::max();
    if (result.ec != std::errc{} || result.ptr != end || value > max + negative)
        throw SemanticError(loc, "integer literal out of range");
    if (value > max) return std::numeric_limits<Int>::min();
    return static_cast<Int>(value);
}

struct SymbolInfo {
    Type type;
    std::optional<Int> constant;  // Only scalar constants are supported so far.
};

class TypeChecker {
public:
    TypedProgram run(const Resolution& resolution) {
        symbols.resize(resolution.symbols.size());
        TypedProgram program;
        for (const auto& item : resolution.program) program.push_back(checkTopLevel(item));
        return program;
    }

private:
    std::vector<std::optional<SymbolInfo>> symbols;
    FuncType returnType = FuncType::Void;

    const SymbolInfo& lookup(VarId id) const { return symbols.at(id.index).value(); }

    T::Expr requireInt(const R::Expr& expr) {
        auto result = checkExpr(expr);
        if (result.type != Type::intType())
            throw SemanticError(expr.loc, "expected int expression");
        return result;
    }

    T::Expr checkExpr(const R::Expr& expr) {
        return std::visit([&](const auto& node) { return checkExprNode(expr.loc, node); },
                          expr.node);
    }

    T::Expr checkExprNode(SourceLocation loc, const R::IntLit& lit) {
        return {loc, T::IntLit{literal(lit, loc)}, Type::intType()};
    }

    T::Expr checkExprNode(SourceLocation loc, const R::Unary& unary) {
        const auto& rhs = *unary.rhs;
        if (unary.op == UnaryOp::Neg) {
            if (auto lit = std::get_if<R::IntLit>(&rhs.node)) {
                auto value = literal(*lit, rhs.loc, true);
                if (value == std::numeric_limits<Int>::min())
                    return {loc, T::IntLit{value}, Type::intType()};
                return {loc,
                        T::Unary{unary.op, std::make_unique<T::Expr>(rhs.loc, T::IntLit{value},
                                                                     Type::intType())},
                        Type::intType()};
            }
        }
        return {loc, T::Unary{unary.op, std::make_unique<T::Expr>(requireInt(rhs))},
                Type::intType()};
    }

    T::Expr checkExprNode(SourceLocation loc, const R::Binary& binary) {
        T::Binary node{binary.op, std::make_unique<T::Expr>(requireInt(*binary.lhs)),
                       std::make_unique<T::Expr>(requireInt(*binary.rhs))};
        return {loc, std::move(node), Type::intType()};
    }

    std::pair<T::LVal, Type> checkLVal(const R::LVal& var) {
        auto type = lookup(var.name.id).type;
        T::LVal node{var.name, {}};
        for (const auto& index : var.indices) {
            auto element = subscript(type);
            if (!element) throw SemanticError(index.loc, "cannot index a scalar");
            node.indices.push_back(requireInt(index));
            type = std::move(*element);
        }
        return {std::move(node), std::move(type)};
    }

    T::Expr checkExprNode(SourceLocation loc, const R::LVal& var) {
        auto [node, type] = checkLVal(var);
        return {loc, std::move(node), std::move(type)};
    }

    T::Expr checkExprNode(SourceLocation loc, const R::Call& call) {
        const auto& symbol = symbols.at(call.name.id.index);
        // The resolver makes the current function visible even in its parameter dimensions.
        if (!symbol) throw SemanticError(loc, "function call in array dimension");
        const auto& fn = std::get<Type::Function>(symbol->type.node);
        if (call.args.size() != fn.params.size())
            throw SemanticError(
                loc, "expected " + std::to_string(fn.params.size()) +
                         (fn.params.size() == 1 ? " argument, got " : " arguments, got ") +
                         std::to_string(call.args.size()));
        T::Call node{call.name, {}};
        for (const auto& arg : call.args) {
            auto value = checkExpr(arg);
            if (decay(value.type) != fn.params[node.args.size()])
                throw SemanticError(arg.loc, "argument type mismatch");
            node.args.push_back(std::move(value));
        }
        return {loc, std::move(node), *fn.result};
    }

    // The initial constant subset is shared by dimensions and static initializers.
    Int constant(const R::Expr& expr) { return evaluate(requireInt(expr)); }

    Int evaluate(const T::Expr& expr) const {
        if (auto lit = std::get_if<T::IntLit>(&expr.node)) return lit->value;
        if (auto var = std::get_if<T::LVal>(&expr.node)) {
            if (auto n = lookup(var->name.id).constant) return *n;
        }
        if (auto unary = std::get_if<T::Unary>(&expr.node)) {
            auto n = evaluate(*unary->rhs);
            if (unary->op == UnaryOp::Pos) return n;
            if (unary->op == UnaryOp::Not) return !n;
            if (n == std::numeric_limits<Int>::min())
                throw SemanticError(expr.loc, "constant overflow");
            return -n;
        }
        if (std::holds_alternative<T::Binary>(expr.node))
            throw SemanticError(expr.loc, "binary constant expressions not yet supported");
        throw SemanticError(expr.loc, "expected constant integer");
    }

    std::vector<Int> dimensions(const std::vector<R::Expr>& dims) {
        std::vector<Int> result;
        for (const auto& dim : dims) {
            auto size = constant(dim);
            if (size <= 0) throw SemanticError(dim.loc, "array dimension must be positive");
            result.push_back(size);
        }
        return result;
    }

    static Type objectType(const std::vector<Int>& dims) {
        auto type = Type::intType();
        for (auto it = dims.rbegin(); it != dims.rend(); ++it)
            type = Type::array(*it, std::move(type));
        return type;
    }

    static const R::Expr& scalar(const R::InitVal& init, SourceLocation loc) {
        if (auto expr = std::get_if<R::Expr>(&init.node)) return *expr;
        throw SemanticError(loc, "expected scalar initializer");
    }

    T::TopLevel checkTopLevel(const R::TopLevel& item) {
        return std::visit([&](const auto& node) -> T::TopLevel { return checkTopLevelNode(node); },
                          item);
    }

    T::GlobalConst checkTopLevelNode(const R::GlobalConst& decl) { return checkDeclNode(decl); }

    T::ConstDecl checkDeclNode(const R::ConstDecl& decl) {
        T::ConstDecl result;
        for (const auto& def : decl) {
            if (!def.dims.empty())
                throw SemanticError(def.name.loc, "constant arrays not yet supported");
            auto n = constant(scalar(def.initializer, def.name.loc));
            symbols[def.name.id.index] = SymbolInfo{Type::intType(), n};
            result.push_back({def.name, {}, n});
        }
        return result;
    }

    T::GlobalVar checkTopLevelNode(const R::GlobalVar& decl) {
        T::GlobalVar result;
        for (const auto& def : decl) {
            auto dims = dimensions(def.dims);
            std::optional<ConstValue> init;
            if (def.initializer) {
                if (!dims.empty())
                    throw SemanticError(def.name.loc,
                                        "global array initializers not yet supported");
                init = constant(scalar(*def.initializer, def.name.loc));
            }
            symbols[def.name.id.index] = SymbolInfo{objectType(dims), {}};
            result.push_back({def.name, std::move(dims), std::move(init)});
        }
        return result;
    }

    T::InitVal localInit(const R::InitVal& init, const std::vector<Int>& dims, SourceLocation loc) {
        if (dims.empty()) return {requireInt(scalar(init, loc))};
        if (dims.size() != 1)
            throw SemanticError(loc, "multidimensional initializers not yet supported");
        auto list = std::get_if<std::vector<R::InitVal>>(&init.node);
        if (!list) throw SemanticError(loc, "expected array initializer list");
        if (list->size() > static_cast<std::size_t>(dims.front()))
            throw SemanticError(loc, "too many array initializers");
        std::vector<T::InitVal> items;
        for (const auto& item : *list) items.push_back({requireInt(scalar(item, loc))});
        return {std::move(items)};
    }

    T::Decl checkDecl(const R::Decl& decl) {
        return std::visit([&](const auto& node) -> T::Decl { return checkDeclNode(node); }, decl);
    }

    T::VarDecl checkDeclNode(const R::VarDecl& decl) {
        T::VarDecl result;
        for (const auto& def : decl) {
            auto dims = dimensions(def.dims);
            std::optional<T::InitVal> init;
            if (def.initializer) init = localInit(*def.initializer, dims, def.name.loc);
            symbols[def.name.id.index] = SymbolInfo{objectType(dims), {}};
            result.push_back({def.name, std::move(dims), std::move(init)});
        }
        return result;
    }

    T::FuncDef checkTopLevelNode(const R::FuncDef& fn) {
        std::vector<T::Param> params;
        std::vector<Type> types;
        for (const auto& param : fn.params) {
            auto [node, type] = checkParam(param);
            params.push_back(std::move(node));
            types.push_back(std::move(type));
        }
        returnType = fn.retType;
        auto result = returnType == FuncType::Int ? Type::intType() : Type::voidType();
        symbols[fn.name.id.index] = SymbolInfo{Type::function(std::move(types), result), {}};
        return {fn.loc, fn.retType, fn.name, std::move(params), checkBlock(fn.body, false)};
    }

    std::pair<T::Param, Type> checkParam(const R::Param& param) {
        return std::visit([&](const auto& node) { return checkParamNode(node); }, param);
    }

    std::pair<T::Param, Type> checkParamNode(const R::ScalarParam& param) {
        auto type = Type::intType();
        symbols[param.name.id.index] = SymbolInfo{type, {}};
        return {T::ScalarParam{param.name}, std::move(type)};
    }
    std::pair<T::Param, Type> checkParamNode(const R::ArrayParam& param) {
        auto dims = dimensions(param.trailingDims);
        auto type = Type::pointer(objectType(dims));
        symbols[param.name.id.index] = SymbolInfo{type, {}};
        return {T::ArrayParam{param.name, std::move(dims)}, std::move(type)};
    }

    T::Block checkBlock(const R::Block& block, bool inLoop) {
        T::Block result;
        for (const auto& item : block.items) result.items.push_back(checkBlockItem(item, inLoop));
        return result;
    }

    T::BlockItem checkBlockItem(const R::BlockItem& item, bool inLoop) {
        return std::visit([&](const auto& node) { return checkBlockItemNode(node, inLoop); },
                          item.node);
    }

    T::BlockItem checkBlockItemNode(const R::Decl& decl, bool) { return {checkDecl(decl)}; }
    T::BlockItem checkBlockItemNode(const R::Stmt& stmt, bool inLoop) {
        return {checkStmt(stmt, inLoop)};
    }

    T::Stmt checkStmt(const R::Stmt& stmt, bool inLoop) {
        auto node = std::visit(
            [&](const auto& s) -> T::StmtKind { return checkStmtNode(stmt.loc, s, inLoop); },
            stmt.node);
        return {stmt.loc, std::move(node)};
    }

    T::Block checkStmtNode(SourceLocation, const R::Block& block, bool inLoop) {
        return checkBlock(block, inLoop);
    }
    T::Assign checkStmtNode(SourceLocation loc, const R::Assign& s, bool) {
        auto [target, type] = checkLVal(s.target);
        if (lookup(target.name.id).constant) throw SemanticError(loc, "cannot assign to constant");
        if (type != Type::intType()) throw SemanticError(loc, "expected scalar assignment target");
        return {std::move(target), requireInt(s.value)};
    }
    T::ExprStmt checkStmtNode(SourceLocation, const R::ExprStmt& s, bool) {
        if (!s.expr) return {};
        return {checkExpr(*s.expr)};
    }
    T::If checkStmtNode(SourceLocation, const R::If& s, bool inLoop) {
        return {
            requireInt(s.condition), std::make_unique<T::Stmt>(checkStmt(*s.thenBranch, inLoop)),
            s.elseBranch ? std::make_unique<T::Stmt>(checkStmt(*s.elseBranch, inLoop)) : nullptr};
    }
    T::While checkStmtNode(SourceLocation, const R::While& s, bool) {
        return {requireInt(s.condition), std::make_unique<T::Stmt>(checkStmt(*s.body, true))};
    }
    Break checkStmtNode(SourceLocation loc, Break s, bool inLoop) {
        if (!inLoop) throw SemanticError(loc, "break outside loop");
        return s;
    }
    Continue checkStmtNode(SourceLocation loc, Continue s, bool inLoop) {
        if (!inLoop) throw SemanticError(loc, "continue outside loop");
        return s;
    }
    T::Return checkStmtNode(SourceLocation loc, const R::Return& s, bool) {
        if (returnType == FuncType::Void && s.value)
            throw SemanticError(loc, "void function cannot return a value");
        if (returnType == FuncType::Int && !s.value)
            throw SemanticError(loc, "int function must return a value");
        if (!s.value) return {};
        return {requireInt(*s.value)};
    }
};
}  // namespace

TypedProgram typeCheck(const Resolution& resolution) { return TypeChecker{}.run(resolution); }
}  // namespace minic
