# 43 P41：第六轮全量回归与维护期总结

> 时间：2026-11-30 15:13（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P35 之后新增 P36–P40（文档/行内 suite/多行括号/switch），复跑全套门禁。
> 结论：**全部通过；code 303/303，file 60/12/39 不变。**

## 1. 证据表（P35 vs P41）

| 门禁 | P35 | P41 | 变化 |
| --- | --- | --- | --- |
| file build / smoke / security / bat | ok / 60 / 12 / 39 | ok / 60 / 12 / 39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| build_gen | ok | ok | 无 |
| code smoke | 280/280 | **303/303** | +23 |
| coding demo | 18/18 | 18/18 | 无 |
| 静态检查 3 项 | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7（kw 18） | 7/7（kw 21） | 词表增加 |
| doc links | files=42 | `files=47 links=53` | 文档增加 |
| action_diff | 16/16/16 | 16/16/16 | 无 |
| capability | 15/0/2 | **16/0/1**（switch 升级） | +1 supported |

## 2. 维护期新增（P36–P40）

| 阶段 | 内容 | 断言增量 |
| --- | --- | ---: |
| P36 | 技能卡/手册校订（P0–P35、双语言、门禁） | +0 |
| P37 | 交付归档 + 最终验收（双语言 280） | +0 |
| P38 | Python 行内 suite（`if x: stmt`） | +4 |
| P39 | Python 多行括号 + 尾逗号 + 未闭合诊断 | +5 |
| P40 | C-like `switch/case/default`（C++ 生成、Python 明确拒绝） | +14 |

## 3. 双语言能力（P41）

| 形态 | supported | planned |
| --- | --- | --- |
| C-like | 16 条：声明/表达式/if/while/for/do-while/switch/break-continue/函数/调用/数组/下标/左值赋值/return | for-range、指针/结构体/类 |
| Python | def/if/elif/else/while/for-in/return/赋值/表达式/pass、行内 suite、多行括号；check/gen py/verify py | 类/异常/lambda/装饰器/f-string |

## 4. 测试增长曲线（P0–P41）

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280
   → 284 → 289 → 303
```

## 5. 限制（维护期保留）

| 限制 | 说明 |
| --- | --- |
| MySQL | 无实例：离线 SQL 生成/解析/往返；未真实执行 |
| C-like | 无 for-range/指针/结构体/类；break/continue 无上下文检查；switch 无 fallthrough 分析 |
| Python | 无类/异常/lambda/装饰器/f-string；无类型检查/作用域 |
| 跨语言 | switch 与 Python 目标明确拒绝；Python 源仅允许 py 目标 |
| 自举 | B1/B3/B4 可行性通过；默认动作表仍手写 |
| POSIX | 进程分支仅编译 |

## 6. 版本

- commit：`Add sixth full regression and maintenance summary`
- tag：`code-package-p41`
- 远端：本轮推送 ≤3 次；P40 推送仍待网络恢复，恢复后 `git push origin master --tags`

## 7. 后续

- P42：截止时间检查 + 最终收尾（若未到 2026-12-02 18:00，继续小步维护；到点汇总结束）。
