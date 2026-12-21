# 03 通用树类库：`src/tree` 设计、API、验证与边界

> 状态（2026-12-22）：**已实现并验证**。基线 commit `f04597da` 的 `src/tree` 是 8 文件 310 行（`git show HEAD:src/tree/*` 实测；旧 KB 摘要记 318 行，口径差异见 `02-tree-code-inventory.md`）的旧桩；
> 当前实现（本轮 tree-upgrade）为 13 个 `.cpp` + 12 个 `.h` + `Makefile` 的通用树类库（`wc -l src/tree/*` 约 1.12 万行，2026-12-22 快照；与本文同批提交）。
> 验证：`python3 ai/tree-class/validation/smoke.py` → **TREE pass=476 fail=0**、
> `real_headers=ok files=13`；`python3 ai/tree-class/tools/tree_languages_check.py --check` →
> `profiles=23 keyword_languages=22 kdb_bytes=15056`。
> 理论/图片解读见 [01-tree-theory.md](01-tree-theory.md)，全仓树代码清单见 [02-tree-code-inventory.md](02-tree-code-inventory.md)，
> 知识库/技能卡见 `ai/kb/47-tree-knowledge.md`、`ai/skills/iwant-tree/SKILL.md`。

## 1. 目标与落地对照

| 用户目标 | 落地 |
| --- | --- |
| 任何事物可建 tree：source/file/code/power/clock/reset/knowledge/object/time | `Ctree` 通用模型 + 9 类 builder：`Ctree_file_builder`、`Ctree_code_builder`、`Ctree_knowledge_builder`、`Ctree_domain_builder`（power/clock/reset/voltage/generic）、`Ctree_object_builder`、`Ctree_time_builder`、`CtreeSpec`、`Ctree_db` |
| 结合四维空间/时间/Object：世界=运动中的无数 Object 与 ObjectTree | `tree_node` 的 `x/y/z`、`start_time/at_time/end_time`、`object/object_uuid`；`Ctree_object_builder` 快照 `Object::family`/`l_relation`；`Ctree_time_builder`（`Ctimeline`/`TimePoint`、WorldTree 多快照）；`Ctree::snapshot_at` 时间切片 |
| 任何语言源代码构建 code tree，方便未来解释器 | `Ctree_code_builder`：23 个数据驱动 profile（22 关键字语言 + SQL）+ generic 回退；保留完整 token 流、源码 span、节点 role、语句/表达式树；验证内含表达式求值演示 |
| 输出 tree 技能与知识库 | `doc/tree/01`、`02`、`03`、`README.md`；`ai/kb/47-tree-knowledge.md`；`ai/skills/iwant-tree/SKILL.md` |
| 不破坏既有 code/VCS/keyword 树 | `Ccode_tree`（`code_tree/1`）、`Ccode_vcs_tree`、`Ckeyword_tree` **未修改**；新库通过 `to_legacy_json()/from_json()` 兼容旧格式 |

## 2. 文件结构

```
src/tree/
  tree_spec.h/.cpp        通用 options、CtreeSpec/SpecNode、CtreeToken、Diagnostic、文本 spec 解析/校验
  tree_node.h/.cpp        tree_node（旧字段兼容 + 通用字段）、Ctree_node
  tree_func.h/.cpp        Ctree_func 访问器（旧 API 保留）
  tree.h/.cpp             Ctree 核心：构建/所有权/遍历/查询/校验/4D 快照/复制/JSON/legacy/文本/DOT
  tree_build.cpp          Ctree::build_* 便捷方法（委托各 builder）
  tree_code_profile.h/.cpp 语言 profile 结构 + 数据加载 + 关键字 sidecar
  tree_code_lexer.h/.cpp   profile 驱动 tokenizer（注释/字符串/前缀/缩进/诊断/span）
  tree_code.h/.cpp         Ctree_code_builder：多族语法结构树 + 表达式树 + API
  tree_file.h/.cpp         file tree / source tree（POSIX/Win32 遍历、安全限制）
  tree_knowledge.h/.cpp    knowledge tree（spec / outline / paths）
  tree_domain.h/.cpp       power/clock/reset/voltage/generic domain tree（属性校验）
  tree_object.h/.cpp       object tree（Object family/relations/4D）+ time tree（timeline/world）
  tree_db.h/.cpp           tree_db：内存树库 + `tree_db/1` 文件持久化
  Makefile                 历史包构建入口（新 `.cpp` 由 `*.cpp` 自动纳入；真实工程以 VS 同步为准）
ai/tree-class/
  knowledge/tree_languages.kdb   23 语言 profile（data-first；生成器见 tools）
  tools/tree_languages_check.py  `--write` 生成 / `--check` 校验（23 profiles / 22 关键字语言）
  validation/harness_main.cpp    476 断言行为验证
  validation/build.py, smoke.py  编译 + 运行 + 真实头 `-fsyntax-only`
  validation/samples/*           24 份多语言样本（23 profile + unknown）
  validation/stub/...            最小 Object/time 验证桩（仅验证用）
```

