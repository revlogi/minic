#pragma once

#include <cstddef>
#include <string>

#include "minic/frontend/SourceLocation.hpp"

namespace minic {

struct Name {
    SourceLocation loc;
    std::string text;
};

using SymbolId = std::size_t;
enum class SymbolKind { Variable, Function };

struct Binding {
    SourceLocation loc;  // Location of this occurrence.
    SymbolId id;         // Index of its declaration in the symbol table.
};

}  // namespace minic
