#include "minic/frontend/Resolver.hpp"

#include <algorithm>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace minic {
namespace {
using R = ResolvedAst;

constexpr std::string_view symbolKindName(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::Variable:
            return "variable";
        case SymbolKind::Function:
            return "function";
    }
    return "unknown";
}

class Resolver {
public:
    Resolution run(const Program& program) {
        for (const auto& item : program) result.program.push_back(resolveTopLevel(item));
        return std::move(result);
    }

private:
    struct Entry {
        SymbolId id;
        SymbolKind kind;
        bool defined;
    };
    using Scope = std::unordered_map<std::string, Entry>;
    std::vector<Scope> scopes{1};  // Global scope, then one scope per nested block.
    Resolution result;

    template <typename F>
    auto withScope(F body) {
        scopes.emplace_back();
        struct Guard {
            std::vector<Scope>& scopes;
            ~Guard() { scopes.pop_back(); }
        } guard{scopes};

        return body();
    }

    Binding declare(const Name& name, SymbolKind kind) {
        SymbolId id = result.symbols.size();
        if (!scopes.back().emplace(name.text, Entry{id, kind, false}).second)
            throw SemanticError(name.loc, "redeclaration of '" + name.text + "'");
        result.symbols.push_back(name);
        result.occurrences.push_back({name.loc, id});
        return {name.loc, id};
    }

    void define(const Name& name) { scopes.back().at(name.text).defined = true; }

