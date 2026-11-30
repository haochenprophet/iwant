# 66 P69：语言画像数据化 + code_tree 语言扩展

> 前置：P68 多语言代码树（`65-p68-code-tree.md`）。本轮把语言画像从 C++ 硬编码改为**数据驱动**，
> 并新增 JS/Go/Rust 代码树支持与测试。验证：编译 0 warning；`smoke.ps1` **383/383 PASS**。

## 1. 数据驱动的语言画像

| 层 | 内容 |
| --- | --- |
| code database | `code_v3_lang_profile.sql`：`lang_profile` 表（lang/family/name_first/class_words/type_words/control_words/modifier_words）+ 8 语言种子（cpp/java/python/php/javascript/go/rust/csharp） |
| 数据文件 | `knowledge/lang_profile.kdb`：`profile <lang> <family> [name_first=1] class=.. type=.. control=.. modifier=..` |
| code class | `Ccode_tree::load_profiles(path)` 解析画像文件；`CODE_LANG_PROFILE` 环境变量启用；`make_profile` 优先数据、无数据回退内置默认 |
| 校验工具 | `lang_profile_check.py`：kdb ↔ SQL 逐语言、逐字段比对（family/name_first/四类词表） |
| 健壮性 | 画像文件 BOM 容错（UTF-8 BOM 跳过）；未知语言回退 cpp 内置画像 |

## 2. code_tree 语言能力扩展

| 语言 | 新增规则 | 实测（tree_sample） |
| --- | --- | --- |
| JavaScript | 类作用域内 `name(` → 方法（constructor/add）；`let/const/var` → 变量 | classes=1 functions=2 variables=1 |
| Go | `package` 行跳过；`name type` 字段（name_first）；`name := value` 短声明；`func name(params...)`；参数 `a int` 交换型 | classes=1 functions=1 variables=2 parameters=2 |
| Rust | `struct/impl/trait` 类节点；`fn` 函数；`name: type` 字段；`&self`/`a: i32` 参数；`let x = ...;` 变量 | classes=2（Struct+Impl）functions=1 variables=2 |
| 自定义语言 | 上述画像文件可为任意语言定义 class/type/control 词表 | `klass Foo { zw y; }` → Class Foo / Variable y |

新增样例：`tree_sample.js`、`tree_sample.go`、`tree_sample.rs`。

## 3. 实测

```powershell
$env:CODE_LANG_PROFILE='knowledge\lang_profile.kdb'
code_cli.exe tree samples\tree_sample.go knowledge\cpp.kdb
tree_language=go tree_items=8 tree_classes=1 tree_functions=1 tree_variables=2 tree_parameters=2 ...

python ai\code-package\tools\lang_profile_check.py
lang_profile_check=ok langs=8 sql=code_v3_lang_profile.sql kdb=lang_profile.kdb
```

## 4. 测试（383 项中本轮新增 10 项）

- JS：统计 + `Function constructor`
- Go：统计 + `Type Demo` + `Variable count : int`
- Rust：统计（2 类）+ `Impl Demo`
- 画像文件模式（`CODE_LANG_PROFILE` 指向 lang_profile.kdb）下 JS 结果一致
- 自定义画像 `langx`（临时文件）：`Class Foo` + `Variable y`
- `lang_profile_check` 退出 0

## 5. 限制（如实）

- 仍为词法级启发式：JS 箭头函数/对象字面量、Go `var/const` 行、Rust 宏/泛型、Python 装饰器/lambda/async 未建模。
- Go 首次声明 `var count int = 3` 的类型字段仍按 `var` 记录（非 `int`）。
- SQL 仅离线生成/比对，未连 MySQL 执行。
- 自定义画像仅通过环境变量选择，CLI 尚无 `--profile` 参数。

## 6. 下一轮建议（P70）

### code class
1. `tree find <kind> <name>` 子命令（复用 `find()`），输出匹配节点+路径；
2. tree JSON schema 版本字段（`"schema":"code_tree/1"`）与父路径 `path` 字段；
3. JS 箭头函数、Go `var/const` 声明、Python 装饰器解析增强；`--profile` CLI 参数替代环境变量。

### code database
1. `code_tree_node` 表（file/node/parent/kind/name/type/line）+ tree JSON 导入工具，建立"代码树入库→查询"链路；
2. `lang_profile` ↔ kdb 往返导出工具（类似 `opt_rules_export`）；
3. `capability.json` 增 `tree-languages` 能力项（8 语言状态矩阵）。

**P70 建议**：先做 `tree find` 子命令 + JSON schema/path 字段（易验证、直接提升可用性），再实现 `code_tree_node` 导入工具。
