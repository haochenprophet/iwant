# 29 P26：第三轮全量回归与发布总结

> 时间：2026-11-30 14:36（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P24–P25 之后跑齐全部门禁，形成 P26 发布基线并汇总 P0–P25 交付物。
> 结论：**全部通过；code 238/238，file 60/12/39 无回归。**

## 1. 证据表（P23 vs P26）

| 门禁 | P23 | P26 | 变化 |
| --- | --- | --- | --- |
| file 编译 | ok | ok | 无 |
| file smoke | 60/60 | 60/60 | 无 |
| file security | 12/12 | 12/12 | 无 |
| file bat | 39/39 | 39/39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| 生成表变体 | build_gen ok | build_gen ok | 无 |
| code smoke | 222/222 | **238/238** | +16（P24 break/continue） |
| coding demo | 18/18 | 18/18 | 无 |
| file_action_check | errors=0 | errors=0 | 无 |
| kb_check | errors=0/0 | errors=0/0 | 无 |
| command_catalog | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（keywords=17） | 数据变化 |
| action_diff | — | 16/16/16 | 新增执行 |

## 2. P0–P25 阶段总表

| 阶段 | 能力 | 断言 |
| --- | --- | ---: |
| P0–P8 | 知识/词法/解析/语义/IR/生成/验证/trace/自举 B1 | 103 |
| P9–P10 | 修复环、动作表 B3 | 127 |
| P11 | kdb↔SQL 离线同步 | 128 |
| P12 | 第一轮全量回归 | 128 |
| P13–P15 | 函数/数组、目录扫描、B4 生成表 | 163 |
| P16–P18 | JSON 存储、三格式一致、第二轮回归 | 182 |
| P19–P22 | 开发者手册、Python 知识、左值赋值、for 循环 | 222 |
| P23 | 最终回归发布 | 222 |
| P24 | break/continue | **238** |
| P25 | 技能卡/文档校订 | 238 |

## 3. 交付物清单

| 类别 | 内容 |
| --- | --- |
| 代码 | `src/code/` 30 文件 / 16 worker / 17 命令；无 shell 进程执行、六阶段 trace、自举/修复/扫描 |
| 验证 | `ai/code-package/validation/`：build/smoke(238)/build_gen/stub/知识/samples |
| 工具 | `kdb_sql_sync.py`、`action_diff.py`、`format_consistency.py`、`test_kdb_sql_sync.py` |
| 设计文档 | `doc/code-database/01`–`29`（含 v2 33 表/v3 28 表 DDL、自举闭环、开发者手册、三轮回归） |
| 知识库 | `ai/kb/25`（进度）、`ai/kb/26`（自举）、`ai/skills/iwant-code-database/SKILL.md` |
| 永久约束 | `AGENTS.md` §5 code 门禁 = 238/238 + build_gen + 7/7 |
| 版本 | tag `code-package-p23`–`p26` 系列 |

## 4. 已知限制（维护期保留）

| 限制 | 说明 |
| --- | --- |
| 未连 MySQL | 离线 SQL 生成/解析；真实实例执行待环境 |
| 语言子集 | C-like：无 do-while/switch/for-range/指针/结构体/类；break 无上下文检查 |
| Python | 仅知识/词法/扫描；缩进语法未解析 |
| 作用域 | 无局部作用域/遮蔽 |
| POSIX | 进程分支仅编译，未在 Linux 运行 |
| 自举 | B1/B3/B4 可行性；默认动作表仍手写 |

## 5. 维护路线

- P27：文档链接一致性检查工具（`tools/doc_links_check.py`）落地 + 修复断链
- P28：Python 缩进语法预研（设计文档/实验分支，不改默认行为）
- P29+：按剩余时间做小步特性与文档校订；每轮仍实现+验证+提交

## 6. 版本

- commit：`Add third full regression and release summary`
- tag：`code-package-p26`
- 远端：推送 ≤3 次；失败保留本地并下轮补推
