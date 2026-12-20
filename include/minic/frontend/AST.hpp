#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "minic/frontend/SourceLocation.hpp"

namespace minic {

// Names outside expressions carry their own source location.
struct Name {
    SourceLocation loc;
    std::string text;
};

enum class UnaryOp { Pos, Neg, Not };
enum class BinaryOp { Add, Sub, Mul, Div, Mod, Gt, Lt, Gte, Lte, Eq, Ne, And, Or };

struct Expr;
struct IntLit {
    std::string value;  // Preserve original spelling until semantic analysis.
};
struct LValExpr {
    std::string name;
    std::vector<Expr> indices;
};
struct LVal {
    Name name;
    std::vector<Expr> indices;
};
struct Call {
    std::string name;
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
using ExprKind = std::variant<IntLit, LValExpr, Call, Unary, Binary>;
struct Expr {
    SourceLocation loc;  // Literal, identifier (including calls), or operator.
    ExprKind node;
};

struct InitVal {
    std::variant<Expr, std::vector<InitVal>> node;
};

template <typename Initializer>
struct Def {
    Name name;
    std::vector<Expr> dims;
    Initializer initializer;
};

// All objects and parameters have base type int in this subset.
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
struct Break {};
struct Continue {};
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
    Name name;
};
struct ArrayParam {
    Name name;
    std::vector<Expr> trailingDims;
};  // First [] is implicit.
using Param = std::variant<ScalarParam, ArrayParam>;
enum class FuncType { Int, Void };
struct FuncDef {
    SourceLocation loc;  // Return type.
    FuncType retType;
    Name name;
    std::vector<Param> params;
    Block body;
};
using TopLevel = std::variant<Decl, FuncDef>;
using Program = std::vector<TopLevel>;

std::string dumpAst(const Expr& expr);
std::string dumpAst(const Program& program);

}  // namespace minic
