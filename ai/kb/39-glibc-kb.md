# 39 glibc 2.44 内部知识与 C 库包装技能

> 来源：GNU glibc **2.44**（2026-07-25 stable），`https://ftp.gnu.org/gnu/glibc/glibc-2.44.tar.xz`。
> 本地源码：`E:\spec\glibc\glibc-2.44`（21,782 个归档条目，约 20.6 MB 压缩包；不纳入 git）。
> SHA256：`37F600F2BEF3C5E8300147059568B2A2E40A7AD6CCC65CE942556D49429CC667`
> 签名文件已下载为 `glibc-2.44.tar.xz.sig`；当前环境没有 `gpg`，**尚未做 GPG 验证**。
> 用途：为 `src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype` 的套壳实现、边界判断和测试设计提供依据。

## 1. 版本与总体架构

- `version.h:3`：`VERSION "2.44"`；`NEWS:8` 起为 2.44 变更（tunables、THP、CORE-MATH 等）。
- 分层：
  - 公共头：`libio/stdio.h`、`stdlib/stdlib.h`、`time/time.h`、`ctype/ctype.h`、`wctype/wctype.h`
  - 通用实现：`libio/`、`stdio-common/`、`stdlib/`、`time/`、`ctype/`、`wctype/`、`malloc/`
  - 平台覆盖：`sysdeps/<os>/<arch>/...` 会覆盖通用实现
  - 符号版本/兼容：`versioned_symbol`、`weak_alias`、`__isoc23_*`
- 重要认知：**glibc 的“公共函数”往往是宏/内联 + 弱别名 + sysdeps 专用实现**，不能只看一个 `.c`。
  - 例：`time/clock.c:27` 只是 `ENOSYS` 桩；Linux 真正实现是 `sysdeps/unix/sysv/linux/clock.c:26`。
  - 例：`ctype/ctype.h` 在优化编译下把 `isalpha` 等展开为表查找宏，`ctype/ctype.c` 只是提供非宏版本。
- 线程/取消：`libio/libio.h:288` 的 `_IO_flockfile/_IO_funlockfile` 根据 `_IO_USER_LOCK` 决定是否真正加锁；`fileops.c:1206` 的读路径在 `_IO_FLAGS2_NOTCANCEL` 时调用 `__read_nocancel`。

## 2. stdio：FILE、缓冲、锁、宽窄朝向

### 2.1 对象模型

- `FILE` 是 `_IO_FILE`/`_IO_FILE_plus`，带跳转表 `_IO_jump_t`、读写缓冲区指针、`_flags/_flags2`、锁、宽字符数据与 codecvt。
- 关键 flags：`libio/libio.h:75`（`_IO_LINKED/_IO_LINE_BUF/_IO_UNBUFFERED/_IO_CURRENTLY_PUTTING/...`），`:83`（`_IO_FLAGS2_MMAP/NOTCANCEL/NOCLOSE/CLOEXEC/NEED_LOCK`）。
- 标准流：`libio/stdfiles.c:44` 定义 `_IO_2_1_stdin_/stdout_/stderr_`，stderr 默认 `_IO_UNBUFFERED`；`libio/stdio.h:153` 暴露 `stdin/stdout/stderr`。

### 2.2 打开/关闭

- `libio/iofopen.c:56` `__fopen_internal`：`malloc` 一个 `locked_FILE`（`_IO_FILE_plus + lock + _IO_wide_data`），`_IO_no_init`/`_IO_new_file_init_internal`/`_IO_file_fopen`，失败时 `_IO_un_link + free`。
- `libio/iofopen.c:34`：只读流可延迟选择 mmap 跳转表。
- `libio/iofclose.c:33` `_IO_new_fclose`：先 `_IO_acquire_lock`，`_IO_file_close_maybe_unlink`，再 `_IO_un_link`、`_IO_FINISH`、宽字符 gconv 释放；**关闭顺序和 `fflush(NULL)` 的全局链表锁**是细节重点。
- 退出时 stdio 清理、`fcloseall` 见 `libio/fcloseall.c`。

### 2.3 读/写/定位

