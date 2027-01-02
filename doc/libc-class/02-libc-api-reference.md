# 02 超级 libc API 参考（R2）

> 源文件：`src/libc/libc_registry.h`、`libc_handles.h`、`libc_bindings.h`、`libc.cpp`、`libc_native.cpp`；共享层 `src/object/object_expr.h/.cpp`。
> 状态：R7 实装（值/签名/注册表/句柄 + 引擎 + FILE/内存句柄 I/O + 时间/环境 + 策略/扫描器/解释器 + CLI + math f/l 补全 + Makefile）；R8+ 加固/性能；本文随轮次更新。

## 1. `LibcValue`（`src/libc/libc_registry.h`）

标签值：`libc_void/int/uint/real/bool/string/bytes/handle`；字段 `type,i,u,r,s,b` 保持 R1 布局并追加 bool/handle 语义（旧 `makeInt/makeUInt/makeReal/makeString/makeBytes` 不变）。

| API | 语义 |
| --- | --- |
| `makeInt/makeUInt/makeReal/makeBool/makeString/makeBytes/makeHandle` | 构造标签值；`makeHandle(id)` 的 id 来自 `ClibcHandles`，0 表示空句柄 |
| `isNull/isIntegral/isNumber/isStringLike` | 类型谓词；`isNull` 对 void、空串/空字节、0 数值、句柄 0 为 true |
| `asInt/asUInt/asReal/asString/asBytes/asBool` | 安全读取/转换（字符串与 bytes 互转；数值提升） |
| `typeName()/describe()` | 类型名与人类可读描述（字符串转义、bytes 十六进制摘要） |

约定：
- `real` 内部为 `long double`；`float/double` 返回值统一存 `libc_real`。
- `string` 表示 C 字符串（NUL 结尾语义），`bytes` 表示带长度缓冲区；两者在参数解析时可互转（评分 1）。
- `handle` 只暴露整数 id，不暴露指针；资源生命周期由 `ClibcHandles` 管理。

## 2. `LibcSignature` / `LibcParam` / `LibcFlag`

```cpp
struct LibcParam { LibcType type; LibcArgMode mode; const char *name; };
struct LibcSignature {
    const char *alias;     // C 名（如 "strlen"、math 变体 "acosf"）
    const char *header;    // 声明头（"string.h"）
    const char *package;   // wrapper 包（"string"）
    const char *category;  // 语义类别（string/memory/stdio/stdlib/ctype/time/wchar/math/process）
    const char *summary;   // 说明
    unsigned int flags;    // LibcFlag 位掩码
    LibcType ret_type;
    int argc;              // 固定参数个数；变参为最小必需参数数
    bool variadic;
    const LibcParam *params;
    LibcThunk thunk;       // 可空：仅描述的 catalog 条目
};
typedef int (*LibcThunk)(const std::vector<LibcValue> &, LibcResult &, LibcContext *);
```

`LibcFlag`（安全策略与自省）：`pure/memory/stdio/fs_read/fs_write/process/env/time/locale/stateful/unsafe/variadic/out/resource/wide/deprecated/nondeterministic/io`。

`LibcResult`：`status`（0 成功；-1 未知/参数/类型错误；-3 预留给策略拒绝；-4 预留资源错误）、`err`（调用后 `errno`）、`value`、`output`（stdout/格式化输出）、`outputs`（出参值，顺序同签名）。

`LibcContext`：`handles`（每次 invoke 指向注册表句柄表）、`max_output`（输出配额）；未来策略/预算在此扩展。

## 3. `ClibcHandles`（`src/libc/libc_handles.h`）

| API | 语义 |
| --- | --- |
| `add_file(FILE*, name, owned)` | 注册流；返回单调递增句柄 id；空指针返回 0；不拥有外部流时 `owned=false` |
| `add_memory(void*, size, owned, name)` | 注册内存块（外部/自有） |
| `allocate_memory(size)` | `malloc` + 注册；失败返回 0 并设 errno |
| `lookup(id, kind, size*)` | 按类型查指针/大小；无效返回 nullptr |
| `valid/kind_of/size_of` | 校验与元数据 |
| `close(id, err*)` | 关闭并移除；file→`fclose`，memory→`free`（仅 owned）；失败返回 -1 且 `err` 为 errno；无效句柄 EBADF |
| `release_all()` | 关闭所有句柄（析构自动调用）；返回成功关闭数 |
| `describe(json)` | 句柄表文本/JSON 自省 |

约束：id 单调递增不复用（防止悬空句柄误用新资源）；`Clibc`/`ClibcRegistry` 析构自动清理；测试验证内存/文件/外部/重复关闭/释放计数。

