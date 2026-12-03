# 14 — 思维起点：从现实到 Object，再到“我就是你，你中有我”

> 定位：本篇是 file-class 的**思维起点**（不是 API 手册）。它回答一个比 file 命令更底层的问题：
> 现实世界如何被抽象成 `Object`？`add_objects`/`addMe` 为什么能让“任意类”把自己的类库动态挂到
> 任意对象上？子类怎样通过覆盖 `Object` 的公共功能长出自己的独特能力？
>
> 方法：10 个迭代任务，每个只研究一个机制；每个结论必须给出 `src/` 行号证据。
> 全部迭代完成后，本篇才是完整的“思维起点”。当前进度见文末进度表。

## 0. 一句话命题

```text
现实 ──抽象──► Object（通用存在槽位）
                 │  addMe / add_objects / operator+
                 ▼
              family（“我的类库” = 我拥有的对象）
                 │  dispatch_cmd / execute / deal_cmd 沿 family 递归
                 ▼
        我就是你：我把自己挂进你；你中有我：你的 family 里有我
```

`Object` 用一组**存在论字段**（名字、时间、空间、关系、家族、状态、动作、记忆）承载现实；
用一组 **virtual 公共功能**（`my_init`/`create`/`execute`/`deal_cmd`/`do_action`/`display`…）承载行为；
`add` 机制则让“存在论”与“行为”都可以在运行时被组合、传播和覆盖。

## 1. 十个迭代任务总览

| # | 迭代问题 | 主要证据 | 产出节 |
| --- | --- | --- | --- |
| 1 | 现实如何被抽象为 `Object` 的字段？ | `src/object/object.h`、`object.cpp` | §2 |
| 2 | `Object` 到底提供了哪些公共功能？ | `object.cpp` 执行/命令/内存 | §3 |
| 3 | `addMe` 的双向链表与所有权语义是什么？ | `object.cpp:272-308` | §4 |
| 4 | `add_objects` / `add_global_objects` 的生成链怎么工作？ | `src/global/g_code.i`、`g_code_func.i`、包级覆盖 | §5 |
| 5 | 子类如何覆盖公共功能而不破坏统一性？ | `virtual` 方法面、`do_action` | §6 |
| 6 | 为什么“任意类”能调度“任意类”？ | `dispatch_cmd` 递归 `object.cpp:1546-1577` | §7 |
| 7 | “我就是你”的身份与别名机制 | `isMe`、`operator==`、`where`/`who` | §8 |
| 8 | “你中有我”的关系网如何表达 | `Orelation`、`ObjectRelation`、`relation_source` | §9 |
| 9 | 这种组合为什么可被保存与重建 | `payload`/`load_row`/`load_family`/`object_export.h` | §10 |
| 10 | 对 file-class 的方法论结论（思维起点落地） | 综合 | §11 + §12 |

> 迭代纪律：每个迭代只回答一个问题；结论必须能在当前代码里指出行号；不把“设计意图”冒充“已实现”。

## 2. 迭代 1：现实如何被抽象为 Object

### 2.1 一个存在者先有“账号”，再有“名字”

`Object::Object()` 在对象出生时分配全局自增 `id`，并给出默认名：

- `object.cpp:91` `long object_id = 0;`
- `object.cpp:94` `this->id = ++object_id;`
- `object.cpp:101-105` `name="Object"` → `name += std::to_string(object_id)`（名字天然唯一）
- `object.cpp:102-103` `alias=name`、`symbol=name`（别名/符号与名字同源）

这对应现实中的一个朴素事实：**任何东西被“指认”之前，必须先被编号与命名**。编号是存在，名字是称呼。
`myName()`（`object.cpp:173-181`）把 name/alias/id/uuid/地址一次打印出来，说明这五者共同构成“我是谁”。

### 2.2 现实的八个维度，落到 `Osetting` 的八组字段

`Object : public Osetting`（`object.h:248`）。`Osetting` 是“存在的变量集合”，它把现实抽象成：

