# 02 Tree CLI 命令面与持久化树存储

> 能力覆盖矩阵见 [05-coverage-matrix.md](05-coverage-matrix.md)，总审计见 [06-audit-report.md](06-audit-report.md)。

> 对应 Round 11–12：`Ctree` 命令对象（`src/tree/tree.cpp`）、动作表 `src/tree/tree_action.h/.i`、
> 验证入口 `ai/tree-class/validation/{cli_main.cpp,cli_smoke.py,actions_check.py}`。
> 设计/API 总览见 [01-tree-algorithm-library.md](01-tree-algorithm-library.md)，KB 见 `ai/kb/47-tree-algorithm-library.md`。

## 1. 结构

- `Ctree` 既是通用森林容器（`list`/`owned_nodes`/`new_root`/`new_child`/迭代遍历等，见 01 文档），
  也是 `tree` 包的唯一命令对象：实现 `deal_cmd` / `do_action` / `set_action_parameter`，
  使用 `tree_action[]` 动作表与 `TREE_ACTION_COUNT`、`TREE_*_HELP` 宏。
- 动作表：**33 个 BITn action / 35 个命令词 + 全零锚点行**（`tree_action.h` 枚举、`tree_action.i` 表）。
  `help` 同时注册 `help`、`-h`、`--help` 三个词；G8 新增 `get-payload`/`set-payload`/`clear-payload`/
  `find-payload` 四个 payload 命令。
- CLI 每次调用使用局部 `Ctree_db`：`--file <db>` 指定数据库文件；动作开始前载入（文件不存在视为空库，
  存在但损坏/不可读则报错且不改写），变更动作成功后自动保存；`export`/`import` 与
  `to-codec`/`from-codec` 提供文件/格式互操作。
- 独立验证入口：`ai/tree-class/validation/cli_main.cpp` 调用 `Ctree::deal_cmd` 并映射
  `main_return_value`（成功 0，失败 1；无参数 2）。仓库完整 `Ciwant` 主程序尚未注册该命令（见 §7）。

## 2. 构建与用法

```bash
g++ -std=gnu++11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter \
    -DLINUX_OS=1 -DWINDOWS_OS=0 -DWHERE_I='((void)0)' \
    -I ai/iwant-class/validation/stub -I /tmp/iwant_tree_incroot -I src/tree \
    -o /tmp/iwant_tree_validation/tree_cli \
    ai/tree-class/validation/cli_main.cpp ai/iwant-class/validation/stub_impl.cpp src/tree/*.cpp
```

```
tree_cli <action> [args] [--file <db>] [--recursive]
```

- `--file <path>` / `-f <path>`：数据库文件；每次调用独立进程，文件持久化保证跨命令状态。
- `--recursive` / `-r`：仅 `remove` 使用，删除整棵子树；无该参数时只能删叶子。
- 未知选项（`--xxx`）报错；位置参数顺序见命令表；负数值（如 `-5`）作为位置参数传给 `add-root` 等。
- 成功输出：数值/ ids / `ok` / `nodes=<n> roots=<r>` / `get` 字段行；失败输出 `error: ...` 并以 1 退出。
- 标签可为空字符串、含空格/换行/任意字节；`get` 与 `dump` 以十六进制输出标签（空标签为 `-`），
  避免控制字符破坏文本输出；`save`/`load` 的文件格式保持字节精确。
- payload 命令的 `text` 是 `tree_payload_codec` 的无空白 token（如 `42`、`6162`、`2:9`、`312c32`）；
  内置示例自定义类型 `custom.point`（`to_text` 为 `x,y`，token 是 `x,y` 的十六进制，如 `312c32` = `1,2`）。
  其余 custom tag 需通过 C++ `tree_payload_registry` 使用（CLI 仅注册 `point`）。

## 3. 命令表

