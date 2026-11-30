# 33 P30：语言能力矩阵（可校验数据）

> 前置：P29 最终交付（`32-p29-final-delivery.md`）。本轮把"支持哪些语言构造"变成可校验数据。
> 验证：`capability=ok total=17 supported=14 partial=1 planned=2`；`smoke.ps1` **254/254 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 能力矩阵 | 17 条构造：status / sample / smoke 标签 / note | `ai/code-package/validation/capability.json` |
| 校验工具 | supported 必须有真实 sample + smoke 中存在断言标签；partial/planned 必须有 note；未知状态报错 | `ai/code-package/tools/capability_check.py` |
| 门禁 | smoke 增加 2 项（ArraySize 断言 + capability 检查）→ 254 | `validation/smoke.ps1` |

## 2. 矩阵内容

| 构造 | 状态 | 样例 |
| --- | --- | --- |
| declaration / expression / if-else / while / return | supported | `sample.cpp` |
| for | supported | `forloop.cpp` |
| do-while | supported | `dowhile.cpp` |
| break-continue | supported | `loop_break.cpp` |
| function-definition / call | supported | `functions.cpp` |
| array / index / lvalue-assign | supported | `lvalue.cpp` |
| python-tokenize | supported | `sample.py` |
| python-parse | **partial**（缩进语法未解析） | `sample.py` |
| switch / pointer-struct-class | planned | — |

## 3. 实测

```powershell
python ai\code-package\tools\capability_check.py
capability=ok total=17 supported=14 partial=1 planned=2
```

- 首次运行发现 `array` 的 smoke 标签缺失（`ArraySize` 未断言）→ 已在 smoke 补断言并复跑通过。
- 矩阵与 SMOKE 脚本交叉验证，避免"文档说支持、测试没覆盖"。

## 4. 维护规则（写进流程）

1. 新增语言构造：先加 sample → 加 smoke 断言 → 更新 `capability.json` → 跑 `capability_check.py`。
2. 状态只升不降；确需降级必须同时改 sample/smoke 并在 note 说明。
3. `supported` 不允许空 sample/空 smoke；`partial`/`planned` 必须有 note，禁止模糊承诺。

## 5. 限制 / 下一步（P31）

- 矩阵只覆盖语法构造，不含语义深度（如类型检查强度）与各构造的跨语言转换质量。
- sample 与 smoke 标签是字符串匹配，重构 smoke 标签名会影响矩阵（已用稳定标签）。
- P31：**Python 缩进语法预研**：写设计文档（indent/dedent token、块栈、`def/if/while/for` 语法映射、
  lexer/parser 改造清单、风险与回滚），不改默认行为；跑既有门禁证明零回归。
