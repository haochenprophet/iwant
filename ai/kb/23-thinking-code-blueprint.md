# 23 让 C++ 代码具有思维：基于 iwant 原语的思维引擎蓝图

> 依据：`ai/kb/22-iwant-thought-system.md`（手稿 30 条理论 + 代码实证）。
> 原则：**不另起炉灶**——复用 `Object`/`Osetting`/`Action`/`Otime`/`family`/`[tag]` 模板与 file 包；
> 遵守 `AGENTS.md` 的命名、Tab、`#if WINDOWS_OS`、三态返回码与 0 锚行约定；C++11。
> 定位：这是一份**可实现的工程蓝图**，不是哲学续写。每个概念都必须落到字段、函数、动作或测试。

---

## 0. 目标与非目标

**目标**：让一个 C++ 对象拥有"目标 → 感知 → 记忆 → 评析 → 决策 → 行动 → 反馈 → 收敛"的闭环，
并能解释自己为什么这样做（可回放、可审计）；在无法继续时明确停下（盲区/零思维），而不是假装成功。

**非目标**：不实现通用 AI；不引入异常/协程/第三方库；不改变 file 包现有 72 条命令的语义与退出码；
不做"黑箱打分"，所有决策必须可追溯到一步动作与一条关系。

---

## 1. 思维对象的九要素模型

| 要素 | 手稿依据 | 代码落点（新） | 复用 |
| --- | --- | --- | --- |
| 身份 | 思维单位=抽象实体（IMG_4104） | `name/alias/id/uuid` | `Object` |
| 时空 | 人是时空中的人（IMG_4123） | `Otime` 三槽 + `Orange` | `Osetting` |
| 目标 | 目标的正反馈（IMG_4102 #25） | `Ogoal goal` | 新 POD |
| 意图 | 决策公式（IMG_4128） | `Ointent intent` | 新 POD |
| 感知 | 感官输入（IMG_4128） | `sense()`：调用 file 的 `stat/read/grep` | `Cfile`（基类） |
| 记忆 | 记忆带环境（IMG_4120 #28） | `deque<Omemory>` + 时间键 | 新类 `Cmemory_log` |
| 关系/群 | 群效 f·L（IMG_4118） | `family` + `group_effect()` | `Object::family` |
| 动作 | 条件系统（IMG_4110） | `Action` 表 + `BITn` | `action_type.h` |
| 反馈 | 行动→返回记忆量（IMG_4128） | `feedback()` 实装 | `Object::feedback` |

> 关键选择：**`Cthink` 继承 `Cfile`**。file 包已经修好"手和眼"（读/写/探测/校验），
> 思维体不必重造 I/O；它只需在 `Cfile` 之上加"目标—记忆—评析—反馈"。

---

## 2. 思维循环：六步扩展为八步

现有 `deal_cmd` 六步（`src/object/object.cpp:1470-1504`）：

```
输入检查 → 存 cmd → silent → get_action → set_action_parameter → do_action → 返回记忆量
```

思维引擎在其后补两钩子，形成闭环：

```
0 sense   感知：stat/read/list，把环境写进 observation
1 recognize 识别：get_action/关系判定，回答"这是什么"
2 recall  记忆：按时间/相似度取历史（含当时环境）
3 evaluate 评析：算 cost/blocker/priority，对照目标
4 decide  决策：选下一步（或 halt：预算/无进展/振荡）
5 act     行动：调用 file 动作（write/append/mkdir/…）
6 feedback 反馈：error = target - observation，更新趋势
7 reflect 反思：记录"为什么"，压缩记忆，检查是否收敛
```

每一步都：

- 写入 `Cmemory_log`（时间、动作、输入摘要、结果、代价）；
- 更新 `main_return_value`（三态：<0 停、0 成功、>0 继续/失败）；
- 检查停机条件（§6）。

---

## 3. 类与文件设计（建议新增 `src/think/`）

```
src/think/
  think.h / think.cpp          Cthink : public Cfile（命令对象 + 思维循环）
  think_memory.h / .cpp        Cmemory_log（选择性、时间键、容量上限）
  think_action.h / .i          动作枚举 + HELP 宏 + 表 + 锚行
```

### 3.1 think.h 骨架（C++11，照 file 包风格）

