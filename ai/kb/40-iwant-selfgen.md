# 40 batch × code class：自动生成代码能力与自迭代路线

> 性质：学习 + 工程实现 KB。对象是 `E:\github\iwant\batch`（legacy 代码生成批处理）与
> `E:\github\iwant\src\code`（现代代码工具链），以及本次新增的
> `batch/iwant.bat` + `ai/tools/iwant_selfgen.py` + `src/iwant/` + `ai/iwant-class/validation/`。
> 配套文档：`doc/iwant-class/01-iwant-class-library.md`；思维理论：`ai/kb/35-accumulation-thinking.md`。

## 1. batch 层：legacy "每包一份生成清单"

`batch/*.bat` 不是普通脚本，而是 **code.exe 的生成清单**，典型形态（`tree.bat`）：

```bat
code class tree
code class tree_node
code class tree_func

code main create_main tree
code main create_main tree_node
code main create_main tree_func
```

实测行为（`batch/code.exe`，legacy 二进制）：

| 命令 | 行为 |
| --- | --- |
| `code class <tag>` | 在 cwd 生成 `<tag>.h` / `<tag>.cpp`（模板来自 `src/template/temp_def.h`：`CLASS_H_TEMP` / `CLASS_CPP_TEMP`），类名 `C<tag>`、namespace `n_<tag>`、`my_init` 设 `name/alias` |
| `code main create_main <tag>` | 向 `<tag>.cpp` 追加受 `#if <TAG>_TEST` 保护的测试 main |
| 批处理组合 | `*.bat` 按包列出全部类（`code.bat` 65 个、`airplane.bat` 15 个、`satellite.bat` 更大），再逐个 `create_main` |
| 辅助脚本 | `all_h_include.bat`（目录聚合头）、`build-*.bat/.sh`（构建/批量生成）、`build_instructions_keyword.sh` 等语言词表生成 |

`batch/` 规模：约 125 个文件，覆盖 60+ 个包；`tree` 是"生成 + 手写业务（traversal/`+=`）"
混合的样板；`iwant.bat` 沿用同一清单语法并追加了新工具链步骤。

## 2. src/code 层：现代代码工具链（Ccode）

`src/code` 130+ 文件，是 iwant 的"代码认知/生成"器官，命令对象 `Ccode` + 动作表
`code_action.i`，主要动作：

| 层 | 动作 | 文件/实现 |
| --- | --- | --- |
| 生成（legacy 模板） | `create_h/create_c/create_func` + `set_package` | `code.cpp::create_head/create_action/create_tail`，模板 `src/template/temp_def.h` |
| 认知 | `tokenize` / `parse` / `store` / `check` / `ir` / `semantic` | `code_lexer.cpp`(11k) / `code_parser.cpp`(55k) / `code_store.cpp` / `code_semantic.cpp` / `code_ir.cpp` |
| 生成（IR→代码） | `gen` / `verify` / `debug` / `repair` | `code_gen.cpp`(13k) / `code_verify.cpp` / `code_debug.cpp` / `code_repair.cpp` |
| 自举 | `selfhost` / `actiongen` | `code_selfgen.cpp`（生成单词类并编译）、`code_actiongen.cpp`（从 spec 生成动作枚举/表/HELP） |
| 仓库感知 | `tree` / `tree_find` / `opt` / `vcs` | `code_tree.cpp`(47k) / `code_optimize.cpp`(14k) / `code_vcs*.cpp` |
| 知识 | `lang` / `scan` / store | `code_knowledge.cpp`、`code.kdb`、`code.sql`（知识→代码的底座） |

现有可复用能力（已实测/有验证工程）：

- `code_cli.exe`（`ai/code-package/validation`）提供上述命令；
- `code selfhost`：按词表生成 `[word].h/.cpp` 并调用编译器逐个验证，输出
  `selfhost_generated/selfhost_compiled` 统计（`code_selfgen.cpp`）；
- `code actiongen`：读取动作 spec，生成 `code_action_gen.h` / `.i`（枚举/表/HELP）；
- `code verify` / `repair`：编译/语义校验与自动修复入口；
- `ai/code-package/validation/smoke.ps1` 有 641 条行为断言，`gitfmt` 矩阵 33 命令全匹配。

## 3. 本次实现的 iwant 自动生成闭环

```text
batch/iwant.bat（legacy 清单，参照 tree.bat）
   ├─ code class iwant_<axis> ×12          # 骨架
   ├─ code main create_main iwant_<axis>   # 测试 main（受宏保护）
   ├─ copy → src/iwant/
   ├─ ai/tools/iwant_selfgen.py --extend   # Ciwant 核心 + all_h + g_code + Makefile
   └─ ai/iwant-class/validation/build.ps1 -Stage 3 → iwant_test.exe（33 断言）

batch/iwant_loop.bat
   └─ iwant_selfgen.py --loop              # 3 阶段"生成→编译→运行"自迭代
        stage1 skeleton     16/16
        stage2 theory-api   32/32
        stage3 registry     33/33   → ai/iwant-class/selfgen_history.json
```