## 4. `ClibcRegistry`（`src/libc/libc_registry.h/.cpp`）

| API | 语义 |
| --- | --- |
| `add(sig)` | 追加签名；相同 alias 多签名构成重载 |
| `find(alias, args, header=null, package=null)` | 按参数类型评分选最佳绑定签名；tie 取先注册；未绑定（thunk==null）永不返回 |
| `find_all(alias, header, package)` | 返回全部描述（含未绑定 catalog） |
| `invoke(alias, args, result, header, package)` | 清空 result → 查找 → `errno=0` → thunk → 捕获 `errno`；未知/不匹配返回 -1、`err=ENOENT` |
| `describe(alias, json)` | 单个 alias 的全部签名（文本/JSON） |
| `list(package, category, callable_only, json)` | 过滤列表（文本/JSON） |
| `signature_text/value_text` | 统一格式化 |
| `size/bound_size/all/handles` | 统计/遍历/句柄表访问 |
| `match_score(sig,args)` | 0 完全匹配、1 可接受提升、2 real 提升、0xffffffff 拒绝 |

**类型评分**：`int↔uint/bool/handle` 1；`int/uint/bool→real` 2；`string↔bytes` 1；`real→int`、`handle→数值` 拒绝；出参（`mode != in`）+1；arity 精确（变参允许额外非 void 参数）。当前样本：`abs` int/real 重载、`strlen` string/bytes、`memcpy` bytes+string+int→uint、`printf` 变参。

**注册顺序**：`libc_register_all` = `libc_register_native`（手写核心）→ `libc_register_auto`（R3 生成 binding）；tie 时核心优先。

## 5. `Clibc`（`src/libc/libc.h/.cpp`）

`Clibc : public Object`，`name="Clibc"`, `alias="libc"`；成员 `registry`（含句柄表）。

| API | 语义 |
| --- | --- |
| `get_registry()` | 访问 `ClibcRegistry` |
| `can_call_expression(alias,args)` | `Object` 表达式接口；按 `Cexpr_value`→`LibcValue` 查找 |
| `invoke_call_expression(alias,args,result)` | 调用并把 `LibcResult` 映射回 `Cexpr_result`（含 outputs） |
| 继承 `eval_call_expression` | `root.addMe(&libc)` 后 `root.eval_call_expression("strlen(\"x\")", r)`；嵌套/`$1` 由 Object 解析器处理 |

表达式结果映射：`libc_uint→cexpr_uint`（同时填 `i` 兼容旧读者）、`libc_bytes→cexpr_bytes`、`libc_handle→cexpr_handle`、`libc_bool→cexpr_bool`。

## 6. 共享表达式层扩展（`src/object/object_expr.h/.cpp`）

- `Cexpr_value`：新增 `cexpr_uint`、`cexpr_bytes`、`cexpr_handle`；字段 `u/bytes`；`makeUInt` 同步设置 `i` 以兼容旧读者；`typeName()`。
- `Cexpr_result`：新增 `std::vector<Cexpr_value> outputs`，与 `LibcResult.outputs` 对齐。
- 兼容性：旧 `cexpr_int/real/bool/string` 与 `Object::eval_call_expression` 行为保持；`ai/object-expression/validation/harness.cpp` 更新到 **EXPR 21/0**。

## 6.1 生成绑定与完整 catalog（R3）

- `ai/libc-class/tools/gen_libc_registry.py` 解析 7 个 wrapper 包的全部 **348** 个 `static *_c` 方法，输出 `src/libc/libc_auto.cpp`（自动 thunk + 全部 descriptor）与 `ai/libc-class/libc_matrix.json`、`doc/libc-class/data/libc_matrix.json`。
- 结果：**348/348 可链接**；**172 auto** + **35 native 签名**（34 个方法，`strtol` 族含 base 重载）= **207 可调用签名**；**142 descriptor**（指针/回调/结构体/变参/危险函数）；`ClibcRegistry` 共 349 签名（`abs` 2）。
- 自动绑定规则：标量/`const char*` 参数 + 标量/`void` 返回；`float/double/long double` 映射同一 `libc_real` 时保留最宽重载；`NO_AUTO` 名单（`gets/tmpnam/system/exit/...`）不自动绑定；`MANUAL_BOUND` 由 native 注册。
- 方法级别名：math 的 70 个 f/l 方法（如 `acosf`/`acosl`/`acoshf`/`truncl`/`nanf`/`nanl`）现在各自成为可解析 C 名；`abs` 是唯一跨包重名。

