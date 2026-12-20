# MiniC

C++17 编译器练习，目标为整数版 SysY → 自定义 IR → RV64 Linux。目前已实现 Lexer、Parser 和 AST。
不依赖 Python、LLVM 库或 Docker。语义分析和后端尚未实现。

```sh
make test
make tokens FILE=examples/sum.sy
make ast FILE=examples/sum.sy
printf 'return a[i] + f(2) * -3;\n' | ./build/minic --dump-tokens -
```

也可以直接运行 `cmake -S . -B build && cmake --build build`。`build/compile_commands.json`
供 clangd 使用。改动测试后执行 `make test`；只跑已编译的测试用 `ctest --test-dir build --output-on-failure`。

## Parser 的输入

```cpp
#include "minic/frontend/Lexer.hpp"

auto tokens = minic::tokenize("x = a[0x10] - 07;");
```

- 返回 `std::vector<minic::Token>`，总以一个 `TokenKind::Eof` 收尾。Parser 可以保留 token 数组和当前下标；不要推进到 EOF 之后。
- `kind` 用于判断语法类别；`lexeme` 拥有原始拼写，不依赖输入缓冲区寿命。
- `loc.offset` 从 0 开始，行列从 1 开始，列按字节计，CRLF 算一次换行。`LexError` 带错误起点。
- 识别十进制、八进制、十六进制整数；负号是独立 Token。词法层验证拼写，不转换数值、不判断 i32 越界。
- 跳过 `//`、非嵌套 `/* ... */` 和空白。运行时函数名（如 `getint`）按标识符处理。不解析预处理指令、字符串或浮点字面量，`float` 不是此子集的关键字。

## 读 Parser

```cpp
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"

auto program = minic::parse(minic::tokenize("int main(){ return 0; }"));
auto expr = minic::parseExpression(minic::tokenize("10-3-2"));
auto tree = minic::dumpAst(expr);  // (- (- 10 3) 2)
```

- 对照 [AST.hs](docs/AST.hs) 和 [AST.hpp](include/minic/frontend/AST.hpp)：`std::variant` 表示不同构造器，`std::unique_ptr` 用于直接递归的子节点。`Program` 和声明列表由解析器保证非空。
- AST 不依赖 `Token`。`Expr.loc` 指向字面量、标识符或运算符，`UnaryOp` 和 `BinaryOp` 区分一元与二元运算。`Stmt.loc` 指向语句起点，赋值语句则指向 `=`，`assign.target.name.loc` 指向左值的标识符。
- [Parser.cpp](src/frontend/Parser.cpp) 从 `parse → topLevel` 开始递归下降。`expressionStatement` 先读表达式，遇到 `=` 再检查左侧是否为 `LVal`。赋值不是表达式。
- `expression` 和 `condition` 分别从加法和逻辑或的绑定强度进入 `exprBP`。括号、实参、下标按 `Exp` 解析。`prefix` 处理原子、一元运算、调用和下标。
- 两个入口都要求读到 EOF。首个语法错误抛出带位置的 `ParseError`。递归解析限制为 256 层。常量求值、循环外的 `break` / `continue` 等检查留给语义分析。
- `./build/minic --dump-ast -` 从标准输入读取完整程序，每个顶层定义打印一行。更多括号树示例见 [ParserTest.cpp](tests/ParserTest.cpp)。
