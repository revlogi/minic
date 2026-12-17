#include "minic/frontend/Lexer.hpp"

namespace minic {
namespace {
using K = TokenKind;

struct FixedToken {
    std::string_view spelling;
    K kind;
    std::string_view name;
};

constexpr FixedToken keywords[] = {
    {"const", K::KwConst, "KwConst"},    {"int", K::KwInt, "KwInt"},
    {"void", K::KwVoid, "KwVoid"},       {"if", K::KwIf, "KwIf"},
    {"else", K::KwElse, "KwElse"},       {"while", K::KwWhile, "KwWhile"},
    {"break", K::KwBreak, "KwBreak"},    {"continue", K::KwContinue, "KwContinue"},
    {"return", K::KwReturn, "KwReturn"},
};

// First match wins: put the two-character operators before their prefixes.
constexpr FixedToken punctuation[] = {
    {"==", K::Equal, "Equal"},
    {"!=", K::NotEqual, "NotEqual"},
    {"<=", K::LessEqual, "LessEqual"},
    {">=", K::GreaterEqual, "GreaterEqual"},
    {"&&", K::AndAnd, "AndAnd"},
    {"||", K::OrOr, "OrOr"},
    {"+", K::Plus, "Plus"},
    {"-", K::Minus, "Minus"},
    {"*", K::Star, "Star"},
    {"/", K::Slash, "Slash"},
    {"%", K::Percent, "Percent"},
    {"!", K::Bang, "Bang"},
    {"=", K::Assign, "Assign"},
    {"<", K::Less, "Less"},
    {">", K::Greater, "Greater"},
    {"(", K::LParen, "LParen"},
    {")", K::RParen, "RParen"},
    {"{", K::LBrace, "LBrace"},
    {"}", K::RBrace, "RBrace"},
    {"[", K::LBracket, "LBracket"},
    {"]", K::RBracket, "RBracket"},
    {",", K::Comma, "Comma"},
    {";", K::Semicolon, "Semicolon"},
};

bool digit(char c) { return c >= '0' && c <= '9'; }
bool hexDigit(char c) { return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool nameStart(char c) { return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

class Lexer {
public:
    explicit Lexer(std::string_view source) : source_(source) {}

    Token next() {
        skipTrivia();
        auto start = pos_;
        if (done()) return {K::Eof, "", start};
        K kind = scan();
        return {kind, std::string(source_.substr(start.offset, pos_.offset - start.offset)), start};
    }

private:
    std::string_view source_;
    SourceLocation pos_;

    bool done() const { return pos_.offset == source_.size(); }
    char peek() const { return done() ? '\0' : source_[pos_.offset]; }
    bool starts(std::string_view text) const {
        return source_.substr(pos_.offset, text.size()) == text;
    }

    void advance() {
        char c = source_[pos_.offset++];
        if (c == '\r' && peek() == '\n') ++pos_.offset;
        if (c == '\r' || c == '\n') {
            ++pos_.line;
            pos_.column = 1;
        } else {
            ++pos_.column;
        }
    }

    void skipTrivia() {
        while (!done()) {
            if (starts("//")) {
                while (!done() && peek() != '\n' && peek() != '\r') advance();
            } else if (starts("/*")) {
                auto start = pos_;
                advance();
                advance();
                while (!starts("*/")) {
                    if (done()) throw LexError(start, "unterminated block comment");
                    advance();
                }
                advance();
                advance();
            } else if (std::string_view(" \t\r\n\v\f").find(peek()) != std::string_view::npos) {
                advance();
            } else {
                return;
            }
        }
    }

    // Validate spelling here. Integer width and signedness belong to later stages.
    void integer() {
        if (starts("0x") || starts("0X")) {
            advance();
            advance();
            if (!hexDigit(peek())) throw LexError(pos_, "expected hexadecimal digit after 0x");
            while (hexDigit(peek())) advance();
        } else {
            bool octal = peek() == '0';
            while (digit(peek())) {
                if (octal && peek() > '7') throw LexError(pos_, "invalid octal digit");
                advance();
            }
        }
        if (nameStart(peek())) throw LexError(pos_, "invalid suffix on integer literal");
    }

    K scan() {
        if (nameStart(peek())) {
            auto start = pos_.offset;
            while (nameStart(peek()) || digit(peek())) advance();
            auto name = source_.substr(start, pos_.offset - start);
            for (auto keyword : keywords) {
                if (name == keyword.spelling) return keyword.kind;
            }
            return K::Identifier;
        }
        if (digit(peek())) {
            integer();
            return K::Integer;
        }
        for (auto op : punctuation) {
            if (starts(op.spelling)) {
                pos_.offset += op.spelling.size();
                pos_.column += op.spelling.size();
                return op.kind;
            }
        }
        throw LexError(pos_, "unexpected character");
    }
};
}  // namespace

std::string_view tokenName(TokenKind kind) {
    if (kind == K::Eof) return "Eof";
    if (kind == K::Identifier) return "Identifier";
    if (kind == K::Integer) return "Integer";
    for (auto token : keywords) {
        if (token.kind == kind) return token.name;
    }
    for (auto token : punctuation) {
        if (token.kind == kind) return token.name;
    }
    throw std::logic_error("unknown token kind");
}

std::vector<Token> tokenize(std::string_view source) {
    Lexer lexer(source);
    std::vector<Token> tokens;
    do {
        tokens.push_back(lexer.next());
    } while (tokens.back().kind != K::Eof);
    return tokens;
}
}  // namespace minic
