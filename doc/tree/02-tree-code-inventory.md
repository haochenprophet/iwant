# 02 全仓 C++ 树代码清单：旧桩、新库、专用树与相邻基础设施

> 状态（2026-12-22 最终快照；00:08 基准行数）：**只读盘点**。基线 commit `f04597da`；本轮 tree-upgrade 已把 `src/tree` 从旧桩替换/扩展为通用树类库（代码与文档同批提交），其余专用树保持原状。
> 行数为 `wc -l` / `git show` 实测，方法数为类定义/头文件中可核对的成员函数统计；行数以复跑为准。
> 配套：理论/图片解读见 [01-tree-theory.md](01-tree-theory.md)，新库 API/用法/边界见 [03-tree-class-library.md](03-tree-class-library.md)；机器验证见 `ai/tree-class/validation/` 与 `ai/tree-class/knowledge/tree_languages.kdb`。

## 0. 一页结论

1. **旧 `src/tree` 不是树，是旧桩**：HEAD `f04597da` 的 8 个文件实测 310 行（`wc -l`），其中 `tree_node::traversal` 只访问自身和直接子节点、恒返回 0；`Ctree`、`Ctree_node`、`Ctree_func`、`Ctree_db` 无所有权/环检测/属性/序列化，`Ctree_db` 甚至没有 `my_size()`。
2. **本轮实现有 13 个 `.cpp` + 12 个头文件 + `Makefile`，00:08 基准快照 11,199 行（00:10 恢复 `TREE_TEST` 后 11,226 行）**：`Ctree` 成为真正可用的森林/有根树容器，保留旧字段和旧调用方式；`tree_node` 保留旧字段并增加 `kind/name/value/role/attrs/parent/span/uuid/x/y/z/time`；新增 9 个 builder 源文件和 8 个新头文件，贯通 4D、文件/源码、23 profile 代码树、知识、域、对象、时间、世界与树库。
3. **仓库里真正“跑起来”的树代码只有三类旧实现和一类新库**：`Ccode_tree`（语言无关启发式代码结构，旧 `code_tree/1` 契约）、`Ccode_vcs_tree`（Git tree/index/worktree）、`Ckeyword_tree`（解释器 AST，绑定 `Ckeyword_node`）、以及当前 `src/tree` 新库。**它们彼此独立，新库没有改写前三者**。
4. **`Ctimetree` 仍是空壳，硬件/领域 `*_tree` 仍是生成桩**：12 个树类（hardware 4 + 领域 8）每类约 50 行、只有生命周期方法；只有 `Cdeploy_tree` 注册了 `REGISTER_OBJECT_CLASS`。新库用 `Ctree_time_builder`/`Ctree_domain_builder` 承接概念，而不是修改这些桩。
5. **兼容性边界已经分开**：旧 `tree_node`/`Ctree`/`Ctree_func`/`Ctree_db`/`operator+=`/`traversal` 等符号保留；旧 `Ctree` 的调用方所有权（栈节点）保留；`Ccode_tree` 的 `code_tree/1` JSON、`tree_import.py`、`code_tree_node` SQL、`Ccode_vcs_tree` 的 Git 格式、`Ckeyword_tree` 的解释器路径均未被新库触碰。
6. **当前边界**：旧 `TREE_TEST` 守卫已于 00:10 在 `tree.cpp` 末尾恢复（harness 的 `test_legacy_nodes` 也保留）；新文件已同步进两个 VS 全量工程（`vs_project_sync=ok projects=3`）；`codebase_survey.py` 已刷新、`check_hygiene` 提交后复跑通过；Windows/MSVC 未实编，`TREE_TEST=1` 未单独编译运行。详见 §6。

---

## 1. 版本口径：HEAD 旧桩 vs 本轮新实现

### 1.1 基线 commit `f04597da` 的旧 `src/tree`（8 文件）

文件清单与 `wc -l`（`git show HEAD:src/tree/<file>`）：

| 文件 | 行数 | 类/结构 | 旧实现要点 |
| --- | ---: | --- | --- |
| `src/tree/tree.h` | 32 | `Ctree : Object`、`tree_list` | 公开 `std::list<tree_node*> list`；只有 `traversal(Ctree*,Ctree_func*)`、`add(tree_node*)`、`operator+=`；无属性/所有权/序列化 |
| `src/tree/tree.cpp` | 59 | `Ctree` | 构造设 `name="Ctree"`、`alias="tree"`；`traversal` 遍历根并累加 `node->traversal(...)`；析构空；旧 `TREE_TEST` 栈上节点 main |
| `src/tree/tree_node.h` | 47 | `tree_node`（**不继承 Object**）、`Ctree_node : Object` | `tree_node` 只有 `node_id/type/property/Udata data/sub_node`；`tree_sub_node = std::list<void*>`；`Ctree_node` 仅按值包一个 `tree_node` |
| `src/tree/tree_node.cpp` | 64 | `tree_node`、`Ctree_node` | 全局 `total_node_id` 自增；`get_id(bool display=true)` 默认打印；`traversal` 只对自身和直接 children 调用 `runme`，不递归，`node_count` 恒为 0 |
| `src/tree/tree_func.h` | 21 | `Ctree_func : Object` | 只有虚函数 `int runme(void*)`，无 visitor 上下文 |
| `src/tree/tree_func.cpp` | 39 | `Ctree_func` | 默认 `runme` 把 `void*` 强转 `tree_node*` 后调用 `get_id()`（打印） |
| `src/tree/tree_db.h` | 18 | `Ctree_db : Object` | 只有 `Ctree_db()/~/my_init()`，**没有 `my_size()`、没有存储** |
| `src/tree/tree_db.cpp` | 30 | `Ctree_db` | 仅设 `name="Ctree_db"`、`alias="tree_db"`；无行为 |

**实测口径说明**：以上 `wc -l` 合计 **310 行**（`tree_db.cpp` 末行无换行，按 `splitlines` 为 311 行）。旧 KB 摘要/任务书摘要曾写“8 文件 318 行”；`doc/tree/03-tree-class-library.md` 已按 310 行修订并注明“旧 KB 摘要 318，口径差异见 02”，`doc/tree/01-tree-theory.md` 也按 310 行。318 与 310 差 8，本文不猜测原因，统一采用 `git show f04597da:src/tree/... | wc -l` 的 310 行实测值；其他仍写 318 的旧文档应以实测为准。

旧桩的实质缺陷（均可在旧 `tree.h/.cpp`、`tree_node.*`、`tree_func.*`、`tree_db.*` 核对）：

- **遍历单层且计数恒 0**：`tree_node::traversal` 只回调 root 和直接 children，不递归；`Ctree::traversal` 把各 `tree_node::traversal` 的返回值相加，结果永远 0；`Ctree_func::runme` 是强转回调，`sub_node` 允许 `void*`，类型不安全。
- **无树拓扑/所有权**：无 `parent`；`add_sub_node` 不拒绝自环/祖先环；无 `detach/remove`；`Ctree` 析构不释放节点；`tree_node` 无析构清理；`node_id` 依赖进程全局计数。
- **无元数据/查询/序列化**：只有 `type/property/Udata`，无 kind/name/attrs/role/span；无线程安全/复制语义；无 JSON/文本/DOT/校验；`Ctree_db` 是名字壳。
- **旧测试覆盖很弱**：旧 `TREE_TEST` 只构造 10 个栈节点（5 根 + 5 子）并调用 `traversal`，不检查返回值/结构；没有公共树验证工程。

### 1.2 本轮新实现（2026-12-22 00:08 基准快照；00:10 恢复 `TREE_TEST`）

`src/tree` 在 00:08 基准快照为 **13 个 `.cpp` + 12 个头文件 + `Makefile` = 11,199 行**（`wc -l`：`.cpp` 10,338、`.h` 840、`Makefile` 21；`tree.cpp` 1357）。00:10 在 `tree.cpp` 恢复 `TREE_TEST` 守卫后，`tree.cpp` 为 1384 行、当前合计 **11,226 行**；行数以复测 `wc -l` 为准。旧 4 个 `.cpp`/4 个头文件被原地重构（`tree.*`、`tree_node.*`、`tree_db.*` 修改，`tree_func.*` 未改），另新增 9 个 `.cpp`、8 个头文件；`tree.h` 变为伞形入口，`tree_build.cpp` 集中 `Ctree::build_*` 便捷入口。

关键变化：

- `Ctree` 现在是**有序森林 + 有根树容器**：保留公开 `list` 和旧 `add`/`operator+=`；新增 `create_root/create_node/adopt`（由 `owned_nodes` 统一释放）、`remove_node/remove_root/unlink_root`、`clone/merge`、拷贝构造/赋值（深拷贝）、`validate`、`snapshot_at`、树级字段 `kind/language/source_path/source_text/attrs/tokens/diagnostics`。
- `tree_node` 保留旧 `node_id/type/property/data/sub_node` 与旧 `operator+=`，新增 `parent`、`kind/name/value/type_name/role/attrs`、完整源码 span、`uuid`、`object/object_uuid`、`x/y/z`、`start_time/at_time/end_time`；`add_sub_node` 拒绝自环/祖先环并自动从旧父节点摘除；遍历改为带 `seen` 的迭代 pre-order。
- 旧 `Ctree::traversal(Ctree*, Ctree_func*)` 与 `tree_node::traversal(tree_node*, Ctree_func*)` 签名保留，现返回真实访问数；`Ctree::walk` 支持 pre/post/BFS；`Ctree_func` 原样保留（默认 `runme` 仍打印 `node_id`）。
- `Ctree` 采用**两套所有权契约**：`create_*`/`adopt` 产生的节点归 `Ctree`（析构释放）；旧 `add`/`operator+=` 仍为调用方所有权（栈节点 legacy 用法安全）。`tree_node` 本身析构仍不删 children，避免栈对象/双删。
- `Ctree_db` 从空壳变为真实内存树库：`put/get/has/remove/ids/count/save/load`，文件格式 `tree_db/1`，`put` 自增 version，`get` 从 JSON 重建完整 `Ctree`（含 source/tokens/diagnostics）。
- 新增 `tree_spec`（通用 options/spec/token/diagnostic）、`tree_code_*`、`tree_file`、`tree_knowledge`、`tree_domain`、`tree_object`、`tree_db`、`tree_build` 等；详见 §4。

