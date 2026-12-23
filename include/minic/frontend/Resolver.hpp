#pragma once

#include <string>
#include <vector>

#include "minic/frontend/AST.hpp"
#include "minic/frontend/Diagnostic.hpp"
#include "minic/frontend/Symbol.hpp"

namespace minic {

class SemanticError : public SourceError {
public:
    using SourceError::SourceError;
};

struct Occurrence {
    SourceLocation loc;
    std::size_t index;
};

struct Resolution {
    ResolvedProgram program;
    std::vector<Name> symbols;
    std::vector<Occurrence> occurrences;  // For --dump-symbols only.
};

// Resolve names in source order. No type checking or constant evaluation.
[[nodiscard]] Resolution resolve(const Program& program);
std::string dumpSymbols(const Resolution& info);

}  // namespace minic
