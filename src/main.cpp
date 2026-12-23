#include <clocale>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

#include "minic/frontend/Diagnostic.hpp"
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"
#include "minic/frontend/Resolver.hpp"
#include "minic/frontend/TypeChecker.hpp"

int main(int argc, char** argv) {
    std::string_view mode = argc == 3 ? argv[1] : "";
    if (mode != "--dump-tokens" && mode != "--dump-ast" && mode != "--check" &&
        mode != "--dump-symbols" && mode != "--dump-typed-ast") {
        std::cerr << "usage: minic (--dump-tokens | --dump-ast | --dump-typed-ast | --check | "
                     "--dump-symbols) <file.sy | ->\n";
        return 2;
    }

    std::string_view path = argv[2];
    std::ifstream file;
    if (path != "-") {
        std::error_code ec;
        if (std::filesystem::is_directory(path, ec)) {
            std::cerr << path << ": expected a file, got a directory\n";
            return 1;
        }
        file.open(argv[2], std::ios::binary);
        if (!file) {
            std::cerr << path << ": cannot open input\n";
            return 1;
        }
    }
    std::istream& in = path == "-" ? std::cin : file;
    std::string source;
    char chunk[8192];
    while (in.read(chunk, sizeof chunk)) source.append(chunk, sizeof chunk);
    source.append(chunk, in.gcount());
    if (in.bad() || !in.eof()) {
        std::cerr << path << ": read failed\n";
        return 1;
    }

    try {
        auto tokens = minic::tokenize(source);
        if (mode == "--dump-tokens") {
            for (const auto& token : tokens) {
                std::cout << token.loc.line << ':' << token.loc.column << '\t'
                          << minic::tokenName(token.kind) << '\t' << token.lexeme << '\n';
            }
            return 0;
        }
        if (mode == "--dump-ast") {
            std::cout << minic::dumpAst(minic::parse(tokens)) << '\n';
            return 0;
        }
        auto info = minic::resolve(minic::parse(tokens));
        if (mode == "--dump-symbols") {
            std::cout << minic::dumpSymbols(info);
            return 0;
        }
        auto typed = minic::typeCheck(info);
        if (mode == "--dump-typed-ast") std::cout << minic::dumpAst(typed) << '\n';
    } catch (const minic::SourceError& error) {
        std::setlocale(LC_CTYPE, "");
        std::cerr << minic::formatDiagnostic(path, source, error.loc, error.what());
        return 1;
    }
}