**当前边界（实测）**：

- 旧 `TREE_TEST` 守卫已于 00:10 在 `tree.cpp` 末尾恢复（`#ifndef TREE_TEST` / `#if TREE_TEST` 的 5 组栈节点 = 5 根 + 5 子 + `operator+=` + `traversal` 示例），`harness_main.cpp::test_legacy_nodes()` 同时保留。本轮 `smoke.py` 只编译默认 `TREE_TEST=0` 的翻译单元，**未单独启用 `TREE_TEST=1` 的 main**；独立编译/运行仍需单独验收。
- 新库尚未接命令对象/动作表/CLI；`Ctree` 和所有 builder 都没有 `REGISTER_OBJECT_CLASS`；`src/tree` 没有 `*_action.i` 或 `deal_cmd`。当前可运行验证只有 `ai/tree-class/validation/` 的独立 harness。

### 1.3 旧 API 兼容与行为变化

| 符号/契约 | 旧 HEAD | 本轮实现 | 兼容性结论 |
| --- | --- | --- | --- |
| `tree_node` 旧字段 | `node_id,type,property,Udata data,std::list<void*> sub_node` | 原样保留，另加通用字段 | 旧字段访问/赋值继续编译 |
| `tree_node::operator+=` / `add_sub_node` | 无条件 push `void*`，无环检查 | 接受 `tree_node*`/`void*`；拒绝 null/self/祖先环；可重挂父 | 旧写法可编译；环/重复语义更严格 |
| `Ctree::list`、`add`、`operator+=` | `tree_list` 根列表；调用方所有权 | 仍保留；`add` 不接管所有权，栈节点安全 | 旧 `TREE_TEST` 风格代码不崩溃 |
| `Ctree::traversal(Ctree*, Ctree_func*)` | 单层累加，恒 0 | 迭代遍历、`seen` 防环、返回访问数 | 签名兼容；返回语义修正（不再恒 0） |
| `tree_node::traversal(tree_node*, Ctree_func*)` | 单层、恒 0 | 迭代 pre-order、返回访问数 | 签名兼容；行为从 bug 修正为递归遍历 |
| `tree_node::get_id(bool display=true)` | 默认打印 | 保留默认打印 | 兼容；新增遍历建议用 `walk(nullptr)` 或 `Ctree_func` 子类 |
| `Ctree_func::runme(void*)` / `tree_func.*` | 打印 node_id 的默认 visitor | **文件未改** | 兼容；`TREE_FUNC` 行为保持 |
| `Ctree_db` | 空壳，无 `my_size` | 同命名空间/类名，新增 `my_size` 和树库 API | 构造/析构/`my_init` 兼容；功能扩展 |
| `Ctree` 别名/注册 | `alias="tree"`，未注册 | 保留 `alias="tree"`，未注册 | 与 `Ckeyword_tree` 的 `alias="tree"` 仍冲突（历史遗留） |
| `TREE_TEST` 独立 main | 存在（旧 `tree.cpp` 末尾） | 已恢复（00:10；`tree.cpp` 末尾；默认 0） | 源码入口可用；本轮 smoke 未启用该 main；harness legacy test 也保留 |

**结论**：新库对 `src/tree` 的旧 C++ 符号基本保持源码兼容；旧 `TREE_TEST` 守卫已补回，但本轮没有单独用 `-DTREE_TEST=1` 编译/运行该 main，验收仍需补一次。仓库内没有发现除 `src/tree` 自身测试以外的旧 `Ctree`/`tree_node` C++ 调用者（`all_h_include`/VS/旧编码规范仍引用这些文件），因此主要风险是工程同步/独立测试验收，而不是大范围调用方破坏。

---

## 2. 全仓 C++ tree 代码清单

> 除 `src/tree` 新库、VS 工程、AGENTS/KB/README 索引和 `doc/coding-mastery/02` 的过时映射行外，以下树/领域/算法文件未被修改（`git diff --name-only` 可核对）。每项按“文件/类、实质/桩、LOC/方法、角色、API/缺陷、与新库关系”列出；行数为 `wc -l`。

### 2.1 `src/code`：两棵专用代码/版本树

| 文件/类 | 实质/桩 | LOC / 方法（实测） | 角色与 API | 缺陷/边界 | 与当前新库关系 |
| --- | --- | --- | --- | --- | --- |
| `src/code/code_tree.h/.cpp`：`CodeTreeItem`、`CodeLangProfile`、`Ccode_tree : Object` | **实质**（旧契约） | 87+1406 = **1493**；`Ccode_tree` 21 个公开/生命周期方法 + 10 个私有 helper | 旧多语言代码结构索引：`build_file` → `CcodeLexer` → `build_braces`/`build_indent`；`items` 是扁平 `vector<CodeTreeItem>`，根为 `Module module`；`find/find_all/find_contains/path_of/traverse/dump/stats/to_json/to_json_hits/export_json/help`；`CodeLangProfile` 固定 8 组画像（cpp-like/java/python/php/js-ts/go/rust/csharp），支持 `CODE_LANG_PROFILE`/`CODE_KDB` | 启发式 token 遍历而非完整 AST；语言词表硬编码在 `make_profile`；无 parse 错误计数；`json_escape` 只处理少数控制字符；`path_of` 无环保护；扁平索引不是通用树节点；`help` 语言清单遗漏部分 profile；`build_file` 对空指针/扫描失败只做粗粒度判断。旧实现未修，这是有意保持契约 | **未改**。旧 `code tree` / `tree_find` CLI 与 `code_tree/1` JSON、`tree_import.py`、`tree_query.py`、`tree_flow.py`、`code_tree_node` SQL 仍由它服务；新 `Ctree_code_builder` 独立提供更完整的 `tree/1` 树，并通过 `Ctree::from_json`/`to_legacy_json`/`Ctree_code_builder::build_from_code_tree_json` 做双向兼容，**尚未取代旧 CLI** |
| `src/code/code_vcs_tree.h/.cpp`：`code_vcs_tree_entry`、`code_vcs_tree_node`、`Ccode_vcs_tree : Object` + 5 个路径 guard 自由函数 | **实质**（Git 专用） | 101+903 = **1004**；`Ccode_vcs_tree` 18 个成员函数定义 + inline `my_size`；5 个自由函数 | Git tree 对象/索引/工作区层：`code_vcs_tree_node` 以 `files:map` + `dirs:map` 表达嵌套目录树；`code_vcs_tree_entry` 是序列化条目；路径安全 `code_vcs_path_split/is_repo_internal_path/is_safe_worktree_path/is_checkout_skipped_path/filter_tree_files`；`.code/index` 文本 L1 与 binary DIRC 读取、flat↔nested 建树、`write_tree_node` 按 Git `base_name_compare` 排序（`"a.txt" < "a/" < "a0.txt"`），只写 `100644`/`40000`；worktree walk、dirty 检查、原子落盘、`cmd_checkout`/`materialize_files` | 不是通用树 API；mode 只支持普通文件/目录（无可执行位/symlink）；`odb/refs/index/cwd/repo_root/repo_dir` 由 `Ccode_vcs` 注入，裸指针无空检查；工作区/索引/树三态与 Git 强绑定；`cmd_checkout` 的脏检查/合并规则专门化。**不可被新通用树替代** | **未改**。Git 字节格式、路径 guard、checkout 语义由 `ai/code-package/validation/vcs_oracle.ps1` 与 Git 对照锁定；新库未碰它；`Ctree_file_builder` 只做文件系统展示树，不复用 VCS 的序列化/索引逻辑 |
| `src/keywords/keyword_tree.h/.cpp` + `keyword_node.h/.cpp`：`Ckeyword_tree : Object`、`Ckeyword_node : Object` | **实质**（解释器 AST） | 40+178 = **218**（`Ckeyword_tree` 10 个成员函数）；40+52 = **92**（`Ckeyword_node` 6 个） | 解释器流水线：`CcodeLexer` → `CcodeParser` 的 `CodeNode{kind,value,kids,line,col}` → `Ckeyword_tree::build/build_node` 递归生成 `Ckeyword_node`（Object，带 `kind/value/line/col/kids/result/keyword`）→ `bind` 用 `keyword_word`/`make_keyword` 绑定词条对象 → `Ckeyword_exec::exec_tree` 执行；`Ckeywords::run_file` 使用 | 指针所有树（root 递归 delete）；节点只有 parent 隐含/无 parent 字段、无通用属性/边/spans（只有 line/col）；`keyword_word` 对 `FunctionDecl/VarDecl` 找不到类型时回退 `"int"`；无环/深度预算在 `Ckeyword_exec` 层；`Ckeyword_tree` 的 alias 也是 `"tree"`，与 `Ctree` 冲突；`build(CodeNode&,lang)` 重载存在，但 `Ckeywords::run_file` 实际只调 `build(root)` | **未改**。它是解释器路径，**尚未接新 `Ctree`/`Ctree_code_builder`**；新库仅在文档/harness 中验证“表达式子树可被解释器风格遍历求值”，未接入 `Ckeyword_exec`。未来可通过节点 kind/role/children 桥接，而不是替换旧 AST |

**旧契约与消费者（未改，不得破坏）**：

