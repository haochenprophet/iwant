# 68 P71：tree 子串查询 + 代码树节点路径/统计

> 前置：P70 tree_find/入库（`67-p70-tree-find.md`）。本轮由子智能体并行实现（tree-worker + db-worker），
> Lead 集成验证。验证：编译 0 warning；`smoke.ps1` **392/392 PASS**。

## 1. code class：tree_find 子串匹配

`tree_find <source_file> <knowledge.kdb> <kind> [name]`：

| 场景 | 行为 | 汇总行 |
| --- | --- | --- |
| name 为空 | kind 精确查找 | `tree_find=ok matches=N mode=exact kind=…` |
| name 精确命中 | 精确匹配 | `… mode=exact …` |
| name 精确未命中 | 回退子串匹配（`items[i].name.find(name)`） | `… mode=contains …` |
| 仍无命中 | 退出 1 | `tree_find=none mode=…` |

实测：

```
tree_find ... Function add   → matches=1 mode=exact    (path=Module module/Class Demo/Function add)
tree_find ... Function ad    → matches=1 mode=contains
tree_find ... Function zzz   → tree_find=none          (exit 1)
```

新增 `Ccode_tree::find_contains(kind,name,out)`：kind 精确、name 子串，返回命中数。

## 2. code database：path 列 + tree_stats 视图

| 项 | 内容 |
| --- | --- |
| 表 | `code_tree_node` 新增 `path VARCHAR(1024) NOT NULL DEFAULT ''`（type 之后）；文件内附 ALTER 迁移注释 |
| 导入 | `tree_import.py` INSERT/UPDATE 写入 `path`（取 JSON `path`，缺省 `''`，SQL 转义） |
| 视图 | `tree_stats`：每文件 `nodes/classes/functions/variables/parameters` 汇总（8 类容器 kind 计入 classes） |
| 校验 | `tree_stats_check.py`：静态校验 SQL path 列/视图/UPATE 与 import 写入 → `tree_stats_check=ok view=tree_stats path_column=1 import_path=1` |

查询示例：

```sql
SELECT * FROM tree_stats ORDER BY functions DESC;
SELECT path,line FROM code_tree_node WHERE kind='Function' AND name LIKE 'add%';
```

## 3. 测试（392 项中本轮新增 2 项）

- `tree find contains`：`ad` → `matches=1 mode=contains`（精确 `add` 仍 exact）
- `tree stats check ok`：tree_stats_check 退出 0
- 既有 390 项全绿（含 tree find exact/none、import 行数=节点数）

## 4. 并行执行说明（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| tree-worker | tree_find 子串 + mode | `src/code/code_tree.h/.cpp`、`src/code/code.cpp` |
| db-worker | path 列/视图/校验工具 | `code_v3_code_tree.sql`、`tree_import.py`、`tree_stats_check.py` |
| Lead | smoke 门禁、编译、回归、文档、commit/push | `smoke.ps1`、文档、状态、git |

两路写域不重叠，Lead 统一构建避免并发编译冲突。

## 5. 限制（如实）

- contains 为大小写敏感子串；`none` 行在 name 非空时显示 `mode=contains`（表示已尝试回退）。
- SQL 视图为 MySQL 8 写法，本机无实例未建库实测（需实测确认）；仅静态校验。
- tree_stats 仅统计已导入的 `code_tree_node` 行。

## 6. 下一轮建议（P72）

### code class
1. `tree_find` 增加 `--json` 输出与 `--max N` 限制；kind 支持多值；
2. **tree→opt 联动**：按 Function 节点行范围做局部优化（opt 增加 node/line 过滤参数）；
3. JS 箭头函数、Go `var/const` 行、Python 装饰器/async 增强；`--profile` CLI 参数。

### code database
1. `code_tree_node` 查询 CLI（`tree_query`）或 SQL 模板工具；`tree_stats` 写入 `package_profile`；
2. 包级类/函数统计列（`package_profile` 增加 tree_functions/tree_classes）；
3. `capability.json` 增 `tree-languages`（8 语言支持矩阵）。

**P72 建议**：先做 `tree_stats` → `package_profile` 联动 + `tree_find --json`（易验证），
再评估 tree→opt 局部优化（需 parser 行号范围与优化器节点定位配合）。

## 7. 版本

- commit：`Add tree substring search and node path`
- tag：`code-package-p71`
