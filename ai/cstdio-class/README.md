# C 标准库包装族（cstdio / cstdlib / ctime / ctype）

> 包源码：`src/cstdio`、`src/cstdlib`、`src/ctime`、`src/ctype`
> 设计文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)
> glibc 2.44 知识库：[ai/kb/39-glibc-kb.md](../kb/39-glibc-kb.md)
> 开发技能：[ai/skills/iwant-libc-wrapper/SKILL.md](../skills/iwant-libc-wrapper/SKILL.md)
> 能力矩阵：[cstdio](cstdio_matrix.json) / [cstdlib](../cstdlib-class/cstdlib_matrix.json) / [ctime](../ctime-class/ctime_matrix.json) / [ctype](../ctype-class/ctype_matrix.json)

## 状态

| 包 | 包装类 | 矩阵 |
| --- | ---: | --- |
| cstdio | 88（窄 49 + 宽 22 + POSIX 17） | 82 checked / 6 link-only |
| cstdlib | 39 | 39 checked |
| ctime | 10 | 10 checked |
| ctype | 32 | 32 checked |

## 命令

```powershell
# 原 cstdio 套件（91 断言）
powershell -File ai/cstdio-class/validation/build.ps1
& ai/cstdio-class/validation/cstdio_test.exe

# 四包合并套件（27 断言）
powershell -File ai/cstdio-class/validation/build_all.ps1
powershell -File ai/cstdio-class/validation/smoke_all.ps1
```

## 验证文件

```text
validation/
  build.ps1 / smoke? 只用 build.ps1 + cstdio_test.exe
  build_all.ps1       # cstdio+cstdlib+ctime+ctype -> cstd_all_test.exe
  smoke_all.ps1       # cstd_all_test.exe -> smoke: pass=27 fail=0
  harness_main.cpp    # cstdio 91 条原生对照
  harness_all.cpp     # 四包 27 条原生对照
  stub/ + stub_impl.cpp
```

## 本轮变化

- `src/ctype`：32 个类全部补上 static 套壳方法（窄、宽、`wctype/wctrans`）。
- `src/cstdlib`：新增 `abs`，修正 `atoll_c` 静态声明，补入 `div_c` 注册。
- `src/ctime`：新增 `timespec_get`。
- `src/cstdio`：新增 `fseeko/ftello/dprintf/vdprintf/flockfile/funlockfile/ftrylockfile`。

## 已知边界

`popen/pclose`、`fmemopen/open_memstream/fopencookie`、`tempnam/ctermid/fcloseall`、`*_unlocked` 尚未包装；`gets_c` 是有界兼容实现，推荐 `fgets_c`。