`#include "tree/tree.h"` 是伞形入口：包含 `Ctree` 与全部 builder；`all_h_include.h` 已包含 `tree/tree.h`，因此新头文件无需再逐条改伞形清单。

## 3. 核心模型

### 3.1 `tree_node`（兼容旧字段）

旧字段原样保留：`node_id`、`type`、`property`、`data`（`Udata`）、`sub_node`（`std::list<void*>`）、`get_id()`、`add_sub_node()`、`operator+=`、`traversal()`、全局 `total_node_id`。

新增字段：

| 字段 | 含义 |
| --- | --- |
| `kind` / `name` / `value` / `type_name` | 节点类别、名称、值/签名/原文、声明类型/关键字 |
| `role` | 相对父节点的角色：`root`、`declaration`、`method`、`condition`、`body`、`param`、`member`、`arg`、`target`、`value`、`branch`、`clause`、`family`、`relation`、`snapshot`、`time_point`、`object`、`domain` 等 |
| `attrs` | 任意 `string→string` 属性（modifiers/bases/operator/pattern/object data/文件元数据/领域数值…） |
| `parent`、`sub_node` | 单亲有序树；`add_sub_node` 拒绝自环/祖先环；`detach/remove_child/children/child(i)` |
| `line/col/end_line/end_col/offset/length` | 1 起始行列 + 源码字节区间 |
| `token_begin/token_end` | `Ctree::tokens` 中的闭区间索引（无则 -1） |
| `uuid`、`object_uuid`、`object` | 节点身份与 Object 引用（`object` 非拥有） |
| `x/y/z`、`start_time/at_time/end_time` | 四维时空载荷（3 空间 + 时间区间） |

### 3.2 `Ctree`（森林 + 强类型能力）

- **构建/所有权**：`create_root(kind,name,value)`、`create_node(parent,...)`、`adopt(node,parent)` 创建的节点由 `owned_nodes` 管理、析构时释放；旧 `add()`/`operator+=` 仍保持调用方所有权（栈节点测试 `TREE_TEST` 不崩溃）。`remove_node(node,destroy)`、`remove_root`、`unlink_root(node)`。
- **遍历**：`preorder()`、`postorder()`、`breadth_first()`、`walk(Ctree_func*, order)`、旧 `traversal(Ctree*, Ctree_func*)`（返回真实访问数；旧版恒 0 已修）。遍历均带 `seen` 集合防脏数据成环；`height()/node_count()/leaf_count()`。
- **查询**：`find(kind,name)`、`find_all`、`find_contains`、`find_attr`、`find_by_id`、`find_by_uuid`、`node_at_path("Root r/Class A/Function f")`、`path_of`、`source_slice(node)`、`token_text(begin,end)`。
- **结构/复制**：`clone`、`clone_node`、`merge`、`sort_children`、拷贝构造/赋值（深拷贝）、`validate(&err)`（父指针一致、根无父、无自环/祖先环、重复引用）。
- **4D**：`snapshot_at(t, out)` 过滤活跃节点；`start_time==0 && end_time==0` 视为恒在；不活跃但含活跃后代的祖先保留并标 `snapshot_container=1`；`out.attrs["snapshot_time"]`。
- **序列化**：
  - `to_json(pretty, include_source, include_tokens)` → `tree/1`：树元数据 + `roots` 嵌套节点 + 可选 `source`/`tokens`/`diagnostics`；节点含 `id/kind/name/value/type/role/uuid/line/col/end_line/end_col/offset/length/token_begin/token_end/object_uuid/x/y/z/start_time/at_time/end_time/attrs/children`。
  - `from_json`：同时接受 `tree/1` 与旧 `code_tree/1`（扁平 `nodes[parent,kids]`）；错误返回 -1 并填 `err`。
  - `to_legacy_json()`：输出 `code_tree/1`，供旧 `tree_import.py`/SQL/查询工具消费（索引 O(n log n)）。
  - `save_json/load_json`、`to_text()`、`to_dot()`、`print()`。
