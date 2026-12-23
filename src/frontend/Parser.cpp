#include "minic/frontend/Parser.hpp"

#include <utility>

namespace minic {
namespace {
using K = TokenKind;

// SysY: Cond starts at LOrExp, Exp and ConstExp start at AddExp.
constexpr int logicalOrBP = 1;
constexpr int additiveBP = 9;
constexpr int prefixBP = 13;

std::optional<UnaryOp> prefixOperator(K kind) {
    switch (kind) {
        case K::Plus:
            return UnaryOp::Pos;
        case K::Minus:
            return UnaryOp::Neg;
        case K::Bang:
            return UnaryOp::Not;
        default:
            return std::nullopt;
    }
}

struct Infix {
    BinaryOp op;
    int leftBP, rightBP;
};

std::optional<Infix> infixOperator(K kind) {
    switch (kind) {
        case K::OrOr:
            return Infix{BinaryOp::Or, logicalOrBP, 2};
        case K::AndAnd:
            return Infix{BinaryOp::And, 3, 4};
        case K::Equal:
            return Infix{BinaryOp::Eq, 5, 6};
        case K::NotEqual:
            return Infix{BinaryOp::Ne, 5, 6};
        case K::Less:
            return Infix{BinaryOp::Lt, 7, 8};
        case K::LessEqual:
            return Infix{BinaryOp::Lte, 7, 8};
        case K::Greater:
            return Infix{BinaryOp::Gt, 7, 8};
        case K::GreaterEqual:
            return Infix{BinaryOp::Gte, 7, 8};
        case K::Plus:
            return Infix{BinaryOp::Add, additiveBP, 10};
        case K::Minus:
            return Infix{BinaryOp::Sub, additiveBP, 10};
        case K::Star:
            return Infix{BinaryOp::Mul, 11, 12};
        case K::Slash:
            return Infix{BinaryOp::Div, 11, 12};
        case K::Percent:
            return Infix{BinaryOp::Mod, 11, 12};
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
        return declaration<TopLevel>();
    }

    FuncDef function() {
        const auto& type = advance();
        auto retType = type.kind == K::KwVoid ? FuncType::Void : FuncType::Int;
        auto name = consumeName("Expect function name.");
        consume(K::LParen, "Expect '(' after function name.");
        std::vector<Param> params;
        if (!check(K::RParen)) {
            do {
                params.push_back(parameter());
            } while (match(K::Comma));
        }
        consume(K::RParen, "Expect ')' after parameters.");
        consume(K::LBrace, "Expect '{' before function body.");
        return {type.loc, retType, std::move(name), std::move(params), block()};
    }

    Param parameter() {
        consume(K::KwInt, "Expect 'int' before parameter name.");
        auto name = consumeName("Expect parameter name.");
        if (!match(K::LBracket)) return ScalarParam{std::move(name)};
        consume(K::RBracket, "Expect ']' for first array parameter dimension.");
        return ArrayParam{std::move(name), dimensions()};
    }

    // Parsed global and local definitions share syntax but belong to different variants.
    template <typename Result>
    Result declaration() {
        bool isConst = match(K::KwConst);
        consume(K::KwInt, "Expect 'int' in declaration.");
        ConstDecl constants;
        VarDecl variables;
        do {
            auto name = consumeName("Expect variable name.");
            auto dims = dimensions();
            if (isConst) {
                consume(K::Assign, "Expect '=' after constant name or dimensions.");
                constants.push_back({std::move(name), std::move(dims), initVal()});
            } else {
                std::optional<InitVal> init;
                if (match(K::Assign)) init = initVal();
                variables.push_back({std::move(name), std::move(dims), std::move(init)});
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
        auto loc = peek().loc;
        Nesting guard(depth, loc);
        if (!match(K::LBrace)) return {loc, expression()};
        std::vector<InitVal> values;
        if (!check(K::RBrace)) {
            do {
                values.push_back(initVal());
            } while (match(K::Comma));
        }
        consume(K::RBrace, "Expect '}' after initializer list.");
        return {loc, std::move(values)};
    }

    Block block() {
        Block result;
        while (!check(K::RBrace) && !isEnd()) {
            if (check(K::KwConst) || check(K::KwInt)) {
                result.items.push_back({declaration<Decl>()});
            } else {
                result.items.push_back({statement()});
            }
        }
        consume(K::RBrace, "Expect '}' after block.");
        return result;
    }

    Stmt statement() {
        auto loc = peek().loc;
        Nesting guard(depth, loc);
        if (match(K::LBrace)) return {loc, block()};
        if (match(K::KwIf)) return {loc, ifStatement()};
        if (match(K::KwWhile)) return {loc, whileStatement()};
        if (match(K::KwBreak)) {
            consume(K::Semicolon, "Expect ';' after 'break'.");
            return {loc, Break{}};
        }
        if (match(K::KwContinue)) {
            consume(K::Semicolon, "Expect ';' after 'continue'.");
            return {loc, Continue{}};
        }
        if (match(K::KwReturn)) {
            std::optional<Expr> value;
            if (!check(K::Semicolon)) value = expression();
            consume(K::Semicolon, "Expect ';' after return value.");
            return {loc, Return{std::move(value)}};
        }
        return expressionStatement();
    }

    If ifStatement() {
        consume(K::LParen, "Expect '(' after 'if'.");
        auto cond = condition();
        consume(K::RParen, "Expect ')' after if condition.");
        auto thenBranch = std::make_unique<Stmt>(statement());
        std::unique_ptr<Stmt> elseBranch;
        if (match(K::KwElse)) elseBranch = std::make_unique<Stmt>(statement());
        return {std::move(cond), std::move(thenBranch), std::move(elseBranch)};
    }

    While whileStatement() {
        consume(K::LParen, "Expect '(' after 'while'.");
        auto cond = condition();
        consume(K::RParen, "Expect ')' after while condition.");
        return {std::move(cond), std::make_unique<Stmt>(statement())};
    }

    Stmt expressionStatement() {
        auto loc = peek().loc;
        if (match(K::Semicolon)) return {loc, ExprStmt{}};
        // Parentheses disappear from the AST, but (a) is not a syntactic LVal.
        bool startsWithName = check(K::Identifier);
        auto expr = expression();
        if (match(K::Assign)) {
            auto equalsLoc = previous().loc;
            auto* target = std::get_if<LVal>(&expr.node);
            if (!startsWithName || !target)
                throw ParseError(equalsLoc, "Invalid assignment target.");
            auto value = expression();
            consume(K::Semicolon, "Expect ';' after assignment.");
            return {equalsLoc, Assign{std::move(*target), std::move(value)}};
        }
        consume(K::Semicolon, "Expect ';' after expression.");
        return {loc, ExprStmt{std::move(expr)}};
    }

    Expr expression() { return exprBP(additiveBP); }
    Expr condition() { return exprBP(logicalOrBP); }

    Expr exprBP(int minBP) {
        Nesting guard(depth, peek().loc);
        auto lhs = prefix();
        while (auto infix = infixOperator(peek().kind)) {
            auto [op, leftBP, rightBP] = *infix;
            if (leftBP < minBP) break;
            auto loc = advance().loc;
            auto rhs = exprBP(rightBP);
            lhs = Expr{loc, Binary{op, std::make_unique<Expr>(std::move(lhs)),
                                   std::make_unique<Expr>(std::move(rhs))}};
        }
        return lhs;
    }

    Expr prefix() {
        if (match(K::Integer)) return {previous().loc, IntLit{previous().lexeme}};
        if (match(K::Identifier)) {
            const auto& name = previous();
            if (match(K::LParen)) return {name.loc, finishCall({name.loc, name.lexeme})};
            return {name.loc, LVal{{name.loc, name.lexeme}, dimensions()}};
        }
        if (match(K::LParen)) {
            auto expr = expression();
            consume(K::RParen, "Expect ')' after expression.");
            return expr;
        }
        if (auto op = prefixOperator(peek().kind)) {
            auto loc = advance().loc;
            return {loc, Unary{*op, std::make_unique<Expr>(exprBP(prefixBP))}};
        }
        throw ParseError(peek().loc, "Expect expression.");
    }

    Call finishCall(Name name) {
        std::vector<Expr> args;
        if (!check(K::RParen)) {
            do {
                args.push_back(expression());
            } while (match(K::Comma));
        }
        consume(K::RParen, "Expect ')' after arguments.");
        return {std::move(name), std::move(args)};
    }

    Name consumeName(const char* message) {
        const auto& token = consume(K::Identifier, message);
        return {token.loc, token.lexeme};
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