| 命令 | 参数 | 输出 | 说明 |
| --- | --- | --- | --- |
| `help` / `-h` / `--help` | — | 动作列表 + 用法 | 打印全部动作与 `--file`/`--recursive` 说明 |
| `init` | — | `ok` | 清空数据库；有 `--file` 时写入空 `tree-db/1` |
| `add-root` | `<value> [label] [type] [property]` | 新 id | 添加根；type/property 为 32 位有符号整数，默认 0 |
| `add-child` | `<parent> <value> [label] [type] [property]` | 新 id | 父必须存在；子追加到父 children 末尾 |
| `get` | `<id>` | `id=<id> parent=<p> value=<v> type=<t> property=<p> label=<hex>` | 标签 hex（空为 `-`） |
| `get-payload` | `<id>` | `id=<id> tag=<tag> text=<token>` | 打印节点 payload 的 codec tag/text；none 为 `none -`；不可序列化负载报错 |
| `update` | `<id> <value> [label] [type] [property]` | `ok` | 替换 value/label/type/property；省略即空/0 |
| `set-value` | `<id> <value>` | `ok` | 仅改 value（维护值索引） |
| `set-label` | `<id> <label>` | `ok` | 仅改 label（维护标签索引） |
| `set-payload` | `<id> <tag> <text>` | `ok` | 解码 token 并设置 payload（保留旧 value/label/type/property）；内置 `custom.point` |
| `clear-payload` | `<id>` | `ok` | 清空 payload（置 none）；旧字段不变 |
| `move` | `<id> <new_parent>` | `ok` | `new_parent=0` 变根；拒绝自环/后代/未知；同父为无操作保序 |
| `remove` | `<id> [--recursive]` | `ok` | 非叶无 `--recursive` 失败；未知 id 失败 |
| `roots` | — | 空格分隔 ids | 根顺序 |
| `children` | `<id>` | 空格分隔 ids | 子顺序；叶输出空行；未知 id 失败 |
| `parent` | `<id>` | 父 id | 根为 0；未知失败 |
| `path` | `<id>` | 空格分隔 ids | 根→节点；未知失败 |
| `depth` | `<id>` | 整数 | 根=0；未知失败 |
| `subtree` | `<id>` | 空格分隔 ids | 先序子树；未知失败 |
| `find-label` | `<label>` | 空格分隔 ids | 按 id 升序；可为空标签 |
| `find-value` | `<value>` | 空格分隔 ids | 按 id 升序；负值可用 |
| `find-payload` | `<tag> <text>` | 空格分隔 ids | 解码 token 后按 payload 规范相等查找（如 int/uint 数值等价）；id 升序；`none -` 查无负载节点 |
| `count` | — | `nodes=<n> roots=<r>` | 节点/根数量 |
| `validate` | — | `ok` 或 `error: ...` | 存储不变量检查 |
| `dump` | — | `tree-db/1` 或 `tree-db/2` 文本 | 无 payload 输出 v1（字节不变）；含 payload 自动输出 v2（9 列） |
| `export` | `<path>` | `ok` | 原子写：无 payload 写 `tree-db/1`，含 payload 自动写 `tree-db/2`（临时文件+fsync+rename） |
| `import` | `<path>` | `ok` | 自动识别 `tree-db/1`/`tree-db/2` 并原子替换当前库（v2 custom 经内置 registry）；有 `--file` 则写回 |
| `to-codec` | `<path>` | `ok` | 无 payload 写 `tree-codec/1`（字节不变）；含 payload 自动写 `tree-codec/2`（保留 payload/旧字段） |
| `from-codec` | `<path>` | `ok` | 自动识别 `tree-codec/1`/`tree-codec/2` 重建当前库（id 先根后子重分配；custom 经内置 registry） |
| `lca` | `<a> <b>` | 节点 id | 通过 `Ctree_lca` 求同一棵树内 LCA；跨树/未知失败；只读 |
| `distance` | `<a> <b>` | 边数 | 通过 `Ctree_lca` 求边距离；跨树/未知失败；只读 |
| `path-stats` | `<a> <b>` | `sum=<s> min=<m> max=<x>` | 通过 `Ctree_hld` 对节点 `value` 做路径聚合；跨树/未知失败；只读 |
| `demo` | — | 5 行演示摘要 | 自包含确定性演示（全部结构/算法/存储），不读写 `--file` |

## 4. 可运行演示（golden transcript）

- 一键运行：`sh doc/tree/demo/run_demo.sh`（未设置 `TREE_CLI` 时自动构建 `tree_cli`；设置
  `TREE_CLI=/path/to/tree_cli` 可复用已有二进制；构建信息走 stderr，临时目录退出即清理）。
