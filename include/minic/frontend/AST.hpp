#pragma once

#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "minic/frontend/Token.hpp"

namespace minic {

// Like docs/AST.hs, but keep the original tokens for spelling and source locations.
struct Expr;
struct IntLit {
    Token value;
};
struct LVal {
    Token name;
    std::vector<Expr> indices;
};
struct Call {
    Token name;
    std::vector<Expr> args;
};
struct Unary {
    Token op;
    std::unique_ptr<Expr> rhs;
};
struct Binary {
    Token op;
    std::unique_ptr<Expr> lhs, rhs;
};
struct Expr {
    std::variant<IntLit, LVal, Call, Unary, Binary> node;
};

struct InitVal {
    std::variant<Expr, std::vector<InitVal>> node;
};

template <typename Initializer>
struct Def {
    Token name;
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
struct Stmt {
    std::variant<Assign, ExprStmt, Block, If, While, Break, Continue, Return> node;
};
struct BlockItem {
    std::variant<Decl, Stmt> node;
};

struct ScalarParam {
    Token name;
};
struct ArrayParam {
    Token name;
    std::vector<Expr> trailingDims;
};  // First [] is implicit.
using Param = std::variant<ScalarParam, ArrayParam>;
struct FuncDef {
    Token retType;
    Token name;
    std::vector<Param> params;
    Block body;
};
using TopLevel = std::variant<Decl, FuncDef>;
using Program = std::vector<TopLevel>;

std::string dumpAst(const Expr& expr);
std::string dumpAst(const Program& program);

}  // namespace minic
