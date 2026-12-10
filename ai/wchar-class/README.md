# wchar 包装类（核心切片）

> 源码：`src/wchar`　矩阵：[wchar_matrix.json](wchar_matrix.json)
> 类化目标：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)

glibc 2.44 的 `<wchar.h>` 约 **108** 个声明；本轮先做最常用的 **20** 个宽字符串/宽内存函数：

`wcslen/wcscpy/wcsncpy/wcscat/wcsncat/wcscmp/wcsncmp/wcschr/wcsrchr/wcsstr/wcscspn/wcsspn/wcspbrk/wmemcpy/wmemmove/wmemset/wmemcmp/wmemchr/wcscoll/wcsxfrm`

包主类 `Cwchar`（`cwchar.h`）提供 `add_global_objects(p)`，聚合文件：

- `wchar_all_h_include.h`
- `wchar_g_code.i`
- `wchar_g_code_func.i`

验证：

```powershell
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1  # CSTD pass=47 fail=0
```

仍未做：宽字符 I/O（`wprintf/fwprintf` 等，cstdio 已有部分）、多字节转换（`mbrtowc/wcrtomb/mbsrtowcs`）、`wcsftime`、POSIX `wcsdup/wcsnlen`、`wcwidth` 等。完整 108 个声明见 [libc_coverage.json](../cstdio-class/libc_coverage.json)。
