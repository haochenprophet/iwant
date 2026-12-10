# cstdio 包：C 标准 stdio 的类库封装（审计 + 补全 + 验证）

> 目标：把 C 标准库 `stdio.h`（以及常用 POSIX/glibc 扩展）的每个函数封装成 iwant 风格的对象类
> `C<name>`，提供 `static <name>_c(...)` 套壳入口；用原生 libc 做对照验证。
> 参考清单：<https://github.com/lattera/glibc/blob/master/libio/stdio.h>
> 验证工程：`ai/cstdio-class/validation/`；能力矩阵：`ai/cstdio-class/cstdio_matrix.json`。

## 1. 包结构（既有约定）

```text
src/cstdio/
  <name>.h / <name>.cpp     # 一个 stdio 函数一个类：C<name> : public Object
  cstdio.h / cstdio.cpp     # 包主类 Ccstdio + 注册入口 cstdio_add_objects()
  cstdio_all_h_include.h    # 全部头文件聚合
  cstdio_g_code.i           # 全部全局对象 g_<name>
  cstdio_g_code_func.i      # cstdio_add_objects() 的 addMe 注册
  Makefile
```

每个类的最小形态：

```cpp
class Cfopen : public Object {
public:
    Cfopen(); ~Cfopen();
    int my_init(void *p=nullptr);
    size_t my_size() { return sizeof(Cfopen); }
    static FILE* fopen_c(const char* filename, const char* mode);
};
```

## 2. 审计结论（补全前）

对 49 个既有 `.cpp` 逐文件核对后确认：

| 问题 | 文件 | 处理 |
| --- | --- | --- |
| `putc` 的类方法被误声明/实现为 `puts_c(const char*)`，真正的 putc 未实现 | `putc.h/.cpp` | 改为 `static int putc_c(int character, FILE* stream)`，调用 `putc` |
| `gets` 是 `AT_LINE; return nullptr;` 占位（且 `AT_LINE` 未定义，整个包无法编译） | `gets.cpp` | 提供有界兼容实现（见 §4） |
| `stdin/stdout/stderr` 只有类，没有返回流对象的入口 | `stdin.h/.cpp`、`stdout.*`、`stderr.*` | 增加 `static FILE* stdin_c/stdout_c/stderr_c(void)` |
| 其余 46 个窄字符函数均为直通 libc 的套壳（`fopen/fclose/fread/.../vsscanf`） | 全部 | 保持套壳；纳入验证 |

审计还发现：本仓库的 Zig/MSVCRT 工具链 **没有导出 `vswscanf`**，
因此 `swscanf`/`vswscanf` 不能直接调用；实现改为「写宽字符临时流 → `vfwscanf`」的等价路径（见 §4）。

## 3. 补全后的能力（81 个包装类）

| 类别 | 数量 | 内容 |
| --- | ---: | --- |
| 窄字符（C 标准） | 49 | `fopen/fclose/fread/fwrite/fseek/ftell/rewind/fgetpos/fsetpos/fflush`、`fgetc/fputc/getc/putc/getchar/putchar/fgets/fputs/puts/ungetc`、`printf/fprintf/sprintf/snprintf/scanf/fscanf/sscanf` 及全部 `v*`、`feof/ferror/clearerr/perror`、`remove/rename/tmpfile/tmpnam/setbuf/setvbuf`、`gets`（兼容） |
| 宽字符（C 标准） | 22 | `fgetwc/fgetws/fputwc/fputws/fwide/getwc/putwc/getwchar/putwchar/ungetwc`、`fwprintf/fwscanf/swprintf/swscanf/wprintf/wscanf` 及全部 `v*` 宽版本 |
| POSIX/glibc 常用扩展 | 10 | `fdopen`、`fileno`、`getw`、`putw`、`setbuffer`、`setlinebuf`、`getline`、`getdelim`、`asprintf`、`vasprintf` |

`src/cstdio` 现共 **169 个源文件**（81 个包装类 + 主类 + 3 个注册/聚合文件）；每个类都在
`cstdio_all_h_include.h`、`cstdio_g_code.i`、`cstdio_g_code_func.i` 三处完成注册。

## 4. 行为说明（不做静默偏差）

- **`gets_c`**：C11 已删除 `gets`（无法安全界定缓冲区）。保留为兼容 API，内部用
  `fgets(str, 65536, stdin)` 并去掉一个换行；输入超过 65535 字节会被截断，**推荐改用 `fgets_c`**。
