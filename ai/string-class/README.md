# string 包装类

> 源码：`src/string`　矩阵：[string_matrix.json](string_matrix.json)　类化目标：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)

当前 **22** 个 `<string.h>` 标准函数包装类，全部有 `static <name>_c`：

`memchr/memcmp/memcpy/memmove/memset/strcat/strchr/strcmp/strcoll/strcpy/strcspn/strerror/strlen/strncat/strncmp/strncpy/strpbrk/strrchr/strspn/strstr/strtok/strxfrm`

包主类 `Cstring`（`cstring.h`）提供 `add_global_objects(p)`，聚合头/全局表为：

- `string_all_h_include.h`
- `string_g_code.i`
- `string_g_code_func.i`

验证：

```powershell
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1  # CSTD pass=47 fail=0
```

注意：`Cstring` 已可聚合本包，但尚未接入 `src/global/g_code.i` 的全局装载链。