- 完整输出（**189 行、88 条命令**）保存为 `doc/tree/demo/expected_output.txt`，必须与演示 stdout
  **逐字节一致**；`python3 ai/tree-class/validation/demo_check.py` 构建 CLI、运行演示、比对 golden，
  并校验本节命令表/节选与 `ai/tree-class/tree_matrix.json` 一致（命令数取自 `demo_commands=88`）。
- 演示覆盖：`init` → 建 3 根 + 4 子（含类型/属性/空标签）→ 查询（`get/roots/children/path/subtree/
  depth/parent/find-label/find-value/count/validate`）→ 算法动作（`lca/distance/path-stats`）→
  预期失败（成环 `move`、非叶 `remove`、未知 `get`）→ 移动/更新/设值/设标签/递归删除 → `dump` →
  `export/import` → `to-codec/from-codec` → **G17 payload 往返**（`pay.db`：i64/custom.point/udata.int
  `set/get/find-payload`、u64/i64 数值等价、clear→`none -`、未知 custom/未知 id 错误、`dump` 输出
  `tree-db/2`、`export`/`import` 与 `to-codec`/`from-codec` 后 payload 保真）→ 内置 `demo`。
- payload CLI 端到端流程说明亦见 [07-generic-payload.md](07-generic-payload.md) §6.2；C++ 侧通用负载与
  codec v2/DB v2 可运行示例见 §6.1（`examples_check.py`，`TREE_EXAMPLE pass=28`）。
- 节选（均取自 golden，完整内容见 `expected_output.txt`）：

```text
$ tree_cli count --file tree.db
nodes=7 roots=3
$ tree_cli lca 6 7 --file tree.db
4
$ tree_cli path-stats 6 5 --file tree.db
sum=160 min=10 max=60
$ tree_cli dump --file tree.db
tree-db/1
count 3
node 1 0 10 0 0 726f6f74206f6e65
node 2 0 20 0 0 726f6f742074776f
node 3 0 30 3 -4 -
$ tree_cli set-payload 1 i64 42 --file pay.db
ok
$ tree_cli get-payload 2 --file pay.db
id=2 tag=custom.point text=312c32
$ tree_cli get-payload 3 --file pay.db
id=3 tag=udata.int text=2:9
$ tree_cli find-payload i64 42 --file pay.db
1
$ tree_cli dump --file pay.db
tree-db/2
count 3
node 1 0 1 0 0 726f6f74 i64 42
node 2 1 2 0 0 6368696c64 custom.point 312c32
node 3 1 3 0 0 756368696c64 udata.int 2:9
$ tree_cli export pay.db.bin --file pay.db
ok
$ tree_cli to-codec pay.tree --file pay.db
ok
$ tree_cli demo
demo: ordered trees ok (bst avl rb btree bplus treap splay)
demo: containers ok (heap trie segment fenwick union-find leftist skew)
demo: algorithms ok (lca=1 distance=4 hld_sum=21 lct_sum=21)
demo: storage ok (db=2 codec=2)
demo=ok checks=23
tree demo: PASS commands=88
```

说明：上面第一段 `dump` 是删除 4 子树后的 3 根状态（`tree-db/1`）；`count` 行取自删除前的 7 节点状态，
因此两段来自不同步骤（golden 中顺序严格为：先 `count nodes=7`，后 `dump count 3`）；第二段 `dump` 来自
`pay.db`（3 节点均带 payload，自动 `tree-db/2`，9 列）。golden 中 payload 段顺序为：set/get/find 三类
payload → u64/i64 数值等价 → clear/none → 错误路径 → count/validate → dump → export/import → to/from-codec。
`demo` 不读写 `--file`。

## 5. 算法动作与 demo

- `lca` / `distance`：把 `Ctree_db` 按根/子顺序转成临时 `Ctree`，逐棵树构建 `Ctree_lca`；
  两个节点必须落在同一根树中，否则输出 `error: nodes are not in the same tree`。
  同一节点 `lca a a` 返回自身、`distance` 返回 0。`lca` 返回 DB id（通过 id↔节点映射回查）。
