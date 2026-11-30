# 52 CLI 一页速查（code 包）

> 可执行文件：`ai/code-package/validation/code_cli.exe`（build.ps1 产出）
> 详细契约见 [DEVELOPER-GUIDE.md](DEVELOPER-GUIDE.md)；本文只给"能直接粘贴"的最短用法。

## 环境变量

| 变量 | 默认 | 用途 |
| --- | --- | --- |
| `CODE_KDB` | — | 默认知识库（tokenize/parse/check/gen/verify 可省略 kdb 参数时不一定生效，建议显式传） |
| `CODE_CC` | `zig c++` | C++ 外部编译器 |
| `CODE_PY` | `python` | Python 外部解释器（verify py 用其 `-m py_compile`） |
| `CODE_INC` | — | 额外 include 参数（build 壳内使用） |

## 退出码

`0` 成功；`1` 结果/失败（parse/semantic/verify/repair 失败等）；`<0` → shell 下表现为非零，表示参数/IO 错误。

## 知识 / 前端

```powershell
code_cli.exe lang     knowledge\cpp.kdb
# knowledge lang=cpp version=cpp17 keywords=21 operators=14

code_cli.exe tokenize samples\sample.cpp knowledge\cpp.kdb
# 1:1 keyword int ... tokens=N token_stats keyword=.. error=0 ... total=N

code_cli.exe parse    samples\sample.cpp knowledge\cpp.kdb
# AST 缩进树 + ast_stats ... + ast_nodes=35 errors=0

code_cli.exe check    samples\sample.cpp knowledge\cpp.kdb
# symbols=.. sem_errors=0 sem_stats duplicate=0 undeclared=0 arity=0 ...
```

## 存储 / 转换

```powershell
code_cli.exe store knowledge\cpp.kdb export out.kdb            # kdb -> kdb
code_cli.exe store knowledge\cpp.kdb export-json out.json      # kdb -> JSON
code_cli.exe store out.json import-json back.kdb               # JSON -> kdb
```

## 中端 / 生成

```powershell
code_cli.exe ir  samples\sample.cpp knowledge\cpp.kdb          # ir: 行 + ir_nodes
code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb cpp out.cpp        # style A
code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb cpp out.cpp 1      # style B（最小括号）
code_cli.exe gen samples\py_good.py knowledge\py.kdb py out.py           # Python 源 -> py
code_cli.exe gen samples\py_good.py knowledge\py.kdb cpp                 # 明确报错：python source requires py target
code_cli.exe gen samples\switch.cpp knowledge\cpp.kdb py                 # 明确报错：switch is not supported for py
```

## 验证 / 修复 / 观测

```powershell
code_cli.exe verify samples\sample.cpp knowledge\cpp.kdb cpp
# verify_result=pass（失败保留编译日志 artifact=...）

code_cli.exe repair samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
# repair_result=pass attempts=1|2 style=A|B

code_cli.exe debug samples\sample.cpp knowledge\cpp.kdb cpp trace.jsonl
# trace:stage=... status=... ms=... + trace_result=...
```

## 自举 / 动作表 / 扫描

```powershell
code_cli.exe selfhost  selfhost_words.kdb out_dir      # 生成 worker 源码并逐个编译
code_cli.exe actiongen actions.kdb out_dir             # 动作表 B3（生成 .h/.i/check）
code_cli.exe actiongen actions.kdb out_dir compat      # B4 compat 表（供 build_gen）
code_cli.exe scan      samples cpp list.txt            # 目录统计 + 清单
# scan_language=cpp scan_files=3 scan_keywords=.. scan_identifiers=.. ...
```

## 工具链（Python）

```powershell
python ai\code-package\tools\kdb_sql_sync.py check ai\code-package\validation\knowledge\cpp.kdb
python ai\code-package\tools\format_consistency.py a.kdb b.kdb
python ai\code-package\tools\action_diff.py        # 16/16/16
python ai\code-package\tools\capability_check.py   # 16 supported / 1 planned
python ai\code-package\tools\doc_links_check.py    # 文档断链
```

## 常见错误 → 修复

| 输出 | 原因/处理 |
| --- | --- |
| `can not open the source file` | 路径错误（相对当前工作目录） |
| `can not open the knowledge file` | kdb 路径错误；先跑 `lang` 验证 |
| `unsupported target` | `gen/verify` 目标只接受 `cpp|py` |
| `unsupported style` | style 仅 `0|1` |
| `switch is not supported for py` | switch 仅 C++ 生成（明确边界） |
| `python source requires py target` | Python 源不能生成 C++ |
| `verify_result=fail` | 看 `artifact=` 指向的编译日志；修复环可 `repair` |
| `parse_errors>0` | `parse` 输出定位到具体行列；先补语法 |

## 帮助

```
code_cli.exe help
code_cli.exe help tree
code_cli.exe tree --help
code_cli.exe tree_find -h
code_cli.exe vcs init .
code_cli.exe vcs hash-object -w a.txt
code_cli.exe vcs cat-file -p <sha>
code_cli.exe vcs rev-parse HEAD
code_cli.exe vcs status --short
code_cli.exe help vcs
```
