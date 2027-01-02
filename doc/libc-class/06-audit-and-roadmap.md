# 06 审计台账与路线（超级 libc）

> 输入：[`ai/libc-class/notes/00-study-lessons.md`](../../ai/libc-class/notes/00-study-lessons.md)（libc++/glibc 学习）、[`notes/01-wrapper-audit.md`](../../ai/libc-class/notes/01-wrapper-audit.md)（R1 基线审计，647 行）、[`PROGRESS.md`](../../ai/libc-class/PROGRESS.md)。
> 状态截至 R3（2027-01-01）。

## 1. 其他包审计发现与处置（W1–W19）

| ID | 级别 | 问题（审计证据） | R1–R3 处置 | 状态 |
| --- | --- | --- | --- | --- |
| W1 | P0 | 6 个 math 类 18 个 `_c` 定义缺 `C<Class>::`（copysign/llround/log2/lrint/nexttoward/rint）→ 链接失败 | 全部补 `C::`；生成器检查 cpp 定义；`libc_suite` 直接调用 6 类全部 18 方法并通过 | **fixed R3** |
| W2 | P0 | `getdelim` 空 EOF 释放调用方缓冲；realloc 失败释放调用方；`cap*2` 溢出；errno 缺失 | 重写：仅释放自有缓冲；调用方缓冲不动；溢出/ENOMEM/EINVAL；ferror 保留 errno；`getline` 继承；ASan 用例通过 | **fixed R3** |
| W3 | P0 | `gets_c` 固定 65536 写小缓冲 → 栈溢出 | 新增 `gets_c(str,size)` 有界安全版本（截断消费整行 + EOVERFLOW）；旧单参版本安全失败（EINVAL），不再溢出；Windows harness 改调有界版；libc catalog 标记 unsafe/deprecated 且不自动绑定 | **fixed R3**（C ABI 已变更，文档记录） |
| W4 | P0 | `g_abs`（cstdlib+math）、`g_exit`（cstdlib+global）重复全局符号 | 改名 `g_cstdlib_abs/g_cstdlib_exit/g_math_abs`；libc 全 7 包链接通过（含 cstdlib + cmath） | **fixed R3** |
| W5 | P1 | `nanl_c` 返回 double；`fpclassify/signbit` 将 long double 窄化为 double | `nanl` 返回 long double；fpclassify/signbit 增加 float/double/long double 重载，使用 `std::fpclassify/signbit`；auto 保留最宽重载；测试 1e400L/1e-400L | **fixed R3** |
| W6 | P1 | 66 math cpp 缺 `<math.h>`/`<cmath>`；`sha.h` 缺 uint 类型；`sum.cpp` 依赖 file 包 | 所有 math 头加 `<math.h>`；`sha.h` 补 uint8/uint32/uint64；`sum.cpp` 改用 stdio 流式求和；libc 构建去掉 `-include math.h` 与跳过列表，全 math 编译 | **fixed R3** |
| W7 | P1 | 70 个 math f/l 方法无别名；22 类仅 double | 生成器按方法名建别名（`acosf/acosl/...`）；f/l 变体进入 auto/descriptor；22 类缺失 f/l 仍为已知覆盖缺口（R5+ 可补 C 名 wrapper） | **partially fixed R3** |
| W8 | P1 | libc 不在 global/g_code、all_h_include、Makefile；`libc_add_objects` 死代码 | `all/all_h_include.h` 加 libc 与 wchar 全头；libc 采用显式 `root.addMe(&libc)`（不强制全包链接，避免 main/包构建依赖爆炸）；`Clibc::add_global_objects`/loader 与 Makefile 移至 R7 | **partial R3** |
| W9 | P1 | registry 接受转换但 thunk 拒绝（abs(bool/uint)、memcpy string dest、printf bytes format、嵌套 abs(strlen)） | 注册表 `invoke` 统一按签名参数强制转换（含 int 范围检查）；thunk 使用访问器；`can_call`/`find`/`invoke` 一致；测试 8 例 | **fixed R3** |
| W10 | P1 | `0x1e`/`0xdead` 被当 real（含 e/E）；`printf("%d",0x1e)` 输出 0 | 整数判定区分 hex：hex 看 `p/P`，十进制看 `.eE`；测试 0x1e/0xdead/1e3/0x1p4 | **fixed R3** |
| W11 | P1 | 样例 printf 512 截断、宽容 coercion、写 stdout、忽略 fwrite 结果；abs 窄化 | abs 已修；R4 `ClibcFormat` 完整引擎替换：无 512 截断、类型严格、`%n` 默认拒绝、输出预算、检查 `Cfwrite` 返回；`sprintf/snprintf/asprintf/format` 接入；`libc_format_test` 54 断言 | **fixed R4** |
| W12 | P1 | Linux gate 用 `-include math.h` 跳过 7 math 文件；无全 wrapper 链接；R2 suite 未覆盖 W1/W2/W3/W5/W9 | 门禁编译全部 7 包 348 方法 + 生成器检查 + 175 断言；覆盖 W1/W2/W3/W5/W9/W10 | **fixed R3** |
| W13 | P2 | 44 cstdio 测试 main 同行 `#include ...int main`；4 主类错路径；3 缺 guard/main；`ABS_TEST` 冲突 | 统一修复 56 文件（`#include "all/all_h_include.h"` + 换行）；给 cstring/cwchar/_math 补测试 guard；全包编译通过 | **fixed R3**（ABS_TEST 重名可后续改名） |
| W14 | P2 | coverage 数据自相矛盾（275 vs 270）；plan/README math 61、missing 10 | 校正 math 60 callable/7 非调用、missing 11、270/269/339 口径；`libc_coverage.json` 与 `doc/cstdio-class/02`/README 对齐 | **fixed R3** |
| W15 | P2 | `Cmath`/`Ccmath` 双 master；`Cctime` 兼函数与包主；`Cdiv_c` 命名 | 文档记录并保留兼容；`Cmath` 补 loader（R1）；inventory 仍 class-level，方法级见 `libc_matrix.json` | **documented** |
| W16 | P2 | 无 wchar/libc Makefile；harness 偏 Windows/硬编码路径 | libc Linux 门禁 + object-expression Linux 门禁建立；`src/libc/Makefile`、wchar Makefile 与 Windows harness 留 R7 | **partial** |
| W17 | P2 | 不安全/状态/回调/变参/locale 需策略门控 | `LibcSignature.flags` 生成（unsafe/deprecated/stateful/process/fs_write/io/locale/wide）；`NO_AUTO` 阻止自动绑定危险函数；`LibcPolicy`+解释器 R6/R7 | **partial R3** |
| W18 | P2 | cstdio 自定义 Windows 近似（fwide/ftrylockfile/asprintf/vdprintf/swscanf） | 未实机 Windows；记录为 R7/R9 残留限制 | **open** |
| W19 | — | `Cabs` 截断与 math loader | R1 已修并测试 | **fixed R1** |

