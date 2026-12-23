#pragma once

#include "minic/frontend/Resolver.hpp"

namespace minic {

// Build a new tree, retaining the bindings assigned by resolve().
[[nodiscard]] TypedProgram typeCheck(const Resolution& resolution);

}  // namespace minic
