#include <iostream>
#include <stdexcept>
#include <string>

#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"

namespace {
using namespace minic;

void expect(const std::string& actual, std::string_view expected) {
    if (actual != expected) throw std::runtime_error("Unexpected AST: " + actual);
}

void expr(std::string_view source, std::string_view expected) {
    expect(dumpAst(parseExpression(tokenize(source))), expected);
}

void program(std::string_view source, std::string_view expected) {
    expect(dumpAst(parse(tokenize(source))), expected);
}

void rejects(std::string_view source, bool standalone = false) {
    try {
        if (standalone)
            (void)parseExpression(tokenize(source));
        else
            (void)parse(tokenize(source));
    } catch (const ParseError&) {
        return;
    }
    throw std::runtime_error("Unexpectedly accepted: " + std::string(source));
}
}  // namespace

int main() {
    try {
        expr("10-3-2", "(- (- 10 3) 2)");
        expr("a + b * c * d + e", "(+ (+ a (* (* b c) d)) e)");
        expr("--(1 * 2)", "(- (- (* 1 2)))");
        expr("1+2*-3", "(+ 1 (* 2 (- 3)))");
        expr("!+a / b % c", "(% (/ (! (+ a)) b) c)");
        expr("x[0][1] + f(g(), 07, 0xA)", "(+ ([ ([ x 0) 1) (call f (call g) 07 0xA))");
        program("const int n=2, m=n+1; int x, a[2][n]={{1,2},{}};",
                "(const (def n 2) (def m (+ n 1)))\n(var (def x) (def a (dims 2 n) (list (list 1 "
                "2) (list))))");
        program("void f(int a[][3], int i){a[f(i+1)][i]=2; f(); return;}",
                "(func void f (params (array a 3) i) (block (= ([ ([ a (call f (+ i 1))) i) 2) "
                "(expr (call f)) (return)))");
        program("int f(){if(a||b&&c==d<e+f*g) if(x) return 1; else ;}",
                "(func int f (params) (block (if (|| a (&& b (== c (< d (+ e (* f g)))))) (if x "
                "(return 1) (expr)))))");
        program("void f(){while(i>=1){if(i!=2)continue;break;}}",
                "(func void f (params) (block (while (>= i 1) (block (if (!= i 2) (continue)) "
                "(break)))))");

        for (auto text :
             {"", "a b", "1+", "(x", "a=b", "x<y", "f(x<y)", "a[]", "f()[0]", "(a)[1]", "f(1,)"})
            rejects(text, true);
        for (auto text : {"", "int", "int a", "const int a;", "int f(int a[2]){}", "void f(){",
                          "int a[]={};", "int a={1,};"})
            rejects(text);
        for (auto stmt : {"(a)=1;", "a+b=1;", "f()=1;", "a=b=c;", "return a<b;", "if((a<b)) ;",
                          "if(a)", "break"})
            rejects(std::string("int main(){") + stmt + "}");
        rejects(std::string(300, '-') + "1", true);
        try {
            (void)minic::parse(minic::tokenize("int main(){\n a + b = 2; }"));
            throw std::runtime_error("Expected assignment error");
        } catch (const minic::ParseError& error) {
            if (error.loc.line != 2 || error.loc.column != 8) throw;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