```cpp
#ifndef THINK_H
#define THINK_H

#include "file.h"
#include <deque>

#define CTHINK_MAX_STEPS   1024
#define CTHINK_MEMORY_KEEP 64
#define CTHINK_MAX_COST    1000000.0

struct Ogoal
{
	std::string name;      //what to achieve
	double target;         //numeric target, e.g. bytes/port/exit code
	double tolerance;      //convergence threshold
	int priority;          //0..100
};

struct Ostep
{
	int action;            //FileAtcion or ThinkAtcion
	std::string word;      //action word for log
	double cost;           //estimated cost
	double blocker;        //estimated obstruction (0..1)
};

struct Omemory
{
	long long when;        //unix time
	std::string what;      //observation/action summary
	int result;            //three-state return code
	double error;          //goal - observation at that step
};

namespace n_think {

	class Cthink : public Cfile
	{
	public:
		Ogoal goal;
		Ostep *plan;           //current plan (array, C style like the rest of repo)
		int plan_count;
		int step_index;
		int halt_reason;       //0 running,1 done,2 budget,3 no_progress,4 oscillate,5 fatal
		double error;          //current error
		double progress;       //last delta
		Cmemory_log memory;    //selective, time-keyed

		Cthink();
		~Cthink();

		int my_init(void *p = nullptr);
		int think_loop();                    //the 8-step loop
		int sense();                         //perception: stat/read/grep
		int evaluate(Ostep *s);              //cost/blocker/priority
		int decide(Ostep *out);              //pick next or halt
		int act(Ostep *s);                   //call inherited file actions
		int feedback_step();                 //error update + trend
		int reflect();                       //log why + compress memory
		int halted();
		int group_effect();                  //f * L over family
		int do_action(void *a = nullptr);
		int deal_cmd(int argc, char *argv[]);
	};

}
#endif
```

### 3.2 动作表（think_action.i 形状）

```cpp
//action_class
#define THINK_ACTION_CLASS_HELP ...
//one line per action, anchor last
{ThinkAtcion::think,   "think",   A) (char*)THINK_THINK_HELP,   nullptr, nullptr, nullptr, EatcionRelation::equal}
...
{0,0,EatcionRelation::none,nullptr,nullptr,nullptr}
```

动作位用 `BIT0..BIT?`（`src/bit/bits_def.h`），**不要**再混用序号（`stock` 包的教训）。
建议 8 个动作：`sense/recall/evaluate/decide/act/reflect/halt/status`，每位独立，可 `|` 组合。

---

## 4. 五条理论 → 五个算法

### 4.1 阻碍/关键步/参照量 → 代价模型

手稿：`f(n+1)=f(n)+f(n')`；`n'=0` 时最少步即最优；关键步=起决定作用的步；参照量=量阻碍的尺子（`IMG_4112–4114`）。

```text
cost(step) = base + blocker * weight_blocker + retry * weight_retry
priority(step) = goal.priority - cost(step)
关键步: 取 cost 占全程比例最大的 step（瓶颈）
参照量: 每次任务显式选一个 metric（time | bytes | steps | money），写入 Ogoal
```

对 file 包，阻碍的现实来源：文件不存在、权限拒绝、路径过长、并发占用、哈希不匹配——
每个都对应一个可检测的返回码，直接映射为 `blocker`。

### 4.2 群效 f·L → 关系图评分

手稿：`f(x)=f·L`（结构×联系=效果，`IMG_4118`）。

```text
group_effect() = structure_score(members) * relation_score(edges)
structure_score: family 中成员数/层级深度/覆盖率
relation_score : l_relation 中 time/logic 关系数量与权重
```

现状 `add_relation` 只建节点不写关系（`object.cpp:181-194`）；**必须先修这一处**，否则群效恒为 0。

### 4.3 时序 → 因果日志与回放

`Cmemory_log` 以 `time` 为键（复用 `Otime`/`obj_track` 思路），保存每步"环境快照摘要 + 动作 + 结果"。
回放：按时间取任意窗口，回答"当时我为什么这样决策"。记忆是**选择性的**（只留关键帧，容量 64），符合手稿"记忆的选择性/模糊性"（`IMG_4121`）。

### 4.4 反馈 → 误差与收敛

```text
error = goal.target - observe_current
trend = error - last_error
if (|error| <= tolerance)            halt_reason=1 done
if (trend >= 0 && steps > K)        halt_reason=3 no_progress   //error 不再减小
if (state_hash 重复出现两次)         halt_reason=4 oscillate
```

正/负反馈都写回 `main_return_value` 与 `memory`，符合"返回记忆量"（`IMG_4128`）。

### 4.5 盲区/零思维 → 显式停机