## 6.2 R3 native 绑定

- 内存/字符串：`strlen`、`memcpy`、`memmove`、`memset`、`memcmp`、`memchr`、`strcpy`、`strncpy`、`strcat`、`strncat`、`strchr`、`strrchr`、`strstr`、`strpbrk`、`strerror`。缓冲区写操作接受 `bytes` 并返回新 `bytes`（容量不足 `ERANGE`）；`strchr/strrchr/strstr/strpbrk/memchr` 返回偏移（-1 表示未找到）。
- 转换：`strtol/strtoul/strtoll/strtoull`（base 可选，默认 10）、`strtod/strtof/strtold`；`endptr` 映射到 `result.outputs[0]`（结束偏移）；`errno` 捕获（`ERANGE`/`EINVAL`）。
- 资源：`malloc/calloc/realloc/free`（内存句柄）、`fopen/fclose`（FILE 句柄）；`ClibcHandles` 新增 `remove(id)`、`replace_memory(id,ptr,size)`；`realloc` 保留句柄 id、失败保留旧块；`fclose` 失败仍移除句柄；`free(NULL handle 0)` 为 no-op，无效句柄 `EBADF`。
- 样例：`printf` 仍为 R2 格式引擎（R4 替换）；`abs` int 检查 `INT_MIN..INT_MAX`（越界 `ERANGE`）、real 用 `long double` 重载（修 R2 窄化）。

## 6.3 `ClibcFormat`（printf 引擎，R4）

`src/libc/libc_format.h/.cpp`：`ClibcFormat::format(fmt, args, out, &err, options)`，返回输出长度/-1。

- 支持：flags `-+ #0'`；宽度/精度（字面量与 `*`，负宽度→左对齐，负精度→忽略）；POSIX 位置参数 `N$` / `*N$`；长度 `hh h l ll j z t L`；转换 `d i u o x X f F e E g G a A c s p %`。
- 语义：每个转换构造规范化 spec 交给原生 `snprintf` 单步格式化（正确舍入/旗标行为）；整数按长度做范围检查（越界 ERANGE）；`%u/o/x/X` 对负值按目标无符号类型取模（`%u -1`→4294967295，`%llu -1`→18446744073709551615）；`%d` 等拒绝 real，浮点转换拒绝整数，`%s` 拒绝整数，`%c` 拒绝字符串（变参类型严格）。
- `%n` 默认拒绝（EPERM，安全硬化）；`allow_percent_n=true` 且提供 `percent_n_counts` 时记录当前输出长度（不消费值参数，避免裸指针）。
- 预算：`max_output`（默认 16MiB）超出 EOVERFLOW；`max_field`（默认 1MiB）限制宽度/精度。输出永不静默截断（修 W11 的 512 字节截断）。
- 位置参数与顺序参数混用报 EINVAL；缺参/尾随 `%`/非法转换/非法长度报 EINVAL。
- 寄存绑定：`printf`（stdout + `result.output` + 返回长度，检查 `Cfwrite` 返回值）；`sprintf/snprintf/asprintf`（值模型适配：返回格式化字符串）；`format`（纯引擎别名）。原生 C 的缓冲区版仍由 wrapper 直接提供。

## 6.4 `ClibcScan`（scanf 引擎，R4）

`src/libc/libc_scan.h/.cpp`：`ClibcScan::scan(input, format, result, &err, options)`，返回赋值转换数（≥0；-1=格式/范围错误）。

- 支持：空白（匹配 0+ 输入空白）、字面量、`%%`、`%*` 抑制、宽度、长度 `hh h l ll j z t L`、转换 `d i u o x X f e E g G a A c s [...] n p`。
- 结果：`ClibcScanResult{assigned, eof, matched, consumed, values, counts}`；`values` 为赋值的类型化值（按出现顺序），`%n` 计数进入 `counts` 且不增加 assigned；`eof` 表示输入耗尽/失败（C `sscanf` 在 assigned==0 且 eof 时返回 EOF）。
- 安全：`s`/`[` 默认宽度 `max_string=4096`，显式宽度上限 `max_width=1MiB`；`%c` 默认 1；数字/浮点通过原生 `sscanf` 单步解析（保持 base/范围/浮点解析规则），再按长度检查整数范围（越界 ERANGE）。
- C 风格 out-pointer `scanf/sscanf` 仍保留在 wrapper 层/descriptor；解释级使用 `ClibcScan` 返回值，不写裸指针。
- 测试：`libc_format_test.cpp` 54 断言（格式/旗标/`*`/位置/长度/`%p`/`%n` 策略/错误/长串；扫描空白/字面量/抑制/宽度/scanset/换算/EOF/`%n`/范围）。

