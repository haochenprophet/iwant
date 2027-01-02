# ai/libc-class — 超级 libc 工作区

> 目标：`src/libc` 从 5 函数调用层样本升级为 iwant 风格“超级 libc”：标签值/签名注册表/资源句柄/printf/scanf 引擎/符号扫描/脚本解释器/安全策略/CLI，并反向优化共享其他 wrapper 包。
> 目标文档：[doc/libc-class/README.md](../../doc/libc-class/README.md)、[01 架构](../../doc/libc-class/01-super-libc-architecture.md)、[15 轮进度](PROGRESS.md)。
> 过程笔记：[notes/00-study-lessons.md](notes/00-study-lessons.md)（libc++/glibc 学习）、[notes/01-wrapper-audit.md](notes/01-wrapper-audit.md)（wrapper 审计，R1）。
> 旧 cstdio 类化计划：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)；覆盖数据：[ai/cstdio-class/libc_coverage.json](../cstdio-class/libc_coverage.json)、[libc_aliases.json](../cstdio-class/libc_aliases.json)。

## 现状（R11，2026-01-02）

- Catalog：7 个 wrapper 包 343 个 static `_c` 方法、281 个 class/alias 条目（270 可调用条目 / 269 个不同别名 / 339 个不同 C 名，含 math 的 70 个 f/l 方法变体）；11 个非可调用条目（包主类/工具类）；唯一重名 `abs`（cstdlib + math）。
- `src/libc`：`LibcValue`（void/int/uint/real/bool/string/bytes/handle）、`LibcResult`（status/err/value/output/outputs）、`LibcSignature/Param`（header/package/category/flags/ret_type/params/variadic/thunk）、`ClibcRegistry`（重载评分、find/find_all/invoke/describe/list）、`ClibcHandles`（FILE*/内存句柄）、`Clibc`（Object 表达式 dispatcher，保留旧接口）。
- 共享：`Cexpr_value` 扩展 `uint/bytes/handle`；`Cexpr_result` 增加 `outputs`；`Clibc` 与表达式层双向转换。
- 其他包：修复 `src/math/abs.cpp` 浮点重载截断；`Cmath::add_global_objects` 并接入 `Object::add_global_objects()`；`Cmath` loader 探针。
- R3：生成器 `tools/gen_libc_registry.py` 产出 348 方法 catalog（172 auto + 35 native 签名 + 142 descriptor、全部可链接）；`src/libc/libc_auto.cpp`；native 扩展内存/字符串/转换/资源；`libc_suite` 175 断言；门禁 `python3 ai/libc-class/validation/libc_check.py`（编译全部 7 个 wrapper 包，`--asan`/`--debug`）。
- R4：`ClibcFormat`/`ClibcScan` 引擎（flags/`*`/位置/长度/`%a`/`%p`/`%n` 策略/预算；扫描抑制/宽度/scanset/EOF）；`sprintf/snprintf/asprintf/format` 适配；`libc_format_test` 54。
- R5：FILE 句柄 I/O、内存句柄 `memcpy/memmove/memset/memcmp/memchr/strlen` 重载、`remove/rename/getenv/time/ctime/strftime`；suite 228。
- R6：`ClibcPolicy`、`ClibcScanner`、`ClibcInterpreter`（直线脚本+表达式+内建+预算+错误位置）；suite 330。
- R7：CLI/action 表（help/list/describe/resolve/call/exec/scan/check/policy）、math 22 类 44 个 f/l 方法、Makefile 56、catalog **392 方法 / 407 签名 / 287 可调用**；suite 345；`LIBC_CLI 45/0`。
- R8：差分 fuzz 3700、CLI fuzz 272、`bench`（find 263k、invoke 266k、format 445k、scan 365k、interp 62k ops/s @5000 次）；ASan 发现并修复 fuzz 测试自身 `random_string` 越界；normal/ASan/debug 验证见 `PROGRESS.md`。
- R11：函数名关联与运行时 API（`libc_function.h/.cpp`、`libc_runtime.cpp`、6 builtins、CLI `functions`/直接函数名、脚本/`libc_call`、`bind_object`）；alias 哈希索引 + 句柄二分；suite **382/0**、CLI **61/0**、CLI fuzz **287/0**、format/scan 54、fuzz 3700；bench find 13.50M（~51×）/invoke 3.25M（~12×）/handle 44.09M ops/s；文档 `doc/libc-class/08`、`ai/kb/50`、`thinking/00-five-round-thinking.md`。
- 文档：`doc/libc-class/01–06`、`ai/kb/48-super-libc.md`、`six wrapper` 审计 W1–W19 台账。

## 目录

| 路径 | 内容 |
| --- | --- |
| `validation/libc_check.py` | Linux 主门禁：suite + format/scan + 差分 fuzz + CLI + cli_smoke/fuzz_check/bench；`--asan`/`--debug` |
| `validation/libc_suite.cpp` | 核心 suite（值/句柄/注册表/表达式/wrapper 修复/策略/扫描/解释/IO/math f/l/R11 函数名运行时） |
| `thinking/00-five-round-thinking.md` | R11 五轮思考（建模/架构/安全/实现/复盘与推算） |
| `validation/libc_format_test.cpp` | printf/scanf 独立快速差分（54） |
| `validation/libc_fuzz_test.cpp` | 格式/扫描确定性差分 fuzz（3700） |
| `validation/cli_smoke.py` / `fuzz_check.py` / `bench.py` | CLI 行为/随机/基准门禁 |
| `validation/harness.cpp`、`build.ps1` | 旧样本与 Windows 构建列表（保留） |
| `tools/` | 生成器 `gen_libc_registry.py`、报告 `gen_libc_report.py` |
| `notes/` | 学习/审计笔记（R1 基线）；`thinking/` R11 五轮思考 |
| `PROGRESS.md` | 10 轮 + R11 逐轮记录 |

## 快速验证

```bash
python3 ai/libc-class/validation/libc_check.py
python3 ai/libc-class/validation/libc_check.py --asan
python3 ai/libc-class/validation/libc_check.py --debug
```
