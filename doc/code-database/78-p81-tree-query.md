# 78 P81：code_tree JSON 离线查询 tree_query.py

> 前置：P71 tree_find 子串匹配 + `code_tree_node.path`/`tree_stats`（[68-p71-tree-stats.md](68-p71-tree-stats.md)）、
> P78 tree→opt 一键脚本（[75-p78-tree-opt.md](75-p78-tree-opt.md)）、P80 tree 语言增强
> （[77-p80-tree-lang-enhance.md](77-p80-tree-lang-enhance.md)）。
> P78 §6 与 P80 §6 遗留清单第 1 项都是“`code_tree_node` 查询 CLI”
> （[75-p78-tree-opt.md:184-185](75-p78-tree-opt.md)、[77-p80-tree-lang-enhance.md:209-210](77-p80-tree-lang-enhance.md)）。
> P81 先做**离线 JSON 查询**这一级：不接数据库、不改 C++，只消费 `tree` 已导出的 `code_tree/1` JSON。
> 实现：treequery-worker（`ai/code-package/tools/tree_query.py`，只新增该脚本）；文档：doc-worker7；
> 构建、smoke、回归由 Lead 集成（实测数字见 §4）。

## 1. 背景：JSON 已有 path/index，却还得重扫源码

- `tree` 命令的 JSON 导出已经包含查询所需的全部字段（`src/code/code_tree.cpp:1090-1126`）：
  `schema=code_tree/1`、`language`、`nodes[]`，每个节点有
  `index/kind/name/type/value/path/line/col/depth/parent/kids`。
  其中 `path` 由 `Ccode_tree::path_of()`（`:979-999`）按 parent 链拼出，形如
  `Module module/Class Demo/Function add`；导出成功打印 `tree_json=<path> bytes=N`（`:1153-1170`）。
- 另一条查询通道 `tree_find`（P70/P71）查的是**现场扫描**结果：每次都要重新读源码 + kdb
  （用法 `code_cli.exe tree_find <source> <kdb> <kind> [name]`，`src/code/code_tree.cpp:1174-1175`），
  输出 `tree_match index= path= line= type=`（`src/code/code.cpp:611`），只支持“kind 精确 +
  name 精确→子串”（P71）：**没有 path 前缀过滤**；条数限制只能靠环境变量 `CODE_TREE_FIND_MAX` 截断
  （P72，`src/code/code.cpp:595-630`），命中 JSON 是 `code_tree_hits/1`
  （`src/code/code_tree.cpp:1128-1151`）而非 `code_tree/1`；也没有“拿一份导出 JSON 反复离线查”的入口。
- 但 tree JSON 早已是下游数据资产：P71 的 `tree_import.py` 把它导入 `code_tree_node`
  （[68-p71-tree-stats.md:27-34](68-p71-tree-stats.md)），P78 的 `tree_opt.py` 从 `tree_find` 行号出发。
  P81 要补的是“**拿到 JSON 之后**”的查询层：按 kind/name/path 组合筛选、可分页打印、可用退出码判空，
  不必为了看一眼树再装数据库或重跑扫描。
- 目标：一条 `python ai\code-package\tools\tree_query.py --json <tree.json> ...` 完成离线筛选；
  smoke 已在 `ai/code-package/validation/smoke.ps1:1048-1057` 预留三项断言
  （`tree query kind name` / `tree query path` / `tree query none`），本轮让它通过。

## 2. 设计

### 2.1 参数

`argparse`，`--json` 必填，其余可选（缺 `--json` 走 argparse 默认退出码 2）：