- `Ccode_tree`：`code tree`/`code tree_find` 动作由 `src/code/code.cpp` 分派；JSON 顶层 `schema:"code_tree/1"`，节点字段 `index/kind/name/type/value/path/line/col/depth/parent/kids`，路径格式 `Module module/Class Demo/Function add`；`ai/code-package/tools/tree_import.py` 校验 schema 并生成 `code_tree_node` SQL，`tree_query.py`/`tree_flow.py` 读取同格式，DDL 在 `doc/code-database/code_v3_code_tree.sql`，`ai/code-package/validation/smoke.ps1`/`code_test.ps1` 锁定 stats/path 字符串。新代码树不得改这些旧输出；新库以 `tree/1` + `to_legacy_json()` 隔离。
- `Ccode_vcs_tree`：Git tree 对象只由它写；`vcs_oracle.ps1` 将我们写的 tree/commit 与 `git mktree`/`git commit-tree` 对比，路径 guard 和 checkout 行为不可用通用树“美化”掉。
- `Ckeyword_tree`：`doc/interpret/01-design.md`、`doc/interpret/01-mini-c-subset.md`、`doc/interpret/02-capability-matrix.md`、`src/keywords/keywords.cpp`、`src/keywords/keyword_exec.cpp` 和 `ai/interpret/validation/build.ps1` 是当前解释器验证面；新库未改动这些文件。

### 2.2 `src/time` 与 4D 时间基础

| 文件/类 | 实质/桩 | LOC / 方法（实测） | 角色与 API | 缺陷/边界 | 与当前新库关系 |
| --- | --- | --- | --- | --- | --- |
| `src/time/timetree.h/.cpp`：`Ctimetree : Object` | **纯桩** | 19+31 = **50**；4 个生命周期方法 | 只有 `my_init` 设 `name="Ctimetree"`、`alias="timetree"` 与 `my_size`；无树结构、根、时间点、算法；未注册/未进 `g_code.i` | README 把它描述为“描述宇宙中事物演化与成长的时间树”，但当前无树能力；`ai/kb/00-readme.md`、`ai/kb/22` 已承认空壳；新库的 `Ctree_time_builder` **不调用 `Ctimetree`** | **未改、仍为桩**。时间树概念由 `Ctree_time_builder`（`TimeTree`/`WorldTree`）承接；`Ctimetree` 仍是待填词条/待桥接类。如果以后实现 `Ctimetree`，应作为 `Ctree_time_builder` 的域包装或兼容子类，而不是另起第三套时间节点 |
| `src/time/timeline.h/.cpp`：`Ctimeline : Object` | **部分模型** | 27+45 = **72**；6 个成员函数 | `TimePoint origin`（值成员，默认零方向/秒） + `std::list<TimePoint*> time_point_list`；`add`、`adjust_status`；设计为 timeline 容器 | 只存/清空 raw `TimePoint*`，不拥有/不删除；`adjust_status` 中把 `adjust_status` 返回枚举做强转后丢弃（只靠副作用更新 status）；`origin` 不用于排序/对齐；无 object/time 树结构；与 `Object::Otime`/`obj_track` 没有任何连接；除 `register_hw` 注释外几乎无用户 | **未改**。`Ctree_time_builder::build_timeline` 直接读取 `Ctimeline::origin` 与 `time_point_list`，按 `timer` 排序生成 `TimeTree`；仍不接管 `TimePoint*` 生命周期。`Ctree_time_builder` 是“消费方”，不是修复后的 `Ctimeline` |
| `src/time/timepoint.h/.cpp`：`TimePoint`（非 Object）、`Ctimepoint : Object` | **部分模型** | 94+104 = **198**；`TimePoint` 6 个成员函数 + `Ctimepoint` 4 个 | `TimePoint`：`timer`、`clock_start/clock_end/clock_now`、`status`、`time_scale`、`std::list<void*> object_list`；41 个 `Etime_scale`（从 `clock` 到 `galactic_year`，含 `hou_day/xun_day/solar_terms_day`）和 6 个 `Etime_orientation`（`zero,start,past,origin,now,future`）；`now()`、`adjust_status` 双重载；`Ctimepoint` 是空壳包装 | `clock()` 是 CPU 时间，不适合做跨对象/跨进程 wall time 排序；`adjust_status(TimePoint*)` 对 null 无检查；`object_list` 是 raw `void*`；`TimePoint` 不是 `Object`；header 是 GBK/非 UTF-8（历史编码问题）；与 `Object::Otime` 三槽完全脱节 | **未改**。新 `tree_node` 用 `start_time/at_time/end_time` + `x/y/z` 记录快照；`Ctree_time_builder` 读取 `TimePoint` 的 `timer/status/time_scale/clock_*` 和 `object_list`，用 `status` 0..5 名字映射；`Ctree_object_builder` 读取 `Object::start_time/at_time/end_time/coord` |
| `src/time/timer.h/.cpp`：`Ctimer : Object` | **实质**（libc 包装） | 29+82 = **111**；11 个成员函数 | 构造设 `name/alias`、注册 `ex_func("time", time_cmd)`、初始化 `t/clk`；`func` 及 `t_clock/t_difftime/t_mktime/t_time/t_asctime/t_ctime/t_gmtime/t_localtime/t_strftime` 包装 C time API | 只是 C 时间函数包装，不是树/时间轴；`g_code.i` 中唯一实例化的 time 类；无新库依赖 | **未改**；新库不依赖 `Ctimer`。时间树的“时间值”语义来自 `TimePoint`，不是 `Ctimer` |

**时间枚举映射（设计要点）**：真实 `src/time/timepoint.h` 的 `Etime_orientation` 顺序为 `zero=0, start=1, past=2, origin=3, now=4, future=5`。`src/tree/tree_object.cpp` 的 `timeline_status_name(int)` 按 **0..5 硬编码**映射为 `zero/start/past/origin/now/future`；`Ctree_time_builder` 把它写到 `TimePoint` 节点的 `status` 属性，并把 `time_scale` 保存为数值。若未来调整枚举顺序，必须同步更新 `tree_object.cpp`；验证 stub 的 `TimePoint` 默认 `status=now`，而真实源码默认 `zero`，harness 未断言 `origin_status`，真实链接时该属性需实测确认。

### 2.3 硬件与领域 `*_tree`：12 个生成桩

这些类均由 `batch/*.bat` 的 `code class <name>_tree` 生成，均为 `: public Object`，只有 `ctor/dtor/my_init/my_size`，无字段、无动作、无注册（除 `Cdeploy_tree`）、无树结构；全部在 `src/all/all_h_include.h` 与两个 VS 全量工程中，仅 `Cdeploy_tree` 有 `REGISTER_OBJECT_CLASS`。

| 文件/类 | LOC（实测） | 注册 | 角色/意图（仅名称与规格笔记） | 与新库关系 |
| --- | ---: | --- | --- | --- |
| `src/hardware/clock_tree.h/.cpp`：`Cclock_tree` | 19+31 = 50 | 否 | 时钟源/PLL/分频/门控/时钟域；spec notes 将其映射到时钟频率/超时域 | 保持桩；`Ctree_domain_builder::build_clock_tree` 用 `CtreeSpec` 构造 `ClockTree` 与 `ClockDomain` 等概念节点，不改 hardware 源码 |
| `src/hardware/power_tree.h/.cpp`：`Cpower_tree` | 50 | 否 | 电源轨/稳压器/负载/电源域与 S0–S5/D0–D3 状态；spec notes 映射到 power domain/PME/SLP 时序 | 同上；`Ctree_domain_builder::build_power_tree` 生成 `PowerTree`，只做声明式属性检查 |
| `src/hardware/reset_tree.h/.cpp`：`Creset_tree` | 50 | 否 | 复位源/复位域/目标；spec notes 明确“reset tree = multi-target AND semantics”/时序 | 同上；`Ctree_domain_builder::build_reset_tree` 生成 `ResetTree`，检查 polarity/sequence 等属性，不是复位仿真器 |
| `src/hardware/voltage_tree.h/.cpp`：`Cvoltage_tree` | 50 | 否 | 电压轨/域/阈值（VIL/VIH/VHYS/VOL 等）；spec notes 映射到电压域约束 | 同上；`Ctree_domain_builder::build_voltage_tree` 生成 `VoltageTree`，检查 `nominal/min/max/ripple_mv` 及 `min_mv > max_mv` 警告 |
| `src/car/car_tree.h/.cpp`：`Ccar_tree` | 50 | 否 | 车辆部件/功能层级（概念名） | 保持桩；未接入新 builder |
| `src/home/home_tree.h/.cpp`：`Chome_tree` | 50 | 否 | 家庭/空间/设备层级（概念名） | 同上 |
| `src/deploy/deploy_tree.h/.cpp`：`Cdeploy_tree` | 19+32 = **51** | **是**（`src/deploy/deploy_tree.cpp` 中 `REGISTER_OBJECT_CLASS(Cdeploy_tree)`） | 部署层级（概念名）；唯一可被 `Object::create_by_name`/`load_row` 构造的 tree 名类 | 保持桩；注册存在不等于有行为 |
| `src/materiel/material_tree.h/.cpp`：`Cmaterial_tree` | 50 | 否 | 物资/设备层级（概念名）；包目录是 `materiel`、类名是 `material` | 保持桩；生成器与包名差异是历史命名 |
| `src/ocean/ocean_tree.h/.cpp`：`Cocean_tree` | 50 | 否 | 海洋观测/环境层级（概念名） | 保持桩 |
| `src/satellite/satellite_tree.h/.cpp`：`Csatellite_tree` | 50 | 否 | 卫星子系统/部件层级（概念名） | 保持桩 |
| `src/security/security_tree.h/.cpp`：`Csecurity_tree` | 50 | 否 | 安全子系/资产层级（概念名） | 保持桩 |
| `src/spaceport/spaceport_tree.h/.cpp`：`Cspaceport_tree` | 50 | 否 | 航天港设施/操作层级（概念名） | 保持桩 |

