---
name: iwant
description: 在 iwant（C++ 元对象框架 + 自我代码生成器）仓库中工作前加载。提供 Object 内核合同、代码生成流水线、101 个包的地图、构建方式与 14 个已实测的坑，避免误判"这是业务系统"或误用过期目录。
---

# iwant 项目操作规程

## 何时用我

- 要读/改 `E:\github\iwant`（或它的克隆）里的任何 C++ 代码
- 要新增类、新增包、重建 `all_h_include.h`、生成 `*_g_code.*`
- 要构建 Linux(`make`)/Windows(`sln`) 产物，或排查链接失败
- 要解释"这个项目到底是干什么的"

## 30 秒心智模型

1. **一切皆 `Object`**（3117 个类），`Object` 自带 id/uuid/name/alias/时间/空间/64 位动作掩码/家族表。
2. **命令靠递归派发**：`dispatch_cmd` → `isMe` 命中就 `deal_cmd`，否则遍历 `family` 递归。
3. **对象宇宙靠 `g_code` 装配**：只有 `cstdio/cstdlib/ctime/ctype/math/message/operator` 7 个包有全局注册。
4. **代码能造自己**：`code class <tag>` 按 `temp_def.h` 模板打印 `.h/.cpp`；`code main create_main <tag>` 补测试 main。
5. **它没有业务闭环**：绝大多数类是"词条"（只有 `my_init`），不是可直接运行的业务系统。

## 硬规则（违反必踩坑）

| 规则 | 说明 |
| --- | --- |
| 新类必须设 `name` + `alias` | `name="Ccar"`、`alias="car"`，id 自动分配 |
| 返回值语义 | `<0` 无事 / `0` 成功 / `>0` 失败 |
| 回调统一签名 | `int f(void *p)`（`MyFunc`），线程用 `runMe(p, true)` |
| 文件名 = 类名去 C 前缀 | `car_door.cpp` ↔ `Ccar_door` |
| 每个 .cpp 末尾留测试 main | `#if <TAG>_TEST`，默认 0 |
| 构建必须给入口 | `sh build.sh code` 或 `make main=CODE`，否则无 main 链接失败 |
| 别用 `include/` | 2024-05 的过期扁平镜像，唯一有效源是 `src/` |

## 常见任务的标准动作

### 读代码找位置
1. 先看包名猜目录（`sensor_temperature` → `src/sensor/`）
2. 需要精确声明位置 → `ai/modules/<pkg>.md` 或 `ai/callgraph/functions.json`
3. 需要设计解读 → `ai/kb/02-architecture.md`、`03-object-model.md`

### 新增一个类
```
code class <tag>                 # 生成骨架（已存在则跳过）
# 编辑 my_init()，设 name/alias，按需 override func/do_action
code main create_main <tag>      # 若无测试 main 则补上
```

### 新增一个包
按 `ai/kb/08-conventions.md` 的 8 步清单做；关键三处易漏：包级 `Makefile`、`src/Makefile` 的 `source_code`、`all_h_include` 重建。

### 构建
```bash
sh build.sh code              # Linux 生成器
cd src && make main=CODE      # 等价手动
cd src/car && make main=CAR   # 只编某个包（并跑它的测试 main）
```

### 全量扫描仓库（先排除产物，否则 16901 个 .obj 会拖死）
```powershell
Get-ChildItem . -Recurse -File |
  Where-Object { $_.FullName -notmatch '\\(.git|x64|Debug|Release|ipch|\.vs)\\' }
```

## 一票否决的错误认知

- ❌ "这是个汽车/卫星/物联网系统" → 那些只是词条域，无业务逻辑
- ❌ "改 `include/*.h` 生效" → 不参与编译
- ❌ "`code build create_all_h` 会重建总头" → 空动作，用 `batch/build-all_h_include.sh`
- ❌ "Linux 上 `all_h_include.h` 能直接编" → 3067 条全是反斜杠路径，且缺 deploy/text
- ❌ "每个对象都有自己的信号处理" → 全局单例 `object_global`

## 详细资料

`ai/kb/README.md` 是索引；深挖按 01(概览)→02(架构)→03(内核)→04(生成器)→05(模块表)→06(构建)→07(存储)→08(约定)→10(坑)。

## 系统思维与全库理解（新增）

- 想拆解任何大目标/设计循环任务：加载 `ai/skills/iwant-accumulation-thinking/SKILL.md`
  （时空积分：资源 · 任务 · 动作 · 数据 · 算法 · 功能在时间线/空间中的正确增量累加；含七步法、账本、停止条件）；
- 想读懂全部代码/接手陌生包：加载 `ai/skills/iwant-code-comprehension/SKILL.md`
  （三张地图、包解剖七件套、能力端到端追踪、30 分钟读包 SOP、理解矩阵、陷阱清单）；
- 配套 KB：`ai/kb/35-accumulation-thinking.md`、`ai/kb/36-code-comprehension-map.md`；
- 全库规模机器快照：`ai/kb/codebase-map.json`（`python ai/tools/codebase_survey.py` 生成）。

- 硬件/固件/带外管理（BMC/IPMI/UEFI/LPC/SMBus/PCIe/GIC/NCSI/BCM2835…）：加载
  `ai/skills/iwant-spec-library/SKILL.md`；规格书在 `E:\spec`（目录 `ai/kb/37-spec-library.md`）。
