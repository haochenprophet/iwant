# 77 P80：code_tree 语言增强（JS 箭头函数 / Go var·const / Python 装饰器）

> 前置：P69 语言画像数据化（[66-p69-lang-profile.md](66-p69-lang-profile.md)）、P71 tree_find 子串匹配
> （[67-p70-tree-find.md](67-p70-tree-find.md)）、P78 tree→opt 一体化（[75-p78-tree-opt.md](75-p78-tree-opt.md)）。
> P69 §5 与 P78 §6 遗留清单第 3 项：JS 箭头函数、Go `var`/`const` 行、Python 装饰器尚未建模
> （[66-p69-lang-profile.md:49](66-p69-lang-profile.md)、[75-p78-tree-opt.md:188](75-p78-tree-opt.md)）。
> 实现：tree-worker3（`src/code/code_tree.cpp`、`src/code/code_tree.h`、三个新样例）；文档：doc-worker6；
> 构建、smoke、回归由 Lead 集成（实测数字见 §4 占位）。行号为 P80 改动后基线（`code_tree.cpp` 1,240 行）。

## 1. 背景：画像齐全，三类语法仍会退化

- P69 让 `code_tree` 的语言画像数据化（`lang_profile` 表 + `knowledge/lang_profile.kdb`），8 语言基础结构可用：
  容器类/函数/变量/参数已能识别。但 `build_braces`/`build_indent` 仍是**词法级启发式**
  （`src/code/code_tree.cpp:469-762`、`:779-907`），以下三类会退化（**P79 基线实测**，
  用改前 `code_cli.exe` 跑新样例）：
  - **JS 箭头函数**：`const add = (a, b) => a + b;`。JS 画像把 `const/let/var` 列在 type_words
    （`:267`），于是走“类型词 + 名字”旧分支（`:704-745`）→ `tree_arrow.js` 输出
    `Variable add : const`、`Variable mul : let`，**没有 Function 节点**：
    `tree_items=5 tree_functions=1 tree_variables=2`，`tree_find ... Function add` 选不中。
  - **Go var/const**：`var count int = 3`。更糟的是 `package` 行跳过循环只以类词/`func`/`type`
    为终止（P80 收紧在 `:502-508`），`var`/`const` 行被整段吞掉：`tree_go_var.go` 基线
    `tree_items=4 tree_functions=1 tree_variables=0`，`count`/`name` 完全无节点。
    即使没有 `package` 行，旧“类型词 + 名字”分支也会把 `var` 当类型、值捕获只认 `;`（Go 无分号，
    非 Python 的 `scan_c_like()` 直接跳过换行，`src/code/code_lexer.cpp:74-75`），值会吞到文件尾。
  - **Python 装饰器**：`@decorator`。Python 词法已把 `@` 归为标点（`src/code/code_lexer.cpp:378`），
    但 `build_indent` 没有 `@` 分支（`:779-907`），装饰器被静默忽略：
    `tree_decorator.py` 基线 `tree_items=9 tree_classes=1 tree_functions=2 tree_variables=1
    tree_parameters=4`，Decorator 节点数为 0，也不记录绑定关系。
- 三者共同点：tree 侧独立扫描，不影响 parser/opt/gen（`src/code/code.cpp:537-558`）；
  因此只动 tree 构建器，`tree`/`tree_find` 的 CLI 语法、dump/stats/JSON 结构都不变。
- 目标：三类语法各产出可查询节点；P79 的 432 项 smoke 零回归 + 新增 3 项（见 §4）。

## 2. 设计

### 2.1 共同约束

- **按文本匹配，不依赖 keyword 分类**：tree 样例常用 `knowledge/cpp.kdb` 做词表（smoke 即如此），
  JS/Go 的 `const`/`var` 在不同 kdb 里可能是 identifier；沿用 P79 §2.1 的结论，规则判断用 token
  文本 + 语言画像（`p.lang`/`p.name_first`），不判 `code_keyword`。
