# 07 超级 libc 十轮战役最终报告（R1–R10）

> 状态：R1–R10 完成（2027-01-01）。分支 `master`；R1–R7 已推送，R8–R10 本地提交（推送受网络影响，3 次重试失败，见 §7）。
> 入口：[README](README.md) · [01 架构](01-super-libc-architecture.md) · [02 API](02-libc-api-reference.md) · [03 解释层](03-interpretation-level.md) · [04 覆盖矩阵](04-coverage-matrix.md) · [05 CLI/工具链](05-cli-and-tooling.md) · [06 审计台账](06-audit-and-roadmap.md) · [KB48](../../ai/kb/48-super-libc.md)

## 1. 目标回顾

把 `src/libc`（原 5 函数调用层样本）升级为 iwant 风格“超级 libc 类库”，同时学习 libc++/glibc、审计并优化共享其他 wrapper 包、实现解释级 libc，进行 10 轮迭代达到世界级工程质量。

## 2. 最终指标（R8/R9）

| 指标 | 最终值 |
| --- | --- |
| wrapper 方法（catalog） | **392**（7 包；全部可链接） |
| 自动绑定 thunk | **212** |
| 手写 native 方法 / 签名 | **60** 方法 / **75** 签名（含 strtol 族/abs/fread/fwrite/fprintf 等重载） |
| 仅描述 descriptor | **120**（wchar 20、cstdio 流/变参/回调/指针、stdlib 回调/结构体等） |
| `ClibcRegistry` 签名 / 可调用 | **407 / 287** |
| 唯一重名 | `abs`（cstdlib int + math real） |
| 自动生成 | `src/libc/libc_auto.cpp`（392 方法目录 + 212 thunk）；`ai/libc-class/libc_matrix.json`、`doc/libc-class/data/libc_matrix.json` |
| 其他包修复 | W1–W19 台账（P0 全部修复：缺 `C::` 定义、getdelim/getline、gets 溢出、g_abs/g_exit 重名等）；math f/l 补 44 方法 |
| 测试（R11 最新） | `LIBC_SUITE 382/0`；`LIBC_FORMAT_SCAN 54/0`；`LIBC_FUZZ 3700/0`；`LIBC_CLI 61/0`；`LIBC_FUZZ_CLI 287/0`；`LIBC_BENCH PASS`；`EXPR 25/0`（R8 时点为 345/45/272） |
| 门禁模式 | normal；ASan+UBSan；`_GLIBCXX_DEBUG`（suite/format/fuzz；CLI normal） |
| 基准（@5000 次，R11 最新） | find 13.50M/s、invoke 3.25M/s、format 396k/s、scan 413k/s、interp 107k/s、handle 44.09M/s（校验和 14,985,000）；R8 基线 find ~263k/invoke ~266k/format ~445k/scan ~365k/interp ~62k |
| 文档 / KB | `doc/libc-class/01–07` + README + 数据；`ai/kb/48-super-libc.md`；`ai/libc-class/PROGRESS.md`、notes 00/01 |
| 全库计数 | 103 包 / 7412 文件 / 274,763 行 / 2846 类 / 469 action rows / 261 文档；VS 7667 条目 / 7510 src；Makefile 56 |

## 3. 十轮记录

