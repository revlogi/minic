#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

#include "minic/frontend/Lexer.hpp"

namespace {
using K = minic::TokenKind;
using minic::SourceLocation;
using minic::tokenize;

void check(bool condition, std::string_view label) {
    if (!condition) throw std::runtime_error(std::string(label));
}

void expect(std::string_view text, std::initializer_list<K> kinds) {
    auto tokens = tokenize(text);
    check(tokens.size() == kinds.size() + 1, text);
    std::size_t i = 0;
    for (K kind : kinds) {
        const auto& token = tokens[i++];
        check(token.kind == kind && !minic::tokenName(kind).empty(), text);
        check(!token.lexeme.empty() &&
                  text.substr(token.loc.offset, token.lexeme.size()) == token.lexeme,
              text);
    }
    check(tokens.back().kind == K::Eof && tokens.back().loc.offset == text.size(), text);
}

void rejects(std::string_view text, SourceLocation expected) {
    try {
        (void)tokenize(text);
    } catch (const minic::LexError& error) {
        check(error.loc == expected, text);
        return;
    }
    throw std::runtime_error("unexpectedly accepted: " + std::string(text));
}
}  // namespace

int main() {
    try {
        expect("", {});
        expect("// no final newline", {});
        expect("const int void if else while break continue return",
               {K::KwConst, K::KwInt, K::KwVoid, K::KwIf, K::KwElse, K::KwWhile, K::KwBreak,
                K::KwContinue, K::KwReturn});
        expect("_a1 if2 int_ Main getint",
               {K::Identifier, K::Identifier, K::Identifier, K::Identifier, K::Identifier});
        expect("0 007 42 0x2a 0XFF -2147483648",
               {K::Integer, K::Integer, K::Integer, K::Integer, K::Integer, K::Minus, K::Integer});
        expect("+ - * / % ! = == != < <= > >= && || (){}[],;",
               {K::Plus,         K::Minus,    K::Star,     K::Slash,  K::Percent,   K::Bang,
                K::Assign,       K::Equal,    K::NotEqual, K::Less,   K::LessEqual, K::Greater,
                K::GreaterEqual, K::AndAnd,   K::OrOr,     K::LParen, K::RParen,    K::LBrace,
                K::RBrace,       K::LBracket, K::RBracket, K::Comma,  K::Semicolon});
        expect("a/**/b/2!=0&&x<=1",
               {K::Identifier, K::Identifier, K::Slash, K::Integer, K::NotEqual, K::Integer,
                K::AndAnd, K::Identifier, K::LessEqual, K::Integer});
        auto tokens = tokenize(std::string("//a\r\n/*b\nc*/ 0x2A"));
        check(tokens.front().lexeme == "0x2A", "literal spelling and lifetime");
        check(tokens.front().loc == SourceLocation{13, 3, 5}, "location after comments");
        rejects("08", {1, 1, 2});
        rejects("0x", {2, 1, 3});
        rejects("0x1G", {3, 1, 4});
        rejects("12abc", {2, 1, 3});
        rejects("\n  /*...", {3, 2, 3});
        rejects("&", {0, 1, 1});
        rejects("|", {0, 1, 1});
        rejects(std::string_view("x\0y", 3), {1, 1, 2});
    } catch (const std::exception& error) {
        std::cerr << "lexer test failed: " << error.what() << '\n';
        return 1;
    }
}
