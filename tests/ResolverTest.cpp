#include <iostream>
#include <stdexcept>
#include <string_view>

#include "Cases.hpp"
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"
#include "minic/frontend/Resolver.hpp"

namespace {
using namespace minic;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Resolution run(std::string_view source) { return resolve(parse(tokenize(source))); }

void checkCase(std::string_view source, std::string_view expected) {
    try {
        run(source);
    } catch (const SemanticError& e) {
        tests::checkDiagnostic(expected, e);
        return;
    }
    check(expected == "ok", "ok");
}

using R = ResolvedAst;

const R::VarDecl& variables(const R::Decl& decl) { return std::get<R::VarDecl>(decl); }

const ResolvedExpr& returned(const R::Block& block) {
    return std::get<R::Return>(std::get<ResolvedStmt>(block.items.back().node).node).value.value();
}

void bindingTests() {
    std::string src = "int x; int main(){int x=1; {int x=2; x=x+1;} return x;}";
    const auto info = run(src);
    auto global = variables(std::get<R::Decl>(info.program.at(0))).front().name.id;
    const auto& body = std::get<R::FuncDef>(info.program.at(1)).body;
    auto local = variables(std::get<R::Decl>(body.items.at(0).node)).front().name.id;
    const auto& block = std::get<R::Block>(std::get<ResolvedStmt>(body.items.at(1).node).node);
    auto inner = variables(std::get<R::Decl>(block.items.at(0).node)).front().name.id;
    const auto& assign = std::get<R::Assign>(std::get<ResolvedStmt>(block.items.at(1).node).node);
    const auto& read = std::get<R::LVal>(std::get<R::Binary>(assign.value.node).lhs->node);
    check(local != global && inner != local, "shadowed declaration reused id");
    check(assign.target.name.id == inner && read.name.id == inner, "wrong read/write binding");
    check(std::get<R::LVal>(returned(body).node).name.id == local, "scope was not restored");

    auto recursive = run("int f(int n){if(n)return f(n-1);return 0;} int main(){return f(3);}");
    const auto& fn = std::get<R::FuncDef>(recursive.program.front());
    const auto& branch = std::get<R::If>(std::get<ResolvedStmt>(fn.body.items.front().node).node);
    auto param = std::get<R::ScalarParam>(fn.params.front()).name.id;
    check(std::get<R::LVal>(branch.condition.node).name.id == param, "wrong parameter binding");
    const auto& call = std::get<R::Return>(branch.thenBranch->node).value.value();
    check(std::get<R::Call>(call.node).name.id == fn.name.id, "wrong recursive call");
    check(run("int main(){return 0;}").symbols.size() == 1, "unexpected predefined symbols");
}

void arrayBindings() {
    // Synthetic nodes may share a source location. Their bindings must not alias.
    auto tokens = tokenize("const int x=2,y=3; int main(){return x+y;}");
    for (auto& token : tokens) token.loc.offset = 0;
    auto synthetic = resolve(parse(tokens));
    const auto& sum = returned(std::get<R::FuncDef>(synthetic.program.back()).body);
    const auto& operands = std::get<R::Binary>(sum.node);
    check(std::get<R::LVal>(operands.lhs->node).name.id !=
              std::get<R::LVal>(operands.rhs->node).name.id,
          "distinct names at the same location share a binding");

    auto info = run("const int n=2, a[n]={n}; int f(int i){return a[i];}");
    const auto& defs = std::get<R::ConstDecl>(std::get<R::Decl>(info.program.front()));
    const auto& a = defs.at(1);
    const auto& list = std::get<std::vector<R::InitVal>>(a.initializer.node);
    const auto& init = std::get<R::Expr>(list.front().node);
    check(std::get<R::LVal>(a.dims.front().node).name.id == defs.front().name.id &&
              std::get<R::LVal>(init.node).name.id == defs.front().name.id,
          "wrong dimension or initializer binding");
    const auto& fn = std::get<R::FuncDef>(info.program.back());
    const auto& read = std::get<R::LVal>(returned(fn.body).node);
    check(read.name.id == a.name.id && std::get<R::LVal>(read.indices.front().node).name.id ==
                                           std::get<R::ScalarParam>(fn.params.front()).name.id,
          "wrong array or index binding");
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: resolver_test CASES");
        bindingTests();
        arrayBindings();
        return tests::runCases(argv[1], checkCase) ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
