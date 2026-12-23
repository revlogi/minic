# MiniC

用 C++17 写的整数版 SysY 编译器练习。目前能分词、构造 AST、解析名字和做基础类型检查，下一步是生成自定义 IR，再编译到 RV64 Linux。

```sh
make test
make tokens FILE=examples/sum.sy
make ast FILE=examples/sum.sy
make typed-ast FILE=examples/sum.sy
make check FILE=examples/sum.sy
make symbols FILE=examples/sum.sy
```

也可以用 `cmake -S . -B build && cmake --build build` 构建。clangd 可直接使用 `build/compile_commands.json`。

`--check` 在名字绑定后调用 [typeCheck](src/frontend/TypeChecker.cpp)，构造 `TypedProgram`，检查表达式、调用、赋值、条件、返回语句和循环控制。不要求 `main`，也不分析所有路径是否返回。检查成功时静默退出，失败时返回 1，在标准错误流中标出首个错误。`--dump-symbols` 仍只做到名字绑定。

只在数组维度、常量初值和全局变量显式初值中求值，检查整数溢出、除零和常量数组下标越界。多维初始化列表中，嵌套的 `{...}` 必须从当前偏移处对齐的最大子数组开始。常量和全局数组的显式初值按行优先展开并补零；局部变量保留带类型的初始化树，缺省元素隐式为零。

`--dump-typed-ast` 通过类型检查后输出与 `--dump-ast` 同风格的前缀树。`#0` 等编号对应 `--dump-symbols` 的绑定，`(: 类型 表达式)` 标出每个表达式的类型。静态数组初值用 `(values ...)`，局部初始化列表用 `(list ...)`。

```sh
printf 'const int a[2]={3}; int f(){return a[0];}' | ./build/minic --dump-typed-ast -
```

```text
(const (def #0 (dims 2) (values 3 0)))
(func int #1 (params) (block (return (: int ([ #0 (: int 0))))))
```

文件名 `-` 表示从标准输入读取：

```sh
printf 'int f() {\n  return bad;\n}\n' | ./build/minic --check -
```

错误输出格式借鉴了 [chibicc](https://github.com/rui314/chibicc)，用 `^` 指向出错位置。

```text
-:2:   return bad;
              ^ undefined variable 'bad'
```

## 从源码到 AST

```cpp
#include "minic/frontend/Lexer.hpp"
#include "minic/frontend/Parser.hpp"

auto tokens = minic::tokenize("10-3-2");
auto expr = minic::parseExpression(tokens);
auto tree = minic::dumpAst(expr);  // (- (- 10 3) 2)
```

`tokenize` 保留每个 Token 的原文和起始位置，末尾附上 `Eof`。

[Parser](src/frontend/Parser.cpp) 用递归下降（recursive descent）解析声明和语句，用 Pratt parsing 解析表达式。`exprBP` 通过左右绑定强度表示运算符的优先级和结合性。

[AST.hpp](include/minic/frontend/AST.hpp) 用 `std::variant` 表示节点的不同构造器，用 `std::unique_ptr` 保存直接递归的子节点，可对照 [AST.hs](docs/AST.hs) 阅读。

## 名字绑定

同一段代码里的 `x` 不一定指同一个声明。用 `--dump-symbols` 可以看到每个 `x` 绑定到了哪里：

```sh
./build/minic --dump-symbols - <<'EOF'
int f(int x) {
    const int a = x, b = a + 3;
    { int x = b; x = x + 1; }
    return x;
}
EOF
```

[Resolver](src/frontend/Resolver.cpp) 的 `resolve` 把 `Ast<Pass::Parsed>` 转成 `Ast<Pass::Resolved>`，并在 [Resolution](include/minic/frontend/Resolver.hpp) 中一起返回解析后的程序、符号表和名字出现记录。树的结构不变，变量和形参的名字绑定到 `VarId`，函数名绑定到 `FuncId`。两种 ID 索引同一张声明表，但不能混用。

顶层声明和块内声明共用 `resolveDeclNode`。块内的 `Decl` 是 `std::variant<ConstDecl, VarDecl>`，`resolveDecl` 用 `std::visit` 配合函数重载分派：

```cpp
return std::visit([&](const auto& node) -> R::Decl { return resolveDeclNode(node); }, decl);
```

上例中的 `const int` 走 `ConstDecl` 重载。每个名字先 `declare`，解析完初始化器再 `define`。因此 `b` 可以引用 `a`，而 `a` 不能引用自己。

嵌套块用 `withScope` 引入新作用域：

```cpp
return withScope([&] { return resolveBlock(block); });
```

`withScope` 用 RAII 在离开时自动弹出作用域。块内的 `x` 绑定到局部变量 `#4`，`return x` 则重新指向形参 `#1`。形参与函数体最外层共享作用域，去掉内层花括号就会重名。

`lookup` 从内向外查找，还会区分变量和函数。例如局部变量 `f` 和外层函数 `f` 同名时，`f` 指向变量，`f()` 仍调用外层函数。见 [bindings.txt](tests/cases/bindings.txt) 和 [SysY 2022](https://gitlab.eduxiji.net/csc1/nscscc/compiler2026/-/raw/c84d735436a0e1fc1af5091713ecb2b8f58bc4d9/SysY2022-Language-Definition-V1-English.pdf) 的 Ident、CompUnit 和 Block。

## 添加测试用例

在 [tests/cases/](tests/cases/) 对应文件末尾追加用例。`===` 独占一行，表示新用例开始；`---` 分隔输入和预期。只改用例时无需重新编译，直接运行 `ctest --test-dir build --output-on-failure`。

| 文件                                                                    | 预期结果                                                          |
| ----------------------------------------------------------------------- | ----------------------------------------------------------------- |
| [lexer.txt](tests/cases/lexer.txt)                                      | 空格分隔的 Token 名称（含 `Eof`），或 `error 字节偏移 行:列`      |
| [expr.txt](tests/cases/expr.txt) / [parser.txt](tests/cases/parser.txt) | 表达式 / 完整程序的 S-expression 快照，或 `error 行:列: 诊断片段` |
| [resolver.txt](tests/cases/resolver.txt)                                | `ok` 或 `error 行:列: 诊断片段`，只检查名字绑定                   |
| [typechecker.txt](tests/cases/typechecker.txt)                          | `ok`、Typed AST 快照或 `error 行:列: 诊断片段`，只检查类型检查阶段               |
| [bindings.txt](tests/cases/bindings.txt)                                | 源码内标注声明和引用，分隔线后写 `bindings`                       |

例如，`resolver.txt` 只匹配本阶段的首个错误，行列从用例源码的 `1:1` 开始：

```text
===
int main(){ return missing; }
---
error 1:20: undefined variable 'missing'
```

要检查具体绑定，用 `=标签` 标记声明，用 `@标签` 标记引用。这样即使符号编号变化，用例也无需修改：

```text
===
int x /* =global */;
int main /* =main */() {
    { int x /* =local */; x /* @local */ = 1; }
    return x /* @global */;
}
---
bindings
```

每个标识符后只放一个标记。标签由字母、数字或下划线组成，声明标签不能重复。单跑绑定测试用 `./build/bindings_test tests/cases/bindings.txt`。

语法快照不会自动更新。修改文法后，先核对失败输出中的 `AST:`，再手动修改 `---` 后的预期并检查 `git diff -- tests/cases`。Token 原文和跨度测试见 [LexerTest.cpp](tests/LexerTest.cpp)，解析后 AST 中的绑定检查见 [ResolverTest.cpp](tests/ResolverTest.cpp)。
