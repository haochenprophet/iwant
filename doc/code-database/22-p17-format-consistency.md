# 22 P17：三格式一致性（kdb ↔ JSON ↔ SQL）

> 前置：P16 JSON store（`21-p16-json-store.md`）。本轮完成 P17：知识库三种格式全链路校验。
> 验证：`smoke.ps1` **182/182 PASS**（新增 5 项 chain 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `format_consistency.py` | 比较两个 `.kdb`：语言/版本/关键字集合/运算符表；不一致打印差异明细 | `ai/code-package/tools/format_consistency.py` |
| 链路 | kdb→JSON（CcodeStore）→kdb→SQL 往返（kdb_sql_sync）→一致性比对 | smoke 内编排 |

## 2. 链路实测

```powershell
code_cli.exe store knowledge\cpp.kdb export-json chain.json
code_cli.exe store chain.json import-json chain.kdb
python format_consistency.py knowledge\cpp.kdb chain.kdb
format_consistency=ok language=cpp version=cpp17 keywords=14 operators=14

python kdb_sql_sync.py check chain.kdb
kdb_sql_roundtrip=ok language=cpp version=cpp17 keywords=14 operators=14
```

负例（去掉一个 keyword）→ `format_consistency=mismatch` + 差异明细，退出 1。

## 3. 测试（182 项中 chain 相关 5 项）

- kdb→JSON 导出、JSON→kdb 导入均成功
- kdb 与 JSON 往返结果一致（format_consistency=ok）
- 导入结果 SQL 往返一致
- 人工破坏（删 keyword）→ 一致性检查失败

## 4. 限制 / 下一步（P18）

- 只比较 language/version/keywords/operators；时间戳/来源路径不比较。
- SQL 侧仍是离线文本往返（未连 MySQL）。
- P18：**第二轮全量回归 + 阶段发布**：
  - 重跑 file 60/12/39 + code 182/182 + demo 18 + 静态检查 + Python 单测；
  - 更新 `17-final-regression.md` 或新增 `23-p18-regression-2.md`；
  - tag `code-package-p18`，确认所有待推送提交与 tag 同步远端。
