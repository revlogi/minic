#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <variant>

#include "Cases.hpp"
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"
#include "minic/frontend/Resolver.hpp"
#include "minic/frontend/TypeChecker.hpp"

namespace {
using namespace minic;
using T = TypedAst;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Resolution run(std::string_view source) { return resolve(parse(tokenize(source))); }

void checkCase(std::string_view source, std::string_view expected) {
    auto resolution = run(source);
    try {
        (void)typeCheck(resolution);
    } catch (const SemanticError& error) {
        tests::checkDiagnostic(expected, error);
        return;
    }
    check(expected == "ok", "ok");
}

void structureTests() {
    const auto program =
        typeCheck(run("const int n=03; int x=-2147483648; void f(int a[]){} "
                      "int g(int i){int a[n]; f(a); return a[i]+0x10;}"));
    const auto& x = std::get<T::GlobalVar>(program.at(1)).front();
    check(std::get<std::int32_t>(x.initializer.value()) == std::numeric_limits<std::int32_t>::min(),
          "wrong minimum int");
    const auto& items = std::get<T::FuncDef>(program.back()).body.items;
    const auto& decl = std::get<T::VarDecl>(std::get<T::Decl>(items.at(0).node)).front();
    const auto& call = *std::get<T::ExprStmt>(std::get<T::Stmt>(items.at(1).node).node).expr;
    const auto& arg = std::get<T::Call>(call.node).args.at(0);
    check(call.type == Type::voidType(), "wrong call result type");
    check(arg.type == Type::array(3, Type::intType()), "wrong array argument type");
    check(std::get<T::LVal>(arg.node).name.id == decl.name.id, "wrong argument binding");
    check(decl.dims.at(0) == 3, "wrong array dimension");
    const auto& sum = *std::get<T::Return>(std::get<T::Stmt>(items.back().node).node).value;
    const auto& binary = std::get<T::Binary>(sum.node);
    check(sum.type == Type::intType(), "wrong sum type");
    check(binary.lhs->type == sum.type && binary.rhs->type == sum.type, "wrong operand type");
    check(std::get<T::IntLit>(binary.rhs->node).value == 16, "wrong hexadecimal literal");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: typechecker_test CASES");
        structureTests();
        return tests::runCases(argv[1], checkCase) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
