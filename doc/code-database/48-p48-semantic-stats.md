# 48 P48：`check` 语义诊断计数

> 前置：P47 scan 分类汇总（`47-p47-scan-token-totals.md`）。低频维护轮小步增强：语义检查输出诊断分类统计。
> 验证：编译 0 warning；`smoke.ps1` **321/321 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 计数表 | `CcodeSemantic::error_counts`（诊断码 → 次数），在 `error_at` 中累加 | `src/code/code_semantic.{h,cpp}` |
| 输出 | `check` 在 `symbols=.. sem_errors=..` 之后追加：`sem_stats duplicate=.. undeclared=.. arity=.. type_mismatch=.. assign_function=.. decl=..` | 同上 |
| 兼容 | 原有 `sem-error:行:列 码 消息` 与 `symbols=.. sem_errors=..` 不变 | 同上 |

## 2. 实测

```powershell
code_cli.exe check samples\functions_bad.cpp knowledge\cpp.kdb
sem-error:... arity ...
sem-error:... undeclared g
symbols=... sem_errors=2
sem_stats duplicate=0 undeclared=1 arity=1 type_mismatch=0 assign_function=0 decl=0

code_cli.exe check samples\lvalue_bad.cpp knowledge\cpp.kdb
sem_stats duplicate=0 undeclared=1 arity=0 type_mismatch=0 assign_function=1 decl=0

code_cli.exe check samples\py_undeclared.py knowledge\py.kdb
sem_stats duplicate=0 undeclared=1 arity=0 type_mismatch=0 assign_function=0 decl=0
```

## 3. 测试（321 项中 sem_stats 相关 4 项）

- `functions_bad`：`arity=1`、`undeclared=1`
- `lvalue_bad`：`assign_function=1`
- `py_undeclared`：`undeclared=1`

## 4. 限制 / 下一步（P49）

- 只统计已知诊断码（其余码仍会出现在 `sem-error:` 行但不出现在固定字段）。
- C-like 与 Python 模式共用同一计数表；Python 模式暂不产生类型类诊断。
- P49：低频维护：全量门禁复核 + 截止检查；如无漂移保持现状；到 2026-12-02 18:00 汇总结束。