- **节点统一走 `add_item()`**（`:165-184`）：line/col 取触发 token 的 1-based 位置，depth/parent/kids 与
  `path_of()`/JSON（`:979-999`、`:1090-1126`）自动成立，dump/stats/JSON 结构无需改。
- **不吞后续声明**：每条规则生成节点后把循环下标 `i` 停在“本声明最后一个 token”，让下一个声明仍
  被外层循环看到；所有值/参数扫描都有终止条件（关键字、`;`、`}`、换行、60 字符上限）。
- **新规则优先于旧分支**：插在“类型词/名字”旧分支（`:704-745`）之前；未命中即回落旧分支，
  因此 `const x = 1`、`name := v`、`int x = 1` 等既有行为不变。

### 2.2 JS 箭头函数（`build_braces`，javascript/typescript 画像）

- **识别条件**：新增 `is_js_arrow()`（`:85-130`）与语言判定 `is_js_lang()`（`:10-15`）：
  - 触发词文本 ∈ {`const`,`let`,`var`}（JS 画像 type_words 子集，`:267`），后接 identifier 名字、
    再接 `=`；前缀修饰词 `export`/`default`/`static` 等沿用 modifier 跳过（`:269`、`:527`）；
  - `=` 之后向前看：`(` … `)` 平衡括号后紧跟 `=>`（括号箭头），或 identifier 后紧跟 `=>`
    （单参箭头）。注意词法把 `=>` 拆成 `=` + `>` 两个 operator token（`src/code/code_lexer.cpp:52-53`、
    `:165`），helper 按两个 token 判断，不依赖 `=>` 单独成 token。
- **生成节点**：`Function`，name=变量名，type=`arrow`（与 `function plain` 的 type=`function` 区分），
  line/col 取 `const`/`let`/`var` token（`:573-598`）。
- **参数处理**：括号形式复用 `parse_params()`（`:408-467`）从 `(` 解析，生成 Parameter 子节点并推进
  到 `)` 之后；单参形式直接 `add_item(..., "Parameter", <x>, "", ...)`。
- **不吞后续声明**：只消费到 `=>`；若 body 首 token 是 `{` 则 `pending=fn`，让函数体 `{` 与既有
  scope/pending 逻辑衔接；表达式 body 则 `pending=-1`，body token 由外层循环跳过（不建节点）
  （`:584-596`）。未命中 `=>` 时完整回落旧变量分支。
- **不破坏**：`const x = 1;` 仍生成 Variable；class 内 `add(...)` 方法识别（`:599-612`）不变。

### 2.3 Go `var`/`const`（`build_braces`，`p.name_first`）

- **识别条件**：`p.name_first`（Go 画像，`:285`）且 token 文本为 `var`/`const`；
  形如 `var|const <name> [<type>] [= <value>]`（`:614-655`）。
- **生成节点**：`Variable`，name=名字；有显式类型时 type=类型 token（`var count int` → `count : int`）；
  无类型时 type=触发词（`var`/`const`），value=初始化摘要（≤60 字符，可空）。
- **参数处理（类型/值槽）**：触发词不是类型，先取名字；下一个 token 若 `is_type()` 且不是
  `var`/`const` 就作为显式类型，否则 type 用触发词；`=` 后收集值摘要。
- **不吞后续声明**（两处关键修复）：
  1. `package` 行跳过循环的终止词加入 `var`/`const`（`:502-508`），否则 `package main` 会把
     `var`/`const` 整段吞掉；
  2. 值扫描终止于 `is_go_decl_end()`（`:17-27`）：`func`/`var`/`const`/`type`/`return`/`if`/`else`/
     `for`/`range`/`switch`/`case`/`default`/`select`/`defer`/`go`/`break`/`continue`/`goto`/
     `fallthrough`/`package`/`import`、`}`/`;` 或 EOF，扫描在终止 token 前停下，`i` 回退到终止
     token，`func total(...)` 仍由函数分支（`:553-572`）生成。
