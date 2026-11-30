# 65 P68：Ccode_tree 多语言代码树

> 前置：P67 第十一轮回归。本轮按用户要求完善 `code_tree`：为任意代码建立**可遍历树形结构**，
> 覆盖类/函数/变量/参数/控制/导入等元素，支持 C++/Java/Python/PHP 及同类语言。
> 验证：编译 0 warning；`smoke.ps1` **373/373 PASS**（+11 tree 断言）；actiongen 18 动作。

## 1. 设计（C++ 类对象）

`Ccode_tree : Object`，统一节点 `CodeTreeItem`：

| 字段 | 含义 |
| --- | --- |
| `kind` | Module/Class/Struct/Interface/Enum/Namespace/Trait/Impl/Type/Function/Variable/Parameter/Control/Comment/Import |
| `name/type/value` | 元素名、声明类型/关键字、初始化或签名摘要 |
| `line/col` | 源码位置 |
| `depth/parent/kids` | 树结构（扁平数组 + 子索引，O(1) 定位、可迭代） |

能力：
- **构建**：`build_file(path, lang)` → 词法（复用 `CcodeLexer`）→ 按语言族构建树；
  `build_tokens` 供上层复用。
- **遍历**：`traverse(order)` 前序非递归；`dump()` 缩进打印（含行号/类型/初始值）。
- **查询**：`find(kind,name)` / `find_all(kind)`。
- **统计**：`stats()` → `tree_items/classes/functions/variables/parameters/controls/comments/imports/max_depth`。
- **序列化**：`to_json()` / `export_json(path)`（节点含 parent/kids，供前端/DB 导入）。

## 2. 多语言支持

| 族 | 语言 | 结构规则 |
| --- | --- | --- |
| 大括号 | C/C++、Java、PHP、JS/TS、Go、Rust、C# | `class/struct/interface/enum/namespace/trait/impl` → 类节点；`type name(` → 函数；`function/func/fn` → 函数；类型+名字 → 变量；`{}` 作用域栈 |
| 缩进 | Python | `class`/`def` → 节点；INDENT/DEDENT → 作用域栈；赋值 → 变量；if/for/while 等 → 控制 |
| 特例 | PHP `$var` | 语句起始/修饰符后/赋值目标才计为变量（右值引用不重复计数） |
| 语言检测 | 显式参数 > 扩展名（`.cpp/.h/.java/.php/.py/.js/.ts/.go/.rs/.cs`） | `detect_lang` |

新增知识样例：`knowledge/java.kdb`、`knowledge/php.kdb`；样例 `samples/tree_sample.{cpp,java,php,py}`。

## 3. CLI

```powershell
code_cli.exe tree samples\tree_sample.cpp knowledge\cpp.kdb cpp out.json
# 0Module module : cpp @0:0
# 1  Class Demo : class @2:1
# 2    Variable count : int @4:2
# 3    Function add : int @5:6
# 4      Parameter a @5:14
# ...
# tree_language=cpp tree_items=9 tree_classes=1 tree_functions=1 tree_variables=3
#   tree_parameters=2 tree_controls=0 tree_comments=1 tree_imports=0 tree_max_depth=3
# tree_json=out.json bytes=...
```

实测多语言（stats）：

```
cpp     items=9  classes=1 functions=1 variables=3 parameters=2 comments=1
java    items=8  classes=1 functions=1 variables=2 parameters=2
php     items=8  classes=1 functions=1 variables=2 parameters=2
python  items=9  classes=1 functions=1 variables=2 parameters=3
```

## 4. 测试（373 项中 tree 相关 11 项）

- C++：exit0 / 统计 / `Class Demo` / `Function add` / JSON 文件 + JSON 合法性（python `json.load`）
- Java / PHP / Python 统计与关键节点；PHP `$count`/`$sum` 变量；缺失文件报错
- actiongen 18 动作（含 tree）全链路通过

## 5. 限制（如实）

- 词法级启发式：不做完整语法/语义分析；Java/C# 大写开头标识符按类型推断，复杂泛型/嵌套表达式可能多计或漏计。
- Rust `impl/trait` 结构、Go `type (...)` 分组、JS 箭头函数/对象字面量未建模。
- Python 装饰器、lambda、推导式、异步未建模。
- PHP 依赖词法器 `$` 标点（已加入 C-like punct），`<?php` 标签不生成节点。
- JSON 为扁平节点数组（parent/kids），未做 schema 版本化。

## 6. 下一轮建议（P69）

### code class
1. **语言画像数据化**：新增 `lang_profile`（语言/族/关键字集合）表与 JSON，`Ccode_tree` 从数据加载 profile，
   移除 C++ 内硬编码关键字列表（遵循 data-first）。
2. 增强解析：JS 箭头函数/对象字面量、Python 装饰器/async、Go `type` 分组、Rust `impl` 内部函数归属。
3. 提供 `tree find <kind> <name>` 子命令与 JSON schema 版本字段；与 `gen/opt` 打通（按函数节点生成/优化）。

### code database
1. `code_v3_lang_profile.sql`（lang/family/class_words/type_words/control_words/modifier_words）+ 种子（cpp/java/py/php/js/go/rs/cs）。
2. `package_profile` 增加 tree 统计列（classes/functions/variables）或将 tree JSON 入库（`code_tree_node` 表）。
3. tree JSON → `kdb_sql_sync` 风格的导出/校验工具。

**P69 建议**：先做 `lang_profile` 表 + 数据文件，`Ccode_tree` 改为数据驱动 profile（保留内置默认兜底），
补 JS/Go/Rust 样例与断言；再做 tree JSON schema 版本与 tree→DB 导入。