## 6.5 R5 资源/IO/时间绑定

- **FILE 句柄 I/O**：`fopen`→handle、`fclose`、`fgetc`/`fputc`/`ungetc`、`fgets(handle,max)`→string（EOF 时 value 为 void）、`fputs`、`fread` 三个重载（`(dest_handle,size,count,file)`→元素数；`(size,count,file)`→bytes；`(file)`→剩余全部 bytes，上限 64MiB）、`fwrite` 两个重载（`(data,size,count,file)`→元素数，data 可为 bytes/string/memory handle；`(data,file)`→写入字节数）、`fflush`（handle 0 清空全部流）、`fseek`/`ftell`/`rewind`/`feof`/`ferror`/`clearerr`/`fileno`、`fprintf(file,fmt,...)`（走 `ClibcFormat` 并校验短写）、`tmpfile`→handle。
- **内存句柄重载**：`memcpy/memmove/memset` 的 `(handle,...)` 版本（dest 为 memory handle，src 为 bytes/string/memory handle）；`memcmp` handle+data / handle+handle；`memchr` handle；`strlen(handle)`。返回 handle 或偏移，不暴露裸指针。
- **路径/环境**：`remove`/`rename`（`fs_write` 标记；策略在 R6 默认拒绝）；`getenv`→string 或 void（未设置）。
- **时间**：`time()`→time_t；`ctime(time)`→字符串（复制静态缓冲）；`strftime(fmt,time)`→本地时间字符串（分配合适缓冲，最大 1MiB，避免截断）。
- **错误/句柄**：所有 FILE/memory 操作对无效句柄返回 `-1`/`EBADF`；C 返回值语义保留在 `value`（如 `remove` 失败返回非 0、参数设置 `errno`），`status` 仅在调用层失败时为 -1；`fclose` 后句柄移除，后续操作 EBADF。
- **catalog**：native 签名 74（37→60 个手动方法登记），registry 总签名 **362**、可调用 **246**；descriptor 116。
- 测试：`libc_suite` 追加 FILE 读写/定位/行 I/O/临时文件/内存句柄/remove/rename/getenv/time/ctime/strftime/无效句柄/句柄清理（见 R5 验证）。

## 6.6 R6 解释层（策略/扫描器/解释器）

完整设计见 [`03-interpretation-level.md`](03-interpretation-level.md)。要点：

- `ClibcPolicy`：安全默认拒绝 `fs-read/fs-write/process/env/unsafe`；`enable_name/disable_name`；`fopen` 写模式额外要求 `fs-write`；解释器/CLI 强制，直接 `invoke` 不受限。
- `ClibcScanner`：`code`（跳过注释/字符串，整词匹配，`call` 检测）、`raw`、`strings`（trie 最长匹配+边界）；`require_call`/`include_descriptors`/`max_matches`；`to_text`/`to_json`。
- `ClibcInterpreter`：直线语句（`let`/赋值/`print`/表达式）、C 风格表达式（算术/比较/逻辑/字符串与 bytes 拼接）、嵌套调用、内建 `bytes/bytes_hex/hex/len/type/int/uint/real/str/bool`、预算（步数/深度/输出/变量/值大小）、`line:col` 错误、`trace`、`printf` 输出捕获；无控制流（R6 范围）。`fread(stream,count)` 增加便捷重载。
- 测试：R6 段 100+ 断言（策略/扫描/解释器/预算/错误/文件往返/句柄清理）；`libc_suite` 330/0；`libc_format_test` 54/0。
- Catalog：native 签名 75；registry 363 签名、可调用 247。

## 6.7 R7 CLI 与覆盖补全

- CLI：`src/libc/libc_action.h/.i`（12 词 + 锚点，`LIBC_ACTION_COUNT` 由表长度计算）、`src/libc/libc_cli.cpp`（`Clibc::deal_cmd` 实现 `help/list/describe/resolve/call/exec/scan/check/policy`）；`LIBC_CLI_TEST=1` 生成独立 `libc` 可执行；详见 [`05-cli-and-tooling.md`](05-cli-and-tooling.md)。
- 类型化参数 `--int/--uint/--real/--str/--bool/--bytes-hex/--handle`；`--json` 输出；策略开关 `--allow-fs-read/--allow-fs-write/--allow-fs/--allow-env/--allow-process/--allow-unsafe/--allow-all`；退出码 0/1/2。
- math f/l：22 个仅有 double 的类补 44 个方法（`acosf/acosl`、`sqrtf/sqrtl`、`powf/powl`、`fabsf/fabsl`、`frexpf/frexpl`、`modff/modfl`、`ldexpf/ldexpl` 等）；其中 `frexp/modf` 的 f/l 因指针出参为 descriptor。
- catalog：**392 方法**（全部可链接）/ **212 auto / 60 manual / 120 descriptor**；native **75** 签名；registry **407** 签名、可调用 **287**。
- 构建：`src/libc/Makefile`、`src/wchar/Makefile`；`libc_check.py` 增加 CLI 构建与 `cli_smoke.py`（45 断言）。
- 测试：`libc_suite` 增加 R7 math f/l 20 断言；`libc_format_test` 54；`LIBC_CLI` 45；见 PROGRESS。

