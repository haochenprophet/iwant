# 01 超级 libc 架构：从 libc++/GNU libc 到 iwant

> 状态：R1 初稿，R2–R9 迭代；最终实现与验证见 [`07-final-report.md`](07-final-report.md)（catalog 392 方法 / 407 签名 / 287 可调用）。
> 参考：[libc++ 文档](https://libcxx.llvm.org/)、[GNU C Library](https://www.gnu.org/software/libc/)、本地 [ai/kb/39-glibc-kb.md](../../ai/kb/39-glibc-kb.md)、[doc/cstdio-class/02-libc-classization-plan.md](../cstdio-class/02-libc-classization-plan.md)。

## 1. 学到的设计原则

### 1.1 libc++（LLVM）

来源：[libc++ index.rst](https://llvm.googlesource.com/llvm-project/+/0ba5d984835ecb16982f166df8b7811f462ce9ba/libcxx/docs/index.rst)、[Hardening.rst](https://llvm.googlesource.com/llvm-project/+/b5f0ec80d59d054617994f0de409c38fabc8c207/libcxx/docs/Hardening.rst)。

1. **正确性优先**（Correctness as defined by the standard）：实现可测、可对照，不凭“看起来对”。
2. **快执行、少内存、快编译**：避免为抽象付出不必要的运行/编译成本；能力按层裁剪。
3. **ABI 兼容是设计约束**：已发布的接口/布局不能随意破坏；新能力以新增类型/重载/版本引入。
4. **大量单元测试**：测试是库的一部分；广覆盖 + 边界 + 回归。
5. **Hardening 分级**：断言/检查按 fast/extensive/debug 分级，在安全与性能间取舍；默认调试模式更严格。
6. **模块化头文件/清晰所有权**：用户可只依赖所需层；资源与异常边界明确。

### 1.2 GNU libc（glibc）

来源：[The GNU C Library](https://www.gnu.org/software/libc/)、[glibc 2.41 手册](https://doc.guix.gnu.org/libc/2.41/en/libc.html)、[glibc 2.44 NEWS](https://savannah.gnu.org/news/?id=10919)、本地 `ai/kb/39-glibc-kb.md`。

1. **向后兼容、可移植、高性能的 ISO C 库**：同时覆盖 ISO C17/POSIX/BSD/OS 扩展；历史符号不能坏。
2. **分层 + 符号版本**：公共头是宏/内联 + 弱别名 + sysdeps 专用实现的组合；同一个名字可能有多个版本/实现。
3. **对象模型**：`FILE`（缓冲、锁、宽窄朝向）、`malloc`（tcache/arena/mmap）、locale、errno/取消点等是系统设计，不是散函数。
4. **边界语义精细**：`strtol` 的 base/endptr/ERANGE、`printf` 的位置参数/宽度/精度/`%n`、`qsort` 的间接排序/回退、`scanf` 的 EOF/转换计数、`fread` 短读等。
5. **错误与安全**：errno 只在失败时设置；`gets`/`tmpnam`/`system` 等必须显式标记风险；新代码要防溢出/TOCTOU/资源泄漏。
6. **基准与测试驱动**：CORE-MATH、tunables、大量 conformance/differential 测试；性能与正确性同时验证。

### 1.3 对 iwant 的映射

| 原则 | iwant 落地 |
| --- | --- |
| 正确性 | 与原生 libc/`snprintf`/`sscanf` 做差分；wrapper 保留 C 语义；已知限制写入文档 |
| 快执行/少内存 | 注册表哈希/索引、格式化引擎零多余分配、扫描器一次线性；基准对照 |
| ABI 兼容 | `LibcValue` 旧枚举/字段保留；新增字段/类型只追加；`Clibc` 旧表达式接口保留 |
| Hardening | `--asan`/`--debug` 门禁；`assert` 不可用时显式边界检查；默认安全策略（解释执行白名单） |
| 分层 | wrapper 层（C ABI）→ 值/句柄 → 签名/注册 → 格式化/扫描 → 解释器 → CLI |
| 向后兼容 | 现有 `ClibcRegistry` 样本接口不变；P1 计划中的别名全部可 `describe` |
| 符号/别名 | 一个方法一个签名；同名多签名（重载）按类型评分选择；`header/package` 可限定 |
| 对象模型 | `ClibcHandles` 管理 FILE*/内存块；`LibcValue` 标签化；不暴露裸地址 |
| 精细边界 | `strtol` endptr→`outputs`；`printf/scanf` 完整格式；errno 捕获；资源关闭语义 |
| 安全风险 | `LibcPolicy` 位掩码 + 默认拒绝 `system/exit/写文件`；预算/递归/输出限制 |
| 基准/测试 | `libc_check.py` + 差分/fuzz/ASan/debug + `bench` |

## 2. 超级 libc 分层

```text
L5 Interface      Clibc（Object 表达式 dispatcher + CLI actions） + JSON/文本输出
L4 Interpretation ClibcScanner（别名扫描）+ ClibcInterpreter（脚本 VM）+ LibcPolicy
L3 Engines        ClibcFormat（printf 引擎）+ ClibcScan（scanf 引擎）
L2 Registry       LibcSignature/Param/Registry（重载解析、描述、列表）+ 生成表
L1 Values         LibcValue/LibcResult + ClibcHandles（FILE*/内存/临时资源）
L0 Wrappers       src/{cstdio,cstdlib,ctime,ctype,string,wchar,math} 的 C<name>::<name>_c
```

- **L0 不动 C ABI**：wrapper 继续一对一映射 C 函数（已修 `Cabs` 浮点截断；审计其他包）。
- **L1**：`LibcValue` 标签值（int/uint/real/bool/string/bytes/handle）；`LibcResult {status, err, value, output, outputs}`；`ClibcHandles` 以整数句柄表示 `FILE*`、`malloc` 块等。
- **L2**：`LibcSignature {alias, header, package, category, flags, ret_type, params, argc, variadic, thunk}`；按 `(alias, arg types)` 评分选重载；`describe/list/resolve` 可自省；表由 `ai/libc-class/tools/gen_libc_registry.py` 生成（catalog 343 方法 / 275 别名；可调用方法绑定 thunk）。
- **L3**：`printf` 族用统一格式引擎（不依赖 variadic C 调用，便于解释执行与安全拦截）；`scanf` 族用统一扫描引擎；与原生对照。
- **L4**：文本级符号扫描（完整标识符边界、最长匹配、字符串字面量模式）；脚本解释器支持变量、嵌套调用、bytes/handle、`print`、赋值与策略；调用可嵌套；预算限制。
- **L5**：`Clibc` 保留 `can_call_expression/invoke_call_expression`；新增脚本/扫描/描述/列表 API 与 `libc` CLI actions；默认安全策略。

## 3. 类型与语义约定

- C 值映射：`int/long/long long` → `libc_int`；`unsigned/size_t` → `libc_uint`；`double/float/long double` → `libc_real`（内部 `long double`）；`const char*` → `libc_string`；`void*/char*` 缓冲区 → `libc_bytes` 或 `libc_handle`；`FILE*` → `libc_handle`。
- 指针返回：`strchr/strstr/...` 返回匹配偏移（不返回裸指针）；`strerror/ctime/asctime` 返回字符串；`malloc/fopen/tmpfile` 返回句柄。
- 出参：`strtol` 的 `endptr`、`modf` 的整数部分等写入 `LibcResult.outputs`（顺序同签名），不写调用方内存；`scanf` 结果见解释级 API/限制。
- 重载：完全匹配 > 数值提升；`bytes` 可作 `string` 输入；`handle` 与 `bytes` 在缓冲区函数上以显式重载区分。
- 错误：`errno` 在调用前清零、调用后捕获；未知别名 `-1`（兼容样本）；策略拒绝 `-3`；参数/句柄错误 `-1/-4`；C 函数“返回失败”（如 `fopen` 返回 NULL）仍可 `status=0`，由 `value`/`outputs`/`err` 表达。
- 资源：`Clibc` 析构时不自动关闭外部句柄（显式 `fclose/free`）；解释器结束时可选择清理未释放句柄并报告泄漏。

## 4. 解释级 libc 设计

1. **扫描（scan）**：把 343 方法名/额外内建名建索引；对文本做一次线性扫描/最长匹配，输出 `{alias, offset, line, column, header, package, callable}`；区分代码模式与字符串字面量模式；默认要求标识符边界（`fabs` 不匹配 `abs`）。
2. **表达式**：兼容 `Object::eval_call_expression` 的 `alias(args...)`、字面量、嵌套调用、位置参数；扩展 uint/bytes/handle；解析错误带偏移。
3. **脚本 VM**：语句 `let x = expr;` / `x = expr;` / `expr;` / `print expr;`（分号或换行分隔、`//`/`/* */` 注释）；变量持有 `LibcValue`；调用进入注册表；错误带行/列；无任意控制流（可后续扩展 `if/while`，当前以无环为安全边界）。
4. **策略**：`LibcPolicy` 位掩码（pure/memory/stdio/fs_read/fs_write/process/env/time/locale/unsafe）；解释器默认允许 pure/memory/stdio/时间读取，拒绝文件写/进程/环境/退出；CLI `--allow-...` 显式开启；限制步数/调用深度/输出字节/字符串长度/变量数。
5. **可解释性**：`describe/list/resolve/scan` 输出机器可读 JSON；`call/exec` 返回 `{status,err,value,outputs,output,trace}`；每次调用可追踪。
6. **为什么不是通用 C 解释器**：只解释“已注册 libc 调用”，不解析声明/指针算术/结构体；以资源句柄替代裸指针，避免 UB；C++ wrapper 仍是完整 C ABI 的直接入口。

## 5. 范围与可调用目标

- Catalog：7 个 wrapper 包 343 个 static `_c` 方法、281 个 class/alias 条目（270 可调用条目）（含 `abs` 重名）；`math` 的 70 个 f/l 方法变体以方法名暴露额外 C 名（如 `acosf`/`acosl`）。全量去重后为 339 个不同 C 名、269 个不同可调用别名、270 个可调用条目。
- 可调用目标：math/ctype/string/stdlib/time 标量与字符串核心 + cstdio 句柄/格式化族 + wchar 核心（UTF-8/宽字符串转换可选）；目标 ≥200 个签名可调用，全部 343 方法可 `describe`。
- 解释级目标：扫描 343 方法别名 + 内建；脚本可执行字符串/内存/stdio/时间/数学调用与变量/嵌套；安全策略与预算测试。

## 6. 10 轮计划

| 轮 | 主题 | 交付/验收 |
| --- | --- | --- |
| R1 | 学习与基线 | libc++/glibc 学习、wrapper 审计、Linux 门禁、`Cabs` 修复、math 全局装载、架构文档 |
| R2 | 值/签名/注册表 | `LibcValue` 扩展、`LibcSignature/Param`、重载评分、`describe/resolve/list`、`Cexpr_value` 共享 uint/bytes、测试 |
| R3 | 句柄 + 生成 thunk | `ClibcHandles`；生成器/矩阵；math/ctype/string/stdlib 标量可调用；差分/边界测试 |
| R4 | printf/scanf 引擎 | 格式/位置/`*`/长度/`%n`；`ClibcFormat`/`ClibcScan`；与原生 snprintf/sscanf 差分 |
| R5 | stdio/资源/内存 | FILE 句柄、malloc/free/calloc/realloc、fread/fwrite/fgets/fputs/fprintf、临时文件；安全策略；测试 |
| R6 | 解释级 I | 扫描器、表达式扩展、脚本 VM、策略/预算；API 测试 |
| R7 | 解释级 II + CLI + 其他包 | `libc` action table/CLI、JSON、示例；math/wrapper/object_expr 共享优化；文档/数据 |
| R8 | 健壮性/性能 | fuzz、ASan/UBSan/`_GLIBCXX_DEBUG`、bench、大输入/错误注入修复 |
| R9 | 文档/矩阵/全门禁 | 02–06、KB、AGENTS/README、codebase/VS/Makefile/矩阵同步；全量回归与审计报告 |
| R10 | 收尾 | 复跑、提交/推送、远端核对、目标关闭 |

## 7. 风险与边界

- **指针/回调/结构体**：`qsort/bsearch` 回调、`FILE*`、`struct tm*`、`va_list` 不能无损映射到标签值；采用句柄/显式适配或标记不可调用（可描述）。
- **wide/locale**：`wchar_t` 宽度平台不同，UTF-8↔wide 转换依赖 locale；先做核心标量/字节接口，wide 标注限制。
- **scanf 出参**：C 语义需要写调用方指针；解释级提供“返回解析值”的独立 API，C 风格 out-pointer 以 `outputs`/句柄约定表达，文档明确。
- **安全性**：真实 libc 调用可访问文件/进程；默认策略必须拒绝危险调用；测试必须验证拒绝路径。
- **构建/注册**：新增文件会影响 codebase/VS/矩阵/action 表计数；每轮同步快照链与 `tree_matrix`/`objective_check`。
