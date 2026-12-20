#pragma once

#include <stdexcept>

#include "minic/frontend/AST.hpp"
#include "minic/frontend/Token.hpp"

namespace minic {

class ParseError : public std::runtime_error {
public:
    ParseError(SourceLocation loc, const std::string& message)
        : std::runtime_error(message), loc(loc) {}
    SourceLocation loc;
};

// Both entry points consume a complete token stream from tokenize(), including Eof.
[[nodiscard]] Program parse(const std::vector<Token>& tokens);
[[nodiscard]] Expr parseExpression(const std::vector<Token>& tokens);

}  // namespace minic