- `libio/iofread.c:36`：`size*count` 乘法后 `_IO_sgetn`，返回完整元素数，短读按 `bytes_read/size`。
- `libio/iofwrite.c:34`：`_IO_sputn`，错误时用 `_total_written` 计算实际写入，避免把“部分写”报成成功。
- `libio/fileops.c:1206` `_IO_file_read` 调用 `read/__read_nocancel`；`:1349` `_IO_file_xsgetn` 处理缓冲、pushback、mmap。
- `libio/fseek.c:33`：加锁后 `_IO_fseek`；`libio/ftello.c:42` 用 `_IO_seekoff_unlocked(..., _IO_seek_cur, 0)`，pushback 时减 `_IO_save_end - _IO_save_base`，越界设 `EOVERFLOW`。
- `libio/ioftell.c:33` 是 `long` 版本；64 位接口另见 `ftello64/fseeko64`。

### 2.4 缓冲

- `libio/iosetvbuf.c:34` `_IO_setvbuf`：`_IOFBF/_IOLBF/_IONBF`，`buf==NULL` 时可能要立刻分配缓冲区以冻结“显式全缓冲”语义；`setbuf` 是 `setvbuf(...,_IONBF/...)` 的特例。
- `setbuffer`/`setlinebuf` 是 `setvbuf` 的语法糖（本仓库已包装）。

### 2.5 格式化

- `stdio-common/printf-parse.h` 的 `printf_spec` 保存格式解析结果（宽度/精度参数位置、数据参数、`%n` 等）。
- `stdio-common/vfprintf-internal.c:578` `printf_positional` 处理 `%2$d` 类位置参数；`:324` 起是格式分类跳转表。
- `stdio-common/vfscanf-internal.c:290` `__vfscanf_internal`；`:144`/`:147` 的 `conv_error/input_error` 区分“转换失败/输入失败”，决定返回 EOF 还是已转换项数。
- 关键边界：`%n` 不增加返回值、宽度/精度溢出、`%lc/%ls` 宽窄转换、locale 千分位/小数点、`errno` 只在失败时设置。

### 2.6 临时文件

- `stdio-common/tmpfile.c:36`：先 `__gen_tempfd`，再 `__path_search + __gen_tempname`，打开后 `unlink`（Unix 语义）。
- `stdio-common/tmpnam.c:28`：静态缓冲区 `tmpnam_buffer`，**不是线程安全**；使用 `__gen_tempname(__GT_NOCREATE)`，只生成名字不创建文件；链接时还有安全警告。
- `remove/rename` 是文件系统操作，注意跨卷、目录、符号链接语义。

## 3. stdlib 与 malloc

### 3.1 整数转换

- `stdlib/strtol.c:105` 是薄包装，实际在 `stdlib/strtol_l.c:236`。
- `strtol_l.c:226` 注释给出完整规则：`base==0` 按前导 `0`/`0x`/`0b` 推断；`base<2 || base>36` 设 `EINVAL` 并返回 0；跳过空白/符号；`endptr` 指向最后一个转换字符后。
- 溢出用预计算 `cutoff/cutlim` 表（`strtol_l.c:216` 起）避免运行期除法；溢出返回 `LONG_MAX/MIN` 并设 `ERANGE`。
- 千分位分组只在 `group` 非零时按 `LC_NUMERIC` 检查（`strtol_l.c:260` 起），普通 `strtol` 不分组。
- `strtoll/strtoul/strtoull` 由同一模板宏生成；C23 二进制常量由 `__isoc23_*` 入口控制。

### 3.2 浮点转换

- `stdlib/strtod_l.c:40` 声明 `____strtod_l_internal`；内部用 GMP `mp_limb_t` 多精度表示。
- `strtod_l.c:189`/`:201`：溢出/下溢设 `ERANGE`，返回 `±HUGE_VAL`/最小次正规值。
- `strtod_l.c:213` `round_and_return` 按当前 rounding mode（`get_rounding_mode`）做正确舍入；`TININESS_AFTER_ROUNDING` 影响下溢判定。
- 支持十进制、十六进制浮点、`inf/infinity/nan`、locale 小数点、`endptr`；`strtof/strtold` 共用模板。

