# libc-class — 超级 libc 类库与解释级 libc

> 目标：以 iwant code 风格把 `src/libc` 建设成“C 标准库/部分 POSIX 的类化 + 类型化调用 + 资源句柄 + 格式化/扫描引擎 + 文本识别 + 脚本解释”的超级 libc 类库，并反向优化/共享 `cstdio/cstdlib/ctime/ctype/string/wchar/math/object_expr`。
> 战役：10 轮循环（2027-01-01 起），逐轮记录见 [ai/libc-class/PROGRESS.md](../../ai/libc-class/PROGRESS.md)。

## 文档地图

| 文件 | 内容 |
| --- | --- |
| [`01-super-libc-architecture.md`](01-super-libc-architecture.md) | 学习 libc++/GNU libc；分层架构、值/签名/资源/解释级模型、边界与 10 轮计划 |
| [`02-libc-api-reference.md`](02-libc-api-reference.md) | `Clibc` / `LibcValue` / `LibcSignature` / `ClibcRegistry` / `ClibcHandles` API 与 R2 样本（`ClibcFormat/Scan/Interpreter` 随后续轮次补充） |
| [`03-interpretation-level.md`](03-interpretation-level.md) | 解释级 libc：符号扫描、调用表达式、脚本 VM、安全策略与示例（待 R5 起补充） |
| [`04-coverage-matrix.md`](04-coverage-matrix.md) | 343 个 wrapper 方法 / 275 个别名的覆盖与可调用矩阵（生成） |
| [`05-validation-and-bench.md`](05-validation-and-bench.md) | 差分/ASan/debug/fuzz/bench 证据与复现命令 |
| [`06-audit-and-roadmap.md`](06-audit-and-roadmap.md) | 缺陷台账、其他包优化/共享、残留限制与后续路线 |

## 当前状态（R1 起点）

- 既有：`src/libc` 为 5 个样本（`strlen/memcpy/printf/abs`）的调用层切片；7 个 wrapper 包共 343 个 static `_c` 方法、281 个 class/alias 条目（270 个可调用条目 / 269 个不同别名；`ai/cstdio-class/libc_aliases.json`）。
- R1：建立 Linux 门禁 `ai/libc-class/validation/libc_check.py`；修复 `src/math/abs.cpp` 浮点重载截断缺陷；把 `Cmath` 接入 `Object::add_global_objects()`；完成 libc++/glibc 设计学习与 wrapper 审计；制定超级 libc 架构。
- 后续：见 `PROGRESS.md` 与 `01` 的 10 轮计划。
