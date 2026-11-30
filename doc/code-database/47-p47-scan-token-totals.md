# 47 P47：`scan` 词法分类汇总

> 前置：P46 技能卡校订（`SKILL.md` 更新）。低频维护轮小步增强：目录扫描输出按 token 类型汇总。
> 验证：编译 0 warning；`smoke.ps1` **317/317 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 统计字段 | `CcodeScan` 增加 keywords/identifiers/numbers/strings/operators/puncts/comments/token_errors 累计 | `src/code/code_scan.{h,cpp}` |
| 汇总行 | `scan_language=.. scan_files=.. scan_tokens=.. scan_errors=.. scan_keywords=.. scan_identifiers=.. scan_numbers=.. scan_strings=.. scan_operators=.. scan_puncts=.. scan_comments=.. scan_token_errors=.. list=..` | 同上 |
| 兼容 | 原有字段与清单行保持不变（新增字段追加） | 同上 |

## 2. 实测

```powershell
code_cli.exe scan <dir-with-3-cpp-files> cpp
scan_language=cpp scan_files=3 scan_tokens=... scan_lines=... scan_bytes=... scan_errors=1
scan_keywords=... scan_identifiers=... scan_numbers=... scan_strings=... scan_operators=...
scan_puncts=... scan_comments=... scan_token_errors=0 list=
```

## 3. 测试（317 项中 scan 统计相关 3 项）

- 3 文件目录：`scan_keywords>=1`、`scan_identifiers>=1`、`scan_numbers>=1`
- 既有 scan 断言（文件数/错误数/清单/空目录/缺失目录/未知语言）继续通过

## 4. 限制 / 下一步（P48）

- 汇总为全目录累计，不按文件/语言细分；Python 的 indent/dedent/newline 未计入分类字段。
- P48：低频维护：doc links/capability/action_diff 审计 + 截止检查；如无漂移则保持现状；
  到 2026-12-02 18:00 汇总全部轮次并结束目标。
