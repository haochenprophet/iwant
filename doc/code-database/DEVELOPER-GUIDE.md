# code 包开发者手册（DEVELOPER-GUIDE）

> 版本：2026-11-30（P0–P55 完成（维护冻结））　状态：**326/326 断言通过；file 包 60/12/39 无回归**
> 面向：要维护/扩展 `src/code` 包与 `database/code` 知识库的开发者。
> 常用命令速查：[52-cli-cheatsheet.md](52-cli-cheatsheet.md)。实现细节按阶段见 `07`–`53` 篇；本手册是"一页入门 + 扩展配方 + 坑位清单"。

---

## 1. 快速开始

```powershell
# 1) 编译 code 包验证壳（真实 src/code + src/file + 最小桩）
powershell -File ai\code-package\validation\build.ps1
# 2) 跑 222 项行为回归
powershell -File ai\code-package\validation\smoke.ps1
# 3) B4 生成动作表变体编译（可选）
powershell -File ai\code-package\validation\build_gen.ps1

# 常用命令（code_cli.exe 在 ai\code-package\validation\）
code_cli.exe lang     knowledge\cpp.kdb
code_cli.exe tokenize samples\sample.cpp knowledge\cpp.kdb
code_cli.exe parse    samples\sample.cpp knowledge\cpp.kdb
code_cli.exe check    samples\sample.cpp knowledge\cpp.kdb
code_cli.exe ir       samples\sample.cpp knowledge\cpp.kdb
code_cli.exe gen      samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
code_cli.exe verify   samples\sample.cpp knowledge\cpp.kdb cpp
code_cli.exe debug    samples\sample.cpp knowledge\cpp.kdb cpp trace.jsonl
code_cli.exe store    knowledge\cpp.kdb export out.kdb
code_cli.exe store    knowledge\cpp.kdb export-json out.json
code_cli.exe store    out.json import-json back.kdb
code_cli.exe selfhost words.kdb out_dir
code_cli.exe repair   samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
code_cli.exe actiongen actions.kdb out_dir [compat]
code_cli.exe scan     src cpp list.txt
```

环境变量（可选）：`CODE_KDB`（默认知识库）、`CODE_CC`（默认 `zig c++`）、`CODE_PY`（默认 `python`）、
`CODE_INC`（额外 include 参数，如 `-I stub -I src`）。

---

## 2. 架构

```
Ccode（命令对象，Object 子类，唯一 deal_cmd）
 ├─ 知识：CcodeKnowledge（.kdb）→ CcodeStore（kdb/JSON/SQL 源抽象）
 ├─ 前端：CcodeLexer（token）→ CcodeParser（AST）
 ├─ 语义：CcodeSemantic（符号/重复/未声明/arity/type_mismatch）
 ├─ 中端：CcodeIR（ir: 行）→ CcodeGen（cpp/py 源码，style A/B）
 ├─ 验证：CcodeProc（无 shell 进程）→ CcodeVerify（语义门禁+外部编译）
 ├─ 观测：CcodeDebug（六阶段 trace）
 ├─ 自举：CcodeSelfGen（词→类）、CcodeActionGen（spec→动作表）
 ├─ 修复：CcodeRepair（A→B 风格重试）
 └─ 扫描：CcodeScan（目录递归统计）
```

动作表：`code_action.h/.i`，纯 `BITn`（BIT0–BIT16），末行全 0 锚点，`CODE_ACTION_COUNT` 含锚点。
旧 3 个生成动作保持原行为；新命令只在 `argv[1]` 命中白名单时路由。

---

## 3. 命令表（17 条）

