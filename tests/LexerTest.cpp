#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

#include "Cases.hpp"
#include "minic/frontend/Lexer.hpp"

namespace {
using namespace minic;

void checkCase(std::string_view text, std::string_view expected) {
    try {
        auto tokens = tokenize(text);
        if (tokens.empty() || tokens.back().kind != TokenKind::Eof ||
            !tokens.back().lexeme.empty() || tokens.back().loc.offset != text.size())
            throw std::runtime_error("missing or misplaced EOF");
        std::string result;
        for (const auto& token : tokens) {
            if (token.kind != TokenKind::Eof &&
                (token.lexeme.empty() ||
                 text.substr(token.loc.offset, token.lexeme.size()) != token.lexeme))
                throw SourceError(token.loc, "invalid lexeme: " + token.lexeme);
            if (!result.empty()) result += ' ';
            result += tokenName(token.kind);
        }
        if (result != expected) throw std::runtime_error(result);
    } catch (const LexError& error) {
        auto loc = error.loc;
        auto actual = "error " + std::to_string(loc.offset) + " " + tests::position(loc);
        if (actual != expected) throw SourceError(loc, actual + ": " + error.what());
    }
}

std::string describeToken(const Token& token) {
    return std::string(tokenName(token.kind)) + " '" + token.lexeme + "' at byte " +
           std::to_string(token.loc.offset) + " " + tests::position(token.loc);
}

// A token spans [offset, offset + lexeme.size()). Use independent expected spellings
// and starts: slicing the input at the lexer's own offsets alone misses shifted tokens.
void checkTokens(std::string source, std::initializer_list<Token> expected) {
    auto tokens = tokenize(source);
    if (tokens.size() != expected.size()) throw std::runtime_error("wrong token count: " + source);
    std::size_t i = 0;
    for (const auto& want : expected) {
        const auto& got = tokens[i++];
        if (got.kind != want.kind || got.lexeme != want.lexeme || got.loc != want.loc)
            throw std::runtime_error("token " + std::to_string(i) + " in " + source +
                                     ": expected " + describeToken(want) + ", got " +
                                     describeToken(got));
    }
}

void checkSpans() {
    using K = TokenKind;
    checkTokens("int int2=007+0Xf;", {{K::KwInt, "int", {0, 1, 1}},
                                      {K::Identifier, "int2", {4, 1, 5}},
                                      {K::Assign, "=", {8, 1, 9}},
                                      {K::Integer, "007", {9, 1, 10}},
                                      {K::Plus, "+", {12, 1, 13}},
                                      {K::Integer, "0Xf", {13, 1, 14}},
                                      {K::Semicolon, ";", {16, 1, 17}},
                                      {K::Eof, "", {17, 1, 18}}});
    checkTokens("\t_a/**/!=2//x\r\n\v\f_a\r", {{K::Identifier, "_a", {1, 1, 2}},
                                               {K::NotEqual, "!=", {7, 1, 8}},
                                               {K::Integer, "2", {9, 1, 10}},
                                               {K::Identifier, "_a", {17, 2, 3}},
                                               {K::Eof, "", {20, 3, 1}}});
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: lexer_test CASES");
        checkSpans();
        auto tokens = tokenize(std::string("//a\r\n/*b\nc*/ 0x2A"));
        if (tokens.at(0).lexeme != "0x2A" || !(tokens.front().loc == SourceLocation{13, 3, 5}))
            throw std::runtime_error("wrong literal spelling, lifetime or comment location");
        checkCase(std::string_view("x\0y", 3), "error 1 1:2");
        return tests::runCases(argv[1], checkCase) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
