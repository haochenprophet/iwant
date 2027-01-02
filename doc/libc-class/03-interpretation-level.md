# 03 解释级 libc（解释器、扫描器与策略）

> R6 实装：`src/libc/libc_policy.*`、`libc_scanner.*`、`libc_interp.*`；测试在 `ai/libc-class/validation/libc_suite.cpp`（R6 段）。
> 目标：让 libc 不只是一组 C 入口，而是可以被**文本/脚本直接调用、扫描、限权**的“类库语义层”。

## 1. 设计动机

C libc 的调用契约是“裸指针 + 变参 + 全局状态”，适合系统编程，但不适合：
- 从脚本/配置/测试用例中直接调用（无类型、无边界、易越界）；
- 静态分析哪些 libc 符号被使用（源文本/字符串中的符号）；
- 在不受信任输入下安全执行（文件/进程/环境/`gets` 等危险能力）。

R2–R5 已把 362 个签名统一为 `LibcValue` 类型化调用（`ClibcRegistry::invoke`），R4 提供无变参的 `ClibcFormat`/`ClibcScan`。R6 在此之上增加三层：
1. **策略层 `ClibcPolicy`**：按能力位（flags）默认拒绝危险能力；
2. **扫描层 `ClibcScanner`**：在源码/文本/字符串字面量中识别 libc 符号（最长匹配、词边界、调用识别）；
3. **解释层 `ClibcInterpreter`**：直线脚本 + 表达式 + 变量 + 嵌套调用 + 预算 + 错误位置。

## 2. 策略 `ClibcPolicy`

- 签名能力位：`pure/memory/stdio/fs-read/fs-write/process/env/time/locale/stateful/unsafe/variadic/out/resource/wide/deprecated/nondeterministic/io`。
- **安全默认**：允许全部位，除 `fs-read`、`fs-write`、`process`、`env`、`unsafe`。即默认允许纯计算、内存、stdio 输出、时间、locale、随机、状态函数等；默认拒绝**打开文件、写文件系统、进程控制、读环境变量、不安全函数**。
- `fopen` 特殊规则：签名带 `fs-read`；解释器另检查 mode，若含 `w`/`a`/`+` 还必须允许 `fs-write`（否则报 `policy denies fopen write mode`）。因此默认 `fopen` 被拒；只开 `fs-read` 可读文件但写模式仍被拒；`allow all` 或同时开 `fs-read`+`fs-write` 才可写。
- API：`allows(sig)`、`allows(flags)`、`denied_flags(flags)`、`enable_name/disable_name`（`fs-read`/`fs_write`/`read`/`write`/`process`/`env`/`unsafe`/`all`/`default` 等）、`describe()`。
- 注意：策略在**解释器/CLI 层**强制；直接 `ClibcRegistry::invoke` 的 C++ 调用者不受策略限制（它们是可信代码）。R7 CLI 提供 `--allow-*` 开关并在结果中报告策略拒绝。

## 3. 扫描器 `ClibcScanner`

`ClibcScanner::scan(text, registry, options)` → `vector<ClibcScanMatch>`。

| 模式 | 行为 |
| --- | --- |
| `libc_scan_code`（默认） | 跳过 `//`、`/* */` 注释与字符串/字符字面量；按 C 标识符整词匹配（`fabs` 不会命中 `abs`）；后随 `(`（允许空白）标记 `call=true` |
| `libc_scan_raw` | 不跳过注释/字面量，所有标识符都扫描（含字符串内单词） |
| `libc_scan_strings` | 只扫描双引号字符串字面量内容；对别名建 trie 做**最长匹配**，并要求词边界（`xabs` 不命中 `abs`；`fread fwrite` 分别命中） |

- 选项：`require_call`（只保留调用）、`include_descriptors=false`（只保留可调用别名）、`max_matches`（默认 4096）。
- 匹配项：`alias/offset/length/line/column/call/callable/headers/packages`；行列为 1-based 字节位置。
- 别名来自 `registry.all()`；同一别名多签名（`abs`、`fread` 等）合并 headers/packages，`callable` 为任一绑定即可调用。
- 输出：`to_text`（`line:col alias call/ref callable/descriptor headers=... packages=...`）与 `to_json`（`{"matches":[...],"count":N}`，JSON 转义）。
- 边界：扫描器不解析 C 预处理/宏/语法树；注释内符号在 code 模式忽略、raw 模式报告；字符串内符号由 strings 模式负责。