### 3.3 qsort / bsearch

- `stdlib/qsort.c:394` `__qsort_r`；`:343` `qsort_r_mergesort`：
  - 小数组/总字节 ≤ `QSORT_STACK_SIZE`(1024) 用栈上临时区归并；
  - 元素大小 > `INDIRECT_SORT_SIZE_THRES`(32) 用间接排序（指针数组）减少大对象搬移；
  - 需要 malloc 时若失败，回退 `heapsort_r`（`:151`，O(n log n)、O(1) 额外空间）。
- `qsort` 不是稳定排序；比较函数必须满足严格弱序。
- `stdlib/bsearch.c` 直接包含 `bits/stdlib-bsearch.h` 的内联二分；要求数组已排序。

### 3.4 rand / random

- `stdlib/rand.c:25` `rand()` = `(int)__random()`；`srand` 设置 `__random` 状态。
- 随机序列质量/线程安全与 `random()`/`random_r()` 不同；不要假设 `rand()` 跨平台序列一致。

### 3.5 malloc（ptmalloc2）

- `malloc/malloc.c:23` 说明这是 ptmalloc2 派生、经 glibc 大量修改；`:57` 起列算法属性。
- 小请求（默认 ≤64B）走 tcache；中等 best-fit；≥128KB 默认 mmap；每线程 arena 降低锁竞争。
- 对齐：默认 `2*sizeof(size_t)`（`malloc.c:83` 附近注释），`malloc(0)` 返回可 free 的最小块。
- `free` 必须来自 malloc/calloc/realloc（或 `aligned_alloc` 的配对语义）；跨 allocator/`_aligned_malloc` 混用是未定义行为。
- 本仓库 Windows 构建使用 UCRT，行为与 glibc 不完全相同；测试应做“语义对照”，不要逐字节比较 allocator 元数据。

### 3.6 exit / atexit

- `stdlib/exit.c:43` `__run_exit_handlers`：TLS 析构 → `atexit/on_exit` 逆序 → stdio 清理 → `_exit`；递归锁允许 handler 再调 `exit`。
- `stdlib/atexit.c:40` `atexit` 转调 `__cxa_atexit(..., __dso_handle)`。
- `_Exit` 不运行 handler/stdio 清理；`quick_exit` 运行 `at_quick_exit` 链但不运行 `atexit`。
- `abort` 不保证 flush，可能触发 SIGABRT。

## 4. time

- `time/time.c:26`：`clock_gettime(TIME_CLOCK_GETTIME_CLOCKID)` 后取 `tv_sec`，不是简单 `gettimeofday`。
- `time/timespec_get.c:24`：`return __clock_gettime(clock_from_timebase(base), ts) == 0 ? base : 0;`；`base` 只支持 `TIME_UTC` 等已映射 timebase。
- `time/clock.c:27` 通用桩返回 `ENOSYS`；Linux 实现在 `sysdeps/unix/sysv/linux/clock.c:26`，用 `CLOCK_PROCESS_CPUTIME_ID`，`CLOCKS_PER_SEC==1000000`。
- `time/ctime.c:26`：`ctime(t) == asctime(localtime(t))`，两者共享静态缓冲区，**非线程安全**；`ctime_r/asctime_r` 才是可重入版本。
- `time/strftime_l.c`：locale/era/替代数字/`%E`/`%O` 支持；格式串可含多字节字符；返回值 0 可能是“结果为空”也可能是“缓冲区不足”（需结合 `errno`/规范判断）。
- `time/mktime.c`：`struct tm` 的归一化（超范围字段）、`tm_isdst`、时区/DST、闰秒、`time_t` 溢出；不是简单 `timegm`。
- `difftime` 返回 `double` 秒差；`time_t` 的宽度/64 位重定向（`__time64_t`）由 `bits/time64.h`/redirect 宏决定。

## 5. ctype / wctype