- **附带加固**：“name type” 旧分支的终止条件增加“下一 token 换行”（`:665` 的 `toks[nk].line > type.line`），
  避免跨行把下一行语句当同一声明。
- **不破坏**：`count := 1` 短声明（`:683-703`）、struct 内 `name int` 字段（`:656-672`）、
  `package main` 跳过（`:502-508`）保持原有结果。

### 2.4 Python 装饰器（`build_indent`）

- **识别条件**：token 为 `code_punct` `@`（`src/code/code_lexer.cpp:378`，本轮不改词法），且位于语句级
  起点——新增 `is_py_line_start()`（`:30-40`）：向前跳过注释/错误 token 后，前一个是
  `code_newline`/`code_indent`/`code_dedent` 或已是序列首 token。`@` 只在此上下文触发，表达式中的
  `@`（矩阵乘）不建节点。
- **生成节点**：`Decorator`（新 kind），name=`@`+点链（`@decorator`、`@a.b.c`；`.name` 后继续拼接），
  line/col 取 `@`；实参括号 `(...)` 只做配对跳过，原始 token 以空格拼接存入 value（≤60 字符，
  遇换行/缩进变化即停），不建 Parameter（`:814-854`）。
- **参数处理**：装饰器实参不生成节点（启发式定位即可）；`def` 的函数参数仍走 `parse_py_params()`
  （`:764-777`）。
- **绑定（不吞后续声明）**：装饰器行扫描到 `code_newline` 即停，不消费 `def`/`class` token；装饰器
  节点先挂在当前作用域并进 pending 列表，紧随的 `class`/`def` 节点创建后调用
  `bind_decorators()`（`:157-163`）用 `move_item()`（`:133-155`）把它们重新挂到目标 kids
  （`:860`、`:871`）。dump/JSON 中表现为 `Function hello → Decorator @decorator`、
  `Class Demo → Decorator @cls_decorator`；若装饰器后不是 class/def（普通语句/文件尾），则停留在
  当前作用域，保证不丢节点也不误绑。
- **不破坏**：普通赋值 `x = 1`（`:890-905`）、class/def/参数解析不变；`help` 的 node kinds 增加
  `Decorator`（`:1186`），`CodeTreeItem::kind` 注释同步（`src/code/code_tree.h:14`）。

## 3. 样例与预期节点

新增三个样例（`ai/code-package/validation/samples/`）：`tree_arrow.js`、`tree_go_var.go`、
`tree_decorator.py`；smoke 断言在 `ai/code-package/validation/smoke.ps1:1042-1047`。

`tree_arrow.js`：

```javascript
const add = (a, b) => a + b;
let mul = (x, y) => x * y;
function plain(c) {
	return c;
}
```

`tree_go_var.go`：

```go
package main

var count int = 3
const name string = "x"

func total(a int, b int) int {
	return a + b
}
```

`tree_decorator.py`：

```python
@decorator
def hello(name):
    return name

@cls_decorator
class Demo:
    def add(self, a, b):
        total = a + b
        return total
```

| 样例 | 预期节点（dump/JSON 可见） | smoke 断言 |
| --- | --- | --- |
| `tree_arrow.js` | `Function add : arrow`（kids `Parameter a`/`Parameter b`）、`Function mul : arrow`（x/y）、`Function plain : function`（c）；**不再有 `Variable add`**；结构推导 `tree_items=9 tree_functions=3 tree_variables=0 tree_parameters=5` | `tree js arrow`：`Function add` 且 `tree_functions=3`（`smoke.ps1:1042-1043`） |
| `tree_go_var.go` | `Variable count : int = 3`、`Variable name : string = "x"`、`Function total : func`（Parameters a/b）；**不再吞 `var`/`const` 行，也不吞 `func total`**；结构推导 `tree_items=6 tree_variables=2 tree_functions=1 tree_parameters=2` | `tree go var`：`Variable count : int` 且 `Function total`（`smoke.ps1:1044-1045`） |
| `tree_decorator.py` | 2 个 `Decorator @...`（`@decorator` 绑 `Function hello`、`@cls_decorator` 绑 `Class Demo`）、`Class Demo`、`Function hello`、`Function add`、`Variable total`；结构推导 `tree_items=11 tree_classes=1 tree_functions=2 tree_variables=1 tree_parameters=4` | `tree python decorator`：`Decorator` 出现 ≥2 次，且含 `Class Demo`、`Function hello`（`smoke.ps1:1046-1047`） |