## 4. 解释器 `ClibcInterpreter`

### 4.1 语法

脚本由 `;` 或换行分隔的**直线语句**构成（括号内换行不切分；块注释内换行不切分）：

```
let x = abs(-7);              // 声明/赋值变量
x = x + 1;                    // 赋值（不要求先 let）
print strlen("hello");        // 打印值的文本表示
printf("%d %s", x, "ok");     // 调用任意已绑定 libc 别名；其 stdout 输出被捕获到 output
let s = format("%05d", 7);    // 表达式值
print abs(strlen("xyz"));     // 嵌套调用
```

- 表达式：C 风格优先级
  - 一元：`!`、`-`、`+`
  - 乘除：`*`、`/`、`%`（整数取模；除零/`LLONG_MIN/-1` 报错）
  - 加减：`+`、`-`（整数溢出检查；任一为 real 则 real 运算；`string+string`、`bytes+bytes` 拼接，受 `max_value_bytes` 限制）
  - 比较：`== != < <= > >=`（数值精确比较；string/bytes 字典序；handle 比较 id；void==void；类型不匹配报错）
  - 逻辑：`&&`、`||`（短路）、`!`（真值：非零数、非空串/bytes、非零 handle、true）
- 字面量：十进制/十六进制/八进制整数（`0x1e`、`010`）、`u/U` 无符号后缀、浮点（`1.5`、`.5`、`1e2`）、字符串（转义 `\n \t \xHH \ooo` 等）、字符（`'A'` → 65）、`true/false/null`、注释 `//`/`/* */`。
- 变量名：`[A-Za-z_][A-Za-z0-9_]*`；保留 `let/print/true/false/null`。
- 标识符调用：先匹配**解释器内建**，否则按 `ClibcRegistry::find(alias,args)` 解析；无匹配/无绑定报 `unknown or unbound function`；重载按参数类型评分选择（R2 规则）。
- 内建（不属于 C catalog）：`bytes(n)`（n 字节 0 缓冲）、`bytes_hex("4142")`、`hex(v)`（string/bytes/memory handle → 小写十六进制）、`len(v)`（string/bytes/内存 handle 长度）、`type(v)`、`int(v)`、`uint(v)`、`real(v)`、`str(v)`、`bool(v)`。
- 打印：`string` 原文；`bytes` 十六进制（无前缀）；`int/uint` 十进制；`real` 文本；`bool` true/false；`handle` `handle(N)`；`void` `void`；`print` 追加换行。
- 调用输出：`printf`/`fprintf` 等写入 `result.output`（受 `max_output` 限制）；`print printf(...)` 会先捕获输出再打印返回值。
- 无控制流（`if`/`while`/函数定义）——R6 明确范围；由预算/策略/错误中止提供可预测性。多语句脚本可视为一次事务性“调用序列”。
- 文件/环境/时间：默认可调用 `printf/format/time/ctime/strftime/rand/strerror` 等；`fopen`/`remove`/`rename`/`tmpfile`/`getenv` 默认被策略拒绝；CLI `--allow-fs-read --allow-fs-write --allow-env` 开启（R7）。

### 4.2 结果与错误

`ClibcInterpResult`：
- `status`：0 成功；-1 解析/运行/策略/预算错误；
- `err`：errno 风格（策略 EPERM、预算 EOVERFLOW、除零 EINVAL、溢出 ERANGE、未定义变量 ENOENT、调用失败取调用 errno）；
- `line/column`：错误位置（绝对脚本位置，1-based）；
- `steps`：已执行步数（语句+表达式节点+调用）；
- `output`：打印与捕获的调用输出；失败前已产生输出保留；
- `error`：`line:col: message`；
- `value`：最后一条语句的值；
- `variables`：结束时变量表；
- `trace`：`trace=true` 时记录 `call <alias>(n) -> ...`、`builtin <name>`。

