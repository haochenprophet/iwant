# iwant 类库：时空积分对象 + 自动生成与编译验证

> 目标：以 `batch/tree.bat` 为参照，新增 `batch/iwant.bat`，用 legacy `code.exe` 的
> `code class` / `code main create_main` 生成 `iwant` 类库骨架，再由
> `ai/tools/iwant_selfgen.py` 补齐 Ciwant 核心 API、注册表、Makefile，复制到 `src/iwant/`，
> 最后用 `ai/iwant-class/validation/` 编译并运行验证。
> 知识库：`ai/kb/40-iwant-selfgen.md`。

## 1. 类库结构（src/iwant，30 个文件）

```text
src/iwant/
  iwant.h / iwant.cpp              # Ciwant 核心：时空积分模型
  iwant_<axis>.h / .cpp × 12       # 十二个轴类（由 legacy code.exe 生成）
  iwant_all_h_include.h            # 聚合头
  iwant_g_code.i                   # 全局对象 g_iwant / g_iwant_<axis>
  iwant_g_code_func.i              # iwant_add_objects() 注册函数（n_iwant 命名空间）
  Makefile
```

十二个轴类：`iwant_goal / iwant_time / iwant_space / iwant_resource / iwant_task /
iwant_action / iwant_data / iwant_algorithm / iwant_function / iwant_integral /
iwant_verify / iwant_memory`（类名 `Ciwant_<axis>`，`my_init` 设置 `name/alias`）。

## 2. Ciwant 的时空积分语义

```text
System(t, s) = ∫ₜ ∫ₛ correct(Resource · Task · Action · Data · Algorithm · Function)

Ciwant : Object
  vector<IwPoint> integral_path   // 已发生增量（含错误增量=负债，被过滤为 0 贡献）
  double total_integral           // 仅正确增量的积分
  int verified, iterations

  accumulate(point)   // 正确增量 +weight，返回 1；错误增量只记录，返回 0
  verify(index, ok)   // 重新裁决一个点并全量重算积分（补偿积分/负积分修正）
  integral()          // 当前积分
  iterate(rounds)     // 自我迭代：每轮追加一个正确增量，返回新增数
  reset() / summary() // 清零 / 一行状态（points/integral/verified/iterations）
```

语义与 `ai/kb/35-accumulation-thinking.md` 一致：**未验证/错误增量是负债，只有通过正确性过滤器
的增量进入积分**；`verify()` 对应"缺陷修复=补偿积分"；`iterate()` 对应按轮推进的循环。

## 3. 生成链路

```text
batch/iwant.bat
  ├─ code.exe class iwant_<axis>              # legacy 模板：<axis>.h/.cpp 骨架
  ├─ code.exe main create_main iwant_<axis>   # legacy：追加受 #if 保护的测试 main
  ├─ copy %TEMP%\iwant_codegen_stage\* src\iwant\
  ├─ python ai/tools/iwant_selfgen.py --extend src\iwant
  │    └─ Ciwant 核心（3 阶段中最高阶段）、iwant_all_h_include.h、
  │       iwant_g_code.i / iwant_g_code_func.i、Makefile
  └─ powershell -File ai/iwant-class/validation/build.ps1 -Stage 3
     └─ iwant_test.exe → 33 条断言
```

`batch/iwant_loop.bat` 调用 `iwant_selfgen.py --loop`，执行 **3 阶段自迭代**：

| 迭代 | 内容 | 断言 |
| ---: | --- | ---: |
| 1 | 骨架：十二轴类 + Ciwant 空壳 | 16/16 |
| 2 | 时空积分 API：accumulate/verify/integral/iterate/summary | 32/32 |
| 3 | 注册表：g_code + iwant_add_objects | 33/33 |

每阶段都"生成 → 编译（0 warning）→ 运行断言"，历史写入
`ai/iwant-class/selfgen_history.json`（`iterations=3`）。

## 4. 验证

```powershell
cmd /c batch\iwant.bat                       # 生成 + 复制 + 编译 + 33 断言
cmd /c batch\iwant_loop.bat                  # 3 阶段自迭代（16/32/33）
powershell -File ai/iwant-class/validation/build.ps1 -Stage 3
& ai/iwant-class/validation/iwant_test.exe   # IWANT pass=33 fail=0
```

实测：`build ok (stage 3)`、无 warning、`IWANT pass=33 fail=0`；失败场景由
`selfgen_history.json` 的 `build/run/fail` 字段记录。

## 5. 设计说明

- 生成器与验证器分离：`iwant_selfgen.py` 只写文件/调用构建，验证工程独立编译，避免"自证"；
- legacy `code.exe` 负责骨架（与 `tree.bat` 完全同源），新工具负责核心/注册/迭代，
  两者可单独替换，便于以后迁到 `src/code` 的 `gen/selfhost/actiongen`；
- 注册函数定义在 `namespace n_iwant` 内（头文件声明一致），避免链接期 `undefined symbol`；
- 生成的轴类保留 `#if <TAG>_TEST` 测试 main（默认 0），不参与验证构建；
- `.gitignore` 中 `src/iwant` 已改为 `src/iwant/iwant`，只忽略同名二进制，不忽略源码目录。

## 6. 局限与下一步

- 当前模板仍是"字符串模板 + 固定轴类"，尚未接到 `src/code` 的 `code gen`（IR→代码）、
  `code actiongen`（动作表生成）、`code selfhost`（生成并编译词表）与 `code repair`（失败修复）；
- 自迭代当前是"能力递增 3 阶段"，不是开放式自我修改；真正的自我修改需要：
  规格入库（code.kdb/SQL）→ 生成 → 编译/测试 → 修复 → 更新规格/模板 → 下一轮；
- 生成物需人工/代理复核后再进入生产包（本类库为演示与骨架，不含业务实现）。
