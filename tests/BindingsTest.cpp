#include <map>
#include <string_view>

#include "Cases.hpp"
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"
#include "minic/frontend/Resolver.hpp"

namespace {
using namespace minic;

std::string_view trim(std::string_view text) {
    constexpr auto space = " \t\r\n\v\f";
    auto first = text.find_first_not_of(space);
    if (first == text.npos) return {};
    return text.substr(first, text.find_last_not_of(space) - first + 1);
}

// Lexer skips comments. Read only the gap after each identifier; keep source offsets intact.
std::string_view marker(std::string_view source, const Token& token, const Token& next) {
    auto start = token.loc.offset + token.lexeme.size();
    auto gap = trim(source.substr(start, next.loc.offset - start));
    if (gap.size() >= 6 && gap.substr(0, 2) == "/*" && gap.substr(gap.size() - 2) == "*/") {
        auto mark = trim(gap.substr(2, gap.size() - 4));
        if (mark.size() > 1 && (mark.front() == '=' || mark.front() == '@') &&
            mark.substr(1).find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == mark.npos)
            return mark;
    }
    throw SourceError(token.loc, "expected /* =label */ or /* @label */");
}

void checkBindings(std::string_view source, std::string_view expected) {
    if (expected != "bindings") throw std::runtime_error("expected 'bindings' after ---");
    auto tokens = tokenize(source);
    auto info = resolve(parse(tokens));
    std::map<std::size_t, Occurrence> actual;
    for (auto binding : info.occurrences) {
        if (!actual.emplace(binding.loc.offset, binding).second)
            throw SourceError(binding.loc, "duplicate binding");
    }

    std::map<std::string_view, SourceLocation> declarations;
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        const auto& token = tokens[i];
        if (token.kind != TokenKind::Identifier) continue;
        auto mark = marker(source, token, tokens[i + 1]);
        auto label = mark.substr(1);
        auto where = tests::position(token.loc) + " " + token.lexeme + " " + std::string(mark);
        if (mark.front() == '=' && !declarations.emplace(label, token.loc).second)
            throw SourceError(token.loc, where + ": duplicate label");
        auto decl = declarations.find(label);
        if (decl == declarations.end()) throw SourceError(token.loc, where + ": unknown label");

        auto it = actual.find(token.loc.offset);
        if (it == actual.end() || it->second.loc != token.loc)
            throw SourceError(token.loc, where + ": missing binding");
        const auto& name = info.symbols.at(it->second.index);
        if (name.loc != decl->second || name.text != token.lexeme)
            throw SourceError(token.loc, where + ": bound to " + name.text + " at " +
                                             tests::position(name.loc) + ", expected " +
                                             tests::position(decl->second));
        actual.erase(it);
    }
    if (!actual.empty() || declarations.empty() || declarations.size() != info.symbols.size())
        throw std::runtime_error("unexpected binding or declaration count");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: bindings_test CASES");
        return tests::runCases(argv[1], checkBindings) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