**合计**：12 个类、24 个文件、600 行 + `Cdeploy_tree` 注册多 1 行 = **601 行**；全部只有 4 个生命周期方法。新库用 `Ctree_domain_builder` 承接“把领域数据声明式地构造成树”的职责，**不修改硬件桩**，也不把硬件树冒充为已完成；后续若要实现硬件能力，应让这些类组合/委托新 `Ctree`，再补真实规格数据与状态语义。

### 2.4 Object / relation / organization / 序列化基础设施

| 文件/类或模块 | 实质/桩 | LOC（实测） | 角色与关键字段/API | 缺陷/边界 | 与新库关系 |
| --- | --- | ---: | --- | --- | --- |
| `src/object/object.h/.cpp`：`Object` 及 `Osetting/Ouuid/Otime/Orange/Ocoord/Otimeline/ObjectRelation` | **实质**（内核） | 562+1810 = **2372** | 唯一根 `Object : Osetting`（`Ouuid`+`Otime`+`Orange`）；身份 `id/uuid/name/alias/package/description`；`Otime{start/at/end_time, clocks, tm*}`；`Ocoord{x,y,z}`；`Orange` Udata 范围；`family`/`exist_family`（原始 `void*` 双向登记）；`l_relation`（`ObjectRelation*` 列表）；`Otimeline obj_track`；`action/status/udata`；`my_uuid/my_id/payload/load_row/addMe/relation_source`；`REGISTER_OBJECT_CLASS` | `family` 是插入序 `list<void*>`、无显式树语义、可多父、无环检测、非拥有；`l_relation` 的边对象/关系对象生命周期分散；`Otime` 构造取当前时间且 `tm_*` 指向 `localtime` 静态存储，`set_time` 只改传入 `tm*`、不写字段；`payload()` 只含 coord/time/action；`load_row` 只恢复这些+name/uuid/action；`Otimeline`/`obj_track` 基本未接线；`isMe` 按 name/alias 匹配 | 新 `Ctree_object_builder`/`Ctree_time_builder` 只读这些字段并生成快照（`object` 为非拥有指针、`object_uuid` 为稳定键、4D 字段复制到 `tree_node`）；**不改变 Object 内核，也不把 `family` 当作树存储** |
| `src/object/object_expr.h/.cpp` | **实质**（表达式解析） | 93+402 = **495** | `Cexpr_node/Cexpr_value/Cexpr_parser` 解析 `alias(args)` 嵌套表达式调用，`Object::parse/eval_call_expression` 递归求值 | 是“调用表达式树”，不是对象树/通用树；`Object` 绑定求值 | 未接入新库；新代码树的表达式树可借鉴其递归结构，但用独立 `Ctree` 节点 kind/role 表达 |
| `src/relation/relation.h/.cpp` + `relation_class.h`/`relation_row.h`/`relation_sql.h`/`relation_action.*` | **实质**（关系模型 + 命令） | 60+287+49+68+58+35+23 = **580** | `RelationType{none,time,human,logic,mathematics,code,positional}`；`CodeRelation{tree,depend,caller,member,class_r}`（`tree` 仅枚举值）；`Orelation{type, void* parameter}`；`Object::l_relation` 的边对象；`Crelation` 提供 add/list/find/clear/who/sql 与行/加载 | `Orelation` 无 role/order/attrs；`CodeRelation::tree` 未形成树结构；关系边的所有权分散在 object 与 `Crelation::owned`；`relation_source` 只对 family 子树递归、128 深度上限；不是树/图引擎 | 新 `Ctree_object_builder` 把 `l_relation` 转成 `Relation` 叶节点（目标 uuid/name/type），但不展开目标图；新通用树不依赖 `Crelation` |
| `database/organization.sql`、`database/organization_v2.sql`、`ai/kb/07-data-model.md` | **表结构/文档**（非 C++ 树实现） | `organization` 22 列（实测；旧 KB 摘要写 23）；v2 增 `class_name/action/payload` | 已有 `uuid/node/type/parents/child/firstchild/nextsibling/name/value_type/value_uuid/value.../relationship/result/feedback`；`ai/kb/07` 称其为“组织/知识树”（左孩子右兄弟） | 表与 `Object::family` 列表语义不一致；“parents”单列不能表达多父；`result/feedback` 无 C++ 写入器；`node`/`name` 双命名 | 新库未写此表；`tree/1`/`tree_db/1` 是内存/JSON 形态，未来若需要落库应做 org 适配层，而不是把 `tree/1` 硬塞进单行 |

### 2.5 算法、文件系统树与知识文档

| 文件/模块 | 实质/桩 | LOC（实测） | 角色/API | 边界 | 与新库关系 |
| --- | --- | ---: | --- | --- | --- |
| `src/algorithm/graph.h/.cpp`、`sort.h/.cpp`、`matrix.*` 等 | **实质**（独立算法库） | graph 58+352 = **410**；`algorithm` 总计约 4,413 行 | `Cgraph` 静态 BFS/DFS/Dijkstra/Kahn 拓扑排序/连通分量/无向环/Kruskal MST（调用方传邻接表/边表）；`Csort::heap` 是堆排序；`Cmatrix` 等线性代数 | 没有 BST/AVL/Trie/堆容器/LCA/通用树类；接口以 `int/double/std::vector` 为主，非模板泛型；`ai/algorithm-class/algorithm_matrix.json` 的“图/树”域只有图算法（7 方法） | 新库的遍历/校验用自身迭代实现，未依赖 `Cgraph`；未来可把树映射为索引或复用 `Cgraph` 的环/拓扑/遍历，但当前无耦合 |
| `src/path/path_fs.h/.cpp`、`src/file/fileDir.h/.cpp`、`file.cpp` 的 tree/walk 相关分支 | **实质**（文件系统树） | `path_fs` 127+1383 = **1510**；`fileDir` 28+268 = **296** | `CpathFs::tree/remove_tree`（递归展示/删除，深度 128、拒绝根/点、不跟随链接）；`CfileDir::walk/tree/walk_one`（递归列目录/打印树）；`file`/`path` 包提供 CLI 动作 `tree`/`remove-tree` | 是文件系统操作，非通用树；输出是文本；不做统一节点属性/引用/序列化；`CfileDir` 与 `CpathFs` 各自实现递归 | `Ctree_file_builder` 是**独立实现**（自有 POSIX/Win32 `tf_walk`、dev:ino 环检测、符号链接策略、max_depth=128），没有调用 `CpathFs`/`CfileDir`；语义/安全约定一致但代码不共享 |
| `doc/coding-mastery/02-dsa-trees-graph-math.md` + `demo/trees_demo.cpp` | **知识文档/演示**（非仓库树实现） | 文档约 148 行；demo 433 行 | 02 是 DSA 速查（树/图/线代/离散）；demo 实现 AVL、线段树、Fenwick、图 Dijkstra/Kahn、矩阵、Pratt parser，共 **18 checks**（C++17） | **不含** Trie、堆容器（只有 `Csort::heap` 堆排序）、独立 BST（AVL 是 BST）等；demo 不参与 `src` 构建；本轮已把 02 顶部“8 类验证”与映射行更新为“6 结构/18 checks + 新 `Ctree/tree_node`”口径（旧 `parent/first-child/sibling` 描述已过时） | 仅作理论与演示参考，不是 `src/tree` 的实现/测试；新库没有复制 demo 的 C++17 语法（项目 `src/tree` 为 `gnu++11`） |
| `doc/tree/*`（8 图）+ `doc/timetree.jpg` | **概念图**（无对应 C++ 实现） | — | `single-tree.png`、`multi-tree.jpg`、`multi-tree-2.png`、`taiji-tree.jpg`、`3d-tree.jpg`、`tree-with-roots.png`、`ai-tree.jpg`、`e-tree.jpg`；`doc/timetree.jpg` 是圆形系统发育/时间树图 | 图片不是规格；`Ctimetree` 仍空壳；`doc/tree/01` 逐图解析，`doc/tree/03` 对照新库 API | 概念映射：单树/森林/多形态→`Ctree`/`tree_node`；taiji→位/状态分支；ai-tree→执行/状态转移；3d/e-tree→4D/能量树；timetree→时间树（当前由 `Ctree_time_builder` 承接，`Ctimetree` 未实现） |

---

## 3. 新树代码与旧代码关系表

