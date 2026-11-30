# 67 P70：tree 查询子命令 + 代码树入库

> 前置：P69 语言画像数据化（`66-p69-lang-profile.md`）。本轮完善 code_tree 的可查询与可入库能力。
> 验证：编译 0 warning；`smoke.ps1` **390/390 PASS**。

## 1. code class：`tree_find` 子命令

```
tree_find <source_file> <knowledge.kdb> <kind> [name]
```

- 复用 `Ccode_tree::find(kind,name)` + 新增 `path_of(index)`（根→节点路径，`Module/Class/Function` 形式）
- 命中：打印每个匹配的 `index/path/line/type` + `tree_find=ok matches=N`，退出 0
- 未命中：`tree_find=none kind=… name=…`，退出 **1**（可脚本判断）
- 动作：`tree_find = BIT19`（动作表 19 条，含 tree）

实测：

```
code_cli.exe tree_find samples\tree_sample.cpp knowledge\cpp.kdb Function add
tree_match index=4 path=Module module/Class Demo/Function add line=5 type=int
tree_find=ok matches=1 kind=Function name=add

code_cli.exe tree_find ... Function zzz
tree_find=none kind=Function name=zzz          (exit 1)
```

## 2. tree JSON 增强

- 顶层新增 `"schema":"code_tree/1"`
- 每个节点新增 `"path"` 字段（如 `Module module/Class Demo/Function add`）
- 既有字段（index/kind/name/type/value/line/col/depth/parent/kids）不变，向后兼容

## 3. code database：`code_tree_node` 入库

| 层 | 内容 |
| --- | --- |
| 表 | `code_v3_code_tree.sql`：`code_tree_node`（file/node_index/parent_index/kind/name/type/line/col/depth，唯一键 file+node_index，kind+name 索引） |
| 工具 | `tree_import.py`：校验 `schema=code_tree/1` → 生成幂等 `INSERT ... ON DUPLICATE KEY UPDATE`；SQL 转义单引号/反斜杠 |
| 实测 | C++ 样例：`tree_import=ok nodes=9`，SQL 9 行，含 `'Function','add'`、`'Class','Demo'` |

查询示例：

```sql
SELECT kind,name,path FROM (SELECT n.*, n.file AS path FROM code_tree_node n) x LIMIT 5;
SELECT kind,COUNT(*) FROM code_tree_node GROUP BY kind;
SELECT file,node_index,name,line FROM code_tree_node WHERE kind='Function' AND name='add';
```

## 4. 测试（390 项中本轮新增 7 项）

- `tree find function`（命中 1 个）、`tree find path`（`Class Demo/Function add`）
- `tree find missing`（退出非 0 + `tree_find=none`）
- JSON `schema`/`path` 校验（python `json.load`）
- `tree_import` 退出 0、SQL 行数 == JSON 节点数（9）、SQL 含 Function/Class 内容

## 5. 限制（如实）

- find 仅精确匹配 kind/name，不支持通配/类型过滤/范围；path 根节点含 `Module module` 前缀。
- import 仅接受 `code_tree/1`；SQL 仅离线生成，未连 MySQL 执行。
- `code_tree_node` 暂无 path 列（可后续从 parent 链计算或加列）。

## 6. 下一轮建议（P71）

### code class
1. `tree_find` 增强：支持 `--kind`/`--name` 模糊（子串）、可选 `--max N`、输出 JSON；
2. `tree` 与 `opt` 联动：按 Function 节点范围做局部优化（`opt` 增加 node 过滤）；
3. JS 箭头函数、Go `var/const`、Python 装饰器解析增强；`--profile` CLI 参数。

### code database
1. `code_tree_node` 增加 `path` 列 + 导入时写入；新增统计视图（每文件函数/变量数）；
2. tree 与 `package_profile` 联动：包级函数/类统计列；
3. `code_tree_node` → `lang_profile` 语言覆盖矩阵（capability 的 tree-languages 项）。

**P71 建议**：先实现 `code_tree_node.path` 列 + tree 统计视图 + `tree_find` 子串匹配（易验证），
再评估 tree→opt 局部优化联动。

## 7. 版本

- commit：`Add tree find command and node import`
- tag：`code-package-p70`
