#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace minic {

struct SourceLocation {
    std::size_t offset = 0;  // Byte offset in the original file.
    std::size_t line = 1;
    std::size_t column = 1;

    constexpr bool operator==(const SourceLocation& other) const noexcept {
        return offset == other.offset && line == other.line && column == other.column;
    }
    constexpr bool operator!=(const SourceLocation& other) const noexcept {
        return !(*this == other);
    }
};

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