- **返回码约定**：新 API 一律 `0` 成功、`<0` 失败；数量通过 `node_count()`/`out.attrs` 获取。旧 `traversal()`/`walk()` 保留计数返回以兼容旧语义。

### 3.3 `CtreeSpec` 与文本 spec

```text
tree <kind> <name>
attr <key>=<value>
node <id> [parent=<id|name>] [kind=<kind>] [name=<label>] [value=<text>]
     [x=.. y=.. z=..] [start=unix at=unix end=unix] [key=value ...]
```

`ctree_spec_parse_text` / `ctree_spec_validate` 校验重复 id、缺失 parent、自身 parent、**按 id 或 name 引用**的环。
知识树、域树、object/time 快照都可用同一 spec 驱动；`tree_languages.kdb` 之外的“问题结构”不必写 C++。

## 4. 各 Builder

| Builder | 入口 | 产物/要点 |
| --- | --- | --- |
| File | `Ctree_file_builder::build_file_tree(out,path,opt)`；`Ctree::build_file_tree` | `FileTree`；目录/文件/符号链接；`ext/size/mtime/mode/rel_path`；目录优先、字节序稳定；符号链接不跟随（除 `follow_symlinks`）；`max_depth=128`；隐藏目录默认包含 |
| Source | `build_source_tree`；`Ctree::build_source_tree` | `SourceTree`；只保留 profile 识别的源代码 + 常见文档/数据扩展名；忽略 `.git/.svn/node_modules/build/dist/x64/...` 与空目录；文件带 `language`；`source_files` 计数 |
| Code | `Ctree_code_builder::build/build_text/build_tokens`；`Ctree::build_code_tree/build_code_text` | `CodeTree`；23 profile + generic；见 §5 |
| Knowledge | `Ctree_knowledge_builder::build/build_from_outline/build_from_paths`；`Ctree::build_knowledge_tree/build_from_outline/build_from_paths` | `KnowledgeTree`；spec；outline（Markdown 标题、`-/*/+` 列表、`1.` 列表、`[Kind]`、`label: value`）；`a/b/c=value` 路径合并 |
| Domain | `Ctree_domain_builder::build/build_power_tree/build_clock_tree/build_reset_tree/build_voltage_tree/build_from_spec` | `PowerTree/ClockTree/ResetTree/VoltageTree/DomainTree`；节点默认 `PowerDomain/ClockDomain/...`；角色 `domain/child`；数值属性（`voltage_mv/current_ma/frequency_hz/period_ns/phase_deg/duty_pct/polarity/sequence/nominal_mv/min_mv/max_mv` 等）非法时写 `warning/invalid-attribute` 诊断但不失败 |
| Object | `Ctree_object_builder::build(out,Object*,opt)`；`Ctree::build_object_tree` | `ObjectTree`；根节点即根 Object；沿 `family`（保序、`family_index`）；循环/共享子→`ObjectRef`；`include_relations` 时 `l_relation`→`Relation` 叶节点（target uuid/name/type）；节点带完整 4D 字段与 object 元数据；`max_depth/max_nodes` |
| Time/World | `Ctree_time_builder::build_timeline/build_world`；`Ctree::build_timeline_tree/build_world_tree` | `TimeTree`：按 `timer` 稳定排序的 `TimePoint`，含 status/scale/clock/对象引用；`WorldTree`：`Snapshot` 子节点克隆各时刻对象树，记录时间范围 |
| DB | `Ctree_db`：`put/get/has/remove/ids/count/save/load` | 内存 map + `tree_db/1` 文件；每条含 id/kind/name/version/updated_at/tree_json；`put` 自增 version；`get` 重建完整 `Ctree`（含 source/tokens/diagnostics） |

便捷调用示例：

