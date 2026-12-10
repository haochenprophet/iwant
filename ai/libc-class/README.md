# libc 调用层（LibcSignature + thunk 样本）

> 源码：`src/libc`　样本矩阵：[libc_signature_matrix.json](libc_signature_matrix.json)
> 目标文档：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)

这是 P1 调用层的最小可运行切片，不是完整 libc 注册表。

## 已实现

- `LibcValue`：`int/uint/real/string/bytes` 六种标签值。
- `LibcResult`：`status/err/value/output`，调用后捕获 `errno`。
- `LibcSignature`：alias、header、参数个数、是否变参、首参类型、thunk。
- `ClibcRegistry`：按 alias + 参数个数 + 首参类型选择签名；重载可共存；未知 alias 返回 -1。
- `Clibc` 包主类 + `libc_g_code.i` / `libc_g_code_func.i`。

## 三个样本 + 重载样本

| alias | 头 | 形式 | thunk |
| --- | --- | --- | --- |
| `strlen` | `string.h` | 1 参数，string/bytes | `Cstrlen::strlen_c` |
| `memcpy` | `string.h` | 3 参数，bytes dest + src + n | `Cmemcpy::memcpy_c` |
| `printf` | `stdio.h` | 变参，format + values | 格式解析 → `Cfwrite::fwrite_c` |
| `abs` | `stdlib.h` / `math.h` | 两个重载：int / real | `Cabs::abs_c` |

`printf` 当前只支持 `%d/%i/%u/%ld/%lld/%f/%g/%e/%s/%c/%%`，并且拒绝 `*` 宽度；这是样本边界，不是完整 printf。

## 验证

```powershell
powershell -File ai/libc-class/validation/build.ps1
& ai/libc-class/validation/libc_test.exe
# LIBC pass=6 fail=0
```

覆盖：

- `strlen("hello") == 5`
- `memcpy` 字节结果
- `printf("x=%d s=%s\n", 42, "hi")` 输出/长度
- `abs(-7)` int 重载
- `abs(-2.5)` real 重载
- 未知 alias 拒绝

## 下一步

- `Clibc` 已作为 `Object` 表达式 dispatcher：`root.addMe(&libc)` 后可执行 `strlen("x")`、`printf("%d", abs(-7))`；解析器见 [ai/object-expression/README.md](../object-expression/README.md)。
- 扩展 `printf/scanf` 的完整格式/长度/`*` 宽度/位置参数。
- 给 `FILE*`、malloc 指针、qsort 回调引入资源句柄。
- 生成签名而不是手写；然后用文本扫描器（alias 哈希 + AC）调用。