| 旧代码/概念 | 当前状态 | 新库处理方式 | 兼容/验证结论 |
| --- | --- | --- | --- |
| `src/tree` 旧 `tree_node/Ctree/tree_func/tree_db` | 旧桩（310 行） | **原地重构**：保留旧符号/字段/调用方式；增加通用字段、所有权、遍历、校验、JSON、4D；`tree_func` 原文件不变 | harness `test_legacy_nodes` 覆盖栈节点；旧 `TREE_TEST` 守卫已恢复（默认 0，未单独启用编译）；旧源码调用可编译 |
| `Ccode_tree`（旧代码树） | 实质、未改 | **保留为 legacy 契约**；新 `Ctree_code_builder` 独立/更完整、profile 数据驱动；桥接：`Ctree::from_json` 识别 `code_tree/1`、`Ctree::to_legacy_json`、`Ctree_code_builder::build_from_code_tree_json` | 旧 `code tree`/`tree_find`、`code_tree/1` JSON、`tree_import.py`/`tree_query.py`/`tree_flow.py`/`code_tree_node` SQL/smoke 不受影响；新 CLI 尚未迁移 |
| `Ckeyword_tree`/`Ckeyword_node`（解释器 AST） | 实质、未改 | **不替换、不桥接**；新库只提供可遍历 `Ctree`/表达式树与 `tokens/source`，留待未来解释器桥 | `Ckeywords`/`Ckeyword_exec`/interpret 验证仍走旧路径；新 harness 的表达式求值只是“证明 Ctree 足以驱动解释器风格遍历”，**不等于接入解释器** |
| `Ccode_vcs_tree`（Git tree/index/worktree） | 实质、未改 | **保持专用**；新库不复刻 Git 格式/索引/路径安全 | `vcs_oracle.ps1` 与 Git 对照锁定；新库仅概念上提供通用文件/源码树 |
| `Ctimetree`（时间树） | 纯桩、未改 | 由 `Ctree_time_builder` 承接“时间树/世界树”能力：`Ctimeline`/`TimePoint` → `TimeTree`，多快照 → `WorldTree` | `Ctimetree` 仍是空壳；新 builder 不实例化它；`Ctimeline` 的 raw pointer/生命周期问题仍在 |
| `hardware/{clock,power,reset,voltage}_tree` + 领域 8 个 `*_tree` | 生成桩、未改 | 由 `Ctree_domain_builder` 承接声明式 `PowerTree/ClockTree/ResetTree/VoltageTree/DomainTree`，不修改桩，不做物理求解 | 仅 `Cdeploy_tree` 仍是唯一注册的 tree 类；新 builder 的属性校验是对数据的 warning，不是硬件验证 |
| `Ctree_db` | 旧空壳 | **新实现**：内存 map + `tree_db/1` JSON，`put/get/has/remove/ids/count/save/load` | 旧名字/命名空间保留；新功能由 harness `test_tree_db` 覆盖 |
| `Ctree_func` | 旧回调基类 | **不变**（文件未改）；新遍历用 `walk(nullptr)` 或自定义 visitor | 默认 `runme` 仍打印 `node_id`；旧行为保留，旧 `TREE_FUNC_*` 仍可编译 |
| `Object`/`family`/`l_relation`/`organization` | 内核/表结构，未改 | `Ctree_object_builder`/`Ctree_time_builder` **只读**这些字段并快照；`ObjectRef` 表示环/共享子，`Relation` 表示关系叶；不写 `organization`、不接管 Object 生命周期 | 4D 字段/UUID/关系叶在 harness 覆盖；不解决 relation 引擎/多父/树表一致性；`object` 指针只在运行期有效 |
| `Cgraph` 等算法 | 独立算法库，未改 | 新库未依赖；未来可按需复用 | 当前无源码耦合；树遍历/环校验为 `Ctree` 自身实现 |
| `CpathFs`/`CfileDir` | 文件系统树，未改 | `Ctree_file_builder` 独立实现文件/源码树 | 安全边界相似（深度 128、不跟链接），但代码不共享 |

---

## 4. 当前新库架构、文件清单与依赖

### 4.1 分层依赖

```text
tree_spec.h/.cpp（std only：CtreeCategory/Token/Diagnostic/BuildOptions/SpecNode/Spec + 文本 spec 解析校验）
        │
        ├── tree_node.h/.cpp ── tree_func.h/.cpp（旧 Ctree_func 保留；tree_node 含 object.h/Udata 旧字段）
        │             │
        │             └── tree.h/.cpp（Ctree 核心；含 object_json.h）
        │                       │
        │                       ├── tree_build.cpp（Ctree::build_* 16 个便捷委托）
        │                       ├── tree_code.h/.cpp
        │                       │       ├── tree_code_profile.h/.cpp（数据/profile 注册表）
        │                       │       └── tree_code_lexer.h/.cpp（profile 驱动 tokenizer）
        │                       ├── tree_file.h/.cpp（tree_code_profile）
        │                       ├── tree_knowledge.h/.cpp（仅 tree.h）
        │                       ├── tree_domain.h/.cpp（仅 tree.h）
        │                       ├── tree_object.h/.cpp（time/timeline.h、time/timepoint.h）
        │                       └── tree_db.h/.cpp（object_json.h）
        └── 所有 builder 头文件由 tree.h 伞形 include 暴露
```

依赖边界：

- 新库核心不依赖 `src/code`、`src/keywords`、`src/code/code_vcs_tree`、硬件包或领域包；`Ctree_code_builder` 是独立实现，不调用 `Ccode_tree`/`CcodeLexer`。
- `tree_node.h`、`tree.cpp`、`tree_db.cpp` 仍使用 `Object` 基类/`Udata`/`object_json.h`；`tree_object.cpp` 依赖时间包的 `Ctimeline`/`TimePoint`；其余 builder 主要依赖 std 与 `tree_spec`/`tree` 公共 API。
- `tree.h` 顶部 include `tree_spec.h`，末尾 include 6 个 builder 头（`tree_code/tree_file/tree_knowledge/tree_domain/tree_object/tree_db`）；`tree_code.h` 等反向 include `tree.h` 依靠 include guard 工作。新增 builder 头必须挂到 `tree.h` 伞底，否则不会进入 `all_h_include` 的传递闭包。
- `Ctree::build_*` 只是便捷入口；实际实现都在各 builder 类，`tree_build.cpp` 只做对象构造与转发。这样新增 builder 不会膨胀 `tree.cpp`。

### 4.2 `src/tree` 文件/方法/LOC 快照

统计口径：`wc -l`；方法数为成员函数定义数（含构造/析构/`my_init`；不计 inline `my_size` 与静态自由函数），按当前快照人工核对。

| 文件 | LOC | 主要类/方法（实测） | 职责 |
| --- | ---: | --- | --- |
| `tree_spec.h/.cpp` | 146+354 = 500 | 枚举 `CtreeCategory`/`CtreeTokenKind`；`CtreeToken`/`CtreeDiagnostic`/`CtreeBuildOptions`/`CtreeSpecNode`/`CtreeSpec`；5 个公开函数：`ctree_category_name`、`ctree_category_from_name`、`ctree_token_kind_name`、`ctree_spec_parse_text`、`ctree_spec_validate`（另 static 解析 helper） | 通用 options/spec/诊断/token 数据；文本 spec 的引用/校验（重复 id、缺失 parent、自环、id/name 引用环、父子环） |
| `tree_node.h/.cpp` | 115+387 = 502 | `tree_node`：28 个 `.cpp` 定义（含 2 构造、析构、child/children、can_add_child/add_sub_node/remove_child/remove_all_children/detach、root×2、is_ancestor_of/depth/path、get/set/has/remove_attr、set_time/set_space/set_object、find/collect/get_id/traversal/print/to_text，另有 header inline 访问器/operator+=）；`Ctree_node : Object` 3 个 `.cpp` 定义 + inline `my_size`（共 4 个） | 通用节点：单亲有序树 + 旧字段 + 属性/span/uuid/4D；环拒绝；迭代遍历；旧 `Ctree_node` 包装 |
| `tree_func.h/.cpp` | 21+39 = **60** | `Ctree_func : Object`：ctor/dtor/my_init/runme（4 个定义）+ inline `my_size`；**未改** | 旧 visitor 回调；默认打印 `node_id` |
| `tree.h/.cpp` | 140+1357 = **1497** | `Ctree : Object`：46 个 `Ctree::` 定义（3 构造/赋值、析构、`my_init`、clear、create_root/create_node/adopt/add/root/remove_node/unlink_root/remove_root、walk/traversal/preorder/postorder/breadth_first/node_count/leaf_count/height、find/find_by_id/find_by_uuid/find_all/find_contains/find_attr/path_of/node_at_path/sort_children/source_slice/token_text、validate、snapshot_at、clone_node/clone/merge、to_json/from_json/save_json/load_json/to_legacy_json/to_text/to_dot/print），另有 inline `my_size` | 通用森林/树核心、所有权、遍历/查询、环/父子/span 校验、时间切片、深拷贝/合并、`tree/1` JSON 与 `code_tree/1` legacy 读写、文本/DOT |
| `tree_build.cpp` | 117 | 无独立头文件；16 个 `Ctree::build_*` 委托方法（file/source/code/code_text/knowledge/outline/paths/domain/power/clock/reset/voltage/from_spec/object/timeline/world） | `Ctree` 便捷 builder 入口；避免 `tree.cpp` 依赖所有 builder |
| `tree_code.h/.cpp` | 66+4992 = **5058** | `Ctree_code_builder : Object`：13 个定义（ctor/dtor/my_init/load_profiles/languages/supports/detect_language/tokenize_text/tokenize_file/build_tokens/build_text/build/build_from_code_tree_json）；`tree_code.cpp` 内含 `CodeParser`（brace/indent/end/shell/sql 分派、header 分类/materialize、参数、语句/块）与 Pratt 表达式解析辅助 | 任意语言代码树核心：profile 驱动 tokenizer + 结构/表达式树 + token/source/span/诊断 + legacy 桥 |
| `tree_code_profile.h/.cpp` | 99+449 = **548** | `CtreeCodeProfile`（10 个定义：ctor/finalize/8 个词表查询）；`CtreeCodeProfiles`（9 个定义：ctor/generic_profile/load_keyword_sidecar/load_file/load_default/default_profile_path/find/find_by_extension/codes） | 语言 profile 的数据结构、加载、别名/扩展名解析、默认路径、`generic_profile`、可选关键字 sidecar |
| `tree_code_lexer.h/.cpp` | 25+708 = **733** | 公开函数 `ctree_code_tokenize`；内部 `CtreeCodeLexerImpl`（注释/字符串/前缀/数字/运算符/缩进/多行括号/诊断/token 上限） | 按 profile 产出完整 token 流（kind/text/line/col/end_line/end_col/offset/length），供代码树与解释器 sidecar |
| `tree_file.h/.cpp` | 44+669 = **713** | `Ctree_file_builder : Object`：9 个定义（ctor/dtor/my_init/is_source_extension/language_for_extension/source_extensions/build/build_file_tree/build_source_tree） | 文件树/源码树：POSIX/Win32 遍历、确定性目录优先排序、符号链接策略、dev:ino 环检测、max_depth/max_nodes、size/mtime/mode/rel_path/ext/language |
| `tree_knowledge.h/.cpp` | 39+352 = **391** | `Ctree_knowledge_builder : Object`：6 个定义（ctor/dtor/my_init/build/build_from_outline/build_from_paths） | 知识树：`CtreeSpec`、Markdown/列表 outline、`a/b/c=value` 路径合并、`[Kind] label`、`label: value` |
| `tree_domain.h/.cpp` | 46+272 = **318** | `Ctree_domain_builder : Object`：9 个定义（ctor/dtor/my_init/build/build_power_tree/build_clock_tree/build_reset_tree/build_voltage_tree/build_from_spec） | 声明式域树：power/clock/reset/voltage/generic；节点 kind/role 与数值属性 warning 校验（不是硬件求解器） |
| `tree_object.h/.cpp` | 50+425 = **475** | `Ctree_object_builder : Object` 4 个定义（ctor/dtor/my_init/build）；`Ctree_time_builder : Object` 5 个定义（ctor/dtor/my_init/build_timeline/build_world） | Object 家族/关系/4D 快照（`ObjectRef`/`Relation` 叶、非拥有 `Object*`/UUID/时间/空间）；`Ctimeline`→`TimeTree`、多快照→`WorldTree` |
| `tree_db.h/.cpp` | 49+217 = **266** | `Ctree_db : Object`：10 个定义（ctor/dtor/my_init/put/get/has/remove/ids/save/load）+ inline `count` | 内存树库 + `tree_db/1` 文件；Entry{id,kind,name,version,updated_at,json}；重放完整 `Ctree`（source/tokens/diagnostics） |
| `Makefile` | 21 | 历史包模板；`source_code = *.cpp ...`，新 `.cpp` 自动 glob；无 object/uuid 链接闭包保证 | 新 `.cpp` 会被 `*.cpp` 纳入，但非完整构建门禁；真实工程以 VS 同步/独立 harness 为准 |