| 现实维度 | 代码承载 | 证据 |
| --- | --- | --- |
| 身份 | `id`、`uuid`、`name`、`alias`、`symbol`、`package` | `object.h:177`、`object.h:204-208` |
| 时间 | `Otime`（start/at/end + clock）、`when()` | `object.h:132-144`、`object.cpp:1108-1111` |
| 空间 | `Orange`（range_start/amount/end）、`Ocoord(x,y,z)` | `object.h:146-152`、`object.h:164-172`；`object.cpp:849-851` |
| 关系 | `l_relation`（`ObjectRelation*` 列表）、`add_relation` | `object.h:162`、`object.h:239`；`object.cpp:183-196` |
| 类属/组合 | `family`、`exist_family`（“我的类库”） | `object.h:224-225` |
| 状态 | `udata`、`status`、`error`、`action` 位图 | `object.h:180-189` |
| 行为 | `ACTION_T action`、`Action* action_table`、虚函数面 | `object.h:184-187`、`object.h:387-446` |
| 记忆 | `my_mem`/`exist_list`、`buf`/`buf_owner`、`uuid` | `object.h:195-196`、`object.h:230-231` |

关键结论：`Object` 不是一个业务类，而是一个**通用存在槽位（slot）**。
现实里的任何东西，只要能回答“我是谁 / 我何时 / 我在哪 / 我和谁有关 / 我由谁组成 / 我处于什么状态 /
我能做什么 / 我记得什么”，就能塞进这个槽位。槽位字段是固定的，内容是空的——这正是可扩展性的来源。

### 2.3 时间与空间不是装饰，是可比较、可查询的坐标

- 时间有三态：`start_time` / `at_time` / `end_time`（`Otime`，`object.h:132-144`），
  `when()` 返回 `start_time` 指针，`cmp_time()` 做年月日时分秒逐级比较（`object.cpp:927-948`），
  `set_time()` 做范围校验后 `mktime` 归一化（`object.cpp:900-925`）。
- 空间由 `Orange`（区间：起、量、止）与 `Ocoord`（三维坐标）共同表达；`Orange` 的
  `range_start/range_amount/range_end` 是 Udata（`object.h:149-151`），意味着“空间”可以同时是
  字节区间、文件长度、像素区域、数组下标范围——**同一抽象适配多种现实**。

结论：Object 的时空字段不是记录用的注释，而是让对象可以被排序、比较、反查的**坐标系统**。

### 2.4 “我”与“我的”分离：字段是“我”，family 是“我的”

`Osetting` 里的 `family` 不是 Object 自身属性，而是它**拥有的对象列表**（`object.h:224`）。
这带来一个根本区分：

```text
Object = 我（this）
family = 我的（this->family，里面是别的 Object*）
```

现实中的“我”永远不是孤立的：人拥有器官，文件拥有内容，仓库拥有对象，命令拥有 worker。
Object 把“拥有”抽象为 `family`，于是**“我”可以动态长大**，而不需要为每种组合预定义新类型。

### 2.5 迭代 1 结论

1. `Object` 是“存在槽位”，`Osetting` 是槽位的字段清单；现实的八个维度被压缩成八组通用字段。
2. 名字/编号（id/uuid/name/alias）解决“指认”，时空坐标解决“定位”，关系与 family 解决“与他者的连接”。
3. **拥有关系（family）与自身属性（字段）被彻底分离**——这是后续 `add` 机制与动态扩展的本体论前提。

## 3. 迭代 2（待续）：Object 的公共功能清单

> 下一迭代：从 `my_init/create/my_exit` 生命周期、`execute` 执行族、`deal_cmd` 六步动作分派、
> `allot` 内存管理、`dispatch_cmd` 命令入口，逐个列出“公共能力”，并说明子类覆盖点在哪里。

## 11. 进度表

| 迭代 | 状态 | 落点 |
| --- | --- | --- |
| 1 现实→Object | ✅ 完成 | §2 |
| 2 公共功能 | ⬜ 待做 | §3 |
| 3 addMe 双向链表 | ⬜ 待做 | §4 |
| 4 add_objects 生成链 | ⬜ 待做 | §5 |
| 5 覆盖机制 | ⬜ 待做 | §6 |
| 6 递归调度 | ⬜ 待做 | §7 |
| 7 身份/别名 | ⬜ 待做 | §8 |
| 8 关系网 | ⬜ 待做 | §9 |
| 9 持久化重建 | ⬜ 待做 | §10 |
| 10 收口与接入 file-class | ⬜ 待做 | §11-§12 |

---

*本文档按迭代增量生长；每个“✅”都对应一次可复核的代码阅读与一次 commit。*
