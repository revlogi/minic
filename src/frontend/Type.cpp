#include "minic/frontend/Type.hpp"

namespace minic {
namespace {
bool sameType(const std::shared_ptr<const Type>& lhs, const std::shared_ptr<const Type>& rhs) {
    return lhs == rhs || (lhs && rhs && *lhs == *rhs);
}
}  // namespace

Type Type::intType() { return Type{Int{}}; }
Type Type::voidType() { return Type{Void{}}; }

Type Type::array(std::int32_t size, Type element) {
    return Type{Array{size, std::make_shared<const Type>(std::move(element))}};
}

Type Type::pointer(Type pointee) {
    return Type{Pointer{std::make_shared<const Type>(std::move(pointee))}};
}

Type Type::function(std::vector<Type> params, Type result) {
    return Type{Function{std::move(params), std::make_shared<const Type>(std::move(result))}};
}

bool operator==(const Type& lhs, const Type& rhs) {
    if (lhs.node.index() != rhs.node.index()) return false;
    if (auto a = std::get_if<Type::Array>(&lhs.node)) {
        const auto& b = std::get<Type::Array>(rhs.node);
        return a->size == b.size && sameType(a->element, b.element);
    }
    if (auto p = std::get_if<Type::Pointer>(&lhs.node))
        return sameType(p->pointee, std::get<Type::Pointer>(rhs.node).pointee);
    if (auto f = std::get_if<Type::Function>(&lhs.node)) {
        const auto& g = std::get<Type::Function>(rhs.node);
        return f->params == g.params && sameType(f->result, g.result);
    }
    return true;  // Int and Void have no fields.
}

bool operator!=(const Type& lhs, const Type& rhs) { return !(lhs == rhs); }

std::optional<Type> subscript(const Type& type) {
    if (auto array = std::get_if<Type::Array>(&type.node); array && array->element)
        return *array->element;
    if (auto ptr = std::get_if<Type::Pointer>(&type.node); ptr && ptr->pointee)
        return *ptr->pointee;
    return std::nullopt;
}

Type decay(const Type& type) {
    if (auto array = std::get_if<Type::Array>(&type.node))
        return Type{Type::Pointer{array->element}};
    return type;
}
}  // namespace minic
