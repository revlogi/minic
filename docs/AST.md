# AST 设计

[AST.hs](AST.hs) 是 MiniC AST 的类型规范，可对照 C++ 实现 [AST.hpp](../include/minic/frontend/AST.hpp) 阅读。

整棵树采用 Trees That Grow（TTG）风格，以编译阶段 `Pass` 为类型参数，只让随阶段变化的字段不同，避免为每个阶段复制整套 AST 定义。

## 阶段与扩展点

`Pass` 分为 `Parsed`、`Resolved` 和 `Typed` 三个阶段：

| 扩展点       | `Parsed`          | `Resolved`          | `Typed`      | 说明                           |
| ------------ | ----------------- | ------------------- | ------------ | ------------------------------ |
| `XName p i`  | `Name`            | `Binding i`         | `Binding i`  | `i` 为 `VarId` 或 `FuncId`，保留位置 |
| `XIntLit`    | `String`          | `String`            | `Int32`      | 词法阶段保留原文，类型阶段求值  |
| `XExpr`      | `()`              | `()`                | `Type`       | 为每个表达式附上语义类型        |
| `XDim`       | `Expr 'Parsed`    | `Expr 'Resolved`    | `Int32`      | 数组声明和数组形参的维度        |
| `XConstInit` | `InitVal 'Parsed` | `InitVal 'Resolved` | `ConstValue` | 常量和全局变量的编译期初值        |

几点约定：

- **语法类型与语义类型分离**：`BType` 和 `FuncType` 只描述源码写法；语义分析引入 `Type`（`IntType`、`VoidType`、`ArrayType`、`PointerType`、`FunctionType`），用来表示数组降维、参数退化等语义结果。
- **只在必需处替换为常量值**：不在每个 `Expr` 上缓存 `Maybe Int32`，避免混淆语言要求的 `ConstExp` 与优化性质的常量折叠。在 `Typed` 阶段，数组维度（`Def.dims`、`ArrayParam`）求值为 `Int32`，常量和全局变量的显式初值求值为 `ConstValue`。
- **数组形参维度也是常量**：SysY 不支持变长数组，`void f(int a[][3][4])` 中除省略的第一维外，其余维度均按 `XDim` 在编译期求值为正整数。

## 全局声明与局部声明

SysY 中全局变量没有运行时初始化阶段，进入 `main` 前就必须确定静态初始值（未写初值则默认全零初始化）。因此，全局变量与常量一样，显式初值必须能在编译期求值：

```c
const int N = 10;
int a = N * 2;      // 合法：编译期可求值
int b = a;          // 非法：a 不是 const
```

`TopLevel p` 用 `GlobalConst` 和 `GlobalVar` 表示全局声明，`Decl p` 只用于块内声明。两者共用 `Def p init`，通过 `init` 区分初值能否省略、是否必须在编译期求值：

| 声明 | `Def` 的 `init` 参数 | `Typed` 阶段的初值类型 |
| --- | --- | --- |
| 全局常量 `GlobalConst` | `XConstInit p` | `ConstValue` |
| 全局变量 `GlobalVar` | `Maybe (XConstInit p)` | `Maybe ConstValue` |
| 局部常量 `ConstDecl` | `XConstInit p` | `ConstValue` |
| 局部变量 `VarDecl` | `Maybe (InitVal p)` | `Maybe (InitVal 'Typed)` |

`Nothing` 在 `GlobalVar` 中表示隐式零初始化，在 `VarDecl` 中则表示未初始化。只有局部变量在 `Typed` 阶段仍保留初始化表达式或列表，供运行时求值。

## 已知边界与待定项

### 构造器级扩展点：显式记录隐式转换（候选方案）

现有五个扩展点决定**字段存什么**。TTG 还可以决定**某个阶段允许出现哪些节点**。例如，源码中没有数组退化的语法，但类型检查器可以在 `Typed` 阶段插入转换节点，让 IR 生成直接读取转换结果，而不必根据调用上下文重新判断。

以 `int x[2][3]` 传给形参 `int a[][3]` 为例，`f(x)` 的实参子树可以表示为：

```text
ArrayToPointerDecay : Pointer(Array(3, Int))
└── LValExpr x      : Array(2, Array(3, Int))
```

内层保留 `x` 的原始类型，外层只将最外维数组退化为指针。`decay` 计算转换后的类型，转换节点记录这次转换发生在哪里。

可以在 [AST.hs](AST.hs) 的 `ExprKind p` 中增加一个分支 `| XExprKind (XXExprKind p)`，由类型族决定该分支的载荷：

```haskell
import qualified Data.Void as V

type family XXExprKind (p :: Pass) where
  XXExprKind 'Parsed   = V.Void
  XXExprKind 'Resolved = V.Void
  XXExprKind 'Typed    = TypedExprExt

data TypedExprExt
  = ArrayToPointerDecay (Expr 'Typed)
  | LValueToRValue (Expr 'Typed)
```

`()` 有一个值，适合表示字段不携带信息；`V.Void` 没有构造器，因此前两个阶段无法构造出有效的扩展节点。C++ 中可以让 `ExprKind` 在 `Typed` 阶段才把转换节点加入 `std::variant`。不要用 `std::monostate` 占位，它仍然是可构造的分支。

目前只记录设计，不改变 AST。实现类型检查和 IR 生成时，再决定哪些转换需要显式保留。

### `-2147483648`（`INT32_MIN`）的处理

`XIntLit 'Typed` 为有符号 `Int32`，而 `-2147483648` 在 `Parsed` / `Resolved` 阶段会被解析为：

```haskell
Unary Neg (IntLit "2147483648")
```

字面量 `"2147483648"` 本身超出 `Int32` 上界 `2147483647`。`Resolved -> Typed` 转换时需要在 `Unary Neg` 处特判该形式，将其直接折叠为 `IntLit (-2147483648)`；其余独立出现的 `IntLit` 仍按 `[0, 2147483647]` 检查溢出。

### `InitVal` 缺少 `SourceLocation`

目前 `InitVal` 未包裹 `Located`：

```haskell
data InitVal p
  = InitExpr (Expr p)
  | InitList [InitVal p]
```

如果后续需要对初始化列表本身精准报错（例如标量使用 `{1}`、数组初始化嵌套过深或元素过多），缺少 `{` 的位置信息。进入类型检查前可考虑给 `InitVal` 加上 `SourceLocation`（或至少在 `InitList` 上记录 `{` 的位置）。

### `ConstValue` 的扁平存储

[AST.hs](AST.hs) 中 `ConstArray [Int32]` 按行优先（row-major）扁平存储数组初值，维度信息单独保存在 `Def.dims` / `ArrayType` 中，C++ 落地时对应 `std::vector<int32_t>`，避免逐元素嵌套 `std::variant`。如果后续遇到超大且几乎全零的常量数组（如 `const int a[100000] = {1};`），也可以在此基础上改成稀疏表示或省略尾部零。