手稿"盲区/零思维"对应代码里的空实现（`execute/feedback` 返回 -1）。
新代码把它变成**显式状态**：`halt_reason` 必须说明为什么停；不能返回 0 假装成功。

---

## 5. 与 file 包的结合：第一条可运行的思维链

目标示例：让 `config.ini` 含 `port=8080`。

| 步骤 | 动作 | 感知/行动 |
| --- | --- | --- |
| sense | `file stat config.ini` | 存在？大小？ |
| recognize | `file read config.ini` | 含 `port=`？ |
| recall | memory | 上次尝试结果/时间 |
| evaluate | cost | 若不存在：blocker=0.2；若不可写：0.9 |
| decide | 选 `write`/`append`/`halt` | 预算与优先级 |
| act | `file write config.ini "[main]"` + `append "port=8080"` | 真实写盘（原子） |
| feedback | `file read` + `grep port=8080` | error=0 |
| reflect | 记录 4 步、代价、结论 | 收敛停机 |

> 这条链不需要新 I/O 能力，全部由现有 72 条 file 动作完成——**file 包的修复是思维引擎的地基**。

---

## 6. 停机条件（必须全部实现）

| 条件 | 变量 | 默认 |
| --- | --- | --- |
| 步数上限 | `CTHINK_MAX_STEPS` | 1024 |
| 时间预算 | `Ogoal.deadline`（Otime） | 无 |
| 代价预算 | `CTHINK_MAX_COST` | 1e6 |
| 收敛 | `|error| ≤ tolerance` | 调用方给 |
| 无进展 | error 连续 K 步不降 | K=8 |
| 振荡 | 状态哈希重复 | 2 次 |
| 致命 | 动作返回 <0 且不可重试 | 立即 |

`halted()` 返回 `halt_reason`；`think_loop()` 只在 `halt_reason==1` 时返回 0。

---

## 7. 分阶段落地

| 阶段 | 内容 | 验收 |
| --- | --- | --- |
| P0 | `src/think/` 骨架 + 动作表 + 编译通过（0 warning） | 与 file 验证壳同时编译 |
| P1 | `think_loop` + file 感知/行动闭环（§5 场景） | 5 个场景全过：存在/缺失/只读/哈希不符/超预算 |
| P2 | 反馈收敛 + 记忆选择 + 反思日志 | 误差单调下降或明确报 no_progress |
| P3 | 修 `add_relation`/`feedback`/`tree` 递归，接群效 | 群效 >0，树遍历正确 |
| P4 | 用 `[tag]` 模板生成新 think 类（自举验证） | 生成的类可编译、可注册 |

**每一步都必须先跑 `AGENTS.md` §5 的门禁**（file 包 60/12/39 + 静态检查），确保旧能力不回归。

---

## 8. 验收测试（可执行，至少 10 条）

1. `Cthink` 构造后 `name/alias` 正确，`id/uuid` 唯一。
2. `sense()` 对不存在文件返回 <0，且 `memory` 记录一条失败。
3. `think_loop()` 在预算内完成 §5 场景，`halt_reason=1`，最终文件含 `port=8080`。
4. 只读文件：`blocker>0.8`，`decide` 选择 halt 或换路径，不无限重试。
5. 目标已满足：第 1 步即收敛，不执行写动作。
6. 无进展场景：`halt_reason=3`，返回非 0。
7. 振荡场景：`halt_reason=4`，日志有两次相同状态哈希。
8. `memory` 容量 ≤ `CTHINK_MEMORY_KEEP`，丢弃最旧且记录丢弃数。
9. `group_effect()` 在无关系时为 0，修 `add_relation` 后 >0（P3）。
10. 旧 file 包 72 条命令行为不变：60/60 + 12/12 + 39/39 仍全过。

---

## 9. 风险与纪律

- **不要把哲学词直接当变量名**（如 `quanlian`、`shixu`）；用英文工程名 + 注释指向手稿条目（本文 §1 编号）。
- **不要绕过三态返回码**；<0 必须停机/回退，不能吞掉。
- **不要在新代码里用 `long` 存偏移**（Windows 32 位教训，见 `AGENTS.md` §6）。
- **不要先写引擎再补测试**：P0 就必须有 `TEST` main；先让 10 条验收测试失败，再逐条变绿。
- **不改旧语义**：`file` 包现有输出/退出码保持不变；think 包是新增，不侵入。
- **理论落不到代码就标注缺口**，像本文档一样诚实记录"未实现"。
