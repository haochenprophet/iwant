# ai/libc-class — 超级 libc 工作区

> 目标：`src/libc` 从 5 函数调用层样本升级为 iwant 风格“超级 libc”：标签值/签名注册表/资源句柄/printf/scanf 引擎/符号扫描/脚本解释器/安全策略/CLI，并反向优化共享其他 wrapper 包。
> 目标文档：[doc/libc-class/README.md](../../doc/libc-class/README.md)、[01 架构](../../doc/libc-class/01-super-libc-architecture.md)、[15 轮进度](PROGRESS.md)。
> 过程笔记：[notes/00-study-lessons.md](notes/00-study-lessons.md)（libc++/glibc 学习）、[notes/01-wrapper-audit.md](notes/01-wrapper-audit.md)（wrapper 审计，R1）。
> 旧 cstdio 类化计划：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)；覆盖数据：[ai/cstdio-class/libc_coverage.json](../cstdio-class/libc_coverage.json)、[libc_aliases.json](../cstdio-class/libc_aliases.json)。

## 现状（R3）

- Catalog：7 个 wrapper 包 343 个 static `_c` 方法、281 个 class/alias 条目（270 可调用条目 / 269 个不同别名 / 339 个不同 C 名，含 math 的 70 个 f/l 方法变体）；11 个非可调用条目（包主类/工具类）；唯一重名 `abs`（cstdlib + math）。
- `src/libc`：`LibcValue`（void/int/uint/real/bool/string/bytes/handle）、`LibcResult`（status/err/value/output/outputs）、`LibcSignature/Param`（header/package/category/flags/ret_type/params/variadic/thunk）、`ClibcRegistry`（重载评分、find/find_all/invoke/describe/list）、`ClibcHandles`（FILE*/内存句柄）、`Clibc`（Object 表达式 dispatcher，保留旧接口）。
- 共享：`Cexpr_value` 扩展 `uint/bytes/handle`；`Cexpr_result` 增加 `outputs`；`Clibc` 与表达式层双向转换。
- 其他包：修复 `src/math/abs.cpp` 浮点重载截断；`Cmath::add_global_objects` 并接入 `Object::add_global_objects()`；`Cmath` loader 探针。
- R3：生成器 `tools/gen_libc_registry.py` 产出 348 方法 catalog（172 auto + 35 native 签名 + 142 descriptor、全部可链接）；`src/libc/libc_auto.cpp`；native 扩展内存/字符串/转换/资源；`libc_suite` 175 断言；门禁 `python3 ai/libc-class/validation/libc_check.py`（编译全部 7 个 wrapper 包，`--asan`/`--debug`）。
- 样本文档（旧）：`libc_signature_matrix.json` 记录 P1 5 函数样本；新矩阵/数据由 R3+ 生成。

## 目录

| 路径 | 内容 |
| --- | --- |
| `validation/libc_check.py` | Linux 主门禁：编译 + 运行 suite / loader 探针；ASan/debug |
| `validation/libc_suite.cpp` | R2 核心 suite（值/句柄/注册表/表达式/wrapper 修复） |
| `validation/cmath_loader_test.cpp` | Cmath loader 转发/幂等探针 |
| `validation/harness.cpp` | 旧 6 项样本（保留兼容） |
| `validation/build.ps1` | Windows Zig 构建脚本（旧样本） |
| `tools/` | R3 起：生成器、矩阵、审计、基准 |
| `notes/` | 学习/审计笔记 |
| `PROGRESS.md` | 10 轮逐轮记录 |

## 快速验证

```bash
python3 ai/libc-class/validation/libc_check.py
python3 ai/libc-class/validation/libc_check.py --asan
python3 ai/libc-class/validation/libc_check.py --debug
```
