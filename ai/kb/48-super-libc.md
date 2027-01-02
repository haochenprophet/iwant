# 48 超级 libc 类库（super libc）

> 10 轮战役 R1–R10 + R11 函数名运行时 API 的知识浓缩；入口文档 `doc/libc-class/`（01 架构、02 API、03 解释层、04 覆盖矩阵、05 CLI/工具链、06 审计台账与路线）。
> 验证门禁：`python3 ai/libc-class/validation/libc_check.py`（normal/`--asan`/`--debug`）、`cli_smoke.py`、`fuzz_check.py`、`bench.py`、`ai/object-expression/validation/check.py`；生成器 `ai/libc-class/tools/gen_libc_registry.py` / `gen_libc_report.py`。

## 1. 定位

把 7 个 C 标准库 wrapper 包（cstdio/cstdlib/ctime/ctype/string/wchar/math）从“C 入口集合”升级为**类库**：
1. 统一类型化调用（`LibcValue`/`LibcSignature`/`ClibcRegistry`）：点值/bytes/handle，重载评分，errno 捕获，句柄资源安全；
2. 完整格式化/扫描引擎（`ClibcFormat`/`ClibcScan`）：无变参、无裸指针、类型严格、预算与 `%n` 策略；
3. 解释级能力（`ClibcPolicy`/`ClibcScanner`/`ClibcInterpreter`）：策略限权、符号扫描、直线脚本；
4. CLI/action-table（`libc_action.h/.i` + `Clibc::deal_cmd`）与 Makefile；
5. 其他包审计修复（W1–W19 台账）与 math f/l 补全。

## 2. 架构速查

```
src/libc/
  libc_value.cpp         LibcValue 值模型（int/uint/real/string/bytes/bool/handle）
  libc_registry.h/.cpp   LibcSignature/LibcParam/LibcContext/ClibcRegistry（find/invoke/describe/list）
  libc_handles.h/.cpp    ClibcHandles（memory/file/external；单调 id；close/remove/release）
  libc_native.cpp        手写 thunk：字符串/内存/转换/资源/IO/时间/环境/abs/printf 族（75 签名）
  libc_auto.cpp          生成：catalog 392 方法（212 auto + 120 descriptor）；src/libc/libc_auto.cpp
  libc_format.h/.cpp     ClibcFormat printf 引擎（flags/*/位置/长度/%a/%p/%n 策略/预算）
  libc_scan.h/.cpp       ClibcScan scanf 核心（抑制/宽度/scanset/EOF/范围）
  libc_policy.h/.cpp     ClibcPolicy（安全默认拒绝 fs/process/env/unsafe；名称开关）
  libc_scanner.h/.cpp    ClibcScanner（code/raw/strings；边界、最长匹配、call、text/JSON）
  libc_interp.h/.cpp     ClibcInterpreter（直线脚本、表达式、变量、内建、预算、错误/trace）
  libc_action.h/.i       CLI 命令表（9 动作/12 词 + 锚点；`LIBC_ACTION_COUNT` 由表长度计算）
  libc_cli.cpp           Clibc::deal_cmd + 独立 CLI main（`-DLIBC_CLI_TEST=1`）
  libc.cpp/.h            Clibc 命令对象 + Cexpr 互操作（root.addMe 显式 opt-in）
```

- **生成器**：`ai/libc-class/tools/gen_libc_registry.py` 解析 wrapper 方法（`C<Class>::<method>_c` 定义 + 头声明 + 别名），分类 auto/manual/descriptor，写 `libc_auto.cpp` 与 `ai/libc-class/libc_matrix.json`、`doc/libc-class/data/libc_matrix.json`；`--check` 纳入门禁。
- **目录数字（R7）**：392 方法（全可链接）/ 212 auto / 60 manual / 120 descriptor / 75 native 签名 / 407 registry 签名 / 287 可调用；唯一重名 `abs`。
- **其他包修复**：`doc/libc-class/06-audit-and-roadmap.md` 的 W1–W19；含 6 类 18 个缺 `C::` 定义、`nanl`/`fpclassify`/`signbit` 宽度、`getdelim/getline`、`gets` 有界/安全失败、`g_abs/g_exit` 重名、math 头自足、`sum` 去 file 依赖、tests main/路径、hex 解析、coercion、errno 捕获、ASan EINVAL endptr 防御、math f/l 44 方法。
- **未做/限制**：wchar 20 方法仍 descriptor（无 UTF-8/wide 转换）；`libc` 不自动进 global loader；回调/结构体/变参 C 入口（qsort/bsearch/div/locale/time 结构体）保持 descriptor；Windows 分支仅语法审查；解释器无 if/while/函数定义。

## 3. 关键设计经验