| 参数 | 必填 | 作用 |
| --- | --- | --- |
| `--json` | 是 | `code_cli.exe tree <src> <kdb> [lang] <json_out>` 导出的 `code_tree/1` JSON |
| `--kind` | 否 | 节点 kind 精确匹配（`Module`/`Class`/`Function`/`Variable`/`Parameter`/`Decorator` 等） |
| `--name` | 否 | 节点 name **子串**匹配，区分大小写（与 P71 `contains` 语义一致） |
| `--path` | 否 | 节点 `path` **前缀**匹配，区分大小写（`path_of()` 拼出的整串，如 `Module module/Class Demo`） |
| `--limit` | 否 | 打印条数上限，默认 `0` = 不限；必须是 ≥0 的整数（否则 argparse 退出 2）；只截断打印，不改变筛选总数 |
| `--strict` | 否 | 严格模式：缺字段/类型不符/重复 `index` 的节点按错误处理；默认宽松（缺字段取默认值 `0`/`""`，跳过非对象节点）。`schema` 两种模式都校验 |

### 2.2 筛选语义

- 读取 JSON 用 `json` 模块、UTF-8（`utf-8-sig`，兼容 BOM，坏字节按替换字符读取）；`json` 根必须是对象，
  `schema` 必须等于 `code_tree/1`（`tree_find` 的 `code_tree_hits/1` 会被拒绝），`nodes` 必须是数组，
  否则 `tree_query_error: ...`，退出 1。
- 取 `nodes` 数组，按 `index` 升序处理；**所有非空筛选条件 AND 组合**：
  `kind` 精确相等、`name` 子串包含、`path` 字符串前缀；条件全空 → 匹配全部节点。
- 每条节点只取 `index/kind/name/path/line` 五个字段：默认宽松（缺字段用默认值 `0`/`""`，
  非对象节点直接跳过）；`--strict` 下缺字段、字段类型不符、`index` 重复都直接报错。
- **`matches` 记实际打印条数（受 `--limit` 限制），`total` 记通过筛选的总数**；汇总行两个都打印，
  便于核对“还有多少没打印”。

### 2.3 输出格式与退出码

每条命中一行（顺序同 `index`）：

```text
tree_query_match index=4 kind=Function name=add path=Module module/Class Demo/Function add line=5
```

汇总行（`matches` = 打印条数，`total` = 筛选总数；默认不限条时两者相等）：

```text
tree_query=ok matches=1 total=1
```

无匹配（筛选总数为 0）：

```text
tree_query=none kind= name=zzz path=
```

失败（文件缺失/非法 JSON/schema 不符/`--strict` 校验失败等）：

```text
tree_query_error: ...
```

| 退出码 | 含义 |
| --- | --- |
| `0` | 至少 1 条命中，已打印 `tree_query=ok matches=N total=M` |
| `1` | 无匹配（`tree_query=none`）/ JSON 读取或解析失败 / schema 不符 / `--strict` 节点校验失败（`tree_query_error`） |
| `2` | 参数缺失或非法（argparse 默认行为，如缺 `--json`、`--limit` 非整数/负数） |

## 3. 使用示例

以下命令在仓库根执行；`code_cli.exe` 与 `samples/`、`knowledge/` 位于
`ai\code-package\validation\` 下。先生成一份 tree JSON（一次导出、多次查询）：

```powershell
ai\code-package\validation\code_cli.exe tree `
  ai\code-package\validation\samples\tree_sample.cpp `
  ai\code-package\validation\knowledge\cpp.kdb cpp %TEMP%\tree_sample.json
