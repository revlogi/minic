#include "minic/frontend/Parser.hpp"

#include <utility>

namespace minic {
namespace {
using K = TokenKind;

// SysY: Cond starts at LOrExp, Exp and ConstExp start at AddExp.
constexpr int logicalOrBP = 1;
constexpr int additiveBP = 9;
constexpr int prefixBP = 13;

std::optional<std::pair<int, int>> infixBindingPower(K op) {
    switch (op) {
        case K::OrOr:
            return {{logicalOrBP, 2}};
        case K::AndAnd:
            return {{3, 4}};
        case K::Equal:
        case K::NotEqual:
            return {{5, 6}};
        case K::Less:
        case K::LessEqual:
        case K::Greater:
        case K::GreaterEqual:
            return {{7, 8}};
        case K::Plus:
        case K::Minus:
            return {{additiveBP, 10}};
        case K::Star:
        case K::Slash:
        case K::Percent:
            return {{11, 12}};
        default:
            return std::nullopt;
    }
}

// Each recursive grammar entry shares the same stack budget.
struct Nesting {
    int& depth;
    Nesting(int& depth, SourceLocation loc) : depth(depth) {
        if (depth >= 256) throw ParseError(loc, "Nesting too deep.");
        ++depth;
    }
    ~Nesting() { --depth; }
};

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens) : tokens(tokens) {
        if (tokens.empty() || tokens.back().kind != K::Eof)
            throw std::invalid_argument("Missing EOF token.");
    }

    Program parse() {
        Program program;
        do {
            program.push_back(topLevel());
        } while (!isEnd());
        return program;
    }

    Expr parseExpression() {
        auto expr = expression();
        consume(K::Eof, "Expect end of expression.");
        return expr;
    }

private:
    const std::vector<Token>& tokens;
    std::size_t current = 0;
    int depth = 0;

    TopLevel topLevel() {
        if (check(K::KwVoid) ||
            (check(K::KwInt) && peek(1).kind == K::Identifier && peek(2).kind == K::LParen)) {
            return function();
        }
        return declaration();
    }

    FuncDef function() {
        auto type = advance();
        auto name = consume(K::Identifier, "Expect function name.");
        consume(K::LParen, "Expect '(' after function name.");
        std::vector<Param> params;
        if (!check(K::RParen)) {
            do {
                params.push_back(parameter());
            } while (match(K::Comma));
        }
        consume(K::RParen, "Expect ')' after parameters.");
        consume(K::LBrace, "Expect '{' before function body.");
        return {type, name, std::move(params), block()};
    }

    Param parameter() {
        consume(K::KwInt, "Expect 'int' before parameter name.");
        auto name = consume(K::Identifier, "Expect parameter name.");
        if (!match(K::LBracket)) return ScalarParam{name};
        consume(K::RBracket, "Expect ']' for first array parameter dimension.");
        return ArrayParam{name, dimensions()};
    }

    Decl declaration() {
        bool isConst = match(K::KwConst);
        consume(K::KwInt, "Expect 'int' in declaration.");
        ConstDecl constants;
        VarDecl variables;
        do {
            auto name = consume(K::Identifier, "Expect variable name.");
            auto dims = dimensions();
            if (isConst) {
                consume(K::Assign, "Expect '=' after constant name or dimensions.");
                constants.push_back({name, std::move(dims), initVal()});
            } else {
                std::optional<InitVal> init;
                if (match(K::Assign)) init = initVal();
                variables.push_back({name, std::move(dims), std::move(init)});
            }
        } while (match(K::Comma));
        consume(K::Semicolon, "Expect ';' after declaration.");
        if (isConst) return constants;
        return variables;
    }

    // Array dimensions and LVal indices both have the syntax ('[' Exp ']')*.
    std::vector<Expr> dimensions() {
        std::vector<Expr> dims;
        while (match(K::LBracket)) {
            dims.push_back(expression());
            consume(K::RBracket, "Expect ']' after expression.");
        }
        return dims;
    }

    InitVal initVal() {
        Nesting guard(depth, peek().loc);
        if (!match(K::LBrace)) return {expression()};
        std::vector<InitVal> values;
        if (!check(K::RBrace)) {
            do {
                values.push_back(initVal());
            } while (match(K::Comma));
        }
        consume(K::RBrace, "Expect '}' after initializer list.");
        return {std::move(values)};
    }

    Block block() {
        Block result;
        while (!check(K::RBrace) && !isEnd()) {
            if (check(K::KwConst) || check(K::KwInt)) {
                result.items.push_back({declaration()});
            } else {
                result.items.push_back({statement()});
            }
        }
        consume(K::RBrace, "Expect '}' after block.");
        return result;
    }