1. **值模型而非裸指针**：把 C 的 out-param 变成 `outputs`（`strtol` endptr→`outputs[0]`）、资源变成 handle（FILE/memory）、bytes 采用 copy-on-write（`strcpy(bytes,...)` 返回新 bytes；memory handle 才原地写）。解释器/CLI 因此无需指针语义。
2. **errno 必须在 C 调用后立即捕获**：thunk 里构造结果/vector 可能改写 errno（ASan 下真实发生）；引入 `LibcResult.err_captured`，生成器与 native 在调用后立刻保存，registry 只在未捕获时兜底。
3. **格式/扫描不要重写数值转换**：`ClibcFormat` 负责解析/校验/预算，单步交原生 `snprintf`；`ClibcScan` 单步交原生 `sscanf`，再做范围检查。差分 fuzz 3700 例即发现并修正了抑制转换的返回值/`%n` 对齐问题。
4. **`%n` 默认拒绝**：无裸指针模型下，解释级 `%n` 只记录计数且必须显式开启；安全默认策略拒绝 fs/process/env/unsafe，`fopen` 写模式额外要 fs-write。
5. **策略在解释层/CLI 层**：直接 C++ `invoke` 是可信代码；不要用策略假装 C ABI 安全。危险能力靠 flags + 默认拒绝 + 显式 `--allow-*`。
6. **生成器要保守**：只自动绑定标量/`const char*` 参数与标量/void 返回；`NO_AUTO`/`MANUAL_BOUND` 显式名单；链接性检查允许 `C:: method` 空白（R3 修复了 18 个缺 `C::` 的真实链接缺陷）。
7. **扫描器边界**：code/raw 用 C 标识符整词（`fabs` 不误报 `abs`，`fabs` 自身作为别名会被报告）；strings 模式用 trie 最长匹配 + 词边界；call 标记看后随 `(`。
8. **解释器输出分层**：`printf` 已写 stdout；`result.output` 为捕获（API/JSON），`print_output` 仅 print；CLI 人类模式只打印 `print_output`，避免重复。
9. **测试与门禁**：suite 覆盖 API/句柄/策略/扫描/解释/文件往返；format/scan 独立快速差分；fuzz 3700 + CLI fuzz；CLI smoke 45；`libc_check` 全包编译链接（392 方法）确保真实链接与 wrapper 自足性。
10. **差分与基准**：`libc_fuzz_test`（format 2500 + scan 1200）确定性差分；`fuzz_check.py` CLI 随机脚本/策略/畸形输入；`libc bench` 输出 find/invoke/format/scan/interp ops/s，`bench.py` 校验每轮 checksum `iters*2996`。R8 三模式全绿。
11. **共享/其他包**：每轮把发现的 wrapper 缺陷直接修回源包并回归 `libc_suite`/`object-expression`/`libc_check`，而不是在 libc 层打补丁。

## 4. 常用命令

```bash
python3 ai/libc-class/tools/gen_libc_registry.py          # 重新生成 auto + matrix
python3 ai/libc-class/tools/gen_libc_report.py            # 重新生成 doc/04
python3 ai/libc-class/validation/libc_check.py            # 全量（suite + format/scan + fuzz + CLI）
python3 ai/libc-class/validation/libc_check.py --asan     # ASan/UBSan（suite + format + fuzz）
python3 ai/libc-class/validation/libc_check.py --debug    # _GLIBCXX_DEBUG
python3 ai/libc-class/validation/cli_smoke.py --exe /tmp/libc_cli
python3 ai/libc-class/validation/fuzz_check.py --exe /tmp/libc_cli
python3 ai/libc-class/validation/bench.py --exe /tmp/libc_cli
python3 ai/object-expression/validation/check.py          # 共享表达式层 EXPR 25/0
```

CLI 示例见 `doc/libc-class/05-cli-and-tooling.md`；解释器语法见 `doc/libc-class/03-interpretation-level.md`。

## 5. 后续方向（非本轮必做）

- wchar/UTF-8：`wcslen/wcscmp` 等可用 UTF-8↔wide 转换实现（受 locale 影响），或独立 `ClibcWide` 值层；
- 回调/结构体：`qsort/bsearch`（受限比较器表达式）、`div` 返回结构、locale/time 结构体；
- 解释器控制流与模块：仅在确有脚本需求时扩展，避免形成第二门语言；
- Windows 实机 + MSVC 构建（`build.ps1` 仅列表同步）；CLI 的管道/终端集成；
- fuzz 扩展：随机格式串解析（非法格式）、随机扫描集、解释器 AST 生成、差分 libc 实现（glibc/musl）。


---

## 6. R11（2026-01-02）：函数名关联与运行时 API

> 详文 `doc/libc-class/08-function-name-runtime-api.md`；五轮思考 `ai/libc-class/thinking/00-five-round-thinking.md`；KB 浓缩 `ai/kb/50-function-name-runtime-api.md`。

- **思路**：除 class name → CLI 外，任意编译期函数/libc/Object 动作可按 function name 被 CLI 直呼、解释器脚本调用、反射发现、动态再分派（Python/PHP 式运行时 API）。
- **实现**：`ClibcFunctionHub`（`libc_function.h/.cpp`）注册/导入/适配/`bind_object`/`list`；`libc_runtime.cpp` 6 builtins（`libc_version/libc_echo/libc_add/libc_upper/libc_functions/libc_call`）；`Clibc` 构造 `import(global())+attach(&registry)`；`ClibcRegistry` 复用 coercion/策略；`LibcContext.registry/user`、`LibcSignature.user`；CLI `functions` + 直接函数名 fallback（action 优先）；脚本自动可调 + `libc_call`；`bind_object` 把 ex_func/action 暴露为 `alias_action` 函数（默认 `io|unsafe`）；`libc_call` 拒绝危险内层 + 递归 ≤16。
- **性能**：`ClibcRegistry` alias 哈希索引；`ClibcHandles` 二分查找；bench 增 `handle_lookup_ops_per_sec`（checksum 2997）。
- **验证**：`LIBC_SUITE 382/0`（R10 334 + R11 48）、cli_smoke/fuzz/bench、ASan/debug、object-expression；数字见 `PROGRESS.md`。
- **限制/推算**：进程内注册（无 dlopen）；构造后注册需重新 import；LibcType 无 struct/回调；ex_func 0/1 字符串；action argv 文本/不捕获 stdout；runtime 名唯一。R12 候选：常驻 JSON-RPC/stdio 服务、更多包绑定示例、并发注册锁、dlopen ABI、Windows 实机。
