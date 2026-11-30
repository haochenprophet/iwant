# 69 P72：tree_find 截断/JSON + package_profile tree 联动

> 前置：P71 树子串/统计（`68-p71-tree-stats.md`）。本轮由子智能体并行实现（tree-worker2 + db-worker2），
> Lead 集成验证。验证：编译 0 warning；`smoke.ps1` **398/398 PASS**。

## 1. code class：tree_find 输出控制

| 环境变量 | 行为 |
| --- | --- |
| `CODE_TREE_FIND_MAX=N` | 命中数超过 N 时只保留前 N 条（`N>0` 生效；`matches` 为截断后数量，`total` 为原始数量） |
| `CODE_TREE_FIND_JSON=path` | 把（截断后）命中写入 JSON：`{"schema":"code_tree_hits/1","hits":[{index,kind,name,type,path,line}]}`；写失败打印 `Error:can not create tree json:<path>` 退出非 0 |

实测（tree_sample.cpp）：

```
CODE_TREE_FIND_MAX=1, tree_find ... Variable
→ tree_find=ok matches=1 mode=exact kind=Variable name= total=3

CODE_TREE_FIND_JSON=%TEMP%\hits.json, tree_find ... Function add
→ tree_find=ok matches=1 mode=exact kind=Function name=add total=1
→ tree_find_json=C:\...\hits.json hits=1   (JSON 校验 schema=code_tree_hits/1)
```

汇总行保持 `matches=… mode=…` 连续（既有断言零回归），`total` 追加末尾。

## 2. code database：package_profile × tree 统计

| 层 | 内容 |
| --- | --- |
| 表 | `package_profile` 新增 `tree_files/tree_classes/tree_functions/tree_variables`（INT UNSIGNED DEFAULT 0，issues 之后）；文件末尾附 MySQL 8 ALTER 迁移注释 |
| 联动工具 | `tree_profile_link.py`：`--json <tree.json[,more]> --package <pkg> --sql out.sql`；校验 `code_tree/1`，统计容器类/Function/Variable，生成幂等 `INSERT ... ON DUPLICATE KEY UPDATE` |
| 校验工具 | `tree_profile_check.py`：SQL 4 列/ALTER + link 脚本列/ON DUPLICATE 静态校验 → `tree_profile_check=ok columns=4 link=1` |

实测：

```
tree_profile_link=ok package=code files=1 classes=1 functions=1 variables=3 sql=...
INSERT INTO `package_profile` (`pkg`,`tree_files`,`tree_classes`,`tree_functions`,`tree_variables`)
VALUES ('code',1,1,1,3) ON DUPLICATE KEY UPDATE ...
```

多 JSON 聚合：cpp+php → `files=2 classes=2 functions=2 variables=5`。

## 3. 测试（398 项中本轮新增 6 项）

- `tree find max`（matches=1 / total=3）
- `tree find json ok` + `tree find json valid`（schema/hits[0].name=add）
- `tree profile link ok` + `tree profile link sql`（`'code'` / tree_functions=1 / tree_variables=3）
- `tree profile check ok`
- 既有 392 项全绿

## 4. 并行执行（子智能体）

| 角色 | 任务 | 范围 |
| --- | --- | --- |
| tree-worker2 | tree_find max/hits JSON | `src/code/code_tree.h/.cpp`、`src/code/code.cpp` |
| db-worker2 | package_profile tree 列 + link/check | `code_v3_package_profile.sql`、`tree_profile_link.py`、`tree_profile_check.py` |
| Lead | smoke 门禁、构建、回归、文档、commit/push | `smoke.ps1`、文档/状态、git |

写域互不重叠；Lead 统一编译与提交。

## 5. 限制（如实）

- 输出控制通过环境变量而非 CLI 参数（避免改动既有路由）；`hits JSON` 只含匹配节点，不含全部节点。
- `tree_files` = 传入 JSON 数（一源文件一 JSON，重复不自动去重）。
- package_profile 的 tree 列来自 tree JSON 聚合，不自动跑 `code tree`；SQL 视图/DDL 未在 MySQL 实例执行（需实测确认）。

## 6. 下一轮建议（P73）

### code class
1. **tree→opt 局部优化**：按 Function 节点 `line` 范围过滤优化（`opt` 增加 node/line 参数）；
2. JS 箭头函数、Go `var/const`、Python 装饰器/async；`--profile` CLI 参数；
3. `tree_find --json` 增加 kind/name 过滤字段与分页（offset）。

### code database
1. `package_profile_import.py` 集成 `tree_profile_link`（审计 + tree 一次入库）；
2. `code_tree_node` 查询 CLI/模板（按 kind/name/path LIKE 查询）；
3. `capability.json` 增 `tree-languages` 支持矩阵（8 语言）；`tree_stats` 历史趋势。

**P73 建议**：先做 `package_profile_import.py` 集成 tree 联动（一次生成审计+树统计 SQL，易验证），
再做 `tree→opt` 行范围局部优化原型（Function 节点 line 过滤 + 优化器节点定位）。

## 7. 版本

- commit：`Add tree find output controls and profile link`
- tag：`code-package-p72`