错误分类：语法（未闭合字符串/注释、非法字符、缺括号/表达式、保留名）、名称（未定义变量、未知/无匹配函数）、类型（运算/比较/内建参数）、数值（除零、溢出、范围）、策略、预算、调用失败。

### 4.3 预算

`ClibcInterpOptions` 默认值：
- `max_steps=100000`（语句+节点+调用计数；计步在求值前，超出即停）；
- `max_depth=64`（嵌套调用/表达式/EBNF 深度；节点求值前检查）；
- `max_output=1MiB`（`print`/调用输出总字节；超限报 `output budget exceeded`）；
- `max_variables=256`；
- `max_value_bytes=1MiB`（string/bytes 值、拼接、bytes(n)、bytes_hex 大小）。
- 调用失败时先保留已捕获的调用输出，再报错；变量/已产生输出保留供诊断。

### 4.4 示例

```
// R6 例：纯计算 + 格式化 + 内存句柄
let b = bytes(8);
let s = strcpy(b, "abc");
print strlen(s);                 // 3
print hex(b);                    // 6162630000000000
let h = malloc(16);
memset(h, 0, 16);
memcpy(h, "hi", 2);
print len(h);                    // 16
print hex(h);                    // 68690000000000000000000000000000
free(h);
```

```
// R6 例：显式开启文件能力（CLI: --allow-fs-read --allow-fs-write）
let f = fopen("/tmp/demo.txt", "wb");
fprintf(f, "n=%d", 42);
fclose(f);
let g = fopen("/tmp/demo.txt", "rb");
print fread(g, 4);               // 6e3d3432（bytes 以 hex 打印）
fclose(g);
remove("/tmp/demo.txt");
```

## 5. 局限与后续（R7–R10）

- 无 `if/while/函数定义/数组`；如后续需要，优先使用 C++/CLI 层而不是扩大脚本语言（避免形成第二门语言）。
- `fopen` 写模式检查是解释器层的模式检查；直接 C++ 调用不受策略约束。
- 扫描器不解析宏/预处理/语法树；`scan-strings` 对转义序列按解码后的内容匹配（偏移映射到原始字节起点）。
- `libc_interp` 不自动释放脚本创建的句柄；CLI 结束时报告/清理（R7），API 调用者可 `registry.handles().release_all()`。
- 时间/环境/locale 行为依赖进程环境；策略允许时与原生一致。
- 待补：CLI action table（R7）、fuzz/bench（R8）、文档/全门禁（R9）、最终复跑（R10）。

## 6. R6 验证

见 `PROGRESS.md` 与 `02` 第 8 节：`libc_suite` R6 段（策略/扫描/解释器/预算/错误/文件往返/句柄清理）+ `libc_format_test` 54/0；normal / ASan+UBSan / `_GLIBCXX_DEBUG` 三模式。


## 7. R11 运行时函数与动态按名调用

脚本里运行时函数与 libc 函数同构（`libc_add(2,3)`、`libc_upper("abc")`）；`libc_call("name", args...)` 让函数名成为数据；`libc_functions()` 返回运行时目录 JSON。

```
print libc_add(2, 3);                 // 5
print libc_upper("abc");               // ABC
print libc_call("strlen", "hello");    // 5
print libc_call("libc_add", 2, 3);     // 5
libc_call("fopen", "/tmp/x", "rb");    // rc=-1 errno=1 (EPERM)
```

安全：脚本调用仍经 `ClibcPolicy`；`libc_call` 内层拒绝 `fs-read/fs-write/process/env/unsafe`，递归 `libc_call` 深度 ≤16；`bind_object` 绑定的 ex_func/action 默认 `io|unsafe`，需 `--allow-unsafe`（或绑定方显式传低 flags）。`libc_call` 成功时把内层 `output/outputs/value` 回传，失败时返回 `-1` 并保留内层 errno。`libc_functions()` 输出 package=`runtime` 的 JSON（含 libc 运行时 builtins 与绑定函数）。
