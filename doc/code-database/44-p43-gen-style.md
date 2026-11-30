# 44 P43：`gen` 风格参数（style 0/1）

> 前置：P42 维护收尾（`39-p37-delivery-archive.md` 更新版）。维护轮小步增强：把内部 A/B 生成风格暴露到 CLI。
> 验证：编译 0 warning；`smoke.ps1` **308/308 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| CLI | `gen <source> <kdb> <cpp|py> [out] [style]`：style `0`=全括号（A），`1`=按优先级最小括号（B） | `src/code/code.cpp` |
| 参数槽 | `Ccode::s_style`；仅 gen 路由读取 `argv[6]` | `code.h` / `code.cpp` |
| 校验 | style 非 0/1 → `Error:unsupported style`，退出 1 | 同上 |
| 帮助 | `CODE_GEN_HELP` 增加 `[style 0|1]` | `code_action.i` |

## 2. 实测

```powershell
code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb cpp out0.cpp 0   # 全括号
code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb cpp out1.cpp 1   # 最小括号
# 两份输出不同；out1.cpp 通过 zig c++ 编译
code_cli.exe gen ... cpp out.cpp 9
Error:unsupported style:9 (0|1)   (exit 1)
```

## 3. 测试（308 项中 style 相关 5 项）

- style 0、style 1 均成功；两者输出不同；style 1 编译通过；非法 style 退出 1。

## 4. 限制 / 下一步（P44）

- style 只影响括号策略，不影响 AST/语义；Python 目标同样支持（表达式括号）。
- `repair` 内部仍按 A→B 重试，CLI style 不影响修复策略。
- P44：维护轮：文档/链接一致性审计 + 若时间允许做 Python `class`/异常预研（只出设计，不改行为）或
  最终截止检查。保持门禁全绿与提交闭环。