    Stmt statement() {
        Nesting guard(depth, peek().loc);
        if (match(K::LBrace)) return {block()};
        if (match(K::KwIf)) return ifStatement();
        if (match(K::KwWhile)) return whileStatement();
        if (match(K::KwBreak)) {
            consume(K::Semicolon, "Expect ';' after 'break'.");
            return {Break{}};
        }
        if (match(K::KwContinue)) {
            consume(K::Semicolon, "Expect ';' after 'continue'.");
            return {Continue{}};
        }
        if (match(K::KwReturn)) {
            std::optional<Expr> value;
            if (!check(K::Semicolon)) value = expression();
            consume(K::Semicolon, "Expect ';' after return value.");
            return {Return{std::move(value)}};
        }
        return expressionStatement();
    }

    Stmt ifStatement() {
        consume(K::LParen, "Expect '(' after 'if'.");
        auto cond = condition();
        consume(K::RParen, "Expect ')' after if condition.");
        auto thenBranch = std::make_unique<Stmt>(statement());
        std::unique_ptr<Stmt> elseBranch;
        if (match(K::KwElse)) elseBranch = std::make_unique<Stmt>(statement());
        return {If{std::move(cond), std::move(thenBranch), std::move(elseBranch)}};
    }

    Stmt whileStatement() {
        consume(K::LParen, "Expect '(' after 'while'.");
        auto cond = condition();
        consume(K::RParen, "Expect ')' after while condition.");
        return {While{std::move(cond), std::make_unique<Stmt>(statement())}};
    }

    Stmt expressionStatement() {
        if (match(K::Semicolon)) return {ExprStmt{}};
        // Parentheses disappear from the AST, but (a) is not a syntactic LVal.
        bool startsWithName = check(K::Identifier);
        auto expr = expression();
        if (match(K::Assign)) {
            auto* target = std::get_if<LVal>(&expr.node);
            if (!startsWithName || !target)
                throw ParseError(previous().loc, "Invalid assignment target.");
            auto value = expression();
            consume(K::Semicolon, "Expect ';' after assignment.");
            return {Assign{std::move(*target), std::move(value)}};
        }
        consume(K::Semicolon, "Expect ';' after expression.");
        return {ExprStmt{std::move(expr)}};
    }

    Expr expression() { return exprBP(additiveBP); }
    Expr condition() { return exprBP(logicalOrBP); }

    Expr exprBP(int minBP) {
        Nesting guard(depth, peek().loc);
        auto lhs = prefix();
        while (auto bp = infixBindingPower(peek().kind)) {
            auto [leftBP, rightBP] = *bp;
            if (leftBP < minBP) break;
            auto op = advance();
            auto rhs = exprBP(rightBP);
            lhs = Expr{Binary{op, std::make_unique<Expr>(std::move(lhs)),
                              std::make_unique<Expr>(std::move(rhs))}};
        }
        return lhs;
    }

    Expr prefix() {
        if (match(K::Integer)) return {IntLit{previous()}};
        if (match(K::Identifier)) {
            auto name = previous();
            if (match(K::LParen)) return finishCall(name);
            return {LVal{name, dimensions()}};
        }
        if (match(K::LParen)) {
            auto expr = expression();
            consume(K::RParen, "Expect ')' after expression.");
            return expr;
        }
        if (match(K::Plus) || match(K::Minus) || match(K::Bang)) {
            auto op = previous();
            return {Unary{op, std::make_unique<Expr>(exprBP(prefixBP))}};
        }
        throw ParseError(peek().loc, "Expect expression.");
    }

    Expr finishCall(const Token& name) {
        std::vector<Expr> args;
        if (!check(K::RParen)) {
            do {
                args.push_back(expression());
            } while (match(K::Comma));
        }
        consume(K::RParen, "Expect ')' after arguments.");
        return {Call{name, std::move(args)}};
    }

    const Token& consume(K kind, const char* message) {
        if (check(kind)) return advance();
        throw ParseError(peek().loc, message);
    }

    bool match(K kind) {
        if (!check(kind)) return false;
        advance();
        return true;
    }

    const Token& advance() {
        if (isEnd()) return peek();
        ++current;
        return previous();
    }

    bool isEnd() const { return check(K::Eof); }
    const Token& peek(std::size_t offset = 0) const { return tokens[current + offset]; }
    const Token& previous() const { return tokens[current - 1]; }
    bool check(K kind) const { return peek().kind == kind; }
};
}  // namespace

Program parse(const std::vector<Token>& tokens) { return Parser(tokens).parse(); }
Expr parseExpression(const std::vector<Token>& tokens) { return Parser(tokens).parseExpression(); }

}  // namespace minic
