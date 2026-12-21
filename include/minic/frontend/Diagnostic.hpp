#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include "minic/frontend/SourceLocation.hpp"

namespace minic {

class SourceError : public std::runtime_error {
public:
    SourceError(SourceLocation loc, const std::string& message)
        : std::runtime_error(message), loc(loc) {}
    SourceLocation loc;
};

std::string formatDiagnostic(std::string_view path, std::string_view source, SourceLocation loc,
                             std::string_view message);

}  // namespace minic
