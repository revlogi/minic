#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "minic/frontend/SourceLocation.hpp"
#include "minic/frontend/Symbol.hpp"
#include "minic/frontend/Type.hpp"

namespace minic {

enum class UnaryOp { Pos, Neg, Not };
enum class BinaryOp { Add, Sub, Mul, Div, Mod, Gt, Lt, Gte, Lte, Eq, Ne, And, Or };
enum class FuncType { Int, Void };
enum class Pass { Parsed, Resolved, Typed };
struct Break {};
struct Continue {};

template <Pass P>
struct Ast {
    struct Expr;
    struct InitVal;

    // Trees That Grow: only these five fields vary by pass (see docs/AST.hs).
    template <typename Id>
    using Identifier = std::conditional_t<P == Pass::Parsed, Name, Binding<Id>>;
    using Literal = std::conditional_t<P == Pass::Typed, std::int32_t, std::string>;
    using ExprType = std::conditional_t<P == Pass::Typed, Type, std::monostate>;
    using Dim = std::conditional_t<P == Pass::Typed, std::int32_t, Expr>;
    using ConstInit = std::conditional_t<P == Pass::Typed, ConstValue, InitVal>;

    struct IntLit {
        Literal value;
    };
    struct LVal {
        Identifier<VarId> name;
        std::vector<Expr> indices;
    };
    struct Call {
        Identifier<FuncId> name;
        std::vector<Expr> args;
    };
    struct Unary {
        UnaryOp op;
        std::unique_ptr<Expr> rhs;
    };
    struct Binary {
        BinaryOp op;
        std::unique_ptr<Expr> lhs, rhs;
    };
    using ExprKind = std::variant<IntLit, LVal, Call, Unary, Binary>;
    struct Expr {
        SourceLocation loc;
        ExprKind node;
        ExprType type;

        // Only the untyped passes can omit the annotation: Type has no default.
        Expr(SourceLocation loc, ExprKind node, ExprType type = {})
            : loc(loc), node(std::move(node)), type(std::move(type)) {}
    };
    using InitKind = std::variant<Expr, std::vector<InitVal>>;
    struct InitVal {
        SourceLocation loc;  // Opening brace or first token of the expression.
        InitKind node;
    };
    template <typename Initializer>
    struct Def {
        Identifier<VarId> name;
        std::vector<Dim> dims;
        Initializer initializer;
    };
    using ConstDecl = std::vector<Def<ConstInit>>;
    using VarDecl = std::vector<Def<std::optional<InitVal>>>;
    using Decl = std::variant<ConstDecl, VarDecl>;

    struct Stmt;
    struct BlockItem;
    struct Block {
        std::vector<BlockItem> items;
    };
    struct Assign {
        LVal target;
        Expr value;
    };
    struct ExprStmt {
        std::optional<Expr> expr;
    };
    struct If {
        Expr condition;
        std::unique_ptr<Stmt> thenBranch, elseBranch;
    };
    struct While {
        Expr condition;
        std::unique_ptr<Stmt> body;
    };
    struct Return {
        std::optional<Expr> value;
    };
    using StmtKind = std::variant<Assign, ExprStmt, Block, If, While, Break, Continue, Return>;
    struct Stmt {
        SourceLocation loc;  // First token, except assignments point to '='.
        StmtKind node;
    };
    struct BlockItem {
        std::variant<Decl, Stmt> node;
    };
    struct ScalarParam {
        Identifier<VarId> name;
    };
    struct ArrayParam {
        Identifier<VarId> name;
        std::vector<Dim> trailingDims;  // First [] is implicit.
    };
    using Param = std::variant<ScalarParam, ArrayParam>;
    struct FuncDef {
        SourceLocation loc;
        FuncType retType;
        Identifier<FuncId> name;
        std::vector<Param> params;
        Block body;
    };
    using GlobalConst = ConstDecl;
    using GlobalVar = std::vector<Def<std::optional<ConstInit>>>;
    using TopLevel = std::variant<GlobalConst, GlobalVar, FuncDef>;
    using Program = std::vector<TopLevel>;
};

using ParsedAst = Ast<Pass::Parsed>;
using IntLit = ParsedAst::IntLit;
using Expr = ParsedAst::Expr;
using LVal = ParsedAst::LVal;
using Call = ParsedAst::Call;
using Unary = ParsedAst::Unary;
using Binary = ParsedAst::Binary;
using InitVal = ParsedAst::InitVal;
template <typename T>
using Def = ParsedAst::Def<T>;
using ConstDecl = ParsedAst::ConstDecl;
using VarDecl = ParsedAst::VarDecl;
using Decl = ParsedAst::Decl;
using Stmt = ParsedAst::Stmt;
using BlockItem = ParsedAst::BlockItem;
using Block = ParsedAst::Block;
using Assign = ParsedAst::Assign;
using ExprStmt = ParsedAst::ExprStmt;
using If = ParsedAst::If;
using While = ParsedAst::While;
using Return = ParsedAst::Return;
using ScalarParam = ParsedAst::ScalarParam;
using ArrayParam = ParsedAst::ArrayParam;
using Param = ParsedAst::Param;
using FuncDef = ParsedAst::FuncDef;
using TopLevel = ParsedAst::TopLevel;
using Program = ParsedAst::Program;

using ResolvedAst = Ast<Pass::Resolved>;
using ResolvedExpr = ResolvedAst::Expr;
using ResolvedStmt = ResolvedAst::Stmt;
using ResolvedProgram = ResolvedAst::Program;

using TypedAst = Ast<Pass::Typed>;
using TypedExpr = TypedAst::Expr;
using TypedStmt = TypedAst::Stmt;
using TypedProgram = TypedAst::Program;

std::string dumpAst(const Expr& expr);
std::string dumpAst(const Program& program);
std::string dumpAst(const TypedExpr& expr);
std::string dumpAst(const TypedProgram& program);

}  // namespace minic
