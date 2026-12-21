#pragma once

#include <cstddef>
#include <vector>

#include "minic/frontend/AST.hpp"
#include "minic/frontend/Diagnostic.hpp"

namespace minic {

class SemanticError : public SourceError {
public:
    using SourceError::SourceError;
};

using SymbolId = std::size_t;
enum class SymbolKind {
    Variable,
    Function,
};
struct Binding {
    SourceLocation loc;  // Location of this occurrence.
    SymbolId id;         // Index of its declaration in SemanticInfo::symbols.
};

using ResolvedAst = Ast<Binding>;
using ResolvedExpr = ResolvedAst::Expr;
using ResolvedStmt = ResolvedAst::Stmt;
using ResolvedProgram = ResolvedAst::Program;

struct SemanticInfo {
    ResolvedProgram program;
    std::vector<Name> symbols;
    std::vector<Binding> occurrences;  // For --dump-symbols only.
};

// Resolve names in source order. No type checking or constant evaluation.
[[nodiscard]] SemanticInfo analyze(const Program& program);
std::string dumpSymbols(const SemanticInfo& info);

}  // namespace minic
