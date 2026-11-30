# 49 P50：第八轮全量回归与维护期收尾

> 时间：2026-11-30 15:31（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P47–P49 之后复跑全套门禁，确认维护期无回归。
> 结论：**全部通过；code 321/321，file 60/12/39 不变；远端补推成功。**

## 1. 证据表（P45 vs P50）

| 门禁 | P45 | P50 | 变化 |
| --- | --- | --- | --- |
| file build / smoke / security / bat | ok / 60 / 12 / 39 | ok / 60 / 12 / 39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| build_gen | ok | ok | 无 |
| code smoke | 314/314 | **321/321** | +7 |
| coding demo | 18/18 | 18/18 | 无 |
| 静态检查 3 项 | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（kw 21） | 无 |
| doc links | files=50 | `files=53 links=56` | 文档增加 |
| action_diff | 16/16/16 | 16/16/16 | 无 |
| capability | 16/0/1 | 16/0/1 | 无 |

## 2. 维护期新增（P47–P49）

| 阶段 | 内容 | 断言增量 |
| --- | --- | ---: |
| P47 | `scan` 词法分类汇总（keywords/identifiers/numbers/…） | +3 |
| P48 | `check` 语义诊断计数（`sem_stats`） | +4 |
| P49 | 技能卡/归档更新至 P0–P48、321 | +0 |

## 3. 测试增长曲线（P0–P50）

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280
   → 284 → 289 → 303 → 308 → 314 → 317 → 321
```

## 4. 版本与同步

- commit：`Add eighth full regression summary`
- tag：`code-package-p50`
- 推送：本轮 `git push origin master --tags` 第 3 次成功（此前 P48/P49 待推提交与 tag 已同步）
- 已知限制：同 `46-p45`（MySQL 未实连、C-like/Python 子集、默认动作表手写、POSIX 仅编译）

## 5. 后续

- 2026-11-30 15:3x，距截止约 51 小时：继续低频维护（审计 + 补推 + 文档一致性）。
- 到 2026-12-02 18:00：汇总 P0–P50 全部成果并结束目标。
