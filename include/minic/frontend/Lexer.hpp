#pragma once

#include <string_view>
#include <vector>

#include "minic/frontend/Diagnostic.hpp"
#include "minic/frontend/Token.hpp"

namespace minic {

class LexError : public SourceError {
public:
    using SourceError::SourceError;
};

// Integer SysY. The last token is always Eof, even for empty input.
[[nodiscard]] std::vector<Token> tokenize(std::string_view source);

}  // namespace minic
