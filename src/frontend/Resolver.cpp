#include "minic/frontend/Resolver.hpp"

#include <algorithm>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>

namespace minic {
namespace {
using R = ResolvedAst;

class Resolver {
public:
    Resolution run(const Program& program) {
        for (const auto& item : program) result.program.push_back(resolveTopLevel(item));
        return std::move(result);
    }

private:
    struct Entry {
        SymbolId id;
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

    template <typename Id>
    Binding<Id> bind(const Name& name, Id id) {
        result.occurrences.push_back({name.loc, id.index});
        return {name.loc, id};
    }

    template <typename Id>
    Binding<Id> declare(const Name& name) {
        Id id{result.symbols.size()};
        if (!scopes.back().emplace(name.text, Entry{id, false}).second)
            throw SemanticError(name.loc, "redeclaration of '" + name.text + "'");
        result.symbols.push_back(name);
        return bind(name, id);
    }

    void define(const Name& name) { scopes.back().at(name.text).defined = true; }

    template <typename Id>
    Binding<Id> lookup(const Name& name) {
        for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
            auto it = scope->find(name.text);
            if (it == scope->end()) continue;
            const auto* id = std::get_if<Id>(&it->second.id);
            if (!id) continue;
            if (!it->second.defined)
                throw SemanticError(name.loc,
                                    "cannot read '" + name.text + "' in its own initializer");
            return bind(name, *id);
        }
        throw SemanticError(name.loc,
                            "undefined " + std::string(Id::kindName) + " '" + name.text + "'");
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
            auto binding = declare<VarId>(def.name);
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
            auto binding = declare<VarId>(def.name);
            std::optional<R::InitVal> init;
            if (def.initializer) init = resolveInit(*def.initializer);
            define(def.name);
            defs.push_back({binding, std::move(dims), std::move(init)});
        }
        return defs;
    }

    R::InitVal resolveInit(const InitVal& init) {
        auto node = std::visit(
            [&](const auto& value) -> R::InitKind { return resolveInitNode(value); }, init.node);
        return {init.loc, std::move(node)};
    }

    R::Expr resolveInitNode(const Expr& expr) { return resolveExpr(expr); }
    std::vector<R::InitVal> resolveInitNode(const std::vector<InitVal>& list) {
        std::vector<R::InitVal> children;
        for (const auto& child : list) children.push_back(resolveInit(child));
        return children;
    }

    R::FuncDef resolveFunction(const FuncDef& fn) {
        auto binding = declare<FuncId>(fn.name);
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
        auto binding = declare<VarId>(param.name);
        define(param.name);
        return R::ScalarParam{binding};
    }
    R::Param resolveParamNode(const ArrayParam& param) {
        auto dims = resolveExprs(param.trailingDims);
        auto binding = declare<VarId>(param.name);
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
        return {lookup<VarId>(var.name), resolveExprs(var.indices)};
    }
    R::IntLit resolveExprNode(const IntLit& lit) { return {lit.value}; }
    R::LVal resolveExprNode(const LVal& var) { return resolveLVal(var); }
    R::Call resolveExprNode(const Call& call) {
        return {lookup<FuncId>(call.name), resolveExprs(call.args)};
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
    for (std::size_t id = 0; id < info.symbols.size(); ++id) {
        const auto& name = info.symbols[id];
        out << '#' << id << ' ' << name.text << " @ " << name.loc.line << ':' << name.loc.column
            << '\n';
    }
    auto occurrences = info.occurrences;
    std::stable_sort(occurrences.begin(), occurrences.end(),
                     [](Occurrence a, Occurrence b) { return a.loc.offset < b.loc.offset; });
    for (auto [loc, id] : occurrences)
        out << '@' << loc.offset << " -> #" << id << ' ' << info.symbols[id].text << '\n';
    return out.str();
}
}  // namespace minic
