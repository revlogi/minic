#pragma once

#include <string>
#include <string_view>

#include "minic/frontend/SourceLocation.hpp"

namespace minic {

enum class TokenKind {
    Eof,
    Identifier,
    Integer,
    KwConst,
    KwInt,
    KwVoid,
    KwIf,
    KwElse,
    KwWhile,
    KwBreak,
    KwContinue,
    KwReturn,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Bang,
    Assign,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    AndAnd,
    OrOr,
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Semicolon,
};

struct Token {
    TokenKind kind;
    std::string lexeme;  // Owned: tokens can outlive the source buffer.
    SourceLocation loc;
};

std::string_view tokenName(TokenKind kind);

}  // namespace minic
