#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <variant>
#include <vector>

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
        auto program = typeCheck(resolution);
        if (expected == "ok") return;
        auto ast = dumpAst(program);
        if (ast != expected) throw std::runtime_error("AST: " + ast);
    } catch (const SemanticError& error) {
        tests::checkDiagnostic(expected, error);
    }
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
    check(dumpAst(*binary.rhs) == "(: int 16)", "wrong typed expression dump");
}

void initializerTests() {
    using Int = std::int32_t;
    using Values = std::vector<Int>;
    const auto program =
        typeCheck(run("const int n=1+2, a[2][n]={{2},4,5}, m=a[1][1]-a[0][0];"
                      "int b[2][2][2]={1,2,{3},{{4}, {}}}, c[m], d[2]={};"
                      "int f(int p[][m]){const int k[2]={-7/3,-7%3};"
                      "int t[2][n]={\n  {p[0][0],1+2},{f(p)}}; return k[1];}"));
    const auto& constants = std::get<T::GlobalConst>(program.at(0));
    check(std::get<Values>(constants.at(1).initializer) == Values{2, 0, 0, 4, 5, 0},
          "wrong constant array padding");
    check(std::get<Int>(constants.at(2).initializer) == 3, "wrong constant subscript");
    const auto& globals = std::get<T::GlobalVar>(program.at(1));
    check(std::get<Values>(globals.at(0).initializer.value()) == Values{1, 2, 3, 0, 4, 0, 0, 0},
          "wrong subarray alignment");
    check(globals.at(1).dims == Values{3} && !globals.at(1).initializer,
          "implicit global initialization should stay absent");
    check(std::get<Values>(globals.at(2).initializer.value()) == Values{0, 0},
          "explicit empty list should be zero-filled");
    const auto& fn = std::get<T::FuncDef>(program.at(2));
    check(std::get<T::ArrayParam>(fn.params.at(0)).trailingDims == Values{3},
          "wrong parameter dimensions");
    const auto& items = fn.body.items;
    const auto& k = std::get<T::ConstDecl>(std::get<T::Decl>(items.at(0).node)).front();
    check(std::get<Values>(k.initializer) == Values{-2, -1}, "wrong signed division or remainder");
    const auto& t = std::get<T::VarDecl>(std::get<T::Decl>(items.at(1).node)).front();
    using List = std::vector<T::InitVal>;
    const auto& rows = std::get<List>(t.initializer.value().node);
    const auto& first = std::get<List>(rows.at(0).node);
    const auto& second = std::get<List>(rows.at(1).node);
    check(first.size() == 2 && second.size() == 1, "changed local initializer shape");
    check(rows.at(0).loc.line == 2 && rows.at(0).loc.column == 3 && first.at(1).loc.column == 12,
          "lost initializer location");
    const auto& sum = std::get<T::Expr>(first.at(1).node);
    const auto& call = std::get<T::Expr>(second.at(0).node);
    check(sum.type == Type::intType() && std::holds_alternative<T::Binary>(sum.node),
          "folded runtime initializer");
    check(call.type == Type::intType() && std::holds_alternative<T::Call>(call.node),
          "lost runtime call");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: typechecker_test CASES");
        structureTests();
        initializerTests();
        return tests::runCases(argv[1], checkCase) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
