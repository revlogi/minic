#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace minic {

// Semantic types are shared across expressions, unlike the uniquely owned AST.
struct Type {
    struct Int {};
    struct Void {};
    struct Array {
        std::int32_t size;
        std::shared_ptr<const Type> element;
    };
    struct Pointer {
        std::shared_ptr<const Type> pointee;
    };
    struct Function {
        std::vector<Type> params;
        std::shared_ptr<const Type> result;
    };
    using Kind = std::variant<Int, Void, Array, Pointer, Function>;
    Kind node;

    explicit Type(Kind kind) : node(std::move(kind)) {}

    static Type intType();
    static Type voidType();
    static Type array(std::int32_t size, Type element);
    static Type pointer(Type pointee);
    static Type function(std::vector<Type> params, Type result);
};

bool operator==(const Type& lhs, const Type& rhs);
bool operator!=(const Type& lhs, const Type& rhs);

// One index removes one array or pointer layer. Other types cannot be indexed.
[[nodiscard]] std::optional<Type> subscript(const Type& type);
// Only the outermost array becomes a pointer; all other types are unchanged.
[[nodiscard]] Type decay(const Type& type);

// Arrays are flat, in row-major order. Their dimensions live on the declaration.
using ConstValue = std::variant<std::int32_t, std::vector<std::int32_t>>;

}  // namespace minic
