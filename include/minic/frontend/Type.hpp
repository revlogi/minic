#pragma once

#include <cstdint>
#include <memory>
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
};

// Arrays are flat, in row-major order. Their dimensions live on the declaration.
using ConstValue = std::variant<std::int32_t, std::vector<std::int32_t>>;

}  // namespace minic
