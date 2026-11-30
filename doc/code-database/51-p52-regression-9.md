# 51 P52：第九轮全量回归与最终状态快照

> 时间：2026-11-30 15:35（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P51 之后复跑全套门禁，形成维护期状态快照。
> 结论：**全部通过；code 326/326，file 60/12/39 不变。**

## 1. 证据表（P50 vs P52）

| 门禁 | P50 | P52 | 变化 |
| --- | --- | --- | --- |
| file build / smoke / security / bat | ok / 60 / 12 / 39 | ok / 60 / 12 / 39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| build_gen | ok | ok | 无 |
| code smoke | 321/321 | **326/326** | +5（P51 ast_stats） |
| coding demo | 18/18 | 18/18 | 无 |
| 静态检查 3 项 | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（kw 21） | 无 |
| doc links | files=54 | `files=55 links=56` | 文档增加 |
| action_diff / capability | 16/16/16 / 16-0-1 | 16/16/16 / 16-0-1 | 无 |

## 2. 测试增长曲线（P0–P52）

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280
   → 284 → 289 → 303 → 308 → 314 → 317 → 321 → 326
```

## 3. 最终状态快照

| 维度 | 数值 |
| --- | --- |
| code 断言 | **326/326**（C-like + Python 双语言） |
| file 包 | 60/12/39 无回归 |
| 命令 | 17 条（含 gen style、tokenize/scan/check/parse 分类统计、switch、Python 全链路） |
| 知识 | `.kdb` / JSON / SQL 三格式互通 + 一致性工具 |
| 自举 | B1/B3/B4 可行性（默认表仍手写） |
| 能力矩阵 | 16 supported / 1 planned |
| 文档 | `01`–`51` + 开发者手册 + 技能卡 |
| 标签 | `code-package-start`、`p0-p2`、`p3`–`p52`（修复后按轮递增） |
| 质量 | doc links / action_diff / capability / kdb↔SQL 单测 / 九轮回归全绿 |

## 4. 版本

- commit：`Add ninth full regression snapshot`
- tag：`code-package-p52`
- 推送：≤3 次；失败保留本地并下轮补推

## 5. 后续

- 2026-11-30 15:3x，距截止约 51 小时：继续低频维护（审计 + 补推 + 文档一致性）。
- 到 2026-12-02 18:00：汇总 P0–P52 全部成果并结束目标。
