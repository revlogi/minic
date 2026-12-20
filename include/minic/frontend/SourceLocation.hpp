#pragma once

#include <cstddef>

namespace minic {

struct SourceLocation {
    std::size_t offset = 0;  // Byte offset in the original file.
    std::size_t line = 1;
    std::size_t column = 1;

    constexpr bool operator==(const SourceLocation& other) const noexcept {
        return offset == other.offset && line == other.line && column == other.column;
    }
    constexpr bool operator!=(const SourceLocation& other) const noexcept {
        return !(*this == other);
    }
};

}  // namespace minic