## 4. 使用与验证（Lead 集成填写）

### 4.1 命令

`code_cli.exe` 指 `ai\code-package\validation\code_cli.exe`（在仓库根执行时写全相对路径）。tree 的语言由
扩展名推断（`.js`→javascript、`.go`→go、`.py`→python，`src/code/code_tree.cpp:186-201`），kdb 与语言词法
配套（Python 必须用 `py.kdb`，否则不走 `scan_python`）。

```powershell
code_cli.exe tree ai\code-package\validation\samples\tree_arrow.js ai\code-package\validation\knowledge\cpp.kdb
code_cli.exe tree ai\code-package\validation\samples\tree_go_var.go ai\code-package\validation\knowledge\cpp.kdb
code_cli.exe tree ai\code-package\validation\samples\tree_decorator.py ai\code-package\validation\knowledge\py.kdb

# 可选：JSON 导出里核对 Decorator 节点
code_cli.exe tree ai\code-package\validation\samples\tree_decorator.py `
  ai\code-package\validation\knowledge\py.kdb python %TEMP%\tree_decorator.json
```

### 4.2 期望与门禁

P79 基线（改前 exe 实测）→ P80 实测（Lead 集成）：

| 样例 | P79 基线（实测） | P80 期望 |
| --- | --- | --- |
| `tree_arrow.js` | `tree_items=5 tree_functions=1 tree_variables=2`（add/mul 是 Variable） | `tree_items=9 tree_functions=3 tree_variables=0 tree_parameters=5`；`Function add : arrow`（实测：items=9 functions=3 variables=0 parameters=5） |
| `tree_go_var.go` | `tree_items=4 tree_functions=1 tree_variables=0`（var/const 被 package 跳过吃掉） | `tree_items=6 tree_variables=2 tree_functions=1 tree_parameters=2`；`Variable count : int = 3`、`Function total`（实测：items=6 variables=2 functions=1 parameters=2） |
| `tree_decorator.py` | `tree_items=9 tree_classes=1 tree_functions=2 tree_variables=1 tree_parameters=4`，Decorator=0 | `tree_items=11 tree_classes=1 tree_functions=2 tree_variables=1 tree_parameters=4`，Decorator=2（实测 `Decorator @decorator` / `@cls_decorator`） |

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning | **0/0；build_gen ok** |
| `smoke.ps1` | P79 基线 432 + 新增 3 项（`tree js arrow`/`tree go var`/`tree python decorator`）= 435，`fail=0` | **pass=435 fail=0** |
| 既有样例 | `tree_sample.js/go/py`、`tree_sample.cpp` 等统计零回归 | **SAME×7（逐行一致）** |
| `capability_check.py` | 仅 note 变化，`total=21 supported=20 partial=0 planned=1` | **实测 `capability=ok total=21 supported=20 partial=0 planned=1`** |
| `tree_languages_check.py` | 不变，`languages=8` | **实测 `tree_languages_check=ok languages=8`** |

## 5. 限制（如实）

- **整体仍是词法级启发式**：不看完整语法/语义，跨行、嵌套、复杂表达式可能误判或漏判；tree 结果
  与 parser/AST 是两套行号与两套节点，不互相校验。
- **JS 箭头只覆盖简单赋值形态**：`const|let|var <name> = <params> => ...`；`async` 箭头、默认参数/
  剩余参数、解构参数、嵌套箭头、对象字面量返回（`=> ({...})`）不保证建模；箭头 body 只识别到语句/
  块边界（`{` 起函数体时挂 pending，否则只跳过 token），body 内部不生成节点。
- **Go 只覆盖单名声明**：`var`/`const` 单名（无 `var ( ... )` 分组、无多名字 `var a, b int`）；
  显式类型只认 `is_type()` 可识别的词（内建类型词或首字母大写的标识符），小写自定义类型
  `var x mytype` 仍记为 `var`/`const`；`var f = func() {}` 遇 `func` 立即终止，匿名函数字面量值不捕获；
  值摘要最多 60 字符。
- **Python 装饰器仅绑定紧随声明**：`@name[.name][(...)]` 只登记名字，实参以原始文本存 value、不做
  语义；实参跨行/超过 60 字符会被截断；装饰器只绑定紧随其后的 `class`/`def`，中间出现普通语句则
  停留在当前作用域；不支持 `async def` 装饰器语义、类内属性装饰器语义与装饰器链求值；装饰器
  节点必须先挂在作用域再 `move_item()` 重挂，顺序依赖扫描顺序（无环）。
- **stats 不新增 Decorator 计数**：`stats()`（`:1040-1073`）没有 `tree_decorators` 字段，Decorator
  只在 dump/JSON/`tree_find` 可见；为避免破坏既有 `tree_...=` 输出格式，本轮不加字段。
- **不参与 check/gen/opt**：新节点只服务 tree/tree_find 查询与 JSON 入库，不改变代码生成或优化。

## 6. 下一轮建议（P81）

1. **`code_tree_node` 查询 CLI**：把 tree JSON 入库后支持按 kind/name/行区间查询（P79 §6 遗留），
   减少 tree→opt 对重新扫描源码的依赖。
2. **Pass 统计趋势**：`opt_stats`/`opt_range`/`skipped`/`rule_counts` 落库并按轮次比较（P78 §6 遗留）。
3. **C++ 构造/析构/声明式成员**：P79 只支持类声明骨架，构造函数/析构函数、类内原型、限定符、
   初始化列表仍缺失（[76-p79-class-parser.md:156-176](76-p79-class-parser.md)）；在 parser 侧补语法，
   tree 侧同步补 `Constructor`/`Destructor` 节点。
4. **可选小项**：`stats()` 增 `tree_decorators` 字段（需同步 smoke/文档）；JS `async` 箭头与解构参数；
   Go 分组 `var ( ... )`；`--profile` CLI 参数替代 `CODE_LANG_PROFILE` 环境变量（P69 遗留）。

## 7. 版本

- 改动文件：`src/code/code_tree.cpp`（新增 `is_js_lang`/`is_go_decl_end`/`is_py_line_start` 静态 helper、
  `is_js_arrow`/`move_item`/`bind_decorators` 私有方法，JS 箭头/Go var·const/Python 装饰器三类规则，
  `package` 跳过与 name-type 终止条件加固，help node kinds 加 `Decorator`）；
  `src/code/code_tree.h`（3 个私有方法声明、kind 注释加 Decorator）；
  新增样例 `ai/code-package/validation/samples/tree_arrow.js`、`tree_go_var.go`、`tree_decorator.py`；
  `src/code/code_lexer.cpp` 未改（`@` 早已是 py 标点）。
- 文档：`doc/code-database/77-p80-tree-lang-enhance.md`（本文）
- capability：`ai/code-package/validation/capability.json` 仅更新 `tree-languages` 的 note（不改 status/数量）
- smoke：P79 432 + 新增 3 项 = **实测 435/435 PASS**
- commit：`Add arrow funcs and var declarations to code tree`
- tag：`code-package-p80`