```cpp
Ctree t;
t.build_file_tree("src/tree");                                  // FileTree
t.build_source_tree("src/tree");                                // SourceTree
t.build_code_tree("src/tree/tree.cpp");                         // CodeTree (cpp)
t.build_code_text("x = 1 + 2 * 3", "py");                       // CodeTree (py)
t.build_from_paths({"ai/kb/47-tree=Tree KB", "ai/kb/48=..."});  // KnowledgeTree
t.build_power_tree(power_spec);                                 // PowerTree
t.build_object_tree(root_object);                               // ObjectTree（4D 快照）
t.build_timeline_tree(&timeline);                               // TimeTree
t.build_world_tree({&snap1, &snap2}, {1000, 2000});             // WorldTree
Ctree slice; t.snapshot_at(1500, slice);                        // 时间切片
```

## 5. 任意语言 Code Tree

### 5.1 数据驱动 profile

- 数据文件：`ai/tree-class/knowledge/tree_languages.kdb`，由 `ai/tree-class/tools/tree_languages_check.py --write` 生成，`--check` 校验（当前 23 语言：`c cpp java php py js ts cs go rs objc swift kotlin ruby perl lua sh scala dart r matlab groovy sql`）。
- 每个 profile 含：`family`（`brace/indent/end/shell/objc/statement`）、扩展名/别名、语句结束方式、注释风格（slash/star/hash/dash/percent/ruby_begin）、字符串风格（double/single/backtick/triple/lua_long/objc_at）、`prefix`（`@/$/#` 合并）、`annotation`、class/function/control/import/modifier/type/literal 词表、`blockpair`（如 `class=end`、`if=fi`、`@interface=@end`、`repeat=until`、`properties=end`）与 `branch` 词表。
- 同时可选加载 `ai/interpret/knowledge/<code>.kdb` 的 `keyword` 行作为 token 关键字补充（`IWANT_TREE_KEYWORDS` 可覆盖）；缺失时仍可用 profile 内核心词表。
- **data-first 边界**：C++ 仅保留 tokenizer/结构启发式与通用 `generic_profile`；语言词表/块配对/扩展名在数据文件。缺失 profile 数据时 builder 退化到 generic，并给 `profile-data-missing` / `unknown-language` 诊断。

### 5.2 语言族与节点

| 族 | 语言 | 结构规则 |
| --- | --- | --- |
| `brace` | C/C++/Java/C#/JS/TS/PHP/Go/Rust/Swift/Kotlin/Scala/Dart/Groovy/R/Perl | `{}` 作用域；类/函数/控制/导入/变量/表达式；C 系 `;` 与 ASI/换行边界；R 的 `name <- function`、箭头 lambda 等特例 |
| `objc` | Objective-C | `@interface/@implementation/@protocol … @end`；`-/+ (type)selector:(type)arg` 方法、属性、C 函数/预处理 |
| `indent` | Python | tokenizer 发 `indent/dedent/newline`；多行括号内隐式续行；装饰器、docstring、类/函数/分支/单行 suite、match/case |
| `end` | Ruby/Lua/MATLAB | 关键字块（`def/if/for/while/case/begin/do/repeat/function/classdef/properties…` + `end/until`）；分支 `elsif/else/when/rescue/ensure/case/otherwise`；Ruby `do |x|`、MATLAB `properties/methods`、Lua `repeat…until` |
| `shell` | sh/bash/zsh | `if/fi`、`for/done`、`case/esac`、`function name {`、`name() {`、`{ }`、`;;` case 项、赋值/命令/导入/重定向原文 |
| `statement` | SQL | `;` 拆分语句；`Select/Insert/Update/Delete/Create/Alter/Drop/With/...`；顶层 `Clause`（SELECT/FROM/WHERE/ORDER/LIMIT/JOIN/...）；`CREATE TABLE` 的 `Column` |
| `generic` | 任何未知语言 | **只** token/Statement/Block/Sequence/Identifier/Literal 等具体结构；**不猜** Class/Function/Variable/Import；`attrs.profile=generic`、`unknown_language=1`、`diagnostics` 含 `unknown-language` warning |

主要节点 kind：`Module`、`Class/Struct/Interface/Trait/Protocol/Enum/Namespace/Module/Impl/Object/Extension/Actor/Record/Mixin/ClassDef/Implementation`、`Function/Method`、`Constructor/Destructor`、`Parameter`、`Variable`、`Import`、`Annotation`、`Docstring`、`Comment`、`Preprocessor`、`If/Else/Elif/For/While/Do/Switch/Case/Default/Try/Catch/Finally/With/Match/When/Return/Throw/Break/Continue/Pass/Assert/Yield/...`、`Block`、`Statement`、`Label`、`Clause`、`Column`、`CaseItem`，以及表达式节点 `Assign/Binary/Unary/Postfix/Call/Member/Index/Paren/Ternary/Array/Map/Property/Sequence/Raw/Literal/Identifier/Unknown`。

