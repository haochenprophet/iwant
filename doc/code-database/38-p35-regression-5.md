# 38 P35：第五轮全量回归与多语言阶段总结

> 时间：2026-11-30 15:00（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P34 完成 Python 全链路后，确认 C-like + Python 双形态基线无回归。
> 结论：**全部通过；code 280/280，file 60/12/39 不变。**

## 1. 证据表（P29 vs P35）

| 门禁 | P29 | P35 | 变化 |
| --- | --- | --- | --- |
| file 编译 / smoke / security / bat | ok / 60 / 12 / 39 | ok / 60 / 12 / 39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| 生成表变体 | build_gen ok | build_gen ok | 无 |
| code smoke | 252/252 | **280/280** | +28（P30–P34） |
| coding demo | 18/18 | 18/18 | 无 |
| 静态检查 3 项 | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（keywords=18） | 无 |
| doc links | ok | `doc_links=ok files=42 links=46` | 文档增加 |
| action_diff | 16/16/16 | 16/16/16 | 无 |
| capability | — | `total=17 supported=15 partial=0 planned=2` | 新增 |

## 2. 双语言能力矩阵（P35）

| 形态 | supported 构造 | planned/限制 |
| --- | --- | --- |
| C-like（cpp.kdb） | 声明/表达式/if-else/while/for/do-while/break-continue/函数/调用/数组/下标/左值赋值/return | switch/for-range/指针/结构体/类 |
| Python（py.kdb） | def+参数/调用/if/elif/else/while/for-in/return/赋值/表达式/pass；词法/解析/check/gen py/verify py | 行内 suite、多行括号表达式、try/class/lambda/装饰器/f-string |
| 知识格式 | `.kdb` / JSON / SQL 三格式互通 | MySQL 实连待环境 |
| 自举 | B1 词→类、B3 动作表、B4 生成表变体 | 默认动作表仍手写 |

## 3. 测试增长曲线（P0–P35）

```
22 → 35 → 45 → 66 → 75 → 90 → 103 → 112 → 127 → 128
   → 150 → 158 → 163 → 177 → 182 → 194 → 209 → 222
   → 238 → 239 → 252 → 254 → 259 → 271 → 280
```

## 4. 交付物（新增部分）

| 类别 | 内容 |
| --- | --- |
| Python 链路 | 缩进词法（indent/dedent/newline）+ 解析器（def/if/elif/while/for-in）+ 语义（符号/内置/arity）+ gen py + verify py |
| 质量门禁 | `doc_links_check.py`、`capability_check.py`（能力矩阵可校验） |
| 文档 | `34`–`37`（设计、词法、解析、语义/生成）；README 索引 42 文件 |
| 约束 | AGENTS §5：281? → 实际 **280/280**（build/build_gen/smoke/单测） |

## 5. 已知限制（P35 基线）

| 限制 | 说明 |
| --- | --- |
| Python 子集 | 行内 suite、多行括号表达式、类/异常/lambda/装饰器/f-string 未支持；无类型检查 |
| C-like 子集 | 无 switch/for-range/指针/结构体/类；break/continue 无循环上下文检查 |
| do-while | Python 翻译中 continue 语义与 C++ 不完全等价 |
| 作用域 | 无局部作用域/遮蔽 |
| MySQL | 离线 SQL 文本；真实实例未执行 |
| 自举 | 默认动作表仍手写 |

## 6. 版本

- commit：`Add fifth full regression and multilingual summary`
- tag：`code-package-p35`
- 远端：推送 ≤3 次；失败保留本地并下轮补推

## 7. 后续（收尾维护）

- P36：技能卡/开发者手册最终校订（280、双语言、门禁清单）
- P37：交付清单归档（README 一页总览 + 版本/标签表）
- 每轮仍执行门禁并提交；到 2026-12-02 18:00 汇总结束。
