---
name: iwant-libc-wrapper
description: 在 iwant 中维护 cstdio/cstdlib/ctime/ctype 等 C 标准库包装、判断 libc 语义、设计原生对照测试、排查 errno/locale/宽字符/缓冲/溢出/线程安全问题时加载。给出 glibc 2.44 源码索引、wrapper 审计、测试清单与提交门禁。
---

# iwant-libc-wrapper：C 标准库套壳技能

## 何时用我

- 修改 `src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype` 任一类/函数。
- 新增 C 库函数包装，或补 `popen/fmemopen/aligned_alloc/*_unlocked` 等边界。
- 需要解释 `errno`、EOF、部分读写、locale、宽窄字符、缓冲区、`off_t/time_t` 宽度。
- 设计“wrapper vs 原生 libc”的对照测试。
- 排查 Windows/UCRT 与 glibc/Linux 语义差异。

## 三分事实

| 项 | 值 |
| --- | --- |
| glibc 源码 | `E:\spec\glibc\glibc-2.44`（2.44 stable，2026-07-25） |
| 压缩包 | `E:\spec\glibc\glibc-2.44.tar.xz`，SHA256 `37F600F2...429CC667` |
| 知识库 | `ai/kb/39-glibc-kb.md`（架构/源码行号/语义/缺口） |
| 类化目标 | `doc/cstdio-class/02-libc-classization-plan.md`（覆盖/组合/调用/识别四层） |
| 覆盖数据 | `ai/cstdio-class/libc_coverage.json`、`libc_aliases.json` |
| 设计文档 | `doc/cstdio-class/01-cstdio-wrapper.md` |
| cstdio | 88 类（窄 49 + 宽 22 + POSIX 17），91 断言 |
| cstdlib | 39 类 |
| ctime | 10 类 |
| ctype | 32 类，全部窄/宽套壳 |
| string | 22 类，全部补 `_c` |
| wchar | 20/108 核心宽字符串/内存切片 |
| 调用样本 | `src/libc`：strlen/memcpy/printf/abs，`LIBC pass=6` |
| 表达式解析 | `Object::parse_call_expression` / `eval_call_expression`，`EXPR pass=17` |
| 合并测试 | `CSTD pass=47 fail=0` |

## 心智模型

```text
公共头（libio/stdio.h, stdlib/stdlib.h, time/time.h, ctype/ctype.h）
  -> 通用实现（libio, stdio-common, stdlib, time, ctype, wctype, malloc）
  -> sysdeps 覆盖（sysdeps/unix/sysv/linux/...）
  -> 符号版本/弱别名/取消点（GLIBC_2.x, __isoc23_*, __read_nocancel）
```

- 只看一个 `.c` 不够：`time/clock.c` 是 ENOSYS 桩，Linux 实现在 `sysdeps/unix/sysv/linux/clock.c`。
- `ctype` 的 `is*` 可能是表查找宏；`ctype.c` 只是提供函数实体。
- `FILE` 不是简单 fd：有 vtable、读/写/回退缓冲、`_flags/_flags2`、宽字符 `codecvt`、锁。
- 大多数 stdio 函数内部 `_IO_acquire_lock`；`*_unlocked` 是语义不同的另一组入口。
- 任何“字节数/EOF/0/负值”的判断先看规范，不要凭直觉。

## 改一个 wrapper 的固定流程

1. 在 glibc 公共头确认原型（参数宽度、const/restrict、返回类型、errno）。
2. 找通用实现和 sysdeps 覆盖，确认 Windows/UCRT/Zig 是否有同名符号。
3. 判断四类风险：
   - 线程安全/可重入（`*_r`、static buffer、锁）；
   - locale（`LC_CTYPE/LC_NUMERIC/LC_TIME`）；
   - 宽度（`off_t/time_t/fpos_t/long long`）；
   - 部分成功（`fread/fwrite`、`printf` 返回值、`errno`）。
4. 写最小套壳，不替调用方补语义、不吞错误。
5. 注册三处：`<pkg>_all_h_include.h`、`<pkg>_g_code.i`、`<pkg>_g_code_func.i`。
6. 更新 matrix + 设计文档 + README。
7. 原生对照测试：同输入调用 wrapper 与 libc；比较返回值、`errno`、字节/宽字符结果。
8. 跑门禁：
   ```powershell
   powershell -File ai/cstdio-class/validation/build.ps1
   & ai/cstdio-class/validation/cstdio_test.exe          # CSTDIO pass=91 fail=0
   powershell -File ai/cstdio-class/validation/build_all.ps1
   powershell -File ai/cstdio-class/validation/smoke_all.ps1  # CSTD pass=47 fail=0
   ```