| 轮 | 主题 | 关键交付 | 提交 |
| --- | --- | --- | --- |
| R1 | 学习 + 审计 + 起始修复 | libc++/glibc 学习（notes/00）、wrapper 审计（notes/01，W1–W19）；修 `Cabs` 浮点截断；`Cmath` 接入全局装载；Linux 门禁 `libc_check.py` | `0689f54e` |
| R2 | 类型化调用层 | `LibcValue`（void/int/uint/real/bool/string/bytes/handle）、`LibcSignature`、`ClibcRegistry`（重载/find/invoke/describe/list）、`ClibcHandles`、`Cexpr_value` 扩展；suite 73；ASan/debug | `5954d423` |
| R3 | 生成绑定 + wrapper 缺陷 | 生成器（348 方法/172 auto/35 native/142 desc）、`libc_auto.cpp`、字符串/转换/资源 native；修 W1–W6/W9/W10/W13（6 类 18 缺定义、nanl/fpclassify、getdelim、gets、g_abs、hex、math 头、coverage）；suite 175；all 7 包链接 | `f58eb341` |
| R4 | printf/scanf 引擎 | `ClibcFormat`（flags/`*`/位置/长度/`%a`/`%p`/`%n` 策略/预算/无截断）、`ClibcScan`；`printf/sprintf/snprintf/asprintf/format`；errno 立即捕获/endptr 越界防御；suite 180 + format 54 | `68214ec5` |
| R5 | 资源/IO/时间 | FILE 句柄 IO（fopen/fread×3/fwrite×2/fgets/fputs/fprintf/fseek/ftell/fflush/feof/ferror/tmpfile/…）、内存句柄 mem* 重载、remove/rename/getenv/time/ctime/strftime；suite 228 | `10997f67` |
| R6 | 解释级 | `ClibcPolicy`（安全默认）、`ClibcScanner`（code/raw/strings、trie、JSON）、`ClibcInterpreter`（直线脚本+表达式+变量+内建+预算+错误位置+trace）；suite 330；`03` | `0db3aa92` |
| R7 | CLI + 其他包补全 | action 表 9 动作/12 词 + `Clibc::deal_cmd`（help/list/describe/resolve/call/exec/scan/check/policy）；math 22 类 44 f/l；Makefile 56；`05`；suite 345 + CLI 45 | `45366c61` |
| R8 | 加固/性能 | 差分 fuzz 3700、CLI fuzz 272、`bench` + bench.py；ASan 发现 fuzz 自身越界并修复；ASan/debug 验证；`06`/KB48 | `724edd05` |
| R9 | 文档/全门禁/快照 | 最终报告、全库同步（codebase/VS/tree/portability/Makefile）、静态门禁与树/文件回归、fuzz 边界修复、action 表风格修复 | `03d59d66` |
| R10 | 最终复跑/推送/收尾 | 最终复核：ASan suite/format/fuzz、debug、CLI 45/272/bench、tree/file/EXPR/静态门禁；推送重试与远端状态报告 | 本提交 |

## 4. 关键工程决策

1. **值模型**：以 `LibcValue` 替代裸指针变参；out-param → `outputs`，资源 → handle，bytes copy-on-write；解释器/CLI 无需指针语义。
2. **生成 + 手写分层**：标量/`const char*` 参数自动绑定；危险/变参/回调/指针出参/资源手写 native；生成器 `--check` 锁定目录与矩阵。
3. **格式/扫描引擎**：只做解析/校验/预算，单步交原生 snprintf/sscanf；`%n` 默认拒绝；差分 fuzz 校验。
4. **安全默认策略**：拒绝 fs-read/fs-write/process/env/unsafe；`fopen` 写模式额外 fs-write；显式 `--allow-*`；策略在解释器/CLI 层，不改变 C++ 可信调用。
5. **errno 捕获契约**：`err_captured` 在 C 调用后立即保存，避免结果构造改变 errno（ASan 实证）。
6. **测试金字塔**：suite（API/IO/策略/解释）+ 独立 format/scan（快速） + 差分 fuzz + CLI smoke/fuzz/bench + 全包编译链接。
7. **共享修复**：wrapper 缺陷回到源包修复并回归各门禁；不留在 libc 层打补丁。

## 5. 验证矩阵（R8/R9）

| 门禁 | 结果 |
| --- | --- |
| `libc_check.py`（normal，R11） | suite 382/0、format 54/0、fuzz 3700/0、CLI 61/0、fuzzCLI 287/0、bench PASS |
| `libc_check.py --asan`（R11） | ASan/UBSan：suite 382/0、format 54/0、fuzz 3700/0；`libc validation: PASS` |
| `libc_check.py --debug`（R11） | `_GLIBCXX_DEBUG`：suite 382/0、format 54/0、fuzz 3700/0；`libc validation: PASS` |
| `object-expression/validation/check.py` | EXPR 25/0 |
| 生成器 `--check` | methods=392 auto=212 manual=60 desc=120 linkable=392；report ok |
| `codebase_survey --check` | packages=103 files=7412 actions=469 |
| `vs_project_sync --check` | ok projects=3；7667/7510 |
| `tree_matrix.py --check` / `objective_check.py` | ok / checks=704 rounds=20 errors=0 |
| `portability64_audit.py --check` | errors=0 warnings=1（既有 uri 窄化） |
| `check_hygiene.py` | errors=0 warnings=1（H08 多文件暂存） |
| `action_table_style.py` | tables=16 errors=0 warnings=0（修复 libc_action 锚点/COUNT 约定） |
| tree / file 回归 | tree smoke/bench PASS、actions/cli/demo/payload/generic/robustness/hardening/examples PASS；file tree 225/0、legacy 63/0 |
| CLI（R10 重建） | `LIBC_CLI 45/0`、`LIBC_FUZZ_CLI 272/0`、`LIBC_BENCH PASS`（checksum 14,980,000） |
| 提交/远端 | 见 §7 |

