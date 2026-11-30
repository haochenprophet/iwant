# 63 P66：包优化看板（package_profile）

> 前置：P63 包级审计、P65 object 守卫修复。本轮把审计数据入库为看板，并修复 `code` 包唯一审计项。
> 验证：编译 0 warning；`smoke.ps1` **362/362 PASS**。

## 1. 本轮实现

| 层 | 内容 | 文件 |
| --- | --- | --- |
| code database | `package_profile` 表（pkg/files_h/files_cpp/classes/guard_missing/test_missing/ifdef/space_indent/issues/collected_at，唯一键 pkg） | `doc/code-database/code_v3_package_profile.sql` |
| 导入工具 | `package_profile_import.py`：调用 `package_class_audit.py --json` → 幂等 `INSERT ... ON DUPLICATE KEY UPDATE`（包名排序稳定） | `tools/package_profile_import.py` |
| code class 修复 | `src/code/code.cpp:533` 注释块内 4 空格 → Tab；`code` 包审计 issues 1→0 | `src/code/code.cpp` |
| 门禁 | smoke 增 3 项（导入 ok / 行数≥100 / 含 math+code） | `validation/smoke.ps1` |

## 2. 实测

```powershell
python ai\code-package\tools\package_profile_import.py --sql profile.sql
package_profile=ok packages=100 sql=profile.sql
# 生成 100 条 INSERT：
#   ('code',82,82,82,0,0,0,0,0)
#   ('instruction',951,951,951,0,951,0,0,951)
#   ('math',69,67,67,0,1,0,978,979)
```

## 3. 看板查询示例（MySQL）

```sql
-- 优化优先级：issues 降序
SELECT pkg, issues, guard_missing, test_missing, ifdef, space_indent
FROM package_profile ORDER BY issues DESC LIMIT 15;
-- 无审计问题的包
SELECT pkg FROM package_profile WHERE issues = 0 ORDER BY pkg;
-- code 包状态
SELECT * FROM package_profile WHERE pkg = 'code';
```

## 4. 测试（362 项中本轮新增 3 项）

- 导入工具退出 0 且生成 SQL 文件
- SQL 行数 ≥100（实际 100 条包记录）
- SQL 包含 `math` 与 `code`

## 5. 下一轮 code class / code database 优化建议（P67 推荐）

### code class
1. **stub 头集合 + 跨包 `-fsyntax-only`**：为 object/sql 等包补最小 `mysql.h` 等声明，把"可编译验证"
   从 code/file 扩展到更多包（当前 object.cpp 仅预处理验证）。
2. **const 审计**：`CcodeScan/CcodeOptimize` 只读 helper 标 `const`；`CcodeParser::dump` 拆 `dump_ast/dump_stats`。
3. math/instruction 缩进按包分批（每批跑 audit 对比 issues 下降，单包提交）。

### code database
1. `kdb_sql_sync.py` 支持 `opt_rule` 的 kdb↔SQL 往返（P64 有 kdb 导出，补 SQL 解析侧）；
2. `capability.json` 增 `rules` 数组并纳入 `opt_rules_check.py`；
3. `package_profile` 增加历史快照/趋势（同一包多次采集）供优化进度图。

**P67 建议**：**第十一轮全量回归 + 项目阶段总结**（code class/database 优化进度、opt 规则链、
跨包修复、看板数据、已知限制、下一阶段路线），整理最终交付归档；若资源允许补 stub 化跨包编译验证。

## 6. 版本

- commit：`Add package profile table and importer`
- tag：`code-package-p66`
