#pragma once

#include <cstddef>
#include <string>
#include <variant>

#include "minic/frontend/SourceLocation.hpp"

namespace minic {

struct Name {
    SourceLocation loc;
    std::string text;
};

// Both kinds index the same declaration table, but are not interchangeable.
struct VarId {
    std::size_t index;
    static constexpr auto kindName = "variable";

    friend constexpr bool operator==(VarId a, VarId b) { return a.index == b.index; }
    friend constexpr bool operator!=(VarId a, VarId b) { return !(a == b); }
};

struct FuncId {
    std::size_t index;
    static constexpr auto kindName = "function";

    friend constexpr bool operator==(FuncId a, FuncId b) { return a.index == b.index; }
    friend constexpr bool operator!=(FuncId a, FuncId b) { return !(a == b); }
};

using SymbolId = std::variant<VarId, FuncId>;

template <typename Id>
struct Binding {
    SourceLocation loc;  // Location of this occurrence.
    Id id;
};

}  // namespace minic