合计：**25 个源码文件 + Makefile = 11,199 行**（00:08 基准快照：`.h` 12 个 840 行、`.cpp` 13 个 10,338 行、Makefile 21 行）。00:10 恢复 `TREE_TEST` 后 `tree.cpp` 为 1384 行、当前合计 11,226 行；以复测为准。`tree_build.cpp` 没有自己的头文件，方便方法挂在 `tree.h`；其他 builder 一一对应（`tree_code` 另拆 profile/lexer 两对文件）。

### 4.3 数据驱动 profile 与 generic

- 数据文件：`ai/tree-class/knowledge/tree_languages.kdb`（436 行，15,056 字节，属 `ai/tree-class/` 新资产）。**生成器/检查器**：`ai/tree-class/tools/tree_languages_check.py`（425 行），`--write` 生成、`--check` 校验；脚本内 `PROFILES` 是唯一手写源，kdb 为生成物，check 会比对文本、重复 code/alias/extension 冲突、family 合法性、23 个 profile 数量、22 个关键字语言覆盖。
- 当前 **23 个 profile**：`cpp, c, java, cs, py, js, ts, php, go, rs, objc, swift, kotlin, scala, dart, groovy, ruby, perl, lua, sh, matlab, r, sql`；`ai/interpret/keyword_languages.json` 的 **22 个关键字语言**均已映射到 profile（`python→py`、`javascript→js`、`typescript→ts`、`csharp→cs`、`rust→rs`、`shell→sh`、`objc→objc` 等），SQL 为第 23 个非关键字 profile（自带 SQL 控制词/类型词表）。
- profile 字段：`code/name/family/aliases/extensions/semicolon/name_first/preprocessor/comments/strings/prefix/annotation/class/function/control/import/modifier/type/literal/blockpair/branch`；`family` 为 `brace/indent/end/shell/objc/statement`；`finalize()` 把分类词表并入 `keywords`，`brace_blocks` 由 family 推导。可选 sidecar：`load_keyword_sidecar` 从 `ai/interpret/knowledge/<code>.kdb` 的 `keyword` 行补充 token 关键字，可由 `IWANT_TREE_KEYWORDS` 覆盖；profile 路径可由 `IWANT_TREE_PROFILE`/`IWANT_TREE_HOME`/参数 hint 指定，默认从仓库相对路径查找。
- **generic 是“安全骨架”不是 C++ fallback**：`CtreeCodeProfiles::generic_profile()` 只配置通用注释/字符串/括号；`tc_build_impl` 在 `generic_mode` 下只出 token/`Statement`/`Block`/`Sequence`/`Identifier`/`Literal` 等具体结构，**不猜** `Class`/`Function`/`Variable`/`Import`；未知扩展或显式未知语言会写 `unknown-language` warning、`attrs.unknown_language=1`；profile 数据缺失会写 `profile-data-missing`。harness 专门断言这些“不猜声明”。
- 语言检测优先级：显式 language/alias → 扩展名 → 首个 shebang/`<?php` 内容 → generic；`.m` 映射 objc；`.xyz` 未知 → generic。
- 23 profile 的样本：`ai/tree-class/validation/samples/` 共 **24 个文件**（23 个语言样本 + `sample_unknown.xyz`）；代码结构/语义断言覆盖 cpp/py/js/ruby/lua/sh/objc/swift/java/go/rs/kotlin/scala/php/perl/matlab/groovy/sql 等，另有 c/cs/dart/r/ts 等基础遍历断言。

### 4.4 验证资产与 stub 边界

| 资产 | LOC（实测） | 作用 |
| --- | ---: | --- |
| `ai/tree-class/validation/harness_main.cpp` | 1088 | 10 组行为测试：`test_legacy_nodes`、`test_generic_tree`、`test_spec`、`test_knowledge_and_domain`、`test_file_builder`、`test_object_and_time`、`test_tree_db`、`test_expression_and_interpreter_readiness`、`test_code_samples`、`test_code_api_and_robustness`；汇总 `TREE pass=... fail=...` |
| `ai/tree-class/validation/build.py` | 58 | 用 g++/clang++ `-std=gnu++11 -Wall -Wextra -Werror`（关闭少量历史告警）编译 13 个 `src/tree/*.cpp` + harness + `stub_impl.cpp`；输出到 `/tmp/iwant_tree_validation/tree_test` |
| `ai/tree-class/validation/smoke.py` | 83 | Stage1 调 build.py；Stage2 运行 harness（要求 `TREE pass=` 且 `fail=0`）；Stage3 真实头 `-fsyntax-only` 检查全部 13 个 `src/tree/*.cpp`，使用 shadow include 根（排除 `src/debug`，避免遮蔽系统 `<debug/debug.h>`） |
| `ai/tree-class/validation/stub_impl.cpp` + `stub/object/*` + `stub/time/*` | 71 + 106/3/25/51 | 行为测试用的最小 `Object`/`Orelation`/`Ocoord`/`Ctimeline`/`TimePoint` 桩；**不是产品代码**。真实头只做语法检查，未链接真实 `object.cpp`/`time/*.cpp` |
| `ai/tree-class/knowledge/tree_languages.kdb` + `tools/tree_languages_check.py` | 436 + 425 | profile 数据与生成/校验器；`--check` 当前通过 |

**stub 边界需如实说明**：行为测试的 `Object` 是精简桩（`my_uuid` 生成 `obj-<id>`，`family`/`l_relation` 仅最小字段）；`TimePoint` 桩默认 `status=now`，真实 `timepoint.cpp` 默认 `zero`；harness 在 time 用例里显式设置 `status`，但未验证 `origin_status`。因此“476 断言通过”只证明新树逻辑与桩/真实头语法通过，不能等同于真实 `Object`/`time` 全量链接运行；真实链接测试需另做实跑。

真实头阶段不能直接用 `-I src` 编译全部 `src/tree/*.cpp`：仓库的 `src/debug/` 会遮蔽系统头 `<debug/debug.h>`；`smoke.py` 因此创建 shadow include 根（挂载 `src` 下除 `debug` 外的目录）再 `-fsyntax-only`，这是 Linux 验证的必要细节，不应为了“直接 -I src”删掉该保护。

### 4.5 构建/工程接线

- **`tree.h` 伞形入口**：`Ctree`/`tree_node`/`tree_func`/`tree_spec` + 6 个 builder 头；`#include "tree/tree.h"` 即可使用全部新 API。`tree.h` 末尾 include builder 头，`tree_code.h` 等再 include `tree.h`，靠 include guard 递归保护。
- **`all_h_include.h`**：当前仍只直接包含 `tree/tree.h`、`tree/tree_db.h`、`tree/tree_func.h`、`tree/tree_node.h`（共 3072 行）；新头文件通过 `tree.h` 传递进入，无需逐个追加到 `all_h_include`。但若 `tree.h` 没 include 某新 builder 头，则 `all_h_include` 不会看见它；新增 builder 必须挂 `tree.h`。
- **`src/tree/Makefile`**：21 行历史模板，`source_code = *.cpp ...` 能自动纳入新 `.cpp`，但不含 `../object/*.cpp`/`../uuid/*.cpp`/`../relation/*.cpp`，未做完整链接；不是验证门禁。`src/Makefile` 不含 `tree/*.cpp`。
- **VS 工程**：已同步。`python3 ai/tools/vs_project_sync.py --check` 当前输出 `vs_project_sync=ok projects=3`（两个全量工程各 `items=7608 src=7451`；`file.vcxproj` `items=720 src_file=17`）；本次新增 17 个 `src/tree` 文件（9 个新 `.cpp` + 8 个新头文件）已加入两个全量工程与 filters。后续再增文件仍需重跑 sync。
- **`src/tree` 类/动作注册**：新库所有类都直接构造使用，没有 `REGISTER_OBJECT_CLASS`，没有 command/action 表；唯一与 tree 名称相关的注册仍是 `Cdeploy_tree`。`Ctree`/`Ctree_db` 的旧 alias/名称不变。
- **文档与生成物**：`AGENTS.md` 已加入树理论/清单/类库/知识库/技能与 tree 门禁条目；`doc/tree/01-tree-theory.md`、`02-tree-code-inventory.md`、`03-tree-class-library.md`、`doc/tree/README.md`、`ai/kb/47-tree-knowledge.md`、`ai/skills/iwant-tree/SKILL.md`、`ai/tree-class/README.md` 均已落地。`ai/kb/codebase-map.json` 已刷新（`packages=103 files=7357 actions=419`），`--check` 通过。

