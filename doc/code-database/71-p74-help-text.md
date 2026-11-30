# 71 P74：数据驱动 help 文本 + intel 命令 --help

> 前置：P73 tree help（`70-p73-tree-help.md`）。本轮由子智能体并行实现（help-db + help-cpp），
> Lead 集成验证。验证：编译 0 warning；`smoke.ps1` **420/420 PASS**。

## 1. code database：help 文本数据化

| 层 | 内容 |
| --- | --- |
| 表 | `code_v3_help_text.sql`：`help_text`（id/topic 唯一/command/body/priority/enabled）+ 8 条幂等种子 |
| 数据文件 | `knowledge/help_text.kdb`：`help <topic> <priority> <body...>`，topic=general/tree/tree_find/opt/scan/gen/verify/debug |
| 校验 | `help_text_check.py`：kdb ↔ SQL 的 topic 集合、body、priority 严格一致 → `help_text_check=ok topics=8` |

## 2. code class：CLI 加载数据 help

- `Ccode::intel_help(topic)`：读取 `CODE_HELP_FILE`（未设置时尝试相对路径 `knowledge/help_text.kdb`）；
  解析 `help <topic> <priority> <body>`，按 priority 升序打印匹配 body；返回条数（0 由调用方兜底）。
- `tree_help()`：数据文件有 tree 条目则打印数据，否则回退 `Ccode_tree::help()` 内置文本。
- `help()`：topic=tree/tree_find → tree_help；general/opt/scan/gen/verify/debug → intel_help；
  未知 topic → 错误 + 退出 1；无 topic → 先 general 数据，再原总帮助/action 表。
- `deal_cmd`：所有 intel 命令参数中出现 help 词（help/-h/--help/-help//?）即打印对应 help 并退出 0。

## 3. 实测

```
CODE_HELP_FILE=ai/code-package/validation/knowledge/help_text.kdb

help            → Usage:code_cli.exe <command> [args]; help | help <topic>; ... + 总帮助
help tree       → tree <source_file> <knowledge.kdb> [language] [json_out]; data-driven help
help opt        → opt <source> <kdb> [target] [out]; rule pipeline
opt --help      → 同上（退出 0）
scan --help     → ...; token totals        gen --help    → ...; generate code
verify --help   → ...; process-isolated verify   debug --help → ...; semantic/verify trace
```

无数据/文件不存在时回退 P73 内置 help（`help tree` 仍输出完整 Usage 与 CODE_TREE_FIND_* 环境变量）。

## 4. 测试（420 项中本轮新增 9 项）

- `help data general` / `help data tree` / `help data opt`
- `opt help`、`scan help`、`gen help`、`verify help`、`debug help`（均退出 0 且命中数据关键词）
- `help text check ok`（help_text_check 退出 0）
- 既有 411 项全绿（含无数据回退路径）

## 5. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| help-db | help_text.sql + kdb + checker | `code_v3_help_text.sql`、`help_text.kdb`、`help_text_check.py` |
| help-cpp | CLI 数据加载 + intel --help | `src/code/code.h`、`src/code/code.cpp` |
| Lead | smoke 门禁、构建、回归、文档、commit/push | `smoke.ps1`、文档/状态、git |

## 6. 限制（如实）

- help body 为单行英文文本；多行/富文本未支持（可用多条同 topic priority 扩展示例）。
- 默认相对路径 `knowledge/help_text.kdb` 仅在 CWD 存在时命中；验证壳通过 `CODE_HELP_FILE` 显式指定。
- 其它 intel 命令的 help 为数据条目级摘要，未含逐参数详情。

## 7. 下一轮建议（P75）

### code class
1. help 增加 `help all` 与 `help --json`（机器可读）；help 文本多行支持（`help+` 续行）；
2. **tree→opt 局部优化原型**：按 Function 节点 line 范围过滤优化（opt 增加 line/node 参数）；
3. tree_find `--max` 改为 CLI 参数（当前 env）；`--profile` CLI 参数。

### code database
1. `help_text` 导出 JSON/kdb 同步工具（类似 opt_rules_export）；根据 command 字段生成 `help <topic>`；
2. `code_tree_node` 查询 CLI（kind/name/path LIKE）+ `tree_stats` 写入 `package_profile` 一键化；
3. capability 增 `help` 与 `tree-languages` 能力项。

**P75 建议**：先做 `tree→opt` 行范围局部优化原型（Function 节点 line 过滤 + 优化器节点定位，易验证），
再做 help 多行/JSON 与 capability 矩阵。

## 8. 版本

- commit：`Add data-driven help text for code CLI`
- tag：`code-package-p74`
