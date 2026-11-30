# 39 P37：交付归档与最终验收（后续维护更新至 P41）

> 时间：2026-11-30 15:02（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 结论：**交付基线全绿；维护至 P92（解冻+SQL 一致性/SQLite 模拟）后 code 478/478，file 60/12/39，双语言（C-like + Python）闭环。**
> 本文是 code 包阶段的"一页交付清单"；细节见同目录 `07`–`38`。

## 1. 一页总览

| 维度 | 内容 |
| --- | --- |
| 引擎 | `src/code/` 30 文件、16 worker；`Ccode` 17 条命令；`CcodeProc` 无 shell 进程；六阶段 trace |
| 前端 | C-like：知识/词法/Pratt 解析/两遍语义；Python：缩进词法 + 块栈解析 + 符号/arity |
| 中端 | IR（`ir:` 行）；生成 C++（style A/B）与 Python |
| 验证 | 语义门禁 → 外部编译（Zig clang / py_compile）→ 修复环 A/B 重试 |
| 自举 | B1（词→类）、B3（动作表生成）、B4（生成表编译变体 + 三方 diff） |
| 知识 | `.kdb` / JSON / SQL 三格式互转 + 往返一致性；离线工具 `kdb_sql_sync.py` |
| 质量 | **478 断言**、doc links、action_diff、capability matrix（16 supported / 1 planned）、file 包全量回归 |
| 文档 | `doc/code-database/01`–`89`（设计 + 实现日志 + 六轮回归 + 手册 + 本归档） |
| 技能 | `ai/skills/iwant-code-database/SKILL.md`（P0–P35 状态） |

## 2. 版本与标签

| 标签 | 内容 |
| --- | --- |
| `file-class-baseline` | file 包改造前基线 |
| `code-package-start` / `p0-p2` | code 包起点、知识/词法/解析 |
| `p3`–`p35` | 逐阶段实现与回归（P3 存储、P4 语义、P5 IR/生成、P6 验证、P7 trace、P8 自举、P9 修复、P10 动作表、P11 SQL、P12 回归 … P35 双语言回归） |
| `code-package-p36` | 技能卡/手册校订 |
| `code-package-p37` | 本交付归档 |

## 3. 最终门禁（P37 实测）

| 门禁 | 实测 |
| --- | --- |
| file build / smoke / security / bat | ok / 60/60 / 12/12 / 39/39 |
| code build | 0 warning / 0 error |
| build_gen（生成动作表变体） | `[build_gen] ok` |
| code smoke | **478/478** |
| coding demo | `ALL PASS checks=18` |
| file_action_check / kb_check / command_catalog | errors=0 / errors=0 / errors=0 |
| kdb↔SQL 单测 | 7/7（keywords=18） |
| doc links | `files=43 links=47` ok |
| action_diff | 16/16/16 |
| capability | 17 条：16 supported / 0 partial / 1 planned（switch 升级，pointer-struct-class planned） |

## 4. 测试增长曲线

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280 → 284 → 289 → 303
```

## 5. 已知限制（如实保留）

| 限制 | 说明 |
| --- | --- |
| MySQL | 无本机实例：SQL 仅离线生成/解析/往返校验，未真实执行 |
| C-like 子集 | 无 switch/for-range/指针/结构体/类；break/continue 无循环上下文检查 |
| Python 子集 | 行内 suite、多行括号表达式、类/异常/lambda/装饰器/f-string 未支持；无类型检查 |
| 作用域 | 无局部作用域/遮蔽；函数内变量进全局符号表 |
| do-while | Python 翻译中 continue 语义与 C++ 不完全等价 |
| 自举 | B1/B3/B4 可行性通过；默认动作表仍手写，未切换 |
| POSIX | 进程分支仅编译，未在 Linux 运行 |

## 6. 复现步骤

```powershell
# 1) file 包
powershell -File ai\file-class\validation\build.ps1
powershell -File ai\file-class\validation\smoke.ps1
powershell -File ai\file-class\validation\security.ps1
cmd /c "doc\file\file-class\demo\test_file.bat nopause"

# 2) code 包
powershell -File ai\code-package\validation\build.ps1
powershell -File ai\code-package\validation\build_gen.ps1
powershell -File ai\code-package\validation\smoke.ps1

# 3) 工具链
python ai\code-package\tools\test_kdb_sql_sync.py
python ai\code-package\tools\doc_links_check.py
python ai\code-package\tools\action_diff.py
python ai\code-package\tools\capability_check.py
```

## 7. 后续（维护轮）

- P38–P41（已完成）：Python 行内 suite、多行括号、switch、第六轮回归（303）。
- P42+：按剩余时间做小步增强（for-range、Python 类/异常预研、MySQL 实连若环境具备）；
  每轮保持"实现 + 编译 0 warning + 测试通过 + 文档 + commit/push"。
- 到 2026-12-02 18:00：汇总全部轮次成果并结束目标。