9. 0 warning 后再提交。

## 语义速查

### stdio

- `fread/fwrite` 返回**完整元素数**，短读/短写要按 `bytes/size`；0 长度直接返回 0。
- `fseek` 成功返回 0；`ftell` 失败返回 -1 且保留/设置 `errno`；`ftello` 越界 `EOVERFLOW`。
- `fflush(NULL)` 刷新所有输出流；`fclose` 会 flush 并释放流。
- `setvbuf` 的 `_IONBF` 忽略 buf/size；`setbuf` 不是完全等价于 `setvbuf(...,_IONBF)` 的直觉写法，按实现处理。
- `printf` 返回写入字符数（负值失败）；`%n` 不计入返回值；位置参数 `%2$d`。
- `scanf` 返回成功转换项数；输入失败且无转换返回 EOF；`%n` 不计入。
- `tmpnam` 使用静态缓冲区、非线程安全；`tmpfile` 在 Unix 打开后 unlink。
- 宽字符流有 orientation；同一流上窄/宽操作混用是 UB。

### stdlib

- `strtol`：`base==0` 推断；非法 base 设 `EINVAL` 返回 0；溢出 `ERANGE`；`endptr` 指向最后转换后。
- `strtod`：正确舍入（当前 rounding mode）、`ERANGE` 上/下溢、locale 小数点、hex float。
- `qsort`：不稳定；大元素间接排序；malloc 失败回退 heapsort；比较器必须严格弱序。
- `bsearch`：要求已排序；返回任意匹配元素。
- `malloc(0)` 可返回可 free 指针；`free(NULL)` 合法；对齐默认 `2*sizeof(size_t)`。
- `exit` 逆序运行 atexit/on_exit，再清理 stdio；`_Exit` 不运行；`quick_exit` 只运行 at_quick_exit。

### time

- `time()` 取 `clock_gettime` 秒；`timespec_get` 是 timebase→clock 映射。
- `mktime` 会归一化 `struct tm` 并处理 DST；失败返回 -1。
- `ctime/asctime/gmtime/localtime` 共享静态缓冲区，非线程安全；`*_r` 可重入。
- `strftime` 受 locale 影响（`%E/%O`、era、替代数字）；返回 0 需区分空结果/缓冲不足。

### ctype

- 负数 `char` 传给 `is*` 是 UB；先转 `unsigned char`。
- 窄字符分类/转换依赖 `LC_CTYPE`；宽字符依赖 locale 表。
- `wctype("alpha")` 返回 0 表示未知；`iswctype(wc,0)` 返回 0。
- `wctrans("tolower")` 同理；`towctrans` 对未知映射未定义。

## 常见坑

- 不要把 `EOF(-1)` 当字节数；不要把部分写当成功。
- 不要跨 allocator free：`_aligned_malloc` 必须 `_aligned_free`；glibc `aligned_alloc` 才配 `free`。
- 不要在 wrapper 里改 `errno`（除非规范要求）；成功路径不要清 errno。
- 不要在 Windows 分支假设 `off_t`/`time_t` 宽度与 Linux 相同。
- 不要把 `gets` 恢复成无界版本；本仓库 `gets_c` 最大 65535。
- 不要声称 `ftrylockfile` 在 Windows 有 POSIX try 语义。
- 不要复制 glibc GPL 源码进本仓库；wrapper 只调用系统 libc，知识用于语义/测试。

## 源码索引（详见 ai/kb/39）

- `libio/libio.h` FILE/flags/lock；`libio/iofopen.c`、`iofclose.c`、`fileops.c`。
- `stdio-common/vfprintf-internal.c`、`vfscanf-internal.c`、`printf-parse.h`。
- `stdlib/strtol.c`、`strtol_l.c`、`strtod_l.c`、`qsort.c`、`malloc/malloc.c`、`exit.c`。
- `time/time.c`、`timespec_get.c`、`mktime.c`、`strftime_l.c`、`ctime.c`。
- `ctype/ctype.c`、`ctype.h`；`wctype/wctype.c`、`wctrans.c`、`iswctype.c`。
- 平台覆盖：`sysdeps/unix/sysv/linux/clock.c`。

## 测试词典

- `libio/tst-fseek.c`、`tst-ftell-*`、`stdio-common/tst-printf*`、`tst-scanf*`。
- `stdlib/tst-strtol*`、`tst-strtod*`、`tst-qsort*.c`、`tst-bsearch.c`、`tst-atexit.c`。
- `time/tst-strftime*`、`tst-mktime*`、`tst-ctime*`。
- `ctype/test_ctype.c`、`wctype/tst-wctype*`。
