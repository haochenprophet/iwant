# cstdio-class（C stdio 包装类）工作区

> 对象：`src/cstdio` 包（C 标准 stdio 的 iwant 类封装）。
> 文档：[doc/cstdio-class/01-cstdio-wrapper.md](../../doc/cstdio-class/01-cstdio-wrapper.md)
> 能力矩阵：[cstdio_matrix.json](cstdio_matrix.json)

## 状态

| 指标 | 值 |
| --- | --- |
| 包装类 | **81**（窄 49 + 宽 22 + POSIX/glibc 10） |
| 主类/注册 | `Ccstdio` + 三处注册表 |
| 构建 | `ai/cstdio-class/validation/build.ps1` → **0 warning** |
| 行为验证 | `cstdio_test.exe` → **CSTDIO pass=91 fail=0** |
| 直接验证 | 75 个函数与原生 libc 对照；6 个宽控制台函数链接级覆盖 |
| 矩阵 | `final.status = done`（81/81 项） |

## 命令

```powershell
powershell -File ai/cstdio-class/validation/build.ps1
& ai/cstdio-class/validation/cstdio_test.exe
```

## 结构

```text
ai/cstdio-class/
  cstdio_matrix.json          # 能力矩阵（81 项、验证方式、断言数）
  validation/
    build.ps1                 # 真实 src/cstdio + 最小 Object 桩 → cstdio_test.exe
    stub/object/object.h      # 最小 Object 桩（含 addMe/where）
    stub_impl.cpp
    harness_main.cpp          # 91 条断言：包装函数 vs 原生 libc
```

## 已知缺口

见文档 §6：`popen/pclose`（安全规则禁用）、`fmemopen/open_memstream/fopencookie`、
`flockfile` 族、`dprintf/vdprintf`、`tempnam/ctermid/fcloseall`、`fseeko/ftello`、`*_unlocked` 变体。
