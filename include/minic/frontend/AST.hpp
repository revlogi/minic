#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "minic/frontend/SourceLocation.hpp"
#include "minic/frontend/Symbol.hpp"

namespace minic {

enum class UnaryOp { Pos, Neg, Not };
enum class BinaryOp { Add, Sub, Mul, Div, Mod, Gt, Lt, Gte, Lte, Eq, Ne, And, Or };
enum class FuncType { Int, Void };
struct IntLit {
    std::string value;  // Preserve original spelling until semantic analysis.
};
struct Break {};
struct Continue {};

// All recursive edges stay in the same phase, including dimensions and initializers.
template <typename Identifier>
struct Ast {
    struct Expr;
    struct LVal {
        Identifier name;
        std::vector<Expr> indices;
    };
    struct Call {
        Identifier name;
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
    };
    struct InitVal {
        std::variant<Expr, std::vector<InitVal>> node;
    };
    template <typename Initializer>
    struct Def {
        Identifier name;
        std::vector<Expr> dims;
        Initializer initializer;
    };
    using ConstDecl = std::vector<Def<InitVal>>;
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
        Identifier name;
    };
    struct ArrayParam {
        Identifier name;
        std::vector<Expr> trailingDims;  // First [] is implicit.
    };
    using Param = std::variant<ScalarParam, ArrayParam>;
    struct FuncDef {
        SourceLocation loc;
        FuncType retType;
        Identifier name;
        std::vector<Param> params;
        Block body;
    };
    using TopLevel = std::variant<Decl, FuncDef>;
    using Program = std::vector<TopLevel>;
};

using ParsedAst = Ast<Name>;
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

using ResolvedAst = Ast<Binding>;
using ResolvedExpr = ResolvedAst::Expr;
using ResolvedStmt = ResolvedAst::Stmt;
using ResolvedProgram = ResolvedAst::Program;

std::string dumpAst(const Expr& expr);
std::string dumpAst(const Program& program);

}  // namespace minic
