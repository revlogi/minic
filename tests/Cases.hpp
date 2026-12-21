#pragma once

#include <clocale>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

#include "minic/frontend/Diagnostic.hpp"

namespace tests {

template <typename Location>
std::string position(Location loc) {
    return std::to_string(loc.line) + ":" + std::to_string(loc.column);
}

// The caller catches only the exception belonging to the stage under test.
template <typename Error>
void checkDiagnostic(std::string_view expected, const Error& error) {
    auto prefix = "error " + position(error.loc) + ": ";
    if (expected.size() <= prefix.size() || expected.substr(0, prefix.size()) != prefix ||
        std::string_view(error.what()).find(expected.substr(prefix.size())) ==
            std::string_view::npos)
        throw minic::SourceError(error.loc, prefix + error.what());
}

// Read one block at a time. Only newlines between source lines belong to the input.
template <typename Check>
bool runCases(const char* path, Check check) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error(std::string("cannot open ") + path);
    file.exceptions(std::ios::badbit);
    std::string line;
    int number = 0;
    auto next = [&] {
        if (!std::getline(file, line)) return false;
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return true;
    };
    if (!next() || line != "===") {
        std::cerr << path << ":1: expected ===\n";
        return false;
    }
    bool passed = true;
    do {
        const int start = number;
        std::string source, expected;
        while (next() && line != "---" && line != "===") {
            if (number > start + 1) source += '\n';
            source += line;
        }
        if (line != "---") {
            std::cerr << path << ':' << start << ": missing ---\n";
            return false;
        }
        while (next() && line != "===") {
            if (!expected.empty()) expected += '\n';
            expected += line;
        }
        try {
            if (expected.empty()) throw std::runtime_error("missing expectation");
            check(source, expected);
        } catch (const minic::SourceError& error) {
            // The offset indexes the snippet, but the printed line indexes the fixture file.
            auto loc = error.loc;
            loc.line += start;
            std::setlocale(LC_CTYPE, "");
            std::cerr << minic::formatDiagnostic(path, source, loc,
                                                 std::string("actual: ") + error.what())
                      << "expected: " << expected << '\n';
            passed = false;
        } catch (const std::exception& error) {
            std::cerr << path << ':' << start << ": " << source << "\nexpected: " << expected
                      << "\nactual: " << error.what() << '\n';
            passed = false;
        }
    } while (file);
    return passed;
}

}  // namespace tests
