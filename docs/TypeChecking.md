# Resolved AST → Typed AST 实施计划（已完成）

以 [AST.hs](AST.hs) 为类型规范，扩展点和初始化规则见 [AST.md](AST.md)。沿用 Resolver 的做法：读取上一阶段的树，构建新树，不原地修改输入。

1. **迁移 TTG**：把 `Ast<Identifier>` 改为 `Ast<Pass>`，按阶段选择名字、字面量、表达式类型、维度和常量初值的表示。区分全局和局部声明，提供 Typed AST 所需的数据定义。用编译期断言验证字段类型，保持 Parser、Resolver 和 AST dump 行为不变。
2. **语义类型系统**：为 `Type` 提供构造、结构相等、取元素类型和数组到指针退化等操作。测试多维数组、数组形参和函数签名。
3. **基础类型检查**：实现 `typeCheck(const Resolution&)`，按 `SymbolId` 查询类型，在检查函数体前登记签名。检查字面量、左值、运算、调用、赋值、条件、返回值和循环控制语句。
4. **常量与数组**：只在要求常量的位置求值。检查维度、下标和初始化列表，处理多维数组对齐与补零。常量及全局显式初值转为 `ConstValue`，局部变量保留运行时初始化树。
5. **诊断与验证**：增加 Typed AST dump、正确程序的结构测试和错误诊断用例，覆盖整数边界、数组形状和初始化错误。运行完整回归测试。

用 `make typed-ast FILE=examples/sum.sy` 查看结果。结构断言见 [TypeCheckerTest.cpp](../tests/TypeCheckerTest.cpp)，快照及错误位置见 [typechecker.txt](../tests/cases/typechecker.txt)。`make test` 运行完整回归测试。
