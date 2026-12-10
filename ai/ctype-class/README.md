# ctype 包装类

> 源码：`src/ctype`　矩阵：[ctype_matrix.json](ctype_matrix.json)　设计文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)

当前 **32** 个包装类，全部有 static 套壳方法：

- 窄字符：`isalnum/isalpha/isblank/iscntrl/isdigit/isgraph/islower/isprint/ispunct/isspace/isupper/isxdigit`、`tolower/toupper`
- 宽字符：`iswalnum/iswalpha/iswblank/iswcntrl/iswdigit/iswgraph/iswlower/iswprint/iswpunct/iswspace/iswupper/iswxdigit`、`towlower/towupper`
- 分类/映射：`iswctype/wctype/towctrans/wctrans`

每个方法直接调用同名 libc 函数；`Cctype` 主类与全部包装类都已在 `ctype_add_objects()` 注册。

验证：

```powershell
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1
```
