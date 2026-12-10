# ctime 包装类

> 源码：`src/ctime`　矩阵：[ctime_matrix.json](ctime_matrix.json)　设计文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)

当前 **10** 个包装类：`asctime/clock/ctime/difftime/gmtime/localtime/mktime/strftime/time` + 新增 `timespec_get`。

`timespec_get` 用 `std::chrono::system_clock` 实现 `TIME_UTC`，避免依赖工具链是否导出 C11 符号。

验证：

```powershell
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1
```