## 7. 当前样本签名（R2，保留）

| alias | header/package | 参数 | 返回 | flags |
| --- | --- | --- | --- | --- |
| `strlen` | string.h / string | string | uint | pure |
| `memcpy` | string.h / string | bytes, bytes, uint | bytes | memory |
| `printf` | stdio.h / cstdio | string, ...（样例格式引擎） | int | stdio, io |
| `abs` | stdlib.h / cstdlib | int | int | pure |
| `abs` | math.h / math | real | real | pure |

## 8. R7 验证（含 R4–R6）

- `libc_suite.cpp`：**330 断言**（R2 73 + R3 102 + R4 5 + R5 48 + R6 102；含策略/扫描/解释器/预算/错误/文件往返）；R7 追加 math f/l 20 断言 → **350**（实际以 `LIBC_SUITE` 输出为准）。
- `libc_format_test.cpp`：54/0；`cli_smoke.py`：R8 时点 45/0，R11 最新 **LIBC_CLI pass=61 fail=0**（正常构建）。
- `libc_format_test.cpp`（独立快速构建）：**LIBC_FORMAT_SCAN pass=54 fail=0**。
- 生成器门禁：`gen_libc_registry.py --check`、`gen_libc_report.py --check` 纳入 `libc_check.py`。
- 全包编译：`libc_check.py` 现在把 7 个 wrapper 包全部 `.cpp` 编译并链接（348 方法 + 35 native 签名），验证 W1/W4/W6/W13 与真实链接；旧样本 `harness.cpp` 6/6；`object-expression` harness `EXPR 25/0`（Linux 手工，R9 整合）。
- ASan/UBSan 与 `_GLIBCXX_DEBUG`：R3 均 `LIBC_SUITE pass=175 fail=0`；errno 在 C 调用后立即捕获（`LibcResult.err_captured`），ASan interceptor 下的 EINVAL endptr 越界已防御。
- 覆盖矩阵：[`04-coverage-matrix.md`](04-coverage-matrix.md)（生成）。


## 9. R11 运行时函数 API（2026-01-02）

> 详见 `08-function-name-runtime-api.md`；头文件 `libc_function.h`。

- `ClibcFunctionHub`：`global()`、`attach(reg)`、`add(name, argc, params, ret, thunk, flags, summary, variadic, package, category, header, user, adapter)`、`add(name, vector<LibcParam>, ...)`、`add_raw(name, int(*)(void*), ...)`、`bind_object(Object*, prefix="", flags=io|unsafe, bind_actions, bind_ex_func)`、`import(src)`、`has/size/all/list(reg,json)`。
- 宏：`LIBC_REGISTER_FUNCTION(name, argc, params, ret, thunk, flags, summary)`、`LIBC_REGISTER_VARIADIC_FUNCTION(...)`。
- `LibcContext` 新增 `registry`（动态再分派）与 `user`（适配器上下文）；`LibcSignature` 末尾新增 `user`。
- `Clibc` 新增 `functions()`；构造时 `import(global())+attach(&registry)`，因此 `call/describe/resolve/list/exec` 自动支持运行时函数。
- 内置 6 个：`libc_version() -> string`、`libc_echo(s) -> string`、`libc_add(a,b) -> int`（溢出 `ERANGE`）、`libc_upper(s) -> string`、`libc_functions() -> string(JSON)`、`libc_call(name, ...) -> dynamic`（内层无危险 flags、递归 ≤16）。
- 错误：未知函数 `ENOENT`，危险内层 `EPERM`，递归超限 `EOVERFLOW`，参数错误 `EINVAL`；运行时函数注册于 registry，计数 `407 + 6`（约 413）/可调用 `287 + 6`（约 293）。
- 查找优化：`ClibcRegistry` alias 哈希索引；`ClibcHandles` 二分查找；语义与旧版一致（add 顺序 tie-break 保持）。
