# 70 P73：code_tree 命令行 help

> 前置：P72 tree 输出控制/画像联动（`69-p72-tree-profile.md`）。本轮由 agent-1 子智能体实现，
> Lead 集成验证。验证：编译 0 warning；`smoke.ps1` **411/411 PASS**（+13）。

## 1. 新增 help 能力

| 输入 | 行为 | 退出码 |
| --- | --- | --- |
| `help` | 总帮助（命令清单/示例/legacy 生成器）+ action 表 | 0 |
| `help tree` / `help tree_find` | tree 详情：用法/参数/node kinds/示例/环境变量/输出/退出码 | 0 |
| `tree --help`、`tree help`、`tree_find -h` 等 | 同 `help tree`（命令后任意位置识别 `help/-h/--help/-help//?`） | 0 |
| `help zzz` | `Error:unknown help topic:zzz` + topics 提示 | 1 |
| `tree`（缺 source） | `Error:tree needs a <source_file>` + 用法 | 1 |
| `tree_find <src> <kdb>`（缺 kind） | `Error:tree_find needs a <kind>` + 用法 | 1 |
| 源文件打不开 | 原错误 + `Hint:code_cli.exe help tree` | 非 0 |
| tree_find 无命中 | `tree_find=none ...` + `Hint:check <kind>|<name>, see:code_cli.exe help tree` | 1 |

实现：help 文本唯一来源为 `Ccode_tree::help()`（`src/code/code_tree.cpp`），`Ccode_tree` 头文件
新增 `help()`；`src/code/code.h` 保留 CLI 入口 `tree_help()`，`src/code/code.cpp` 的 `tree_help()`
委托 `Ccode_tree::help()`，并新增 `code_is_help_word()`、扩展 `help()` 与 `deal_cmd` 识别、
tree/tree_find 缺参与失败提示；`code_tree.cpp` 的 `CODE_TREE_TEST` 独立 main 也支持
`help/-h/--help` 与失败提示。

## 2. 兼容性与附带修复

- 合法 `tree` / `tree_find` 输出与旧版逐字节一致；legacy `code <src> <pack> <action>` 生成行为不变（文件名+MD5 一致）。
- 动作表/枚举不变（action_diff 19/19/19），capability 19 条不变。
- **附带修复真 bug**：此前 `code_cli.exe help` 会落入 legacy 生成器，在当前目录生成
  `helpg_code.h`、`helpg_code.i`、`g_code_func.i` 垃圾文件；现在只打印帮助、退出 0、无文件写入。
- 行为变更（如实记录）：`tree` 缺 source、`tree_find` 缺 kind 由"原始 IO 错误/列出全部节点"改为
  "明确缺参 + 用法 + 退出 1"。

## 3. help 输出示例

```
Usage:code_cli.exe <command> [args]
Example:code_cli.exe tree samples\tree_sample.cpp knowledge\cpp.kdb
Help topics:help | help tree | help tree_find
Any command also accepts -h|--help, e.g.:code_cli.exe tree --help
Legacy generator:code_cli.exe <src_path> <pack_name> <action>
...
```

tree 详情包含：用法（tree/tree_find）、参数、node kinds、示例（cpp/py/tree_find）、
环境变量（CODE_KDB/CODE_LANG_PROFILE/CODE_TREE_FIND_MAX/CODE_TREE_FIND_JSON）、输出与退出码。

## 4. 验证

| 项 | 结果 |
| --- | --- |
| 编译 | 0 error / 0 warning（`-Wall -Wextra`） |
| 生成变体 | `-DCODE_ACTION_USE_GEN=1` 构建 0 warning，help 行为一致 |
| smoke | **411/411 PASS**（新增 13 项 help/缺参/Hint 断言，既有 398 项零回归） |
| action_diff / capability | 19/19/19、total=19 |
| 真实命令 | `help`、`help tree`、`help tree_find`、`tree --help`、`tree help`、`tree_find -h` 退出 0；`help zzz`、`tree`、`tree_find <src> <kdb>` 退出 1 |

## 5. 限制（如实）

- help 文本为英文纯文本、硬编码于 `Ccode_tree::help()`（`code_tree.cpp`）；尚未数据化（可由 code database 的 `help_text` 表驱动）。
- 仅 tree/tree_find 有专项 help；其它 intel 命令仍显示 action 表级帮助。
- `help` 输出直接写 stdout，无 `--json` 机器可读格式。

## 6. 下一轮建议（P74）

### code class
1. 其它 intel 命令（opt/scan/gen/verify…）统一专项 help 与 `--help` 识别；
2. `help --json` / `help all`；help 文本数据化（`help_text` 表：command/topic/text/priority）；
3. tree→opt 局部优化原型（Function 节点 line 范围过滤）。

### code database
1. `code_v3_help_text.sql`（command/topic/body/priority）+ 导出 JSON，CLI 从数据加载 help；
2. `code_tree_node` 查询 CLI（kind/name/path LIKE）+ `tree_stats` 写入 `package_profile` 一键脚本；
3. capability 增 `tree-languages` 支持矩阵与 `help` 能力项。

**P74 建议**：先做 help 文本数据化（SQL+kdb→CLI 加载，保留内置兜底），再统一其它 intel 命令专项 help；
之后推进 tree→opt 行范围局部优化。

## 7. 版本

- commit：`Add Ccode tree help command and usage hints`
- tag：`code-package-p73`