- `ctype/ctype.c:22` 用宏生成 `isalnum...isxdigit` 的非宏函数；`tolower/toupper` 在 `-128..255` 范围查 `LC_CTYPE` 表，否则原样返回（`:48`）。
- `ctype/ctype.h:100` 起声明函数；`:150` 起在优化构建中把 `is*` 变成 `__isctype`/表查找宏。
- 负数 `char` 直接传给 `is*` 是 UB；正确做法是先转 `unsigned char`。本仓库 wrapper 原样透传，调用方需负责。
- `wctype/wctype.c:24` 从 `LC_CTYPE` 的 class name 表查 `wctype_t`；`wctrans.c:24` 查映射名；`iswctype.c:26` 对 `desc==0` 返回 0，否则查宽字符表。
- 宽字符分类依赖 locale；`setlocale(LC_CTYPE, ...)` 后结果会变。测试应在 C locale 和至少一个 UTF-8 locale 下分别验证。

## 6. 对本仓库 wrapper 的映射

| 包 | 覆盖 | glibc 对照重点 |
| --- | --- | --- |
| `src/cstdio` | 88 类：窄 49 + 宽 22 + POSIX 17 | 窄/宽 FILE、锁、缓冲、定位、printf/scanf、tmpfile/tmpnam；新增 `fseeko/ftello/dprintf/vdprintf/flockfile` |
| `src/cstdlib` | 39 类 | strtol/strtod 溢出与 locale、qsort 归并/堆回退、malloc 对齐、exit/atexit |
| `src/ctime` | 10 类 | time/timespec_get、mktime 归一化、strftime locale、ctime 静态缓冲 |
| `src/ctype` | 32 类 | 窄/宽分类表、`wctype/wctrans`、locale 依赖 |

### 6.1 套壳实现的已知差异

- `gets_c` 是有界兼容（65535 字节），不是已删除的 C11 `gets`。
- Windows 分支的 `swscanf_c` 用临时文件 + `vfwscanf` 模拟，不直接调用 `vswscanf`。
- `fseeko_c/ftello_c` 公开签名用 `long long`，规避 `off_t` 宽度差异；glibc 的 `off_t` 可能 32/64 位。
- `ftrylockfile_c` 在 Windows 只做 `_lock_file` 后返回 0，缺少 POSIX 的“尝试失败”语义。
- `timespec_get_c` 用 `std::chrono::system_clock` 实现，Windows 上不依赖 C11 符号。
- `aligned_alloc` 尚未包装；`free` 配对语义需要额外设计。
- `popen/pclose` 受仓库安全规则限制未包装；`fmemopen/open_memstream/fopencookie`、`tempnam/ctermid/fcloseall`、`*_unlocked` 仍在边界清单。

## 6.5 从 wrapper 到“全 libc 可识别/可调用”

当前 wrapper 只是“C++ 可直接调用的类”，离“文本识别 + 调用”还差四层，详见 [doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)：

- 覆盖：`src/string` 22 个类已补 `_c`；`wchar` 核心 20/108；`locale/signal/setjmp/inttypes/fenv/complex/threads/uchar` 尚无包。
- 组合：cstdio/cstdlib/ctime/ctype/string/wchar 的 loader 已接入 `Object::add_global_objects`，`addMe` 去重，重复调用幂等；`math` 未接入。
- 调用：`src/libc` 已有 `LibcSignature + thunk` 样本（strlen/memcpy/printf/abs，`LIBC pass=6`）；全量 thunk 仍未生成。
- 识别：`Object::isMe` 仍是线性比较；`Object::parse_call_expression/eval_call_expression` 已实现通用调用表达式解析（字符串/注释/嵌套/`$1`），AC 文本扫描和 report/execute 未做。

实测数据：七包 **281** 个别名，**11** 个无 static 入口（全是主类/工具类），`abs` 在 cstdlib/math 重名。数据文件：
[libc_aliases.json](../../ai/cstdio-class/libc_aliases.json)、[libc_coverage.json](../../ai/cstdio-class/libc_coverage.json)。

## 7. 测试知识（可直接借鉴）

