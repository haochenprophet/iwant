# 32 P29：第四轮全量回归与最终交付总结（P0–P28）

> 时间：2026-11-30 14:42（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P28 之后跑齐全部门禁，作为 code 包当前最终交付基线。
> 结论：**全部通过；code 252/252，file 60/12/39 无回归。**

## 1. 证据表（P26 vs P29）

| 门禁 | P26 | P29 | 变化 |
| --- | --- | --- | --- |
| file 编译 / smoke / security / bat | ok / 60 / 12 / 39 | ok / 60 / 12 / 39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| 生成表变体 | build_gen ok | build_gen ok | 无 |
| code smoke | 238/238 | **252/252** | +14 |
| coding demo | 18/18 | 18/18 | 无 |
| file_action_check | errors=0 | errors=0 | 无 |
| kb_check | errors=0/0 | errors=0/0 | 无 |
| command_catalog | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（keywords=18） | 数据变化 |
| doc links | 239 基线 | `doc_links=ok files=36 links=40` | 新增文档 |
| action_diff | 16/16/16 | 16/16/16 | 无 |

## 2. 测试增长曲线（P0–P29）

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252
```

## 3. P0–P28 阶段总表

| 阶段 | 能力 | 断言 |
| --- | --- | ---: |
| P0–P8 | 知识/词法/解析/语义/IR/生成/验证/trace/自举 B1 | 103 |
| P9–P11 | 修复环、动作表 B3、kdb↔SQL | 128 |
| P12–P15 | 回归、函数/数组、扫描、B4 生成表 | 163 |
| P16–P18 | JSON、三格式一致、回归 | 182 |
| P19–P22 | 手册、Python 知识、lvalue、for | 222 |
| P23–P25 | 回归发布、break/continue、文档/技能卡 | 238–239 |
| P26–P28 | 第三轮回归、文档链接门禁、do-while | **252** |

## 4. 交付物清单

| 类别 | 位置/内容 |
| --- | --- |
| 引擎代码 | `src/code/`：30 文件、16 worker、17 条命令；CcodeProc 无 shell 进程；六阶段 trace |
| 验证壳 | `ai/code-package/validation/`：build / build_gen / smoke（252）/ stub / 知识样本 |
| 工具 | `kdb_sql_sync.py`、`format_consistency.py`、`action_diff.py`、`doc_links_check.py`、`test_kdb_sql_sync.py` |
| 文档 | `doc/code-database/`：01–32（设计 + 实现日志 + 三轮回归 + 开发者手册） |
| 知识库 | `ai/kb/25`（进度）、`ai/kb/26`（自举）、技能卡 `iwant-code-database/SKILL.md` |
| 永久约束 | `AGENTS.md` §5：build / build_gen / smoke=252 / 单测 7 |
| 版本标签 | `code-package-start`、`p0-p2`、`p3`–`p29` 系列 |

## 5. 已知限制（最终基线）

| 限制 | 说明 |
| --- | --- |
| 未连 MySQL | 离线 SQL 生成/解析；真实实例执行待环境 |
| 语言子集 | C-like：无 switch/for-range/指针/结构体/类；`break/continue` 无上下文检查 |
| Python | 仅知识/词法/扫描；缩进语法未解析 |
| do-while | Python 翻译中 `continue` 语义与 C++ 不完全等价（已记录） |
| 作用域 | 无局部作用域/遮蔽 |
| 自举 | B1/B3/B4 可行性通过；默认动作表仍手写 |
| POSIX | 进程分支仅编译 |

## 6. 维护路线

- P30：语言能力矩阵落地（`capability.json` + `capability_check.py`，把"支持/不支持"变成可校验数据）
- P31+：Python 缩进语法预研、MySQL 实连（若环境具备）、switch/for-range 等构造
- 每轮保持：实现 + 编译 0 warning + 测试通过 + 文档 + commit/push（推送 ≤3 次）

## 7. 版本

- commit：`Add final delivery regression and summary`
- tag：`code-package-p29`
- 远端：推送 ≤3 次；失败保留本地并下轮补推