### 5.3 表达式树与解释器就绪

- 语句/声明中的表达式用 Pratt 解析器构树，`attrs.operator` 保留运算符；赋值目标/值、二元左右、调用 callee/args、成员 object/member、三元 condition/then/else 等以 `role` 标注；无法完整解析的尾部保留为 `Raw` 子节点（不丢 token）。
- `Ctree::tokens` 保存完整 token 流（kind/text/line/col/offset/length），`source_text` 保存源码，节点用 `token_begin/token_end` 与字节 span 定位；`source_slice()` 可还原节点原文。
- 验证脚本内实现了只依赖 `Ctree` 的微型表达式求值器：对 `cpp/py/js/ruby/lua/java` 的 `x = 1 + 2 * 3` 从 code tree 的 `Variable`→表达式子树求出 `7`（含括号优先级 `(1+2)*3 = 9`），证明树足以驱动解释器。
- **未来解释器路径**：① 直接按节点 `kind/role/children` 遍历执行（语句/控制/函数/类）；② 用 `Ctree::tokens` 与已有 `CcodeLexer` 预处理（`#if`、PHP 替代语法）对接；③ 已有 `CcodeParser`/`Ckeyword_tree` 保持原样，通过 `Ctree_code_builder::build_from_code_tree_json` 或 `Ctree::from_json` 消费旧 `code_tree/1`；④ 为语言加 profile/专用 builder 即可扩展。
- **未做**：没有把 `Ctree` 直接接到 `Ckeyword_exec`/`CcodeParser` 的全量解释器桥；没有为所有语言实现完整语法/类型/语义（见 §8）。

### 5.4 示例输出（节选）

```text
Tree kind=CodeTree name=sample.py language=py source=.../sample.py
Module sample.py = .../sample.py
  Docstring = """module doc"""
  Import os : import = import os
  Class Greeter : class = class Greeter:
    Constructor __init__ : function = def __init__(self, n: int = 0):
      Parameter self
      Parameter n : int = 0
        Literal 0 : number = 0
      Statement self = self.count = n
        Assign = [operator==]
          Member count [operator=.]
            Identifier self
            Identifier count
          Identifier n
    Function add : function = def add(self, a, b):
      ...
      If if : If = if total > 10:
        Binary > [operator=>]
          Identifier total
        Return return = return total
        Else else [branch=else]
          Return return = return 0
```

## 6. 4D / Object / World 语义

- 空间：`x/y/z` 来自 `Object::coord`；文件/代码节点无空间坐标默认为 0。
- 时间：`start_time/at_time/end_time` 来自 `Object::Otime` 三槽；代码节点为 0（源码坐标用 line/col/offset）。
- Object：`node->object` 为非拥有指针，`object_uuid`/`object_name`/`action`/`priority`/`count`/`family_count` 写成属性；`Object` 生命周期由调用方管理，树不 delete Object。
- 关系：`l_relation` 成为 `Relation` 叶节点（target uuid/name/type），不递归展开目标，避免图爆炸；`family` 循环/共享子成为 `ObjectRef`（`cycle=1` 或重复出现），保证单亲树可表示 DAG/环。
- 时间树：`Ctimeline` 的 `origin` + `TimePoint*` 按 `timer` 排序；`TimePoint` 状态枚举按真实 `Etime_orientation{zero,start,past,origin,now,future}` 映射；每个 `object_list` 成员生成 `ObjectRef` 节点（4D 字段）。
- 世界树：`WorldTree`→`Snapshot(t=…)`→各时刻对象树克隆；`Ctree::snapshot_at(t)` 提供单树时间切片。二者配合可表达“世界是不断变化运动的无数 Object 和 ObjectTree”的离散快照模型。
- **边界**：没有连续物理引擎、速度/加速度、空间变换传播、时间旅行/版本合并、跨快照对象同一性消解（仅用 uuid 关联）；世界模型是快照集合，不是实时仿真。

## 7. 验证与门禁

