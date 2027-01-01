# C 标准库包装族（cstdio / cstdlib / ctime / ctype / string）

> 包源码：`src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype`、`src/string`
> 设计文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)
> 类化目标：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)
> 覆盖/别名数据：[libc_coverage.json](libc_coverage.json) / [libc_aliases.json](libc_aliases.json)
> 调用层样本：[ai/libc-class/README.md](../libc-class/README.md)
> 通用表达式解析器：[ai/object-expression/README.md](../object-expression/README.md)
> glibc 2.44 知识库：[ai/kb/39-glibc-kb.md](../kb/39-glibc-kb.md)
> 开发技能：[ai/skills/iwant-libc-wrapper/SKILL.md](../skills/iwant-libc-wrapper/SKILL.md)
> 能力矩阵：[cstdio](cstdio_matrix.json) / [cstdlib](../cstdlib-class/cstdlib_matrix.json) / [ctime](../ctime-class/ctime_matrix.json) / [ctype](../ctype-class/ctype_matrix.json) / [string](../string-class/string_matrix.json) / [wchar](../wchar-class/wchar_matrix.json)

## 状态

| 包 | 包装类 | 矩阵 |
| --- | ---: | --- |
| cstdio | 88（窄 49 + 宽 22 + POSIX 17） | 82 checked / 6 link-only |
| cstdlib | 39 | 39 checked |
| ctime | 10 | 10 checked |
| ctype | 32 | 32 checked |
| string | 22 | 22 已补 `_c`，已接入全局装载 |
| wchar | 20/108 | 核心宽字符串/内存切片 |
| math | 60 类 / 181 方法（168 可调用） | 6 个工具/主类 + `Cmath`；R1 修 `Cabs`；R3 修 6 类 18 个缺 `C::` 定义、`nanl`/`fpclassify/signbit`、头自足与全局装载；R7 补 22 类 44 个 f/l 方法（`acosf/acosl` 等） |

## 命令

```powershell
# 原 cstdio 套件（91 断言）
powershell -File ai/cstdio-class/validation/build.ps1
& ai/cstdio-class/validation/cstdio_test.exe

# 多包合并套件（47 断言：cstdio/cstdlib/ctime/ctype/string/wchar）
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1

# 别名清单（281 条 class/alias；R7 方法级 392 个 static _c、全部可链接、1 重名 abs）
python ai/cstdio-class/tools/alias_inventory.py --check
```

## 验证文件

```text
validation/
  build.ps1 / smoke? 只用 build.ps1 + cstdio_test.exe
  build_all.ps1       # cstdio+cstdlib+ctime+ctype -> cstd_all_test.exe
  smoke_all.ps1       # cstd_all_test.exe -> smoke: pass=47 fail=0
  harness_main.cpp    # cstdio 91 条原生对照
  harness_all.cpp     # 多包 47 条原生对照
  stub/ + stub_impl.cpp
```

## 本轮变化

- `src/ctype`：32 个类全部补上 static 套壳方法（窄、宽、`wctype/wctrans`）。
- `src/cstdlib`：新增 `abs`，修正 `atoll_c` 静态声明，补入 `div_c` 注册。
- `src/ctime`：新增 `timespec_get`。
- `src/cstdio`：新增 `fseeko/ftello/dprintf/vdprintf/flockfile/funlockfile/ftrylockfile`。

## 已知边界

`popen/pclose`、`fmemopen/open_memstream/fopencookie`、`tempnam/ctermid/fcloseall`、`*_unlocked` 尚未包装；`gets_c` 是有界兼容实现，推荐 `fgets_c`。