## 1.1 R4 追加修复

- W11 已修复：`ClibcFormat` 引擎（flags/`*`/位置/长度/`%a`/`%p`/预算/`%n` 策略）+ `ClibcScan` 核心（抑制/宽度/scanset/EOF/范围）；`printf` 改走引擎并校验 `fwrite` 结果；新增 `sprintf/snprintf/asprintf/format` 适配绑定；`libc_format_test` 54/0。
- 其他：R4 发现 `strtol` 在 ASan interceptor 下 EINVAL endptr 可能越界，`finish_endptr` 增加范围校验；errno 在 C 调用后立即捕获（`err_captured`）。

## 1.2 R5 追加

- R5 完成 FILE 句柄读写/定位/行 I/O/临时文件、`fread`/`fwrite`/`fprintf`/`fflush`/`fseek`/`ftell`/`feof`/`ferror`、`remove`/`rename`、`getenv`、`time`/`ctime`/`strftime`、内存句柄 `memcpy/memmove/memset/memcmp/memchr/strlen` 重载；句柄无效统一 EBADF；catalog 362 签名 / 246 可调用。
- W16 仍未加 `src/libc/Makefile`/wchar Makefile；W8 libc 仍为显式 opt-in（不加入 global loader）；W17 策略在 R6；W7 22 类缺 f/l C 名仍待补（方法级 f/l 已暴露）。

## 1.3 R6 追加

