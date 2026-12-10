# cstdlib 包装类

> 源码：`src/cstdlib`　矩阵：[cstdlib_matrix.json](cstdlib_matrix.json)　设计文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)

当前 **39** 个包装类：C 标准 `cstdlib` 全量函数 + `div_c` 类 + 新增 `abs`、`exit`。

本轮修正：

- `Catoll::atoll_c` 改为静态方法
- `Cdiv_c` 补入 `cstdlib_all_h_include.h`、`cstdlib_g_code.i`、`cstdlib_g_code_func.i`
- 新增 `Cabs`、`Cstdlib_exit`（alias `exit`，避免与 `command/exit.h` 的 `Cexit` 冲突）

验证：

```powershell
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1   # cstdlib 段覆盖核心函数
```

已知未包装：`aligned_alloc`（Windows 对齐分配与 `free` 配对语义需单独设计）。
