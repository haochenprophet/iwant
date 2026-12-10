# cstdio 包与 C 标准库包装族

> glibc 2.44 内部知识库：[ai/kb/39-glibc-kb.md](../../ai/kb/39-glibc-kb.md)
> 开发技能：[ai/skills/iwant-libc-wrapper/SKILL.md](../../ai/skills/iwant-libc-wrapper/SKILL.md)
> 范围：`src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype`。每个 C 库函数对应一个 `C<name> : public Object`，并提供 `static <name>_c(...)` 套壳入口；测试直接调用原生 C 库做对照。

## 1. 当前规模

| 包 | 包装类 | 能力矩阵 | 说明 |
| --- | ---: | --- | --- |
| `cstdio` | 88 | [cstdio_matrix.json](../../ai/cstdio-class/cstdio_matrix.json) | 窄 49 + 宽 22 + POSIX/glibc 17 |
| `cstdlib` | 39 | [cstdlib_matrix.json](../../ai/cstdlib-class/cstdlib_matrix.json) | 含新增 `abs`、`exit`、`div_c` 注册 |
| `ctime` | 10 | [ctime_matrix.json](../../ai/ctime-class/ctime_matrix.json) | 含新增 `timespec_get` |
| `ctype` | 32 | [ctype_matrix.json](../../ai/ctype-class/ctype_matrix.json) | 本轮补全全部窄/宽字符包装 |
| `string` | 22 | [string_matrix.json](../../ai/string-class/string_matrix.json) | 本轮补全，已接入全局装载 |
| `wchar` | 20/108 | [wchar_matrix.json](../../ai/wchar-class/wchar_matrix.json) | 核心宽字符串/内存切片 |
| `math` | 67 | 暂无矩阵 | 61 个函数类可调用，6 个工具/主类 |

`cstdio` 原有 81 个包装（49 窄 + 22 宽 + 10 POSIX），本轮新增 7 个 POSIX/glibc 常用函数：`fseeko`、`ftello`、`dprintf`、`vdprintf`、`flockfile`、`funlockfile`、`ftrylockfile`。

## 2. ctype 补全

此前 `src/ctype` 的 32 个类只有 `my_init`，没有套壳函数。本轮为每个类增加静态入口：

| 类别 | 函数 |
| --- | --- |
| 窄字符判断 | `isalnum/isalpha/isblank/iscntrl/isdigit/isgraph/islower/isprint/ispunct/isspace/isupper/isxdigit` |
| 窄字符转换 | `tolower/toupper` |
| 宽字符判断 | `iswalnum/iswalpha/iswblank/iswcntrl/iswdigit/iswgraph/iswlower/iswprint/iswpunct/iswspace/iswupper/iswxdigit` |
| 宽字符转换 | `towlower/towupper` |
| 分类/映射 | `iswctype/wctype/towctrans/wctrans` |

每个方法直接调用同名 libc 函数，例如 `Cisalpha::isalpha_c(int ch)` → `isalpha(ch)`。

## 3. cstdlib / ctime 补全

- `cstdlib`
  - 新增 `Cabs::abs_c(int)`
  - 新增 `Cstdlib_exit::exit_c(int)`（alias `exit`，避免与命令包 `Cexit` 冲突）
  - `atoll_c` 修正为静态方法
  - `Cdiv_c` 补入聚合头与 `cstdlib_add_objects()`
- `ctime`
  - 新增 `Ctimespec_get::timespec_get_c(struct timespec*, int)`，使用 `std::chrono::system_clock` 实现 `TIME_UTC`

## 4. cstdio 新增 POSIX/glibc 包装

| 函数 | 类 | 行为 |
| --- | --- | --- |
| `fseeko` | `Cfseeko` | Windows `_fseeki64`，POSIX `fseeko`；偏移用 `long long` |
| `ftello` | `Cftello` | Windows `_ftelli64`，POSIX `ftello`；返回 `long long` |
| `dprintf` | `Cdprintf` | `vsnprintf` + `_write/write` |
| `vdprintf` | `Cvdprintf` | 同上，接收 `va_list` |
| `flockfile` | `Cflockfile` | Windows `_lock_file`，POSIX `flockfile` |
| `funlockfile` | `Cfunlockfile` | Windows `_unlock_file`，POSIX `funlockfile` |
| `ftrylockfile` | `Cftrylockfile` | POSIX `ftrylockfile`；Windows 无 try 语义，锁定后返回 0 |

均已加入 `cstdio_all_h_include.h`、`cstdio_g_code.i`、`cstdio_g_code_func.i`。

## 5. 验证

```powershell
# 原有 cstdio 91 条断言
powershell -File ai/cstdio-class/validation/build.ps1   # 0 warning
& ai/cstdio-class/validation/cstdio_test.exe            # CSTDIO pass=91 fail=0

# 多包合并测试（cstdio/cstdlib/ctime/ctype/string）
powershell -File ai/cstdio-class/validation/build_all.ps1  # 0 warning
powershell -File ai/cstdio-class/validation/smoke_all.ps1  # CSTD pass=47 fail=0
```

`smoke_all` 覆盖：

- ctype 全部窄字符判断/转换（0..127）与宽字符判断/转换，以及 `wctype/wctrans`
- cstdlib 核心：`abs/labs/llabs`、`atoi/atol/atoll`、`atof/strtod/strtof/strtold`、`strtol/strtoul/strtoll/strtoull`、`malloc/calloc/realloc/free`、`qsort/bsearch`、`div/ldiv/lldiv`、`rand/srand`、`getenv`、`mbtowc/wctomb`、`mblen/mbstowcs/wcstombs`
- ctime：`time/clock/gmtime/localtime/mktime/strftime/asctime/ctime/difftime/timespec_get`
- string：22 个 `<string.h>` 函数全部与原生 libc 对照
- cstdio 新增：`fseeko/ftello`、`dprintf/vdprintf`、`flockfile` 家族

原有 `cstdio_test.exe` 仍覆盖 75 个 cstdio 包装并与原生 libc 对照；6 个宽字符控制台函数只做链接级覆盖。

## 6. 已知边界

- `popen/pclose` 未包装（仓库安全规则禁用 `system/popen`）。
- `fmemopen`、`open_memstream`、`fopencookie` 未包装（需要自建内存流）。
- `fseeko/ftello` 使用 `long long` 公开签名，避免跨平台 `off_t` 宽度差异。
- Windows 的 `ftrylockfile_c` 只做加锁后返回 0，不具备 POSIX 的“尝试失败”语义。
- 其余 `*_unlocked`、`tempnam/ctermid/fcloseall` 尚未包装。
- `gets_c` 为有界兼容实现（最大 65535 字节），新代码应使用 `fgets_c`。

## 7. 新增包装的步骤

1. 新建 `<name>.h/.cpp`：`C<name>` + `my_init` + `static <name>_c`。
2. 加入 `<pkg>_all_h_include.h`。
3. 在 `<pkg>_g_code.i` 声明 `g_<name>`。
4. 在 `<pkg>_g_code_func.i` 加 `p->addMe(g_<name>.where());`。
5. 在对应 matrix 增加条目，并在 harness 中加原生对照断言。
6. 运行 `build.ps1` / `build_all.ps1` 与 smoke，0 warning 后提交。