- R6 解释层：`ClibcPolicy`（安全默认 + 按名称开关）、`ClibcScanner`（code/raw/strings 三模式、trie 最长匹配、边界、call 识别、text/JSON）、`ClibcInterpreter`（直线脚本、表达式、变量、内建、策略、预算、错误位置、trace、`printf` 输出捕获）；新增 `fread(stream,count)` 重载。
- W17（不安全/状态/危险操作策略）**done R6**（解释器/CLI 层；直接 C++ 调用仍可信）；`sprintf/snprintf/asprintf/format` 纯返回值不再写 `output`（避免解释器重复捕获）。
- Catalog：native 75 签名、registry 363、可调用 247；测试 `libc_suite` 330/0 + `libc_format_test` 54/0。
- 仍开放：W7 22 类缺 f/l C 名；W8 libc 未加入 global loader（显式 opt-in）；W16 `src/libc/Makefile`/wchar Makefile；W18 Windows 近似未实机；R7 CLI/action table 与 docs/KB。

## 1.4 R7 追加

- CLI/命令表：`libc_action.h/.i` + `Clibc::deal_cmd`（help/list/describe/resolve/call/exec/scan/check/policy）；`LIBC_CLI pass=45 fail=0`；`--json`/策略开关/退出码；`cli_smoke.py` 纳入 `libc_check.py`。
- math f/l 缺口（W7）**fixed R7**：22 类补 44 个 f/l 方法（`acosf/acosl`、`sqrtf/sqrtl`、`powf/powl`、`fabsf/fabsl`、`frexpf/frexpl`、`modff/modfl`、`ldexpf/ldexpl` …）；其余 2 个（`fpclassify/signbit`）已有宽重载、`Cabs` 已有 f/l 重载。catalog 392 方法 / 407 签名 / 287 可调用。
- W16 **fixed R7**：新增 `src/libc/Makefile`、`src/wchar/Makefile`；Makefile 54→56；portability 审计通过（errors=0 warnings=1 既有 uri 警告）。
- W8：libc 仍显式 opt-in（不加入 global `g_code` 自动装载）；`all/all_h_include.h` 已含 libc/wchar 头；`Clibc::deal_cmd` 提供独立 CLI。
- W18 仍未实机 Windows；wchar 仍 descriptor（20 方法）→ R8/R9 文档限制；R8 加固/性能；R9 文档/KB/全门禁。

## 1.5 R8 追加

- 差分 fuzz：format 2500 + scan 1200 = `LIBC_FUZZ 3700/0`；`--asan`/`--debug` 同步跑 fuzz（无 sanitizer 报错）。
- CLI fuzz：`fuzz_check.py`（随机算术差分/随机 scan/check/畸形脚本/策略拒绝/allow-env/随机 call+resolve）；`LIBC_FUZZ_CLI pass/0`。
- 微基准：`libc bench`（find/invoke/format/scan/interp 各 N 次，ops/s + 每轮 checksum 2996）；`bench.py` 校验；R8 实测见 PROGRESS。
- 性能/加固：CLI bench 校验和（iters×2996）与快路径无堆泄漏；R8 基准 find 263k / invoke 266k / format 445k / scan 365k / interp 62k ops/s @5000；ASan 发现 fuzz 测试自身 `random_string` alphabet 越界（修复后 ASan fuzz 3700/0）；suite/format/CLI 在 ASan 下通过（345/54/45/272），debug 见 PROGRESS。
- 仍开放：W18 Windows 实机；wchar descriptor；解释器无控制流；`%n` 仅记录模式。

## 1.6 R9 收尾

- 文档闭环：`07-final-report.md`、全库计数与 Makefile/VS/action-row 同步；`04` 生成物、`05` bench 实测、`KB48`。
- 修复：ASan 暴露 fuzz 测试自身 `random_string` 越界；`libc_action.i` 对齐仓库锚点/COUNT 约定（`action_table_style` 16/0/0）；CLI fuzz 的 C 取模/策略断言修正。
- 门禁：生成器、codebase、VS、tree_matrix、objective、portability、keyword、file action/style/catalog/kb、hygiene、object-expression（25/0）、tree 快速回归、CLI 最终构建（R8 时点 45/272；R11 起 61/287/bench PASS，见下）。
- 残留：W18 Windows 实机、wchar descriptor、解释器无控制流、bench 非正式承诺；详见 `07` §6。