---

## 5. 设计评审、教训、已知边界与扩展

### 5.1 设计评审（关键决策）

1. **通用核心与领域 builder 分离**：`Ctree`/`tree_node` 只负责形态、遍历、查询、校验、序列化、4D 元数据；file/code/knowledge/domain/object/time 各自做“翻译”，避免把硬件/语言逻辑塞进核心。`tree_build.cpp` 的转发进一步避免 `tree.cpp` 膨胀。
2. **旧接口原地兼容，旧专用树不动**：`tree_node` 保留旧字段和 `operator+=`，`Ctree` 保留 `list/add/operator+=`，`Ctree_func` 文件不动；旧 `code_tree`/VCS/keyword 保持既有契约，用 `to_legacy_json`/`from_json`/`build_from_code_tree_json` 做边界兼容。这降低了“新树替换旧树”对 code/keywords/VCS 的回归面。
3. **数据驱动语言 profile**：C++ 只保留 tokenizer/结构启发式和 `generic_profile`，语言词表/扩展/注释/字符串/块配对/分支词放到 `ai/tree-class/knowledge/tree_languages.kdb`，生成器 `--write`、校验器 `--check` 保证数据/脚本一致；新增语言不必改 C++ 核心。
4. **显式“不知道”**：未知语言走 generic 并给 `unknown-language`，不把自己伪装成 C++，也不猜 Class/Function/Variable；profile 缺失给 `profile-data-missing`；这比旧 `Ccode_tree` 的静默 cpp fallback 更诚实。
5. **4D 快照与离散世界模型**：`tree_node` 直接携带 x/y/z/start/at/end 与对象 UUID；对象树/时间树/世界树分别表达对象家族快照、时间轴、多时刻快照；`snapshot_at` 按时间过滤；明确不冒充连续物理/碰撞/变换引擎。
6. **所有权分层**：新 `create_*`/`adopt` 有明确所有者，旧 `add` 保持调用方所有权；既让新代码不泄漏，又不破坏旧栈节点/`TREE_TEST` 风格。
7. **真实头语法门禁 + stub 行为门禁**：Linux 上用 shadow include 根避开 `src/debug` 遮蔽系统 `<debug/debug.h>`，既检查真实产品头，又用最小桩跑行为回归；这比只跑旧 Makefile 更接近真实编译面。

### 5.2 已知边界与风险（如实清单）

1. **启发式而非完整 parser**：`Ctree_code_builder` 是“token + 结构/表达式树”，不是编译器前端。复杂 C++ 模板/宏、Rust struct literal/模式匹配、Ruby `{}` block/hash、Shell heredoc/算术展开、C++ direct-init/函数指针/成员目标等可能降级为 `Statement`/`Block`/`Raw` 或结构不精确；`skip_parens` 明确不追踪泛型 `<...>`，`parse_brace_scope` 对 `{` 以作用域启发式处理。诊断不会失败报错，但精度有限。
2. **C++ direct-init/成员目标**：`classify_header` 对函数体内的 `Type name(args)` 有专门启发式（注释明确为 direct-initialized variable），对 `Member`/`Index`/解引用赋值目标则按“语句/Assign 表达式”处理，不保证所有初始化/赋值形式都精确归类到 `Variable` 或 `target`。
3. **Rust/Ruby/heredoc/宏**：Rust struct literal/宏、Ruby braces/heredoc、Shell heredoc、Perl heredoc、C 宏展开均没有专门语义模型；词法器只支持 profile 声明的 comment/string/prefix 规则，无 heredoc/宏展开状态；这些输入会按通用 token/块规则处理，可能产生 `Raw`/`Block`，不能当作完整语法树。
4. **`Ccode_tree` 旧契约冻结**：不改 `code_tree/1` schema/path/stats，旧 JSON 转义缺陷（控制字符）与硬编码 profile 仍在；新 `tree/1` 已补全控制字符转义（`\b/\f/\u00XX`），但**不要把 `tree/1` 直接替换旧 `code_tree/1` 消费者**；迁移必须双写/兼容并更新 `tree_import.py`、`tree_query.py`、`tree_flow.py`、SQL/smoke。
5. **`all_h_include`/`tree.h` 伞形耦合**：`all_h_include` 通过 `tree.h` 传递包含所有 builder；新 builder 若忘记挂 `tree.h`，全库头检查看不到；若把重依赖（parser/keywords/code/VCS）塞进 `src/tree` 头，会污染 `object.cpp` 的编译面和编译时间。保持核心头依赖 std/Object，特殊依赖放对应 builder `.cpp` 或时间/对象边界。
6. **VS 同步与文档刷新**：本轮 VS 已同步（`vs_project_sync=ok projects=3`）；`codebase-map.json` 已刷新、`--check` 通过；`check_hygiene` 提交后复跑通过；后续新增文件必须再次运行 `vs_project_sync.py`/`codebase_survey.py`。
7. **`TREE_TEST` 已恢复但未单独跑**：`tree.cpp` 末尾已补回 `TREE_TEST` 守卫（00:10），符合 AGENTS §2.8；但本轮 `smoke.py` 只编译默认 `TREE_TEST=0`，旧栈树场景仍由 harness 覆盖。`TREE_TEST=1` 独立编译/运行需单独验收并记入复测。
8. **时间枚举/时间语义**：`Etime_orientation` 0..5 的硬编码映射在 `tree_object.cpp`；`time_scale` 只存数字；`Ctimeline`/`TimePoint` 的 raw pointer/CPU `clock()`/`localtime` 静态存储问题仍在；`Object::Otime` 与 `TimePoint` 仍脱节；真实链接时 `origin_status` 等需实测（stub 默认值不同）。
9. **对象/关系/DB 边界**：`Ctree_object_builder` 把 `Object*` 作为非拥有指针存入节点；对象被 delete 后 `node->object` 悬空，只有 `object_uuid`/name attrs 可持久化；`ObjectRef`/`Relation` 是伪节点（把 DAG/关系压进树），不是完整图；`organization` 表/`Object::family` 多父语义未解决；新 `tree_db` 不是 MySQL/SQL 存储。
10. **Ctree 自身细节**：`Ctree::sort_children(bool recursive)` 当前对 preorder 中每个节点都排序，`recursive` 参数未起区分作用；`Ctree::to_json` 递归写节点未设显式深度上限（`from_json` 限 4096 层）；`snapshot_at`/`clone` 复制节点与部分元数据，不复制 `tokens`/`diagnostics`（`copy ctor`/JSON 才保留 token/diagnostic）；`total_node_id` 仍是全局自增（跨进程不稳定，持久身份应使用 `uuid`/object_uuid）；`Ctree` 与 `Ckeyword_tree` 的 `"tree"` alias 冲突仍在；`CtreeBuildOptions` 的 `include_empty_dirs`、部分 builder 的 `max_depth/max_nodes` 覆盖不一致（knowledge/domain 不消费 max_nodes/max_depth）。
11. **验证边界**：`smoke.py` 行为测试使用 stub（不是真实 Object 全量链接）；真实头只 `-fsyntax-only`；Windows PowerShell/MSVC 未实编；`trees_demo.cpp` 为 C++17、与 `src/tree` 的 C++11 不一致，不能直接抄其语法；旧 `code`/`keywords`/VCS 套件本轮未重跑（仅由“未改动”与既有门禁约束）。
12. **文档口径**：`README.md` 仍称 `Ctimetree` 描述宇宙演化，实际仍是空壳；`ai/kb/00`/`22`/`30` 已记录旧缺口，但 `ai/kb/24` 的“Ctimetree 空壳”等需要与 01/03/02 一起刷新；`doc/coding-mastery/02` 顶部“8 类验证”与 demo 18 checks/6 个结构不一致，映射行已更新但仍需统一；旧桩行数在 01/02/03 已按实测 310 统一（03 注明旧 KB 摘要 318），其余旧文档仍应核对。

### 5.3 如何扩展

**新增语言 profile（优先数据路径，不改核心）**

1. 在 `ai/tree-class/tools/tree_languages_check.py` 的 `PROFILES` 增加一条 `P(code, name, family, aliases=..., extensions=..., comments=..., strings=..., cls=..., function=..., control=..., imports=..., modifier=..., types=..., literal=..., blockpairs=..., branches=...)`；
2. 若语言属于已有族（brace/indent/end/shell/objc/statement），无需改 C++；若是新块结构（如新的 end 词/新缩进规则），在 `src/tree/tree_code.cpp` 增加对应 `parse_*` 方法并在 `tc_build_impl` 的 family 分派中注册，同时在 `CtreeCodeProfile::finalize`/profile 加载中支持新字段；
3. `python3 ai/tree-class/tools/tree_languages_check.py --write` 生成 `tree_languages.kdb`，再 `--check`；添加样本到 `ai/tree-class/validation/samples/` 并在 `harness_main.cpp` 的 `test_code_samples` 增加预期（语言、根、节点/诊断/span 不变量）；
4. 如语言有独立关键字表，可放 `ai/interpret/knowledge/<code>.kdb` 供 sidecar 读取（可选）；不要手改 `tree_languages.kdb`。

**新增 builder**