- **`swscanf_c` / `vswscanf_c`**：工具链缺少 `vswscanf` 导入符号；在 Windows 分支用临时文件 +
  `vfwscanf` 实现同等语义（读取后关闭临时流）；Linux 分支直接调用 `vswscanf`。
- **`fdopen_c`/`fileno_c`**：Windows 用 `_fdopen/_fileno`，POSIX 用 `fdopen/fileno`。
- **`getline_c`/`getdelim_c`**：可移植实现（`fgetc` + `realloc` 增长），返回 `long long`
  以对应 POSIX `ssize_t`；`getline_c` 复用 `getdelim_c`。
- **`asprintf_c`/`vasprintf_c`**：`vsnprintf(nullptr,0,...)` 求长度 + `malloc` 填充；调用方负责 `free`。
- **`setbuffer_c`/`setlinebuf_c`**：分别映射 `setvbuf(...,_IOFBF,size)` 与 `setvbuf(...,_IOLBF,0)`。
- **`getw_c`/`putw_c`**：用 `fread/fwrite` 读写一个 `int`，失败返回 `EOF`。

## 5. 验收

```powershell
powershell -File ai/cstdio-class/validation/build.ps1   # 0 warning
& ai/cstdio-class/validation/cstdio_test.exe            # CSTDIO pass=91 fail=0
```

验证方式（`ai/cstdio-class/validation/harness_main.cpp`）：

- 用最小 `Object` 桩编译 **真实 `src/cstdio/**.cpp`**（169 个源文件）→ `cstdio_test.exe`；
- 对照原生 libc：同一组输入分别调用包装函数与 `stdio.h` 函数，比较返回值/字符串/文件内容；
- 覆盖 75 个包装函数的直接行为；宽字符控制台函数
  `getwchar/putwchar/wprintf/wscanf/vwprintf/vwscanf` 做链接级覆盖（6 个，无法安全重定向宽控制台流）；
- 断言覆盖：文件读写/定位/缓冲、格式化/解析（含 `v*`）、宽字符文件 I/O 与格式化、
  fdopen/fileno、getline/getdelim、asprintf、remove/rename/tmpfile/tmpnam、stdin/stdout/stderr 取值、
  控制台窄字符函数（stdin/stdout 重定向）。

结果：`build=0 warning`、`CSTDIO pass=91 fail=0`。

## 6. 已知缺口 / 未套壳函数

以下 glibc/POSIX 函数尚未封装（未列入本次 81 个矩阵项，后续可扩展）：

| 函数 | 原因 |
| --- | --- |
| `popen`/`pclose` | 仓库禁用 `system()/popen`（AGENTS 安全规则） |
| `fmemopen`、`open_memstream`、`fopencookie` | Windows 工具链无对应 libc 实现，需自建内存流引擎 |
| `flockfile`/`funlockfile`/`ftrylockfile` | POSIX 线程锁 API，Windows 需 `_lock_file` 分支 |
| `dprintf`/`vdprintf`、`tempnam`、`ctermid`、`fcloseall` | POSIX/glibc 特有，跨平台语义差异大 |
| `fseeko`/`ftello` | 需先统一 `off_t` 宽度的跨平台定义 |
| 各 `*_unlocked` 变体 | 语义等价于加锁版本；可作为别名批量补，但需先明确平台 |
| 宽字符控制台函数 | 已封装，但验证仅链接级（6 个） |

## 7. 如何新增一个 stdio 包装类

1. 新建 `<name>.h/.cpp`（照既有模板：`C<name>` + `my_init` + `static <name>_c`）；
2. 把 `<name>.h` 加入 `cstdio_all_h_include.h`；
3. 在 `cstdio_g_code.i` 加 `C<name> g_<name>;`；
4. 在 `cstdio_g_code_func.i` 加 `p->addMe(g_<name>.where());`；
5. 在 `cstdio_matrix.json` 增加矩阵项，并在 `harness_main.cpp` 增加对照断言；
6. 跑 `build.ps1`（0 warning）和 `cstdio_test.exe`（全绿）后再提交。

## 8. 文件索引

- 包源码：`src/cstdio/`（169 个文件）
- 能力矩阵：`ai/cstdio-class/cstdio_matrix.json`（81 项 / 75 checked / 6 link-only / 91 断言）
- 验证工程：`ai/cstdio-class/validation/{build.ps1, stub/, stub_impl.cpp, harness_main.cpp}`
- 注册表：`src/cstdio/cstdio_all_h_include.h`、`cstdio_g_code.i`、`cstdio_g_code_func.i`