    Binding lookup(const Name& name, SymbolKind kind) {
        for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
            auto it = scope->find(name.text);
            if (it == scope->end()) continue;
            if (it->second.kind != kind) continue;
            if (!it->second.defined)
                throw SemanticError(name.loc,
                                    "cannot read '" + name.text + "' in its own initializer");
            Binding binding{name.loc, it->second.id};
            result.occurrences.push_back(binding);
            return binding;
        }
        throw SemanticError(
            name.loc, "undefined " + std::string(symbolKindName(kind)) + " '" + name.text + "'");
    }

    R::TopLevel resolveTopLevel(const TopLevel& item) {
        return std::visit([&](const auto& node) { return resolveTopLevelNode(node); }, item);
    }

    R::TopLevel resolveTopLevelNode(const ConstDecl& decl) { return resolveDeclNode(decl); }
    R::TopLevel resolveTopLevelNode(const VarDecl& decl) { return resolveDeclNode(decl); }
    R::TopLevel resolveTopLevelNode(const FuncDef& fn) { return resolveFunction(fn); }

    R::Decl resolveDecl(const Decl& decl) {
        return std::visit([&](const auto& node) -> R::Decl { return resolveDeclNode(node); }, decl);
    }

    R::ConstDecl resolveDeclNode(const ConstDecl& decl) {
        R::ConstDecl defs;
        for (const auto& def : decl) {
            auto dims = resolveExprs(def.dims);
            auto binding = declare(def.name, SymbolKind::Variable);
            auto init = resolveInit(def.initializer);
            define(def.name);
            defs.push_back({binding, std::move(dims), std::move(init)});
        }
        return defs;
    }
    R::VarDecl resolveDeclNode(const VarDecl& decl) {
        R::VarDecl defs;
        for (const auto& def : decl) {
            auto dims = resolveExprs(def.dims);
            auto binding = declare(def.name, SymbolKind::Variable);
            std::optional<R::InitVal> init;
            if (def.initializer) init = resolveInit(*def.initializer);
            define(def.name);
            defs.push_back({binding, std::move(dims), std::move(init)});
        }
        return defs;
    }

    R::InitVal resolveInit(const InitVal& init) {
        return std::visit([&](const auto& node) { return resolveInitNode(node); }, init.node);
    }

    R::InitVal resolveInitNode(const Expr& expr) { return {resolveExpr(expr)}; }
    R::InitVal resolveInitNode(const std::vector<InitVal>& list) {
        std::vector<R::InitVal> children;
        for (const auto& child : list) children.push_back(resolveInit(child));
        return {std::move(children)};
    }

    R::FuncDef resolveFunction(const FuncDef& fn) {
        auto binding = declare(fn.name, SymbolKind::Function);
        define(fn.name);  // A function can call itself.

        // Parameters and the outer body share this scope.
        return withScope([&] {
            auto params = resolveParams(fn.params);
            auto body = resolveBlock(fn.body);
            return R::FuncDef{fn.loc, fn.retType, binding, std::move(params), std::move(body)};
        });
    }

    std::vector<R::Param> resolveParams(const std::vector<Param>& parameters) {
        std::vector<R::Param> params;
        for (const auto& param : parameters) params.push_back(resolveParam(param));
        return params;
    }

    R::Param resolveParam(const Param& param) {
        return std::visit([&](const auto& node) { return resolveParamNode(node); }, param);
    }

    R::Param resolveParamNode(const ScalarParam& param) {
        auto binding = declare(param.name, SymbolKind ::Variable);
        define(param.name);
        return R::ScalarParam{binding};
    }
    R::Param resolveParamNode(const ArrayParam& param) {
        auto dims = resolveExprs(param.trailingDims);
        auto binding = declare(param.name, SymbolKind::Variable);
        define(param.name);
        return R::ArrayParam{binding, std::move(dims)};
    }

    R::Block resolveBlock(const Block& block) {
        R::Block body;
        for (const auto& item : block.items) body.items.push_back(resolveBlockItem(item));
        return body;
    }

    R::BlockItem resolveBlockItem(const BlockItem& item) {
        return std::visit([&](const auto& node) { return resolveBlockItemNode(node); }, item.node);
    }

    R::BlockItem resolveBlockItemNode(const Decl& decl) { return {resolveDecl(decl)}; }
    R::BlockItem resolveBlockItemNode(const Stmt& stmt) { return {resolveStmt(stmt)}; }

    R::Stmt resolveStmt(const Stmt& stmt) {
        auto node =
            std::visit([&](const auto& s) -> R::StmtKind { return resolveStmtNode(s); }, stmt.node);
        return {stmt.loc, std::move(node)};
    }

    R::Block resolveStmtNode(const Block& block) {
        return withScope([&] { return resolveBlock(block); });
    }
    R::Assign resolveStmtNode(const Assign& s) {
        return {resolveLVal(s.target), resolveExpr(s.value)};
    }
    R::ExprStmt resolveStmtNode(const ExprStmt& s) {
        if (!s.expr) return {};
        return {resolveExpr(*s.expr)};
    }
    R::If resolveStmtNode(const If& s) {
        return {resolveExpr(s.condition), std::make_unique<R::Stmt>(resolveStmt(*s.thenBranch)),
                s.elseBranch ? std::make_unique<R::Stmt>(resolveStmt(*s.elseBranch)) : nullptr};
    }
    R::While resolveStmtNode(const While& s) {
        return {resolveExpr(s.condition), std::make_unique<R::Stmt>(resolveStmt(*s.body))};
    }
    Break resolveStmtNode(Break s) { return s; }
    Continue resolveStmtNode(Continue s) { return s; }
    R::Return resolveStmtNode(const Return& s) {
        if (!s.value) return {};
        return {resolveExpr(*s.value)};
    }

    std::vector<R::Expr> resolveExprs(const std::vector<Expr>& exprs) {
        std::vector<R::Expr> resolved;
        for (const auto& expr : exprs) resolved.push_back(resolveExpr(expr));
        return resolved;
    }

    R::Expr resolveExpr(const Expr& expr) {
        auto node =
            std::visit([&](const auto& e) -> R::ExprKind { return resolveExprNode(e); }, expr.node);
        return {expr.loc, std::move(node)};
    }

    R::LVal resolveLVal(const LVal& var) {
        return {lookup(var.name, SymbolKind::Variable), resolveExprs(var.indices)};
    }
    R::IntLit resolveExprNode(const IntLit& lit) { return {lit.value}; }
    R::LVal resolveExprNode(const LVal& var) { return resolveLVal(var); }
    R::Call resolveExprNode(const Call& call) {
        return {lookup(call.name, SymbolKind::Function), resolveExprs(call.args)};
    }
    R::Unary resolveExprNode(const Unary& e) {
        return {e.op, std::make_unique<R::Expr>(resolveExpr(*e.rhs))};
    }
    R::Binary resolveExprNode(const Binary& e) {
        return {e.op, std::make_unique<R::Expr>(resolveExpr(*e.lhs)),
                std::make_unique<R::Expr>(resolveExpr(*e.rhs))};
    }
};
}  // namespace

Resolution resolve(const Program& program) { return Resolver{}.run(program); }

std::string dumpSymbols(const Resolution& info) {
    std::ostringstream out;
    for (SymbolId id = 0; id < info.symbols.size(); ++id) {
        const auto& name = info.symbols[id];
        out << '#' << id << ' ' << name.text << " @ " << name.loc.line << ':' << name.loc.column
            << '\n';
    }
    auto occurrences = info.occurrences;
    std::stable_sort(occurrences.begin(), occurrences.end(),
                     [](Binding a, Binding b) { return a.loc.offset < b.loc.offset; });
    for (auto [loc, id] : occurrences)
        out << '@' << loc.offset << " -> #" << id << ' ' << info.symbols[id].text << '\n';
    return out.str();
}
}  // namespace minic