## 6. 已知限制（如实声明）

- `wchar` 20 个方法仍为 descriptor（未实现 UTF-8↔wide 转换）；C `wchar_t*` 不进入值模型。
- 回调/结构体/变参/裸指针 C 入口（qsort/bsearch/div/scanf 族/stdio 缓冲/`locale`/`time` 结构体等）保持 descriptor；C 风格指针 API 仍由 `Cxxx` wrapper 直接提供。
- `t`/`z`/`j` 部分 printf 长度按平台宽度实现；Windows 分支只做语法/列表审查，未实机（W18）。
- 解释器为直线脚本（无 if/while/函数定义/数组）；`%n` 仅在显式开启时记录计数，不写内存。
- `ClibcRegistry` 直接调用不受策略限制（可信 C++ 层）；策略只在解释器/CLI 强制。
- 基准为单机容器数字，含噪声；非正式性能承诺。
- `src/libc` 采用显式 opt-in（`root.addMe(&libc)`/CLI），未加入 global 自动装载（避免全包链接依赖变化）。

## 7. 提交与远端

- 提交链：R1 `0689f54e`、R2 `5954d423`、R3 `f58eb341`、R4 `68214ec5`、R5 `10997f67`、R6 `0db3aa92`、R7 `45366c61`（以上已推送至 `origin/master`）；R8 `724edd05`、R9 `03d59d66`、R10（本提交）为本地提交。
- 远端：`origin/master` 当前在 `45366c61`；R8 起推送连续 3 次失败（GnuTLS `-110` / 空响应超时 / GnuTLS `-110`），按仓库规则停止重试并在本报告如实记录；网络恢复后 `git push origin master` 即可同步 R8–R10。
- 工作区：`git status` 仅剩未推送的本地提交（无未提交/未跟踪交付物）。

## 8. 复现

```bash
python3 ai/libc-class/validation/libc_check.py           # 全量 normal
python3 ai/libc-class/validation/libc_check.py --asan    # ASan/UBSan
python3 ai/libc-class/validation/libc_check.py --debug   # _GLIBCXX_DEBUG
python3 ai/object-expression/validation/check.py
python3 ai/tools/codebase_survey.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/portability64_audit.py --check
python3 ai/tree-class/tools/tree_matrix.py --check
python3 ai/tree-class/tools/objective_check.py
python3 ai/tools/check_hygiene.py
```


---

## 9. R11 追加报告（2026-01-02）：函数名关联/运行时 API

- 任务：继续优化一轮 libc；提出并实现 function name 关联 CLI/解释器脚本，使外部脚本或 CLI 字串调用编译期运行时的内部函数（Python/PHP 式 API）；5 轮思考与思维库更新。
- 交付：`src/libc/libc_function.h/.cpp`、`libc_runtime.cpp`、`Clibc`/`ClibcRegistry`/`ClibcHandles`/CLI 增强；CLI `functions`/直呼/脚本/`libc_call`/`bind_object`；6 builtins；alias 索引与句柄二分；文档 `08`、KB50、五轮思考。
- 验证：`LIBC_SUITE 382/0`（+48 R11 断言）、format/scan 54、fuzz 3700、CLI smoke/fuzz/bench、ASan/debug、object-expression；实测数字见 PROGRESS/08。
- 推算：复用 registry 使 R11 仅约 1.1k 行新增即获五入口；每包接入 `bind_object` 0.5–1 人日；R12 常驻 JSON-RPC 200–400 行、dlopen ABI 1–2 周；风险与限制见 `08` §7。