```bash
python3 ai/tree-class/validation/smoke.py
# 构建 stub Object/time + 全部 src/tree/*.cpp（-Werror）
# 运行 476 断言：旧 API、核心、Spec、知识/域、文件/源码、Object/4D、time/world、tree_db、
#   表达式求值、23 profile + unknown 样本、span/token 不变量、legacy 桥
# 真实头 -fsyntax-only（shadow 根排除 src/debug，避免 Linux <debug/debug.h> 遮蔽）

python3 ai/tree-class/tools/tree_languages_check.py --check
python3 ai/tree-class/tools/tree_languages_check.py --write   # 改 profile 表后重生成 kdb
python3 ai/tools/portability64_audit.py --check
python3 ai/tools/vs_project_sync.py --check
python3 ai/tools/check_hygiene.py
python3 ai/tools/codebase_survey.py --check
```

当前实测：`TREE pass=476 fail=0`、`real_headers=ok files=13`、`tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056`。
既有 `Ccode_tree`/`Ccode_vcs_tree`/`Ckeyword_tree` 未改，旧 `code_tree/1` 契约与工具兼容；`tocode`/解释器/PowerShell 套件未在本轮重跑。

## 8. 边界与如实清单

1. **启发式而非完整 parser**：code tree 是语言无关结构/表达式树，不保证覆盖全部语法；复杂模板、宏、Rust struct literal/模式匹配、Ruby `{}` block、Shell heredoc/算术展开、C++ direct-init/函数指针等可能降级为 Statement/Block/Raw；诊断不会报错失败，但节点精度有限。
2. **`generic` 不是 C++ fallback**：未知语言只出 token/statement/block 骨架；不会伪装成 C++ 或猜测声明，并写 `unknown-language` 诊断。
3. **profile 数据依赖**：默认从仓库 `ai/tree-class/knowledge/tree_languages.kdb` 查找（`IWANT_TREE_PROFILE`/`IWANT_TREE_HOME`/相对路径）；脱离仓库运行且无数据时退化为 generic 并写 `profile-data-missing`。
4. **Object/time 验证用迷你桩**：真实头已 `-fsyntax-only` 通过；行为测试用 `validation/stub`（不是完整 Object 宇宙），未做 MSVC/Windows 实编，也未链接/运行原 `code`/`keywords` 全量套件。
5. **域树仍是声明式**：`Ctree_domain_builder` 校验/构建 power/clock/reset/voltage 结构，但不替代硬件时序/电气求解；`src/hardware/*_tree.*` 仍是旧空桩（由 `Ctree_domain_builder` 承接其概念，未改硬件包）。
6. **`Ctree_func::runme` 保持旧默认行为**（打印 node_id）；新遍历用 `walk(nullptr)` 或自定义 visitor。
7. **Ccode_tree 旧 JSON 转义**未修改（仍可能漏控制字节）；新 `tree/1` 已补齐 `\u00XX` 转义。
8. **`all_h_include`/旧 Makefile**：Linux 直接用 `-I src` 会遮蔽系统 `<debug/debug.h>`，验证脚本使用 shadow include 根；`src/tree/Makefile` 为历史模板，未做全库链接。
9. **`Ctree::to_json` 递归**未针对恶意深度做栈保护；正常 builder 有 `max_depth`/`max_nodes`，`from_json` 限制 4096 层；`tree_node::print` 已改为迭代 + seen 防环。

## 9. 扩展指南

- **加语言**：在 `ai/tree-class/tools/tree_languages_check.py` 的 `PROFILES` 增一条 `P(...)`（family/扩展/注释/字符串/词表/blockpair），`--write` 生成 kdb，`--check`；复杂语言族（如新块结束模型）在 `tree_code.cpp` 加 family 函数并注册到 `parse_*` 分派。
- **加树类型**：用 `CtreeSpec` + `build_from_spec`/domain builder 即可；若需专用语义，新增 `Ctree_*_builder : Object`，实现 `int build(Ctree&,...)`，在 `Ctree` 增便捷方法并在 `tree_build.cpp` 委托；`tree.h` 伞形 include 新头。
- **加序列化/持久化**：`tree/1` 节点字段可扩展（unknown 字段忽略）；`tree_db` 可存任意 `Ctree`；旧 `code_tree/1` 只作为兼容层，不扩旧 schema。
- **解释器对接**：优先按 `role` 与节点 kind 消费；source span/token 区间供报错回溯；新语言只需 profile + 解释器映射，不必改通用树核心。
