# libc-class — 超级 libc 类库与解释级 libc

> 目标：以 iwant code 风格把 `src/libc` 建设成“C 标准库/部分 POSIX 的类化 + 类型化调用 + 资源句柄 + 格式化/扫描引擎 + 文本识别 + 脚本解释”的超级 libc 类库，并反向优化/共享 `cstdio/cstdlib/ctime/ctype/string/wchar/math/object_expr`。
> 战役：10 轮循环（2027-01-01 起）+ R11 函数名运行时 API（2026-01-02），逐轮记录见 [ai/libc-class/PROGRESS.md](../../ai/libc-class/PROGRESS.md)。

## 文档地图

| 文件 | 内容 |
| --- | --- |
| [`01-super-libc-architecture.md`](01-super-libc-architecture.md) | 学习 libc++/GNU libc；分层架构、值/签名/资源/解释级模型、边界与 10 轮计划 |
| [`02-libc-api-reference.md`](02-libc-api-reference.md) | `Clibc` / `LibcValue` / `LibcSignature` / `ClibcRegistry` / `ClibcHandles` / `ClibcFormat` / `ClibcScan` / 策略 / 扫描器 / 解释器 API（R7） |
| [`03-interpretation-level.md`](03-interpretation-level.md) | 解释级 libc：安全策略、符号扫描、脚本解释器语法/预算/错误与示例 |
| [`04-coverage-matrix.md`](04-coverage-matrix.md) | 392 方法 / 407 签名 / 287 可调用的覆盖矩阵（生成） |
| [`05-cli-and-tooling.md`](05-cli-and-tooling.md) | CLI 命令/类型化参数/策略开关/JSON；Makefile、fuzz/bench 证据与复现 |
| [`06-audit-and-roadmap.md`](06-audit-and-roadmap.md) | W1–W19 缺陷台账、其他包优化/共享、残留限制与后续路线 |
| [`07-final-report.md`](07-final-report.md) | 十轮最终报告：指标、逐轮记录、验证矩阵、限制与复现（含 R11 追加） |
| [`08-function-name-runtime-api.md`](08-function-name-runtime-api.md) | **R11 函数名关联与运行时 API**：`ClibcFunctionHub`、6 builtins、CLI `functions`/直呼、脚本/`libc_call`、Object 桥、安全/性能/推算 |

## 当前状态（R11，2026-01-02）

- Catalog：7 个 wrapper 包 **392** 个 static `_c` 方法（全部可链接）；**212 auto + 60 manual + 120 descriptor**；native **75** 签名；`ClibcRegistry` **407** 签名 / **287** 可调用；唯一重名 `abs`。
- R4–R8：printf/scanf 引擎；FILE/内存句柄 IO/时间/环境；策略/扫描器/解释器；CLI/action 表；math f/l；差分 fuzz 3700、CLI fuzz 272、bench（find 263k/invoke 266k/format 445k/scan 365k/interp 62k ops/s）；ASan/UBSan 与 `_GLIBCXX_DEBUG`。
- 已实现：标签值/句柄/注册表/重载/自省；auto/native 覆盖；printf/scanf；FILE/内存句柄/时间/环境；策略/扫描/解释；CLI；math f/l；fuzz/bench；`Cexpr_value` 共享；`Cmath` 全局装载；W1–W6/W9–W11/W13/W17 修复；`ai/kb/48-super-libc.md`。
- R11：函数名关联与运行时 API（`libc_function.h/.cpp`、`libc_runtime.cpp`、6 builtins、`functions`/直呼/脚本/`libc_call`、`bind_object`）；alias 哈希索引 + 句柄二分；suite 382/0、CLI 61/0、CLI fuzz 287/0、format/scan 54、fuzz 3700；bench find 13.50M（~51×）/invoke 3.25M（~12×）/handle 44.09M ops/s。详见 [`08`](08-function-name-runtime-api.md)、[`07`](07-final-report.md) 追加、PROGRESS。
- 最终报告：[`07-final-report.md`](07-final-report.md)；R9 全门禁/R10 收尾/R11 追加见 PROGRESS。
