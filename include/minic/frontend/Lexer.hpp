#pragma once

#include <stdexcept>
#include <string_view>
#include <vector>

#include "minic/frontend/Token.hpp"

namespace minic {

class LexError : public std::runtime_error {
public:
    LexError(SourceLocation loc, const std::string& message)
        : std::runtime_error(message), loc(loc) {}
    SourceLocation loc;
};

// Integer SysY. The last token is always Eof, even for empty input.
[[nodiscard]] std::vector<Token> tokenize(std::string_view source);

}  // namespace minic