- `path-stats`：逐棵树构建 `Ctree_hld`，以 DB 节点的 `value` 为权值，输出路径（含两端）的
  `sum/min/max`；支持负值；反向 `a b` 与 `b a` 结果相同。只读，不修改 DB。
- 示例（DB 值即 id 的树：1 根，2/3 子，4/5 为 2 的子，6 为 3 的子，7 为 5 的子）：

```text
$ tree_cli lca 4 6 --file algo.db
1
$ tree_cli distance 4 6 --file algo.db
4
$ tree_cli lca 5 7 --file algo.db
5
$ tree_cli distance 5 7 --file algo.db
1
$ tree_cli path-stats 4 7 --file algo.db
sum=18 min=2 max=7
$ tree_cli path-stats 2 6 --file algo.db
sum=12 min=1 max=6
$ tree_cli lca 4 8 --file algo.db      # 8 是另一棵根
error: nodes are not in the same tree
```

- `demo`（无 `--file`，忽略参数）：

```text
$ tree_cli demo
demo: ordered trees ok (bst avl rb btree bplus treap splay)
demo: containers ok (heap trie segment fenwick union-find leftist skew)
demo: algorithms ok (lca=1 distance=4 hld_sum=21 lct_sum=21)
demo: storage ok (db=2 codec=2)
demo=ok checks=23
```

`demo` 依次验证：BST/AVL/RB/B-tree/B+ tree/Treap/Splay 的插入/查询/删除/有序遍历/`validate`；
堆/前缀树/线段树/Fenwick/并查集/左偏堆/斜堆（含合并）；`Ctree_lca`、`Ctree_hld`、`Ctree_lct`；`Ctree_db` 序列化往返与
`Ctree_codec` 编解码往返。任何一项失败会打印 `FAIL` 与 `demo=FAIL checks=N` 并返回 1。

## 6. 持久化与格式互操作

- `tree-db/1`：见 [01-tree-algorithm-library.md](01-tree-algorithm-library.md) §4/`Ctree_db`；先序 `node id parent value type property label_hex`，`count` 精确；`export` 原子写（同目录临时文件 + `fsync` + `rename`），`import`/`load` 解析失败保留当前内存库；`--file` 自动保存也走同一原子路径。
- `tree-codec/1`：见 `Ctree_codec`；`to-codec` 将 DB 森林转为 `Ctree`（保持根/子顺序、value、label、type、property）后编码；`from-codec` 解码 `Ctree` 再转为 DB（id 按先序重新分配；`next_id = max_id + 1`）。`to-codec` 的写出使用检查过的直接写文件（非原子），失败会删除半成品并报错。
- `get`/`dump` 中的 label hex 与 `tree-db/1` 一致；空标签为 `-`。

### 6.1 Payload 命令与自动 v2（G8）

- 存储侧：`Ctree_db` 节点持有 `tree_payload`（见 07 文档）；CLI 的 `set-payload`/`clear-payload` 只改
  payload，不改旧 `value/label/type/property`（`get` 仍显示旧字段；payload 单独用 `get-payload`）。
  `update/set-value/set-label` 按 DB 语义保留 payload。
- 自动格式：`dump`/`export` 在库内存在非 none payload 时切到 v2（`tree-db/2`），无 payload 保持 v1 字节
  不变；`import`/`--file` 加载经 `deserialize_auto`（v2 custom 用内置 `point` registry）；`to-codec` 同理
  在 v1/v2 间选择，`from-codec` 用 `decode_auto`。v2 转换保留旧 `value/type/property/label`（payload 节点
  也保留旧 value，通过 `set_value` 恢复）；DB→Ctree→DB 会按 CLI 既有规则重排 id（先根后子）。
- 示例（`pay.db` 中 node 1 旧值 10）：

```text
$ tree_cli set-payload 1 i64 42 --file pay.db
ok
$ tree_cli get-payload 1 --file pay.db
id=1 tag=i64 text=42
$ tree_cli find-payload i64 42 --file pay.db
1
$ tree_cli set-payload 2 custom.point 312c32 --file pay.db
ok
$ tree_cli get-payload 2 --file pay.db
id=2 tag=custom.point text=312c32
$ tree_cli to-codec pay.tree --file pay.db      # 写出 tree-codec/2
ok
$ tree_cli dump --file pay.db                   # 自动 tree-db/2
tree-db/2
count 2
...
```