- stdio：`libio/tst-fseek.c`、`tst-ftell-*`、`stdio-common/tst-printf*`、`tst-scanf*`、`tst-fopenloc*`、`tst-fmemopen*`。
- stdlib：`stdlib/tst-strtol*`、`tst-strtod*`、`tst-qsort*.c`、`tst-bsearch.c`、`tst-atexit.c`、`tst-rand-sequence.c`。
- time：`time/tst-strftime*`、`tst-mktime*`、`tst-ctime*`、`tst-clock*`。
- ctype：`ctype/test_ctype.c`、`ctype/tst-ctype-tls-*`；`wctype/tst-wctype*`、`wctype/tst-wctrans*`。
- 测试设计原则：
  1. 对同一输入分别调用 wrapper 与原生 libc；
  2. 比较返回值、`errno`、输出字节/宽字符；
  3. 覆盖溢出/下溢、空指针、0 长度、EOF、非法 base、locale、宽窄混合；
  4. 对 malloc/qsort 只比较语义结果，不比较分配器元数据/排序稳定性。

## 8. 新 wrapper 的开发检查表

1. 在 glibc 公共头找到**规范原型**，确认参数宽度、`restrict`、`errno`、返回值含义。
2. 找通用实现 + sysdeps 覆盖；确认 Windows/zig 工具链是否有同名符号。
3. 判断线程安全/可重入：`*_r`、`*_unlocked`、static buffer、locale 依赖。
4. 判断大文件/64 位：`off_t`、`time_t`、`fpos_t`、`long long` 公开签名。
5. 不改变语义：不要替调用方补 `errno`、不要吞掉部分读写、不要把 `EOF(-1)` 与 byte count 混用。
6. 写原生对照断言：正常值、边界值、失败路径、`errno`。
7. 更新 `<pkg>_all_h_include.h`、`g_code.i`、`g_code_func.i`、matrix、README/doc。
8. 构建 0 warning，跑对应 smoke/全量 harness 后再提交。

## 9. 下一步学习路线

- 深入 `stdio-common/vfprintf-internal.c` 的 positional/`%n`/宽字符路径。
- 深入 `stdlib/strtod_l.c` 的 GMP/rounding 细节与十六进制浮点。
- 深入 `malloc/malloc.c` 的 tcache/arena/mmap 阈值与 `MALLOC_*` tunables。
- 深入 `time/strftime_l.c` 的 era/替代数字和 `mktime` 的 DST/闰秒算法。
- 用 glibc 自带测试在小范围做“移植对照”，不直接复制 GPL 代码进本仓库；本仓库 wrapper 只调用系统 libc。

## 10. 源码索引

| 主题 | 路径 |
| --- | --- |
| 公共 stdio | `libio/stdio.h` |
| FILE/锁/flags | `libio/libio.h` |
| fopen/fclose | `libio/iofopen.c`、`libio/iofclose.c` |
| 读写/定位 | `libio/iofread.c`、`libio/iofwrite.c`、`libio/fseek.c`、`libio/ftello.c`、`libio/fileops.c` |
| 缓冲/标准流 | `libio/iosetvbuf.c`、`libio/stdfiles.c` |
| printf/scanf | `stdio-common/vfprintf-internal.c`、`stdio-common/vfscanf-internal.c`、`stdio-common/printf-parse.h` |
| 临时文件 | `stdio-common/tmpfile.c`、`stdio-common/tmpnam.c` |
| strtol/strtod | `stdlib/strtol.c`、`stdlib/strtol_l.c`、`stdlib/strtod_l.c` |
| qsort/bsearch | `stdlib/qsort.c`、`stdlib/bsearch.c`、`bits/stdlib-bsearch.h` |
| 分配器 | `malloc/malloc.c`、`malloc/arena.c` |
| exit/atexit | `stdlib/exit.c`、`stdlib/atexit.c` |
| time | `time/time.c`、`time/timespec_get.c`、`time/clock.c`、`time/mktime.c`、`time/strftime_l.c`、`time/ctime.c` |
| 字符分类 | `ctype/ctype.c`、`ctype/ctype.h`、`wctype/wctype.c`、`wctype/wctrans.c`、`wctype/iswctype.c` |
| 平台覆盖示例 | `sysdeps/unix/sysv/linux/clock.c` |