1. 在 `src/tree/` 新增 `tree_<domain>.h/.cpp`，定义 `class Ctree_<domain>_builder : public Object`（构造设 name/alias、`my_init`、`my_size`），实现 `int build(Ctree &out, <输入>, const CtreeBuildOptions &opt)`，返回 `0/<0` 并把自己的失败写入 `last_error`；输出统一 `Ctree` + `kind` + `attrs` + `diagnostics`；
2. 在 `tree.h` 的伞底 include 新头；若需便捷入口，在 `tree.h` 声明 `Ctree::build_<domain>_*`，在 `tree_build.cpp` 转发（保持 `tree.cpp` 无新依赖）；
3. 输入优先使用 `CtreeSpec`/声明式数据；需要外部依赖（如时间/Object/VCS）尽量放在 builder `.cpp` 或适配层，保持核心头轻量；
4. 补 harness 断言/样本/真实头编译；同步 VS、codebase-map、文档/技能。

**解释器桥（不做成“替换”）**

推荐路径：① 新 `Ctree` 的 code tree 直接按 `kind/role/children`/`tokens`/`source_text` 供未来新解释器消费；② 旧 `CcodeParser`/`Ckeyword_tree`/`Ckeyword_exec` 保持原样，通过 `Ctree_code_builder::build_from_code_tree_json` 或 `Ctree::from_json` 消费旧 `code_tree/1`；③ 若要复用 `Ckeyword_exec`，先做节点适配器（`Ctree` → `Ckeyword_node` 或反之），保留 `Ckeyword_node` 的 `result/keyword` 语义；④ 用 `source span`/`token_begin/token_end` 做错误定位。当前 harness 的微型表达式求值只是消费证明，不是接入。

### 5.4 后续路线（建议优先级）

1. **收口本轮工程状态**：`TREE_TEST` 已恢复、VS 已 sync、codebase-map 已刷新、01/02/03/README/KB/技能卡已落地；剩余是 `TREE_TEST=1` 独立编译/运行验收、Windows/MSVC 实编、生产解释器桥。
2. **Windows/MSVC 实编与 PowerShell 门禁**：当前只有 Linux g++/clang++ 验证；需确认 `_mkdir`、`FindFirstFileA`、`GetFileAttributesExA`、`time_t`/64 位、Win32 路径与 `Ctree_file_builder` 实跑，避免只在 Linux 通过。
3. **解释器桥**：把 `Ctree` code tree 接到 `Ckeyword_exec`/新执行器，或先完成 `code_tree/1` ↔ `tree/1` 的双向保真测试；随后把 `code` CLI 的新旧树输出做版本化/双写迁移（旧契约不变）。
4. **域树表驱动**：为 power/clock/reset/voltage 建真实数据表（规格/寄存器/域关系），把 `Ctree_domain_builder` 从“结构+warning 校验”推进到状态/时序/依赖求解；再让 `src/hardware/*_tree.*` 组合/委托新库，保持旧类名。
5. **对象/时间真实链接**：用真实 `Object`/`Ctimeline`/`TimePoint` 而非 stub 跑 object/time/world；修复 `Ctimeline` raw pointer/`adjust_status` 丢弃返回值、`Object::Otime` 与 `TimePoint` 脱节；评估 `Ctimeline` 所有权/`Ctimetree` 兼容包装。
6. **持久层适配**：`tree_db` 的 JSON 之外，评估 `organization`/MySQL 适配（parents/firstchild/nextsibling 或逐边行），先解决 `Object::family` 多父/无序与单父树表不一致，不要直接声称 `tree_db` 是 DB。
7. **性能/边界**：对 `Ctree_code_builder` 大文件（`tree_code.cpp` ~5k 行、token/节点上限）、大文件树、深树/大 JSON、对象图循环做基准与内存/深度预算；补 `to_json` 递归深度保护与 `sort_children` 的 `recursive` 语义。

---

## 6. 验证摘要

### 6.1 本轮实跑（2026-12-22，Linux）

```text
$ python3 ai/tree-class/validation/smoke.py
building: /tmp/iwant_tree_validation/tree_test
tree validation: build ok (15 sources)
running: /tmp/iwant_tree_validation/tree_test /home/hunter/github/iwant/ai/tree-class/validation/samples
TREE pass=476 fail=0
real_headers=ok files=13
tree validation: PASS
```

说明：15 sources = `src/tree/*.cpp` 13 个 + `harness_main.cpp` + `stub_impl.cpp`；`build.py` 使用 `-std=gnu++11 -Wall -Wextra -Werror`（关闭少量历史告警）；`real_headers` 对 13 个真实 `.cpp` 做 `-fsyntax-only`，shadow include 根排除 `src/debug`。

```text
$ python3 ai/tree-class/tools/tree_languages_check.py --check
tree_languages: ok profiles=23 keyword_languages=22 keyword_files=22 kdb_bytes=15056
```

样本：`ai/tree-class/validation/samples/` 共 **24** 个文件（23 profile + unknown）；kdb 436 行；harness 1088 行，覆盖旧 API、泛型树、spec、知识/域、文件/源码、对象/时间、tree_db、表达式求值、23 profile + unknown、span/token 不变量与 legacy 桥。

### 6.2 最终门禁状态（2026-12-22）

```text
$ python3 ai/tools/vs_project_sync.py --check
vs_project winIWant/winIWant/winIWant.vcxproj: items=7608 src=7451
vs_project winIWant/winIWant/winIWant-vs2022.vcxproj: items=7608 src=7451
vs_project winIWant/file/file/file.vcxproj: items=720 src_file=17
vs_project_sync=ok projects=3

$ python3 ai/tools/codebase_survey.py
codebase-map written: ai/kb/codebase-map.json
packages=103 files=7357 lines=242255 class_decls=2827 action_rows=419 docs=247 tags=182
$ python3 ai/tools/codebase_survey.py --check
codebase-map=ok packages=103 files=7357 actions=419

$ python3 ai/tools/check_hygiene.py
hygiene: scanned=9048 errors=0 warnings=1   # H08: 76 staged files in one feature commit (expected)
$ python3 ai/tools/portability64_audit.py --check
portability64: errors=0 warnings=1 status=pass  # existing uri_query size() narrowing
```

- VS 已同步（新增 17 个 `src/tree` 文件进入两个全量工程与 filters）；`vs_project_sync --check` 通过。
- `codebase_survey.py` 已刷新；`codebase-map=ok packages=103 files=7357 actions=419`。
- `check_hygiene.py`：`errors=0`，唯一 warning 是 H08（大提交 76 个 staged 文件），不是内容问题。
- `portability64_audit.py --check`：`errors=0 warnings=1 status=pass`（warning 来自既有 `src/uri/uri_query.cpp`，与本轮树代码无关）。
- 仓库旧 `TREE_TEST=1` main 已恢复但未单独编译运行；`smoke.py` 覆盖了等价的栈节点/`operator+=`/`traversal` 场景（`test_legacy_nodes`）。

### 6.3 未验证/不宣称

- **未跑**：Windows PowerShell/MSVC 实编、`code`/`keywords`/VCS 原全量门禁、真实 `Object`/`time` 全量链接运行、MySQL/`organization` 持久化、Windows 下 `Ctree_file_builder` 运行。
- **未证明**：所有 23 profile 的完整语法正确性（只证明样本与断言）；`Ctree_code_builder` 是完整 parser；`Ctimetree` 已实现；硬件/领域树有能力；`Ctree_db` 是数据库；`Ckeyword_exec` 已接入新树；`TREE_TEST=1` 独立编译/运行（源码守卫已恢复，但本轮未启用）。
- **需实测确认**：真实 `Object` 链接时 `my_uuid`/`Otime`/`family`/`l_relation` 行为；`origin_status` 在真实 `TimePoint` 默认 `zero` 下的属性；大文件/深树性能与内存。

---

## 7. 引用与相关文档索引

- 理论/图片：`doc/tree/01-tree-theory.md`；清单/类库/索引：`doc/tree/02-tree-code-inventory.md`、`doc/tree/03-tree-class-library.md`、`doc/tree/README.md`；图源：`doc/tree/*.png|jpg`、`doc/timetree.jpg`；知识库/技能：`ai/kb/47-tree-knowledge.md`、`ai/skills/iwant-tree/SKILL.md`。
- 验证/数据：`ai/tree-class/validation/{harness_main.cpp,build.py,smoke.py,stub_impl.cpp,stub/**,samples/**}`；`ai/tree-class/knowledge/tree_languages.kdb`；`ai/tree-class/tools/tree_languages_check.py`。
- 旧专用树：`src/code/code_tree.*`、`src/code/code_vcs_tree.*`、`src/keywords/keyword_tree.*`/`keyword_node.*`；旧消费者：`src/code/code.cpp`、`src/keywords/keywords.cpp`、`src/keywords/keyword_exec.cpp`、`ai/code-package/**`、`doc/code-database/code_v3_code_tree.sql`、`ai/interpret/**`。
- 时间/Object/关系：`src/time/*`、`src/object/object.h/.cpp`、`src/object/object_family.h`、`object_snapshot.h`、`object_rows_text.h`、`object_payload.h`、`object_export.h`、`object_row.h`、`object_expr.*`、`src/relation/*`、`database/organization*.sql`、`ai/kb/07-data-model.md`。
- 邻近树/算法：`src/algorithm/graph.*`、`src/algorithm/sort.*`、`src/path/path_fs.*`、`src/file/fileDir.*`、`doc/coding-mastery/02-dsa-trees-graph-math.md`、`doc/coding-mastery/demo/trees_demo.cpp`。
- 构建/注册：`src/all/all_h_include.h`、`src/tree/Makefile`、`src/global/g_code.i`、`winIwant/winIwant/*.vcxproj|filters`、`winIwant/winIwant-vs2022.vcxproj`。
- 历史口径：`AGENTS.md`、`ai/kb/00-readme.md`、`ai/kb/22-iwant-thought-system.md`、`ai/kb/24-package-worldview-map.md`、`ai/kb/30-object-cosmos.md`、`ai/kb/36-code-comprehension-map.md`、`doc/interpret/01-design.md`、`doc/interpret/01-mini-c-subset.md`、`doc/interpret/02-capability-matrix.md`。
