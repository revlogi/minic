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
template <typename A>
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

    void print(const Name& name) { out += name.text; }
    template <typename Id>
    void print(const Binding<Id>& binding) {
        out += '#';
        out += std::to_string(binding.id.index);
    }
    void print(const std::string& text) { out += text; }
    void print(std::int32_t n) { out += std::to_string(n); }
    void print(const Type& type) { print(type.node); }
    void print(Type::Int) { out += "int"; }
    void print(Type::Void) { out += "void"; }
    void print(const Type::Array& type) {
        out += "(array";
        child(type.size);
        child(*type.element);
        out += ')';
    }
    void print(const Type::Pointer& type) {
        out += "(ptr";
        child(*type.pointee);
        out += ')';
    }
    void print(const Type::Function& type) {
        out += "(fn (params";
        children(type.params);
        out += ')';
        child(*type.result);
        out += ')';
    }

    void print(const typename A::Expr& expr) {
        if constexpr (std::is_same_v<A, TypedAst>) {
            out += "(:";
            child(expr.type);
            child(expr.node);
            out += ')';
        } else {
            print(expr.node);
        }
    }
    void print(const typename A::IntLit& literal) { print(literal.value); }
    void print(const typename A::LVal& var) {
        for (std::size_t i = 0; i < var.indices.size(); ++i) out += "([ ";
        print(var.name);
        for (const auto& index : var.indices) {
            child(index);
            out += ')';
        }
    }
    void print(const typename A::Call& call) {
        out += "(call";
        child(call.name);
        children(call.args);
        out += ')';
    }
    void print(const typename A::Unary& expr) {
        out += '(';
        out += symbol(expr.op);
        child(*expr.rhs);
        out += ')';
    }
    void print(const typename A::Binary& expr) {
        out += '(';
        out += symbol(expr.op);
        child(*expr.lhs);
        child(*expr.rhs);
        out += ')';
    }

    void print(const std::vector<std::int32_t>& values) {
        out += "(values";
        children(values);
        out += ')';
    }
    void print(const typename A::InitVal& init) { print(init.node); }
    void print(const std::vector<typename A::InitVal>& list) {
        out += "(list";
        children(list);
        out += ')';
    }
    void print(const typename A::ConstDecl& decl) {
        out += "(const";
        children(decl);
        out += ')';
    }
    template <typename T>
    void print(const std::vector<typename A::template Def<std::optional<T>>>& decl) {
        out += "(var";
        children(decl);
        out += ')';
    }
    template <typename T>
    void print(const typename A::template Def<T>& def) {
        out += "(def";
        child(def.name);
        if (!def.dims.empty()) {
            out += " (dims";
            children(def.dims);
            out += ')';
        }
        initializer(def.initializer);
        out += ')';
    }
    void initializer(const typename A::ConstInit& init) { child(init); }
    template <typename T>
    void initializer(const std::optional<T>& init) {
        if (init) child(*init);
    }

    void print(const typename A::BlockItem& item) { print(item.node); }
    void print(const typename A::Stmt& stmt) { print(stmt.node); }
    void print(const typename A::Block& block) {
        out += "(block";
        children(block.items);
        out += ')';
    }
    void print(const typename A::Assign& stmt) {
        out += "(=";
        child(stmt.target);
        child(stmt.value);
        out += ')';
    }
    void print(const typename A::ExprStmt& stmt) {
        out += "(expr";
        if (stmt.expr) child(*stmt.expr);
        out += ')';
    }
    void print(const typename A::If& stmt) {
        out += "(if";
        child(stmt.condition);
        child(*stmt.thenBranch);
        if (stmt.elseBranch) child(*stmt.elseBranch);
        out += ')';
    }
    void print(const typename A::While& stmt) {
        out += "(while";
        child(stmt.condition);
        child(*stmt.body);
        out += ')';
    }
    void print(const Break&) { out += "(break)"; }
    void print(const Continue&) { out += "(continue)"; }
    void print(const typename A::Return& stmt) {
        out += "(return";
        if (stmt.value) child(*stmt.value);
        out += ')';
    }

    void print(const typename A::ScalarParam& param) { print(param.name); }
    void print(const typename A::ArrayParam& param) {
        out += "(array";
        child(param.name);
        children(param.trailingDims);
        out += ')';
    }
    void print(const typename A::FuncDef& func) {
        out += func.retType == FuncType::Void ? "(func void " : "(func int ";
        print(func.name);
        out += " (params";
        children(func.params);
        out += ')';
        child(func.body);
        out += ')';
    }
    void print(const typename A::Program& program) {
        for (const auto& item : program) {
            if (!out.empty()) out += '\n';
            print(item);
        }
    }
};

template <typename A, typename T>
std::string dump(const T& tree) {
    Printer<A> printer;
    printer.print(tree);
    return std::move(printer.out);
}
}  // namespace

std::string dumpAst(const Expr& expr) { return dump<ParsedAst>(expr); }
std::string dumpAst(const Program& program) { return dump<ParsedAst>(program); }
std::string dumpAst(const TypedExpr& expr) { return dump<TypedAst>(expr); }
std::string dumpAst(const TypedProgram& program) { return dump<TypedAst>(program); }

}  // namespace minic
