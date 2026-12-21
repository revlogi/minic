#pragma once

#include "minic/frontend/AST.hpp"
#include "minic/frontend/Diagnostic.hpp"
#include "minic/frontend/Token.hpp"

namespace minic {

class ParseError : public SourceError {
public:
    using SourceError::SourceError;
};

// Both entry points consume a complete token stream from tokenize(), including Eof.
[[nodiscard]] Program parse(const std::vector<Token>& tokens);
[[nodiscard]] Expr parseExpression(const std::vector<Token>& tokens);

}  // namespace minic
