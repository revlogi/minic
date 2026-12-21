#include <iostream>
#include <stdexcept>
#include <string>

#include "Cases.hpp"
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"

namespace {
using namespace minic;

void checkParse(std::string_view source, std::string_view expected, bool expression) {
    auto tokens = tokenize(source);
    try {
        auto ast = expression ? dumpAst(parseExpression(tokens)) : dumpAst(parse(tokens));
        if (ast != expected) throw std::runtime_error("AST: " + ast);
    } catch (const ParseError& error) {
        tests::checkDiagnostic(expected, error);
    }
}

void checkLocations() {
    auto tree = parse(tokenize("void f(){\n  a[i] = -f(2) + x;\n  if (x) break;\n  (x);\n}"));
    const auto& items = std::get<FuncDef>(tree.at(0)).body.items;
    const auto& stmt = std::get<Stmt>(items.at(0).node);
    const auto& assign = std::get<Assign>(stmt.node);
    if (stmt.loc.line != 2 || stmt.loc.column != 8 || assign.target.name.loc.column != 3 ||
        assign.target.indices.at(0).loc.column != 5)
        throw std::runtime_error("Wrong assignment or target location");

    const auto& sum = std::get<Binary>(assign.value.node);
    const auto& call = *std::get<Unary>(sum.lhs->node).rhs;
    if (sum.op != BinaryOp::Add || std::get<Unary>(sum.lhs->node).op != UnaryOp::Neg)
        throw std::runtime_error("Wrong binary or unary operator");
    if (assign.value.loc.column != 16 || sum.lhs->loc.column != 10 || call.loc.column != 11 ||
        std::get<Call>(call.node).args.at(0).loc.column != 13)
        throw std::runtime_error("Wrong operator, call or literal location");

    const auto& branch = std::get<Stmt>(items.at(1).node);
    const auto& body = *std::get<If>(branch.node).thenBranch;
    const auto& grouped = std::get<Stmt>(items.at(2).node);
    if (branch.loc.line != 3 || branch.loc.column != 3 || body.loc.column != 10 ||
        grouped.loc.column != 3 || std::get<ExprStmt>(grouped.node).expr->loc.column != 4)
        throw std::runtime_error("Wrong statement location");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::runtime_error("usage: parser_test EXPR_CASES PROGRAM_CASES");
        checkLocations();
        checkParse(std::string(300, '-') + "1", "error 1:257: Nesting too deep", true);
        bool expr = tests::runCases(argv[1], [](auto& s, auto& e) { checkParse(s, e, true); });
        bool program = tests::runCases(argv[2], [](auto& s, auto& e) { checkParse(s, e, false); });
        return expr && program ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