生成器 `ai/tools/iwant_selfgen.py` 的职责边界：

| 函数 | 作用 |
| --- | --- |
| `generate(out, stage)` | 写十二轴类 + Ciwant 核心（阶段 1/2/3）+ 聚合头/注册/Makefile |
| `run_build(stage)` / `run_harness()` | 调用独立验证工程编译并运行断言 |
| `verify_stage(stage)` | 解析 `IWANT pass=N fail=M`，记录 build/run/pass/fail |
| `loop(out)` | 三阶段递增生成 + 验证 + history（可重复跑，幂等覆盖） |
| `extend(out)` | 承接 legacy `code.exe` 产物，补齐缺失骨架与包级文件并验证 |

**成功判据**：每阶段 `build ok`、`run ok`、`fail==0`；任一阶段失败立即停止并保留
`selfgen_history.json`（含 `build_log`/`run_log`），便于下一轮修复。

## 4. 自动生成能力分层（L0–L4）

| 层 | 能力 | iwant 现状 |
| --- | --- | --- |
| L0 | 模板替换（`code class`） | ✅ legacy `code.exe` + `temp_def.h` |
| L1 | 模板 + 包级胶水 + 验证（本次 `iwant_selfgen.py`） | ✅ src/iwant 29 文件、33 断言 |
| L2 | 语言前端 → IR → 代码（`tokenize/parse/semantic/ir/gen`） | ✅ Ccode 已实现，验证在 `ai/code-package` |
| L3 | 自举：生成单词类并编译（`selfhost`）、动作表生成（`actiongen`） | ✅ CLI 可用；本次未接入 iwant 生成器 |
| L4 | 自我迭代：规格→生成→验证→修复→更新规格 | ⚠️ 演示 3 阶段递增；真正的开放式自迭代尚未实现 |

## 5. 强化方案：从"生成"到"自我迭代"（P1–P5）

1. **P1 规格外置**：把类/字段/方法/注册/验证点放进 `code.kdb` 或 JSON/SQL 表，
   生成器只消费规格，不再硬编码模板字符串（模板放 `batch/templates/` 或 `src/template/`）。
2. **P2 后端统一**：`iwant_selfgen.py` 改为调用 `code_cli gen/actiongen/selfhost`，
   让 IR/动作表/词表生成走同一条 Ccode 流水线（同时保留 legacy `code.exe` 兼容层）。
3. **P3 验证闭环**：每轮固定 `build 0 warning → smoke → 矩阵`；失败进入
   `code repair`/`code verify` 修复阶段；修复不成则回滚上一轮生成物。
4. **P4 迭代反馈**：把验证结果写成下一轮输入（缺类补齐、缺注册补 gluing、性能/覆盖率缺口），
   迭代次数、断言数、覆盖率构成"积分账本"（对应 KB35：增量必须正确且可复利）。
5. **P5 自举与护栏**：生成器自身可由 `selfhost` 生成；每次自修改必须
   （a）沙箱/临时目录、（b）编译+测试通过、（c）git commit 可回滚、（d）人工/AI 复核门禁，
   禁止未验证写回生产目录。

目标自迭代伪代码：

```text
spec = load("iwant.spec")                 # P1
history = []
while not spec.done and round < cap:
    code = generate(spec)                 # L1/L2
    result = build_and_test(code)         # P3
    history.append(result)
    if result.fail:
        code = repair(code, result.log)   # code_repair
        result = build_and_test(code)
    spec = feedback(spec, result)         # P4：只吸收正确增量
    commit_if_green(result)               # P5
```

## 6. 使用命令

```powershell
cmd /c batch\iwant.bat                       # 生成 src/iwant + 编译 + 33 断言
cmd /c batch\iwant_loop.bat                  # 3 阶段自迭代（16/32/33）
powershell -File ai/iwant-class/validation/build.ps1 -Stage 3
& ai/iwant-class/validation/iwant_test.exe   # IWANT pass=33 fail=0
```

实测：`src/iwant` 30 个文件；`iwant.bat` 端到端 `exit=0`，构建无 warning，
`IWANT pass=33 fail=0`；`selfgen_history.json` 记录 3 轮全绿。

## 7. 局限（如实）

- `iwant` 类库是**骨架 + 时空积分演示**，不含业务实现；生成物中十二轴类仅 `my_init`；
- `iwant_selfgen.py` 仍是模板拼接，未接 IR/知识库，生成质量取决于模板；
- 自迭代是"三阶段递增能力"，不是开放式自我修改；没有自动修复闭环（仅保留日志）；
- 未改动 `src/code` 本体；若要"代码自动生成和自我迭代"，优先按 P1–P5 接入
  `code_cli gen/actiongen/selfhost` 与 `code_repair`，并沿用现有 smoke/矩阵门禁；
- 生成物进入生产前必须人工/AI 复核，禁止把未验证生成直接提交。