- 限制：CLI 内置 registry 只有 `point`；其它 custom tag 的 DB/codec 文件在 CLI 中会报 unknown custom
  payload tag（C++ API 可传自定义 registry）。`get-payload` 对指针/对象/wstring 等运行时负载报
  “payload is not serializable”。`to-codec` 仍为非原子直写（既有行为）。

## 7. 验证与边界

```bash
python3 ai/tree-class/validation/actions_check.py   # actions_check=ok actions=33 words=35 errors=0
python3 ai/tree-class/validation/cli_smoke.py       # TREE_CLI pass=393 fail=0
python3 ai/tree-class/validation/smoke.py           # TREE_ALGO pass=68077 fail=0; real_headers=ok files=29
python3 ai/tree-class/validation/fuzz.py            # TREE_FUZZ normal pass=28260 fail=0; asan pass=7644 fail=0
python3 ai/tree-class/validation/bench.py           # TREE_BENCH pass=219 fail=0 n=50000 total_ms≈2650
python3 ai/tree-class/validation/hardening_check.py # hardening_check=ok files=29 warnings=0 m32=skipped win_branch=ok source_audit=ok
python3 ai/tree-class/validation/demo_check.py      # tree_demo=ok commands=88 lines=189 words=35 docs=ok errors=0
```

- `actions_check.py`：BITn 唯一/范围、命令词唯一、HELP 宏、表/枚举一致（每个 enum action 有表行且
  `do_action` 引用）、锚点唯一且位于数组末尾、`TREE_ACTION_COUNT` 存在。
- `cli_smoke.py`：临时目录黑盒调用 `tree_cli`，覆盖 393 检查：动作表/帮助、空库、建树、字段/类型/
  属性、标签十六进制与空/换行标签、索引（label/value，更新/删除后同步）、移动/成环拒绝、叶/递归删除、
  `--file` 自动持久化、`-f`/`-r` 别名、`export`/`import`、`to-codec`/`from-codec`、`lca`/`distance`/
  `path-stats`（含负值/跨树/未知/缺参）、`demo` 精确输出、缺失文件=空库且不创建、损坏文件报错不改写、
  `LLONG_MAX`/`INT_MIN`/`INT_MAX` 边界与溢出拒绝、未知选项/动作/多余参数；G8 payload 命令
  `get/set/clear/find-payload`（i64/u64/string/custom.point/udata.int、数值等价、none、未知 id/坏 token/
  未知 custom）、旧字段与 payload 互不影响、dump/export/import/to-codec/from-codec 自动 v2 与 id 重排、
  未知 custom 文件失败保留目标、清空全部 payload 后 dump 回 v1。
- 限制：未在完整 `Ciwant` 主程序注册命令（当前独立 `cli_main.cpp` 调用 `Ctree::deal_cmd`）；
  Windows 文件分支仅语法检查未实跑；`to-codec` 非原子写；`to-codec`/`from-codec` 转换深链依赖
  `Ctree::new_child`（Round 16 后建链不再 O(n²)，实际 O(n log n)，见 01 文档）；`--file` 缺失在只读动作上产生空库而非错误
  （与“缺失文件=空库”一致）。

## 8. 扩展新动作

1. 在 `tree_action.h` 的 `TreeAtcion` 增加新的 `1ull << N` 位（保持唯一、连续），在 `TreeAtcionClass`
   选择或新增分类，并添加 `TREE_<X>_HELP` 宏。
2. 在 `tree_action.i` 增加行（`{ (int)TreeAtcionClass::..., (ACTION_T)TreeAtcion::..., EatcionRelation::equal, nullptr, (char *)"word", (char *)TREE_..._HELP }`），保持锚点行在最后。
3. 在 `Ctree::do_action` 增加分支（需要 DB 的读写动作复用 `--file` 载入/保存；只读动作不要保存），
   在 `Ctree::set_action_parameter` 处理新参数。
4. 更新 `ai/tree-class/validation/actions_check.py`（自动读取表/枚举，通常无需改）与 `cli_smoke.py`
   用例，跑 `actions_check.py`、`cli_smoke.py`、`smoke.py`；更新本文档、`doc/tree/01` 与 KB 47。
