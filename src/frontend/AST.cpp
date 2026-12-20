#include "minic/frontend/AST.hpp"

namespace minic {
namespace {
const char* symbol(UnaryOp op) {
    switch (op) {
        case UnaryOp::Pos:
            return "+";
        case UnaryOp::Neg:
            return "-";
        case UnaryOp::Not:
            return "!";
    }
    return "?";
}

const char* symbol(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add:
            return "+";
        case BinaryOp::Sub:
            return "-";
        case BinaryOp::Mul:
            return "*";
        case BinaryOp::Div:
            return "/";
        case BinaryOp::Mod:
            return "%";
        case BinaryOp::Gt:
            return ">";
        case BinaryOp::Lt:
            return "<";
        case BinaryOp::Gte:
            return ">=";
        case BinaryOp::Lte:
            return "<=";
        case BinaryOp::Eq:
            return "==";
        case BinaryOp::Ne:
            return "!=";
        case BinaryOp::And:
            return "&&";
        case BinaryOp::Or:
            return "||";
    }
    return "?";
}

// Print prefix notation like pratt.swift, appending to one buffer for the entire tree.
struct Printer {
    std::string out;

    template <typename... Ts>
    void print(const std::variant<Ts...>& node) {
        std::visit([this](const auto& value) { this->print(value); }, node);
    }

    template <typename T>
    void child(const T& value) {
        out += ' ';
        print(value);
    }

    template <typename T>
    void children(const std::vector<T>& values) {
        for (const auto& value : values) child(value);
    }

    void print(const Expr& expr) { print(expr.node); }
    void print(const IntLit& literal) { out += literal.value; }
    void print(const LValExpr& var) { printLVal(var.name, var.indices); }
    void print(const LVal& var) { printLVal(var.name.text, var.indices); }
    void printLVal(const std::string& name, const std::vector<Expr>& indices) {
        for (std::size_t i = 0; i < indices.size(); ++i) out += "([ ";
        out += name;
        for (const auto& index : indices) {
            child(index);
            out += ')';
        }
    }
    void print(const Call& call) {
        out += "(call " + call.name;
        children(call.args);
        out += ')';
    }
    void print(const Unary& expr) {
        out += '(';
        out += symbol(expr.op);
        child(*expr.rhs);
        out += ')';
    }
    void print(const Binary& expr) {
        out += '(';
        out += symbol(expr.op);
        child(*expr.lhs);
        child(*expr.rhs);
        out += ')';
    }

    void print(const InitVal& init) { print(init.node); }
    void print(const std::vector<InitVal>& list) {
        out += "(list";
        children(list);
        out += ')';
    }
    void print(const ConstDecl& decl) {
        out += "(const";
        children(decl);
        out += ')';
    }
    void print(const VarDecl& decl) {
        out += "(var";
        children(decl);
        out += ')';
    }
    template <typename T>
    void print(const Def<T>& def) {
        out += "(def " + def.name.text;
        if (!def.dims.empty()) {
            out += " (dims";
            children(def.dims);
            out += ')';
        }
        initializer(def.initializer);
        out += ')';
    }
    void initializer(const InitVal& init) { child(init); }
    void initializer(const std::optional<InitVal>& init) {
        if (init) child(*init);
    }

    void print(const BlockItem& item) { print(item.node); }
    void print(const Stmt& stmt) { print(stmt.node); }
    void print(const Block& block) {
        out += "(block";
        children(block.items);
        out += ')';
    }
    void print(const Assign& stmt) {
        out += "(=";
        child(stmt.target);
        child(stmt.value);
        out += ')';
    }
    void print(const ExprStmt& stmt) {
        out += "(expr";
        if (stmt.expr) child(*stmt.expr);
        out += ')';
    }
    void print(const If& stmt) {
        out += "(if";
        child(stmt.condition);
        child(*stmt.thenBranch);
        if (stmt.elseBranch) child(*stmt.elseBranch);
        out += ')';
    }
    void print(const While& stmt) {
        out += "(while";
        child(stmt.condition);
        child(*stmt.body);
        out += ')';
    }
    void print(const Break&) { out += "(break)"; }
    void print(const Continue&) { out += "(continue)"; }
    void print(const Return& stmt) {
        out += "(return";
        if (stmt.value) child(*stmt.value);
        out += ')';
    }

    void print(const ScalarParam& param) { out += param.name.text; }
    void print(const ArrayParam& param) {
        out += "(array " + param.name.text;
        children(param.trailingDims);
        out += ')';
    }
    void print(const FuncDef& func) {
        out += func.retType == FuncType::Void ? "(func void " : "(func int ";
        out += func.name.text + " (params";
        children(func.params);
        out += ')';
        child(func.body);
        out += ')';
    }
};
}  // namespace

std::string dumpAst(const Expr& expr) {
    Printer printer;
    printer.print(expr);
    return printer.out;
}

std::string dumpAst(const Program& program) {
    Printer printer;
    for (const auto& item : program) {
        if (!printer.out.empty()) printer.out += '\n';
        printer.print(item);
    }
    return printer.out;
}

}  // namespace minic
