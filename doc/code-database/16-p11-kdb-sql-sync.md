# 16 P11：离线知识同步（.kdb ↔ SQL）

> 前置：P10 动作表自举（`15-p10-actiongen.md`）。本轮完成 P11：无 MySQL 也能把 `.kdb` 与 `code_v2.sql`
> 表结构互转、校验，为将来 `CcodeStore` 接库铺路。
> 验证：Python 单测 **7/7 OK**；`smoke.ps1` **128/128 PASS**（新增 1 项同步测试门禁）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `kdb2sql` | `.kdb` → `language/language_version/token_type/token/operator` 的 INSERT（`ON DUPLICATE KEY UPDATE`，可重复执行） | `ai/code-package/tools/kdb_sql_sync.py` |
| `sql2kdb` | 解析本工具生成的 SQL → `.kdb` | 同上 |
| `check` | kdb→sql→kdb 往返一致（语言/版本/关键字集合/运算符优先级） | 同上 |
| 单测 | 7 项：往返、SQL 形状、BOM/CRLF、缺 version、空文件、SQL→kdb、CLI exit | `ai/code-package/tools/test_kdb_sql_sync.py` |
| 门禁 | smoke 内运行单测，失败即整体失败 | `ai/code-package/validation/smoke.ps1` |

## 2. 实测

```powershell
python ai\code-package\tools\kdb_sql_sync.py check ai\code-package\validation\knowledge\cpp.kdb
kdb_sql_roundtrip=ok language=cpp version=cpp17 keywords=14 operators=14

python ai\code-package\tools\kdb_sql_sync.py kdb2sql ...\cpp.kdb --out cpp.sql
kdb2sql=ok out=cpp.sql lines=34

python ai\code-package\tools\kdb_sql_sync.py sql2kdb cpp.sql --out back.kdb
sql2kdb=ok out=back.kdb keywords=14 operators=14

python ai\code-package\tools\test_kdb_sql_sync.py
Ran 7 tests ... OK
```

生成的 SQL 形态（节选）：

```sql
INSERT INTO `language` (`code`,`name`) VALUES ('cpp','C++') ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);
INSERT INTO `language_version` (`language_id`,`version`) SELECT `id`,'cpp17' FROM `language` WHERE `code`='cpp' ...;
SET @lv := (SELECT `id` FROM `language_version` WHERE `version`='cpp17' AND `language_id`=(...));
INSERT INTO `token` (...) VALUES (@lv,'int',(SELECT `id` FROM `token_type` WHERE `name`='keyword'),NULL,100,1,1) ...;
INSERT INTO `operator` (...) VALUES (@lv,'+',2,12,'left','infix',1) ...;
```

## 3. 设计决定

1. **离线优先**：本机无 MySQL 客户端，用"SQL 文本生成/解析"验证映射正确性；SQL 可在任意 MySQL 8 执行。
2. **幂等 SQL**：全部 `ON DUPLICATE KEY UPDATE`，可重复导入；用 `GET_LOCK/RELEASE_LOCK` 防并发写。
3. **确定性输出**：关键字/运算符排序，便于哈希比对与 diff。
4. **UTF-8 BOM 兼容**：`encoding="utf-8-sig"` + 解析容错；单测覆盖 BOM/CRLF。
5. **范围明确**：`sql2kdb` 只解析本工具生成的形态；外部 dump 解析属后续工作。

## 4. 限制 / 下一步（P12）

- 未连接真实 MySQL 执行（无实例），只保证 SQL 文本合法形态与往返一致。
- 词表仅 14 关键字/14 运算符示例；全量词表需从标准导入（工具已可批量转换）。
- P12：**全量回归 + 发布总结**：
  - file 包：build 0 warning、smoke 60/60、security 12/12、bat 39/39；
  - code 包：build 0 warning、smoke 128/128；
  - coding-mastery demo 18/18；
  - 文档 `17-final-regression.md`（证据表）+ 版本 tag `code-package-p11`（本轮已打）/ 阶段 tag；
  - 之后继续 P13（解析器扩展：函数/调用/数组）。
