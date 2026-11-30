# 17 P12：全量回归与阶段发布

> 时间：2026-11-30 13:48（Asia/Shanghai）　环境：Windows + Zig clang（无 MSVC SDK）+ Python 3.12
> 目的：一次性跑齐 file / code / coding-mastery / 静态检查 / Python 单测，防止"局部绿、整体坏"。
> 结论：**全部通过，无回归；code 包累计 128/128 断言，file 包保持 60/60 + 12/12 + 39/39。**

## 1. 证据表

| 门禁 | 命令 | 期望 | 实测 | 结果 |
| --- | --- | --- | --- | --- |
| file 编译 | `powershell -File ai\file-class\validation\build.ps1` | 0 error / 0 warning | `[build] ok` | ✅ |
| file 行为 | `smoke.ps1` | 60/60 | `pass=60 fail=0` | ✅ |
| file 安全 | `security.ps1` | 12/12 | `security: pass=12 fail=0` | ✅ |
| file 批处理 | `doc\file\file-class\demo\test_file.bat nopause` | 39/39 | `RESULT: PASS=39 FAIL=0` | ✅ |
| code 编译 | `powershell -File ai\code-package\validation\build.ps1` | 0 warning | `warnings=0 errors=0` | ✅ |
| code 行为 | `smoke.ps1` | 128/128 | `code-cli: pass=128 fail=0` | ✅ |
| 语言能力 demo | `trees_demo.cpp`（C++17） | 18/18 | `ALL PASS checks=18` | ✅ |
| 动作静态检查 | `python ai\file-class\tools\file_action_check.py` | errors=0 | `summary: errors=0`（72 引用） | ✅ |
| 知识库检查 | `python ai\file-class\tools\kb_check.py check` | errors=0 | `errors=0 warnings=0`（300 条） | ✅ |
| 命令目录检查 | `python ai\file-class\tools\command_catalog.py check` | errors=0 | `errors=0`（103 新 + 43 旧） | ✅ |
| kdb↔SQL 单测 | `python ai\code-package\tools\test_kdb_sql_sync.py` | 7/7 | `Ran 7 tests ... OK` | ✅ |

## 2. code 包阶段成果（P0–P11）

| 阶段 | 能力 | 新增文件 | 断言 |
| --- | --- | --- | --- |
| P0–P2 | 知识加载 / 词法 / C-like 解析（AST） | `code_knowledge/code_lexer/code_parser` | 22 |
| P3 | 知识源抽象、校验、导出 | `code_store` | 35 |
| P4 | 语义检查（duplicate/undeclared/type_mismatch） | `code_semantic` | 45 |
| P5 | IR + C++/Python 生成 | `code_ir/code_gen` | 66 |
| P6 | 无 shell 进程 + 外部编译器验证 | `code_proc/code_verify` | 75 |
| P7 | 六阶段 trace（可观测） | `code_debug` | 90 |
| P8 | 自举 B1：词表 → 类 → 编译 | `code_selfgen` | 103 |
| P9 | 修复环（A/B 风格重试） | `code_repair` | 112 |
| P10 | 自举 B3：动作表生成 + 编译 | `code_actiongen` | 127 |
| P11 | 离线 `.kdb` ↔ SQL 同步 | `kdb_sql_sync.py` + 单测 | 128 |

## 3. 兼容性检查

- `Ccode` 旧命令 `code <src_path> <pack> <action>`：本次未改该分支；新命令只在 `argv[1]` 命中 `lang/tokenize/parse/store/check/ir/gen/verify/debug/selfhost/repair/actiongen` 时路由。
- file 包：本轮零改动，四套门禁全绿。
- 生成器输出确定性：同输入两次 diff 为空（`store export`/`gen`/`actiongen` 均排序输出）。

## 4. 已知限制（保持诚实）

| 限制 | 说明 |
| --- | --- |
| 未连接真实 MySQL | 本机无客户端；DDL/同步只验证文本形态与往返，执行需你的实例 |
| C-like 子集 | 无函数定义/调用/数组/指针/结构体；P13 扩展 |
| 单语言知识样例 | 仅 C++17 词表（14+14）；全量词表需导入 |
| POSIX 进程分支 | 仅保证编译，未在 Linux 运行 |
| 自举范围 | B1/B3 已通；B2（字段/注册）/B4（替换真实动作表）待做 |

## 5. 版本

- commit：本次 `Add full regression report and release gates`
- tag：`code-package-p12`（阶段发布）；历史 tag：`code-package-start`、`p0-p2`、`p3`–`p11`
- 远端：本轮推送若因网络失败，按 AGENTS 规则保留本地并下轮重试

## 6. 下一阶段

P13：解析器扩展（函数定义/调用/数组），并同步扩展语义/IR/生成的测试；之后 P14（项目级 scan）、P15（kdb JSON 存储）、P16（B4 真实替换动作表）。
