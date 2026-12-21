# MiniC

C++17 编译器练习，目标为整数版 SysY → 自定义 IR → RV64 Linux。目前已实现 Lexer、Parser、AST 和名字绑定。
不依赖 Python、LLVM 库或 Docker。IR 生成和后端尚未实现。

```sh
make test
make tokens FILE=examples/sum.sy
make ast FILE=examples/sum.sy
make check FILE=examples/sum.sy
make symbols FILE=examples/sum.sy
printf 'return a[i] + f(2) * -3;\n' | ./build/minic --dump-tokens -
```

也可以直接运行 `cmake -S . -B build && cmake --build build`。`build/compile_commands.json`
供 clangd 使用。改动测试后执行 `make test`；只跑已编译的测试用 `ctest --test-dir build --output-on-failure`。

## 错误输出

词法、语法和名字绑定错误都写到标准错误流，打印出错行并用 `^` 指向错误位置。例如：

```text
-:2:   return bad;
              ^ undefined variable 'bad'
```

`-` 表示标准输入。

## Parser 的输入

```cpp
#include "minic/frontend/Lexer.hpp"

auto tokens = minic::tokenize("x = a[0x10] - 07;");
```

- 返回 `std::vector<minic::Token>`，总以一个 `TokenKind::Eof` 收尾。Parser 可以保留 token 数组和当前下标；不要推进到 EOF 之后。
- `kind` 用于判断语法类别；`lexeme` 拥有原始拼写，不依赖输入缓冲区寿命。
- `loc.offset` 从 0 开始，行列从 1 开始，列按字节计，CRLF 算一次换行。`LexError` 带错误起点。
- 识别十进制、八进制、十六进制整数；负号是独立 Token。词法层验证拼写，不转换数值、不判断 i32 越界。
- 跳过 `//`、非嵌套 `/* ... */` 和空白。不解析预处理指令、字符串或浮点字面量，`float` 不是此子集的关键字。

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
- 两个入口都要求读到 EOF。首个语法错误抛出带位置的 `ParseError`。递归解析限制为 256 层。语法分析只构造树，不查找名字。
- `./build/minic --dump-ast -` 从标准输入读取完整程序，每个顶层定义打印一行。

## 名字绑定

`--check` 在词法、语法分析后只检查名字绑定，成功时静默退出，失败时打印第一个错误的位置并返回 1。
不要求 `main`，不做类型、参数个数、数组布局或控制流检查，也不求常量值。
`--dump-symbols` 在检查通过后打印声明及绑定，`#` 是本次分析中的 SymbolId，
`@行:列` 是声明位置，`@字节偏移 -> #id` 包含声明、读取、赋值目标和调用。

```sh
printf 'int x; int main(){int x=1; {int x=2; x=x+1;} return x;}' | ./build/minic --dump-symbols -
printf 'int x = x;' | ./build/minic --check -
```

[Resolver](src/sema/Sema.cpp) 按源码顺序把 `Ast<Name>` 转成 `Ast<Binding>`。树的结构不变，每个名字都换成它在源码中的位置和对应声明的 ID。

以 `const int a = 2, b = a + 3;` 为例，从 `run → resolveDecl` 读起：

1. `declare(a)` 在当前作用域登记 `a → #0`。解析完 `2` 后，`define(a)` 允许后续引用它。
2. `declare(b)` 登记 `b → #1`。解析 `a + 3` 时，`resolveLVal` 调用 `lookup(a, SymbolKind::Variable)`，得到 `#0`。此时若引用 `b` 自身会报错。
3. `define(b)` 完成声明。`a + 3` 仍然是加法节点，不会被替换为 `5`。

`lookup` 从最内层作用域向外查找，跳过同名但种类不符的声明。找不到匹配声明时报 `undefined variable` 或 `undefined function`。同一层不能重名，内层可以遮蔽外层。函数名在解析函数体之前就已可用，因此支持直接递归。形参与函数体最外层共享作用域。退出作用域只移除名字映射，声明仍保存在 `symbols`。

```cpp
auto info = minic::analyze(minic::parse(minic::tokenize("const int a=2, b=a+3;")));
using R = minic::ResolvedAst;
const auto& defs = std::get<R::ConstDecl>(std::get<R::Decl>(info.program.front()));
const auto& sum = std::get<R::Binary>(std::get<R::Expr>(defs[1].initializer.node).node);
auto id = std::get<R::LVal>(sum.lhs->node).name.id;  // 等于 defs[0].name.id
const auto& declaration = info.symbols.at(id);       // a 的声明位置和原名
```