# → tree_json=... bytes=...
```

`tree_sample.cpp` 共 10 行、9 个节点（`ai/code-package/validation/samples/tree_sample.cpp:1-10`），
`Class Demo` 下有 `Function add`（带 `Parameter a`/`Parameter b`、`Variable sum`）。

### 3.1 kind + name（AND）

```powershell
python ai\code-package\tools\tree_query.py --json %TEMP%\tree_sample.json --kind Function --name add
```

期望：命中 1 条，`tree_query=ok matches=1 total=1`，`path` 为 `Module module/Class Demo/Function add`。**Lead 复核：PASS（实测 matches=1 total=1、path 一致）**

```text
tree_query_match index=4 kind=Function name=add path=Module module/Class Demo/Function add line=5
tree_query=ok matches=1 total=1
```

### 3.2 path 前缀

```powershell
python ai\code-package\tools\tree_query.py --json %TEMP%\tree_sample.json --path "Module module/Class Demo"
```

期望：`Class Demo` 整棵子树 6 个节点（Class + Variable count + Function add + 2 Parameter + Variable sum）
全部命中，`tree_query=ok matches=6 total=6`；换成 `--path "Module module/Variable"` 只命中 `Variable main_value`。**Lead 复核：PASS（实测 matches=6 total=6）**

```text
tree_query_match index=2 kind=Class name=Demo path=Module module/Class Demo line=2
tree_query_match index=3 kind=Variable name=count path=Module module/Class Demo/Variable count line=4
tree_query_match index=4 kind=Function name=add path=Module module/Class Demo/Function add line=5
tree_query_match index=5 kind=Parameter name=a path=Module module/Class Demo/Function add/Parameter a line=5
tree_query_match index=6 kind=Parameter name=b path=Module module/Class Demo/Function add/Parameter b line=5
tree_query_match index=7 kind=Variable name=sum path=Module module/Class Demo/Function add/Variable sum line=6
tree_query=ok matches=6 total=6
```

### 3.3 limit 截断打印

```powershell
python ai\code-package\tools\tree_query.py --json %TEMP%\tree_sample.json --kind Parameter --limit 1
```

期望：只打印 1 条 `tree_query_match`，汇总行 `tree_query=ok matches=1 total=2`
（`matches` 是打印条数，`total` 是筛选总数 `a`/`b` 两个参数）。**Lead 复核：PASS（--limit 1 → matches=1 total=2）**

```text
tree_query_match index=5 kind=Parameter name=a path=Module module/Class Demo/Function add/Parameter a line=5
tree_query=ok matches=1 total=2
```

### 3.4 无匹配

```powershell
python ai\code-package\tools\tree_query.py --json %TEMP%\tree_sample.json --name zzz
```

期望：输出 `tree_query=none kind= name=zzz path=`，退出 1（smoke 的 `tree query none` 断言即此路径）。**Lead 复核：PASS（exit 1、tree_query=none）**

## 4. 验证（Lead 集成填写）

```powershell
powershell -File ai/code-package/validation/build.ps1
powershell -File ai/code-package/validation/build_gen.ps1
powershell -File ai/code-package/validation/smoke.ps1
python ai/code-package/tools/capability_check.py
```

| 门禁 | 期望 | 实测 |
| --- | --- | --- |
| `build.ps1` / `build_gen.ps1` | 0 error / 0 warning（P81 无 C++ 改动，仅新增 Python 工具） | **0/0；未涉及 build_gen** |
| `smoke.ps1` | P80 基线 435 + 新增 3 项（`tree query kind name`/`tree query path`/`tree query none`）= 438，`fail=0` | **pass=438 fail=0** |
| `tree query kind name` | 退出 0，`tree_query=ok matches=1` 且含 `Function add`（`smoke.ps1:1052`） | **PASS** |
| `tree query path` | 退出 0，`tree_query=ok matches=`（`smoke.ps1:1054`） | **PASS（matches=6）** |
| `tree query none` | 退出 1，`tree_query=none`（`smoke.ps1:1056`） | **PASS** |
| `capability_check.py` | 新增 `tree-query` supported 一条：`total=22 supported=21 partial=0 planned=1` | 实测 `capability=ok total=22 supported=21 partial=0 planned=1` |

## 5. 限制（如实）

- **只查已导出的 JSON**：不重扫源码、不重读 kdb；JSON 与源码不同步时查询结果是**导出时刻**的旧树，
  需重新 `tree ... <json_out>` 刷新；也不接受 `tree_find` 的 `code_tree_hits/1` JSON（schema 不同）。
- **不接 SQL/数据库**：不读写 `code_tree_node`/`tree_stats`、不生成 SQL、不调 `tree_import.py`；
  “库内查询”仍走 MySQL（P71 §2 的示例 SQL），P81 只是补离线这一级。
  `--path` 是 `path_of()` 生成的整串前缀，不是文件/目录路径，也不支持 `%`/`*` 通配。
- **`--path` 前缀区分大小写**：直接字符串 `startswith`，`module module/...` 不会命中；同时
  `path` 用 `/` 分层，若节点 name 自身含 `/`（如 `operator/`），前缀语义会退化为普通字符串前缀。
- **`--name` 子串区分大小写**：仍是子串而非正则/glob/全词匹配；`--kind` 必须精确（`function`
  不等于 `Function`）；多条件只能 AND，不能表达 OR/NOT；`Comment`/`Block`/`Control`/`Import`
  等节点也参与匹配，不隐藏，需要时用 `--kind` 排除。
- **顺序与字段固定**：按 `index` 升序输出 `index/kind/name/path/line` 五个字段，无排序/字段投影/
  JSON 输出开关；`--limit` 只截断打印（`matches` 记打印数、`total` 记筛选总数），
  适合人看和 grep，不适合大数据集分页（需 `--limit/--offset`）。
- **默认宽松容错**：节点缺字段用默认值 `0`/`""`、非对象节点跳过、`index` 不要求唯一；导出文件损坏时
  可能查得到“补过默认值”的结果而不报错，需要严格校验时加 `--strict`。两种模式都不校验
  `kids`/`parent` 引用完整性（信任 `tree` 导出），也不校验 `language` 与节点内容是否一致。
- **仅 Python 3.8+ 标准库**：依赖 `json`/`argparse`；JSON 按 UTF-8 读取（`utf-8-sig` 兼容 BOM，
  非法字节以替换字符读出），坏字节/超深嵌套可能导致解析失败并按 `tree_query_error` 退出。

## 6. 下一轮建议（P82）

1. **`opt_stats` 落库**：把 `opt_stats folded/if_removed/identities/dead_removed/nodes_before/nodes_after/parse_errors`
   与 `opt_range first/last/skipped` 入表（`opt_stats` 或 `package_profile` 追加列），按轮次比较折叠率/跳过率
   （[75-p78-tree-opt.md:186-187](75-p78-tree-opt.md)、[77-p80-tree-lang-enhance.md:211](77-p80-tree-lang-enhance.md)）。
2. **`code_tree_node` SQL 模板**：把 `tree_query.py` 的三个筛选条件映射成参数化 SELECT/视图
   （`kind=`、`name LIKE '%...%'`、`path LIKE '...%'`、`LIMIT n`），与 `tree_import.py` 幂等导入配套，
   形成“JSON 离线查询 / SQL 库内查询”双通道（[68-p71-tree-stats.md:36-41](68-p71-tree-stats.md)）。
3. **C++ 构造/析构**：P79 只支持类声明骨架，构造/析构、类内原型、限定符、初始化列表仍缺失
   （[76-p79-class-parser.md:156-176](76-p79-class-parser.md)、[77-p80-tree-lang-enhance.md:212-214](77-p80-tree-lang-enhance.md)）；
   parser 侧补语法，tree 侧同步补 `Constructor`/`Destructor` 节点，`tree_query --kind` 才能筛到。
4. **可选小项**：`--offset`/`--sort`/`--format json`；`--name` 增加 `--ignore-case`；
   `tree_find` 增加 path 前缀过滤（与离线查询语义对齐）；`stats()` 增 Decorator 计数
   （[77-p80-tree-lang-enhance.md:203-204](77-p80-tree-lang-enhance.md)）。

## 7. 版本

- 新增文件：`ai/code-package/tools/tree_query.py`（本轮唯一代码产物；无 C++/CLI/kdb 改动）
- 文档：`doc/code-database/78-p81-tree-query.md`（本文）
- capability：`ai/code-package/validation/capability.json` 新增 `tree-query` supported 一条（实测 `capability=ok total=22 supported=21 partial=0 planned=1`）
- smoke：P80 435 + 新增 3 项 → **实测 438/438 PASS**
- commit：`Add tree JSON query tool`
- tag：`code-package-p81`
