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

## 当前状态（R7）

- Catalog：7 个 wrapper 包 **348** 个 static `_c` 方法（全部可链接）；**172 auto + 35 native = 207 可调用签名**；**142 descriptor**；`ClibcRegistry` 349 签名；唯一重名 `abs`。
- R7：`libc` CLI（action table + `Clibc::deal_cmd`：help/list/describe/resolve/call/exec/scan/check/policy；`LIBC_CLI 45/0`）；math 补齐 44 个 f/l 方法（catalog **392 方法 / 407 签名 / 287 可调用**，native 75）；`src/libc/Makefile`、`src/wchar/Makefile`；`05-cli-and-tooling.md`。
- 已实现：标签值/句柄/注册表/重载/自省；auto/native 覆盖；printf/scanf；FILE/内存句柄/时间/环境；策略/扫描/解释；CLI；math f/l；`Cexpr_value` 共享；`Cmath` 全局装载；W1–W6/W9–W11/W13/W17 修复。
- 下一步（R8）：格式/扫描/解释器/CLI fuzz、ASan/UBSan/debug、基准与性能修复；R9 文档/KB/全门禁；R10 收尾。