| 命令 | 语法 | 输出/退出 |
| --- | --- | --- |
| `lang` | `lang [kdb]` | `knowledge lang=.. keywords=.. operators=..`；0/1 |
| `tokenize` | `tokenize <file> [kdb]` | 每行 `line:col kind text` + `tokens=N`；0/1 |
| `parse` | `parse <file> [kdb]` | AST 缩进树 + `ast_nodes=N parse_errors=..`；错误 1 |
| `store` | `store <kdb> [export <out> \| export-json <out>]` / `store <json> import-json <out.kdb>` | 统计 + `store_errors=..` |
| `check` | `check <file> [kdb]` | `sem-error:line:col code msg` + `symbols=.. sem_errors=..` |
| `ir` | `ir <file> [kdb]` | `ir:...` + `ir_nodes=N` |
| `gen` | `gen <file> <kdb> <cpp\|py> [out] [style 0\|1]` | 写文件 + `gen_target=.. gen_lines=..` |
| `verify` | `verify <file> <kdb> <cpp\|py>` | `verify_result=pass\|fail` + 编译日志；0/1/2 |
| `debug` | `debug <file> <kdb> <cpp\|py> [trace]` | `trace:stage=.. status=.. ms=..` + `trace_result=..` |
| `selfhost` | `selfhost <words.kdb> <out_dir>` | 生成 `code_<word>.h/.cpp` 并逐个编译 |
| `repair` | `repair <file> <kdb> <cpp\|py> [out]` | `repair_result=pass attempts=N style=A\|B` |
| `actiongen` | `actiongen <actions.kdb> <out_dir> [compat]` | 生成动作表 + 编译检查；compat 供 B4 |
| `scan` | `scan <dir> <cpp\|py> [list]` | `scan_files/tokens/lines/errors` + 清单 |
| legacy | `code <src_path> <pack> <action>` | 原生成器行为不变 |

> Python 源（`py.kdb`）：`parse/check/gen py/verify py` 可用；`gen cpp` 对 Python 源明确报错。
> 语言子集与边界以 `ai/code-package/validation/capability.json` 为准（15 supported / 2 planned）。

---

## 4. 知识格式

- **`.kdb` 文本**：`language/version/keyword/operator` 行；UTF-8 BOM 兼容；注释 `#`。
- **JSON**：`{"language","version","keywords":[...],"operators":[{"symbol","precedence","assoc"}]}`；
  最小解析器（无第三方库），支持 `\" \\ \n \t \r \/`。
- **SQL**：`code_v2.sql` 表结构；`kdb_sql_sync.py` 离线互转（幂等 INSERT）。
- **一致性**：`format_consistency.py a.kdb b.kdb`；kdb→JSON→kdb→SQL 链路已纳入 smoke。

---

## 5. 扩展配方

### 5.1 加一条命令（动作）
1. `code_action.h`：加 `word = BIT<N>`（N 唯一、≤63）。
2. `code_action.i`：加 HELP 宏与 `{0,(ACTION_T)CodeAtcion::word,EatcionRelation::equal,nullptr,"word",HELP}` 行。
3. `code.cpp`：`code_is_intel_word` 白名单 + 参数路由 + `do_action` 分支 + `xxx_cmd()`。
4. 新增 worker 头/源（单类单文件、`this->`、Tab、`#if WINDOWS_OS`）。
5. `build.ps1` 源列表加文件；`smoke.ps1` 加正/负例；跑门禁。

### 5.2 加一种语言
1. 写 `<lang>.kdb`（词表/运算符）；`code lang <kdb>` 验证统计。
2. 若是 C-like 结构可直接 `tokenize/parse/check/gen`；否则需扩展 lexer/parser（缩进语言要加 indent token）。
3. `scan` 扩展名映射（`code_scan.cpp::match_ext`）。
4. `verify` 的 `verify_suite.cmd` 对应编译器命令（如 `python -m py_compile`、`node --check`）。

### 5.3 加生成目标/模板
1. `CcodeGen` 增加目标分支（`gen_file` 里的 `py/cpp` 判定 + emit 函数）。
2. 保持确定性输出（排序/固定缩进），并加"生成物可编译"的 smoke 用例。
3. 长期方向：模板入库（`code_template/gen_rule`），由数据决定而不是 if 分支。

### 5.4 重建动作表（B4）
`actiongen actions.kdb gen_table compat` → `build_gen.ps1` 编译 `-DCODE_ACTION_USE_GEN=1` 变体 →
`action_diff.py` 三方一致性检查；确认后人工审阅再切默认。

---

## 6. 测试门禁

| 级别 | 命令 | 期望 |
| --- | --- | --- |
| code 编译 | `build.ps1` | 0 warning / 0 error |
| code 行为 | `smoke.ps1` | **326/326** |
| 生成表变体 | `build_gen.ps1` + smoke 内 `code_cli_gen` 运行 | 构建/运行通过 |
| 静态/单测 | `file_action_check.py`、`kb_check.py`、`command_catalog.py`、`test_kdb_sql_sync.py` | errors=0 / 7 OK |
| file 包回归 | file `build/smoke/security/bat` | 0 warning / 60/12/39 |

失败排查：`build.log` 看 warning/error；`code_cli <cmd> ...` 手工复跑；`CODE_CC` 指向可用编译器；
清理 `ai/code-package/validation/*.exe` 重建；确认 `code_table/gen_table` 已被 `.gitignore`。