## 2. R1–R3 已落地的共享/优化

- **共享值层**：`Cexpr_value` 增 uint/bytes/handle、`typeName()`；`Cexpr_result.outputs`，libc/表达式双向映射。
- **共享注册层**：`LibcSignature/Param/Flag/Context`、`ClibcHandles`；`ClibcRegistry` 重载评分/coercion/自省；生成器统一 catalog 与 auto thunk。
- **共享构建**：7 个 wrapper 包 + libc 一起编译链接；`all_h_include` 补 wchar/libc 头；`Cmath` loader 接 `Object::add_global_objects()`。
- **wrapper 修复**：Cabs/nanl/fpclassify/signbit、getdelim/getline、gets、math 6 类缺定义、math 头自足、sum 去 file 依赖、global 重名、测试 main/头路径、coverage 计数。

## 3. 后续轮次（R4–R10）

| 轮 | 工作 |
| --- | --- |
| R4 | `ClibcFormat` 完整 printf（`*`/位置/长度/`%a`/`%n` 策略/预算/截断）与 `ClibcScan`（sscanf 核心 + 差分）；`printf` 族迁移；`fwrite` 结果检查（**done**） |
| R5 | FILE 句柄读写/定位/行 I/O/`fprintf`/`fgets`/`fread`/`fwrite`/`remove/rename/tmpfile`；内存句柄 `memcpy/memset` 重载；时间格式化；`getenv`（**done**） |
| R6 | `ClibcScanner`（348 方法 + f/l 别名扫描、完整标识符边界、字符串模式、JSON）；脚本 VM（变量/嵌套/bytes/handle/print/赋值）；预算与策略（**done**） |
| R7 | `libc` action table/CLI（call/exec/scan/describe/list/resolve/check）、JSON、示例；`src/libc/Makefile` + wchar Makefile；剩余 wrapper 缺口（f/l C 名、wchar 适配、回调/struct 策略）；文档/KB（**done**，wchar 适配留后续） |
| R8 | ASan/UBSan/`_GLIBCXX_DEBUG`、格式/扫描/解释器/CLI fuzz、差分、bench、错误注入与修复（**done**） |
| R9 | 文档 01–06、KB39/48、AGENTS/README、codebase/VS/Makefile/矩阵/objective 全门禁、审计报告与最终结果 |
| R10 | 最终复跑、提交/推送、远端核对、目标关闭 |

## 4. 明确限制（当前）

- `printf` 仍是 R2 样例（512 截断、无 `*`/位置/`%n`），R4 替换。
- descriptor 函数（cstdio 流、wchar、qsort/bsearch、div、locale/进程、time 结构体等）可 `describe` 不可调用；R5+ 逐项 native。
- `gets` C ABI 已改为安全失败/有界重载（非 C11 原语义）。
- Windows 分支仅语法审查；W18 近似行为未实机验证。
- libc 不加入 `global/g_code_func.i`（避免全包链接依赖）；使用 `root.addMe(&libc)` / CLI 显式入口。


## R11 更新（2026-01-02）

- 新能力：`ClibcFunctionHub` + 6 builtins + CLI `functions`/直呼 + 脚本/`libc_call` 动态 + `bind_object`（ex_func/action）+ 反射；安全：绑定默认 `io|unsafe`、动态拒绝危险内层、递归 ≤16、冲突 libc 优先。
- 新优化：`ClibcRegistry` alias 哈希索引；`ClibcHandles` 二分；bench `handle_lookup` 项。
- 新文件：`src/libc/libc_function.h/.cpp`、`src/libc/libc_runtime.cpp`（+3 src；VS 同步 7670/7513，Makefile 仍 56）；CLI action 行 +1（`functions`）。
- 仍未做（保留限制）：进程内注册无 `dlopen`；构造后全局注册需重新 import；`LibcType` 无 struct/回调；ex_func 0/1 字符串；action 不捕获 stdout；runtime 名唯一；Windows 未实机；并发注册无锁。
- R12 候选：长驻 JSON-RPC/stdio 服务（复用 hub，预计 200–400 行）、更多包 `bind_object` 示例、并发注册锁、`libc_call` 策略细化、dlopen ABI（1–2 周，风险中高）、Windows 实机。
