#include <iostream>
#include <stdexcept>

#include "minic/frontend/Type.hpp"

namespace {
using namespace minic;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void arrayTests() {
    const auto i = Type::intType();
    const auto row = Type::array(3, i);
    const auto matrix = Type::array(2, row);
    check(i != Type::voidType(), "int and void must differ");
    check(matrix == Type::array(2, Type::array(3, Type::intType())), "array equality by address");
    check(matrix != Type::array(4, row), "ignored outer dimension");
    check(matrix != Type::array(2, Type::array(4, i)), "ignored inner dimension");
    check(subscript(matrix) == row && subscript(row) == i, "wrong array element type");
    check(!subscript(i) && !subscript(Type::voidType()), "indexed a scalar or void");

    // int a[2][3] decays to int (*)[3], not int **.
    const auto param = Type::pointer(Type::array(3, i));
    check(matrix != param, "equality must not apply decay");
    check(decay(matrix) == param && decay(matrix) == decay(Type::array(4, row)),
          "decay should discard only the first dimension");
    check(param != Type::pointer(Type::pointer(i)), "ignored pointee type");
    check(subscript(param) == row, "indexing an array parameter should yield a row");
    check(decay(row) == Type::pointer(i), "wrong scalar array decay");
    check(decay(param) == param && decay(i) == i, "decayed a pointer or scalar");
}

void functionTests() {
    const auto i = Type::intType();
    const auto v = Type::voidType();
    const auto p = Type::pointer(Type::array(3, i));
    const auto fn = Type::function({p, i}, v);
    check(fn == Type::function({Type::pointer(Type::array(3, i)), i}, Type::voidType()),
          "function equality by address");
    check(fn != Type::function({p, i}, i), "ignored result type");
    check(fn != Type::function({i, p}, v), "ignored parameter order");
    check(fn != Type::function({p}, v), "ignored parameter count");
    check(!subscript(fn) && decay(fn) == fn, "treated a function as an array");
}
}  // namespace

int main() {
    try {
        arrayTests();
        functionTests();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
