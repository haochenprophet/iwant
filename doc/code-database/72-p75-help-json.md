# 72 P75：机器可读 help + tree_languages 矩阵

> 前置：P74 数据驱动 help（`71-p74-help-text.md`）。本轮由子智能体并行实现（help-json + lang-db），
> Lead 集成验证。验证：编译 0 warning；`smoke.ps1` **424/424 PASS**。

## 1. code class：help --json / help all

| 命令 | 行为 | 退出码 |
| --- | --- | --- |
| `help --json` | 单行 JSON：`{"schema":"help_text/1","topics":[{"topic","priority","body"}...]}`（全部 8 topics，按 topic,priority 排序） | 0 |
| `help --json <topic>` | 仅该 topic 条目（无匹配输出空数组仍 0） | 0 |
| `help all` | 每个 topic 一行 `topic: <topic>`（字典序去重） | 0 |
| 数据缺失 | `Error:help data file missing, set CODE_HELP_FILE to knowledge\help_text.kdb` | 1（`help all` 回退总帮助） |

实现：`Ccode::intel_help_json(topic)` + help 分支扩展；help 数据解析抽为共享 helper
（`code_help_file_path/load_help_entries/json_escape`），`intel_help` 原有打印顺序/返回值保持不变。

## 2. code database：tree_languages 支持矩阵

| 项 | 内容 |
| --- | --- |
| 表 | `code_v3_tree_languages.sql`：`tree_languages`（lang 唯一/family/name_first/parser/tested/sample/note）+ 8 语言幂等种子 |
| 校验 | `tree_languages_check.py`：以 `lang_profile.kdb` 为唯一数据源，逐语言比对 family/name_first，校验表结构/幂等/parser/tested/sample 存在性 → `tree_languages_check=ok languages=8` |
| 能力矩阵 | `capability.json` 增 `tree-languages`（supported）→ **total=20 supported=19 partial=0 planned=1** |

种子：cpp/java/php/javascript/rust/csharp → brace；python → indent；go → brace(name_first=1)；
csharp 无样例（tested=0，profile only）。

## 3. 实测

```
CODE_HELP_FILE=... help --json
{"schema":"help_text/1","topics":[{"topic":"debug",...},...,"verify"]}   (python json.load 通过, n=8)

help all
topic: debug
topic: gen
... (8 行)

python ai\code-package\tools\tree_languages_check.py
tree_languages_check=ok languages=8 sql=code_v3_tree_languages.sql kdb=lang_profile.kdb
```

## 4. 测试（424 项中本轮新增 4 项）

- `help json ok` / `help json valid`（JSON schema + topics≥8）
- `help all topics`（含 `topic: opt`、`topic: tree`）
- `tree languages check ok`
- 既有 420 项全绿（P73/P74 help 回退与缺参断言无回归）

## 5. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| help-json | `help --json`/`help all` + loader 重构 | `src/code/code.h`、`src/code/code.cpp` |
| lang-db | tree_languages 矩阵 + checker | `code_v3_tree_languages.sql`、`tree_languages_check.py` |
| Lead | smoke 门禁、构建、回归、文档、commit/push | `smoke.ps1`、capability、文档/状态、git |

## 6. 限制（如实）

- `help --json` 为单行输出（便于管道），未做 pretty/分页；topic 过滤为精确匹配。
- csharp 仅画像支持（无 test/sample），矩阵中 tested=0。
- SQL 表未在 MySQL 实例执行（无实例），仅离线+静态校验。

## 7. 下一轮建议（P76：tree→opt 行范围前置）

**P75 规划时确认的关键事实**：`CodeNode`（`src/code/code_parser.h:11`）只有 `kind/value/kids`，
**没有 line/col**，因此无法直接把 tree_find 的行范围映射到优化器节点。

因此 P76 先做"行范围优化"的前置改造：

### code class
1. `CodeNode` 增加 `line/col`（默认 0）；parser 在创建关键节点（Block/If/While/Return/Binary/Assign/Call）时用当前 token 的 line/col 填充；
2. `CcodeOptimize` 增 `CODE_OPT_RANGE=first:last`：仅对范围内节点执行规则（范围外保持不变），
   `dump_stats` 输出 `opt_range first=.. last=.. skipped=..`；非法范围报错退出。
3. 与 tree_find 打通：`tree_find` 输出 line → 设置范围 → `opt` 局部优化（文档给一行脚本）。

### code database
1. `package_profile` 已有 tree 统计列，可复用；无需新表；
2. 可选：`capability.json` 增 `optimize-range`（P76 完成后）。

**P76 建议**：先加 CodeNode line/col + parser 填充（保持 424 断言零回归），再做范围过滤与
`CODE_OPT_RANGE`，最后给 tree→opt 示例。

## 8. 版本

- commit：`Add machine readable help and tree language matrix`
- tag：`code-package-p75`