---

## 7. 坑位清单（真实踩坑）

1. **UTF-8 BOM**：PowerShell `Set-Content -Encoding utf8` 会写 BOM；kdb/JSON/actiongen 加载器都已跳过 `EF BB BF`。
2. **目录判断**：用 `ifstream` 判断目录不可靠；用 `stat`。
3. **生成器 expr**：style A 曾漏 `Call/Index`，生成 `int x = add;`；新增节点必须同步两条渲染路径。
4. **arity 误报**：函数声明本身也会命中"调用"模式；token 级语义要区分声明/调用。
5. **BOM/CRLF 在 smoke 断言**：PowerShell 字符串 `$` 锚点遇 `\r`，用 `\s*$` 或 `-match` 宽松匹配。
6. **拼接脚本行**：编辑 smoke 时误把两行拼一行导致整脚本解析失败。
7. **推送**：国内 GitHub 不稳定，最多 3 次后停；`push --porcelain` 看逐 ref 结果。
8. **生成物误提交**：`gen_table/`、`__pycache__/`、`*.exe` 已加入 `.gitignore`，提交前 `git status` 必看。
9. **Zig `-fsyntax-only` 缓存 rename 报错**：改用 `-c -o`。
10. **`system()/popen()` 禁用**：外部进程走 `CcodeProc`（`CreateProcessA`/`fork+exec`），带超时与输出截断。

---

## 8. 阶段索引

| 文档 | 阶段 | 一句话 |
| --- | --- | --- |
| `07` | P0–P2 | 知识/词法/解析（22 断言） |
| `08` | P3 | `CcodeStore` 校验/导出（35） |
| `09` | P4 | 语义检查（45） |
| `10` | P5 | IR + cpp/py 生成（66） |
| `11` | P6 | 无 shell 进程 + verify（75） |
| `12` | P7 | 六阶段 trace（90） |
| `13` | P8 | 自举 B1：词→类（103） |
| `14` | P9 | 修复环 A/B（112） |
| `15` | P10 | 动作表 B3（127） |
| `16` | P11 | kdb↔SQL 离线同步（128） |
| `17` | P12 | 第一轮全量回归 |
| `18`–`26` | P13–P22 | 函数/数组、目录扫描、B4/JSON/一致性/Python/lvalue/for/break/do（252） |
| `21`–`23` | P16–P18 | JSON 存储、三格式一致、第二轮回归 |
| `24`–`26` | P19–P22 | 开发者手册、Python 知识、左值赋值、for 循环 |
| `27`–`28` | P23–P24 | 最终回归发布、break/continue（**238**） |
| `29`–`33` | P25–P30 | 文档/技能卡、do-while、能力矩阵、Python 缩进设计（254） |
| `34`–`38` | P31–P35 | Python 缩进词法/解析/闭环、第五轮回归（**280**） |

---

## 9. 路线图

| 优先级 | 事项 |
| --- | --- |
| P0 | MySQL 实连：`CcodeStore` 读 `token/operator`（需实例） |
| P0 | 更多语言：Python 缩进 lexer、JS/Go 词表与生成目标 |
| P1 | 语义作用域：局部作用域/遮蔽/返回类型 |
| P1 | 数组赋值/lvalue、结构体/指针子集 |
| P2 | 模板入库（`code_template/gen_rule`）替代 if 分支 |
| P2 | DAP 调试适配器（gdb/debugpy） |
| P3 | B4 正式切换生成动作表为默认（需全量回归 + 人工审阅） |

---

## 10. 文件地图

| 内容 | 路径 |
| --- | --- |
| 命令对象/动作表 | `src/code/code.cpp`、`code.h`、`code_action.h/.i` |
| 知识/存储 | `code_knowledge.*`、`code_store.*` |
| 前端/语义 | `code_lexer.*`、`code_parser.*`、`code_semantic.*` |
| IR/生成 | `code_ir.*`、`code_gen.*` |
| 验证/观测 | `code_proc.*`、`code_verify.*`、`code_debug.*` |
| 自举/修复/扫描 | `code_selfgen.*`、`code_actiongen.*`、`code_repair.*`、`code_scan.*` |
| 验证壳 | `ai/code-package/validation/`（build/smoke/build_gen/stub） |
| 工具 | `ai/code-package/tools/`（kdb_sql_sync、action_diff、format_consistency） |
| 知识样本 | `ai/code-package/validation/knowledge/cpp.kdb`、`actions.kdb`、`selfhost_words.kdb` |
