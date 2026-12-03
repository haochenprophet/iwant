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

## 3. 迭代 2：Object 的公共功能清单——统一协议，留出覆盖点

Object 的公共功能不是“工具箱”，而是五份**协议**：生命周期、执行、动作、内存、命令入口。
每份协议在基类给出默认实现（多为 `-1`/`0` 的“什么都不做”），子类用 C++ 覆盖它，就完成了“个性化”。

### 3.1 生命周期协议：my_init / create / my_exit / my_clear

- 默认实现都是“无操作”：`my_init` 返回 `-1`（`object.cpp:1505-1511`）、`create` 返回 `-1`
  （`object.cpp:1501-1504`）、`my_exit` 返回 `0`（`object.cpp:1513-1519`）、`my_clear` 返回 `0`
  （`object.cpp:1521-1527`）；`clear()` 只是转发到 `my_clear()`（`object.cpp:1529-1532`）。
- 构造期由基类 `Object::Object()` 负责“存在槽位”初始化（id/name/alias/family 等，
  `object.cpp:92-136`），**不**调用 virtual `my_init`；派生类构造器自己调用 `this->my_init()`。
  证据：`Cobject::Cobject() { this->my_init(); }`（`object.cpp:168-171`）、
  `Cfile::Cfile() { this->my_init(); }`（`src/file/file.cpp:96-99`）。
- 每个包的第一件事都是覆盖 `my_init` 写身份：`Ccode::my_init`（`src/code/code.cpp:16-32`）、
  `Cfile::my_init`（`src/file/file.cpp:73-92`）、`Ccstdio::my_init`（`src/cstdio/cstdio.cpp:5-10`）。

结论：生命周期是**两段式**——基类构造负责“存在”，派生类 `my_init` 负责“成为什么”。

### 3.2 执行协议：execute 重载族 + ex_func 函数表

`execute` 有十几组重载，本质是三条执行路径：

1. **对象执行**：`execute()` 默认 `-1`（`object.cpp:488-494`）；`execute(Object*)` 转发到目标
   （`object.cpp:496-500`）。
2. **家族寻址执行**：`execute(Object* o, obj_name, fun_name, p, new_thread)`
   遍历 `o->family`，按 `isMe(obj_name)` 找到对象后调用其 `execute(fun_name, p, new_thread)`；
   若全家族都没命中，则回退到本对象 `ex_func` 里的 `runcmd`（`object.cpp:507-536`，回退见 `:534`）。
   这就是“**一个对象可以命令它家族里的任意成员**”的最小闭环。
3. **裸函数执行**：`execute(void*)` 转 `func()`（`object.cpp:546-549`）；`execute(MyFunc)` /
   `execute(ObjectFunc)` 直接调用函数指针，`new_thread==true` 时 `std::thread(...).detach()`
   （`object.cpp:574-591`）；`execute(fun_name)` 在 `this->ex_func` 表中按名查找并 `runMe`
   （`object.cpp:607-621`）。

`ex_func` 是对象私有的“函数库”，`add_ex_func(name, MyFunc)`（`object.cpp:351-356`）注册，
基类构造器已预置 `objec_func`、`runcmd` 两个函数（`object.cpp:107-108`）。
结论：执行协议的扩展点是 `ex_func` 表（运行时添加函数）与 `execute` 覆盖（编译期改语义）。

### 3.3 动作协议：deal_cmd 六步 + 位图分派 + do_action 覆盖

`deal_cmd(argc, argv, action, action_count, min_input)` 是项目唯一的“决策骨架”
（`object.cpp:1579-1623`）：

```text
step1 检查输入下限        :1583-1588
step2 保存 cmd.argc/argv  :1590-1592
step3 解析 silent 开关     :1594-1595
step4 查动作表得到 action :1597-1600
step5 set_action_parameter:1602-1607   ← virtual，子类可自定义参数解析
step6 do_action(action)   :1609-1610   ← virtual，子类实现动作
```

配套机制：
- 动作位图 `ACTION_T action` + 动作表 `Action* action_table`（`object.h:184-187`），
  `is_action()` 支持 16 种位关系（`object.cpp:975-993`），`deal_action()` 遍历表、位命中就分派
  （`object.cpp:995-1006`）。
- 动作表以全零行收尾：`is_action_end()`（`object.cpp:1024-1028`）；`action_help()` 打印帮助
  （`object.cpp:1030-1041`）。
- **覆盖点**：`set_action_parameter`（默认 0，`object.cpp:1008-1014`）与 `do_action`
  （默认 0，`object.cpp:1016-1022`）都是 virtual（`object.h:387-388`）。包类覆盖这两个方法，
  就把“公共的命令协议”变成了自己的命令集。

### 3.4 内存协议：allot / delete_allot / buf_owner

- `allot(size, void**)` 用 `new char[size]`，失败捕获异常返回 0（`object.cpp:623-653`）；
- 扩容 `allot(old, addr, new, mem_cpy)`：只有变大才 `new`，需要时 `memcpy`，再释放旧块
  （`object.cpp:655-677`）；
- 对象自带 `buf` 与 `buf_owner`：`allot(size, buf_owner)` 先释放旧 `buf` 再分配，`buf_owner`
  用来防止“别人释放我的内存”（`object.cpp:679-698`；字段见 `object.h:195-196`）。

结论：内存协议把“谁分配、谁释放、释放谁的”用 `buf_owner` 表达，避免跨对象析构踩踏。

### 3.5 命令入口协议：dispatch_cmd / dispatch_runme / runme / transfer

- `dispatch_cmd(argc, argv)`（`object.cpp:1546-1577`）是程序真正入口：
  1. `argc<2` 返回错误（`:1549`）；
  2. `argv[1]=="runme"` 特殊走 `dispatch_runme(argv[2], ...)`（`:1550`，注释自称 “!!magical”）；
  3. `isMe(argv[1])` 命中自己 → `deal_cmd(argc-1, &argv[1])`（`:1552-1559`）；
  4. 否则若 `family` 非空，**逐个让家族成员递归 `dispatch_cmd`**（`:1561-1574`，见迭代 6）。
- `dispatch_runme`（`object.cpp:1422-1442`）：先 `this->runme`，未命中再递归 family。
- `runme(myname, p)`（`object.cpp:1449-1490`）是一张“文本名 → virtual 方法”的大分派表：
  `"go"→go`、`"task"→task`、`"help"→help`、`"who"→who` … 40 余条；
  因此任何对象都能被一个字符串调用其能力，且子类覆盖同名 virtual 即改变行为。
- `transfer(myname, p, o)`（`object.cpp:1444-1448`）：把调用显式转交给另一个对象，
  是“我就是你”的直接语法（详见迭代 7）。

### 3.6 迭代 2 结论：公共功能即“可被覆盖的协议”

| 协议 | 基类默认 | 子类覆盖点 | 动态扩展点 |
| --- | --- | --- | --- |
| 生命周期 | `my_init` 返回 -1 | 包类 `my_init` 写身份/初始化 | 构造后可再 `my_init` |
| 执行 | `execute()` 返回 -1 | 覆盖 `execute`/`func` | `add_ex_func` 注入函数 |
| 动作 | `do_action` 返回 0 | 覆盖 `do_action`/`set_action_parameter` | `set_action` 换动作表 |
| 内存 | `allot` 通用堆分配 | 覆盖分配策略 | `buf_owner` 所有权标记 |
| 命令 | `deal_cmd` 六步 | 覆盖第 5/6 步 | `dispatch_runme` 文本分派 |

> 一句话：**Object 把“统一”做在协议上，把“独特”留给覆盖；把“组合”留给下一步的 add 机制。**

## 4. 迭代 3：addMe 双向链表——“类库”是引用账本，不是所有权池

`addMe` 是整个对象宇宙**唯一的写入原语**：一次调用，正反两本账同时登记。所有图查询、调度、
序列化都建立在它维护的链表之上。

### 4.1 一条语句，两本账

```cpp
// object.cpp:272-279
void Object::addMe(Object *o)
{
    if (o && o != this) {
        this->family.push_back(o);        // 我的类库：我拥有 o
        o->exist_family.push_back(this);  // 谁的类库里有我：o 属于 this
    }
    else this->family.push_back(this);    // 允许把自己加入自己
}
```

- `family`（`object.h:224`）：**我拥有的对象列表**（正向账本）。
- `exist_family`（`object.h:225`，注释 “class exist other family for removeMe from other class”）：
  **谁拥有我**（反向账本）。它存在的唯一目的，就是将来能把“我”从那些父对象的 family 里移除。
- 生成代码里的调用形态是 `p->addMe(g_action.where())`（`src/global/g_code_func.i:5`）：
  目标对象 `p` 把全局对象 `g_action` 加进自己的类库。方法名 `addMe` 读作“把参数加进我”，
  数据流方向是 **p ← g_action**。

### 4.2 所有权语义：family 不拥有内存，只拥有引用

- 析构器只 `family.clear()`（`object.cpp:143`），**从不 delete 家族成员**；
- `my_mem`/`exist_list` 的内存关系也是同样两本账（`object.cpp:358-391`），但那是“托管内存”，
  与 `family` 的“对象引用”刻意分开。

结论：`family` 是**引用注册表**，不是对象池。父对象死亡不会杀子对象；子对象死亡也不会自动
从父对象的 family 里消失——生命周期由使用者负责，这正是动态组合的灵活性与风险来源。

### 4.3 删除的三条不对称规则（必须记住）

| 操作 | 效果 | 证据 |
| --- | --- | --- |
| `addMe(o)` | `this->family += o` 且 `o->exist_family += this`（双向） | `object.cpp:272-279` |
| `removeMe(item)` | 只从 `this->family` 删，**不**改对方的 `exist_family` | `object.cpp:291-294` |
| `remove_exist_family()` | 遍历 `exist_family`，让每个父对象 `removeMe(this)`，再清空自己 | `object.cpp:296-308` |

所以“干净的解除”必须由**子对象发起** `remove_exist_family()`；直接父对象 `removeMe()` 会留下
不对称的反向账本。析构器里的注释（`object.cpp:150` `//this->remove_exist_family();// error exception !!`）
说明作者故意不在析构时反向清理：父对象可能先于子对象析构，此时访问父对象是未定义行为；
于是选择 `exist_family.clear()`（`:151`）只保证自己不留悬垂引用。**代价**：若子对象先死、
父对象后死，父对象 family 里会留下悬垂指针——使用约定是“子对象死亡前自己 remove_exist_family()”。

### 4.4 自引用与重复：灵活性的两个副作用

- **允许自引用**：`addMe(this)` 走 `:278`，对象把自己放进自己的 family。这是“我命令我自己”
  / 递归组合的入口；但 `dispatch_cmd`（`:1561-1574`）与 `dispatch_runme`（`:1431-1440`）
  沿 family 递归时**没有 visited 集合或深度上限**，自引用或环会导致无限递归（迭代 6 会再验证）。
- **不做去重**：同一个对象可以被 `addMe` 多次，family 里出现多份；`my_family` 计数
  （`:393-405`）与调度都会按份数执行。需要唯一性时由调用方保证，类库本身不检查。

### 4.5 `operator+` 只是语法糖，且当前未被使用

`object.h:449-451` 把加法/减法绑定到 add/remove：

```cpp
void operator+(Object *o) { this->addMe(o); }    // a + b  等价 a.addMe(b)
void operator-(Object *o) { this->removeMe(o); } // a - b
```

但全仓库检索显示它基本没有调用点（只命中声明本身）。它返回 `void`，无法链式 `a + b + c`，
所以“加类库”实际都走 `addMe`/`add_objects`。结论：糖在，语法未落地，不要把它当主要扩展方式。

### 4.6 一条 add 撑起的整张图

`family` 链表的读者（全部只读，不负责生命周期）：

- 遍历显示：`sort_family`（`object.cpp:310-322`）、`my_family`（`:393-405`）；
- 家族执行：`execute` 的 family 扫描（`:516-533`）；
- 命令下钻：`dispatch_cmd`（`:1561-1574`）与 `dispatch_runme`（`:1431-1440`）；
- 反向关系查询：`relation_source` 递归 family（`:254-261`）；
- 序列化：`export_family` 导出“子对象 + 下一兄弟”行（`src/object/object_export.h:39-58`），
  重建时 `load_family` 再逐条 `addMe`（`object.cpp:854-872`）。

> 一句话：**add 一次，图就长一寸；family 是关系，exist_family 是退路。**

### 4.7 迭代 3 结论

1. `addMe` 是双向登记：父的 `family`（我的）与子的 `exist_family`（谁拥有我）。
2. `family` 只存引用，不拥有生命周期；删除是不对称的，干净拆除必须由子对象
   `remove_exist_family()` 发起。
3. 自引用与重复被允许且无环检测——灵活，但调用方必须自律。
4. `addMe` 是对象宇宙唯一写入原语；显示、执行、调度、反查、序列化全部读它。

## 5. 迭代 4：add_objects 生成链——把“世界”装进一个对象

迭代 3 的 `addMe` 是单点写入；`add_objects` 是它的**批量封装**：一个函数一次把某个包（或整个
全局宇宙）的所有对象挂到目标对象的 family 上。这条链由“模板 + 代码生成器”生产，不是手写。

### 5.1 生成链全景：一行模板长成 62 行挂载代码

```text
src/template/temp_def.h:10   ADD_ME_TEMP  "\tp->addMe(g_[tag].where());\n"
        │  Ccode::create_action（src/code/code.cpp:97-105）逐个类替换 [tag] 并追加
        ▼
src/<pkg>/<pkg>_g_code_func.i   void <pkg>_add_objects(Object *p) { p->addMe(g_xxx.where()); ... }
        │  全局模式：g_code.i 声明 62 个 g_xxx 实例（src/global/g_code.i:5-67），
        │  全局模式：g_code_func.i 生成 62 条 addMe（src/global/g_code_func.i:3-69）
        ▼
src/global/g_code.h:4           void add_objects(Object *p);
Object::add_global_objects(p)   { add_objects(p); }   // object.cpp:281-284
Object::add_global_objects()    { this->add_global_objects(this); } // object.cpp:286-289
```

关键代码事实：
- 全局函数外壳由 `G_CODE_ADD_OBJECT`（`src/code/code.h:36`）生成，包级外壳由
  `G_CODE_ADD_OBJECT_PACKAGE`（`code.h:43`，名 `<pkg>_add_objects`）生成；
- 头文件声明由 `G_CODE_ADD_OBJECT_H` / `G_CODE_ADD_OBJECT_H_PACKAGE`（`code.h:37,44`）生成；
- 函数体的开括号在 `Ccode::create_head`（`code.cpp:167-183`），闭括号在 `Ccode::create_tail`
  （`code.cpp:225-231`），中间每一行 addMe 由 `Ccode::create_action` 追加（`code.cpp:97-105`，
  模板 `ADD_ME_TEMP` 见 `temp_def.h:10`）；
- **Object 自己 include 了整个宇宙的头文件**：`object.cpp:4`
  `#include "global/g_code.i"//for Object::add_global_objects()`。因此任何 `Object` 都天然知道
  62 个全局对象的存在——这是“一键挂载全宇宙”能成立的结构前提，也是最强的耦合点。

### 5.2 三种粒度的挂载

| 粒度 | 调用 | 实际效果 | 证据 |
| --- | --- | --- | --- |
| 单个对象 | `p->addMe(g_xxx.where())` | family +1，双向登记 | `object.cpp:272-279` |
| 全宇宙（62 个） | `p->add_global_objects()` | 62 个全局单例全挂到 p 的 family | `object.cpp:281-289`、`g_code_func.i:5-67` |
| 单包类库 | `<pkg>_add_objects(p)`（生成函数） | 只挂该包对象 | `cstdio_g_code_func.i:3-69`、`code.h:43` |

> 注意：62 个全局对象之间**不互相 addMe**。层级是“根对象 → 62 个全局对象”，每个全局对象
> 各自再持有包内对象；这不是全连接图，而是一棵两层起步的树。

### 5.3 包级“覆盖”钩子：意图是扩展，现实是静态钩子

四个包实现了与基类同名的 `add_global_objects`：

- `Ccstdio::add_global_objects`（`src/cstdio/cstdio.cpp:21-24`）→ `cstdio_add_objects(p)`
- `Ccstdlib::add_global_objects`（`src/cstdlib/cstdlib.cpp:21-23`）
- `Ccmath::add_global_objects`（`src/math/cmath.cpp:19-21`）
- `Cmessage::add_global_objects`（`src/message/message.cpp:21-23`）

但必须如实指出三个 gap：
1. 基类方法**不是 virtual**（`object.h:262-263`），派生类的同名函数是**隐藏**（name hiding），
   不是多态覆盖；通过 `Object*` 调用仍然执行全局 `add_objects`；
2. 全仓库**没有调用点**（除定义本身）；唯一运行时挂载调用是 `code.cpp:971`
   的 `CODE_TEST` 测试 main；验证 harness 直接 `c.deal_cmd(...)`（`ai/code-package/validation/harness_main.cpp:16`），
   并不执行 `add_global_objects`；
3. 运行中的 `code_cli.exe` 因此并没有真的挂载 62 个全局对象——`add_objects` 链路目前是
   “可用的手动钩子 + 代码生成产物”，不是自动装载器。

> 这是本迭代最重要的诚实结论：**设计意图（PackageLoader）> 当前实现（生成好的函数没人调用）**。
> 真要让任意类扩展任意类，下一步不是再加模板，而是给入口加一次显式挂载（见 §11 路线）。

### 5.4 为什么叫 add_objects 而不是 add_classes

`add_objects` 挂的是**对象实例**（`g_xxx` 单例），不是类定义。对象携带自己的 family，
所以挂一个全局对象就等于挂它的整棵子树——**挂对象 = 挂世界**。这与“我就是你”一致：
我把我的世界交给你，你通过一次 add 就继承了我的全部词汇。

### 5.5 迭代 4 结论

1. `add_objects`/`add_global_objects` 不是魔法，是“模板 + 代码生成 + 一行 addMe”的产物；
2. 三种粒度（单对象 / 全宇宙 / 单包）共享同一个 `addMe` 写入原语；
3. 包级 `add_global_objects` 钩子目前是**静态隐藏**而非多态覆盖，且无调用点；
4. `Object` 通过 `#include "global/g_code.i"` 与全宇宙强耦合——简单，但决定了“挂载必须由
   根对象发起、且只需一次”的启动模型。

## 6. 迭代 5：覆盖机制——61 个 virtual 动词，子类只改写自己那一个

“公共功能”之所以能被覆盖而不破坏统一性，靠的是两件事：**虚函数面**（行为词汇表）与
**动作表**（把命令行字符串映射成位）。本迭代把这两件事拆开看。

### 6.1 虚函数面：Object 预置了 61 个“可覆盖动词”

`object.h:387-446` 连续声明了 **61 个 `virtual` 方法**（实测 `Select-String '^\s*virtual '` 计数），
按语义可分四组：

| 组 | 代表方法 | 默认实现 |
| --- | --- | --- |
| 生命周期 | `my_init`、`create`、`my_exit`、`my_clear`、`deal_cmd` | -1 / 0（无操作） |
| 执行 | `execute` 重载、`func`、`runme`、`transfer` | -1 或转交 |
| 动作/显示 | `set_action_parameter`、`do_action`、`display`、`help`、`deploy` | 0 / 打印 |
| 领域语义（预留） | `url/style/image/audio/video/get/ui/vray/event/task/transaction/commit/interrupt/callback/exception/message/feedback/past/rollback/previous/future/next/reservation/current/condition/depend/environment/context/secure/go/different/question/before_object/after_object/copy` | 多为 -1 或 0 |

这不是“面向对象教科书式的接口”，而是一张**行为词汇表**：作者先把现实里“对象可能做的事”命名成
动词（看/听/问/回滚/预约/安全/上下文…），默认什么都不做，谁需要谁覆盖。

### 6.2 最核心的覆盖点：do_action

`Object::do_action(void*)` 默认直接返回 0（`object.cpp:1016-1022`）。包类把它覆盖成
“位值 → 具体成员函数”的分派表：

- `Cfile::do_action`（`src/file/file.cpp:794-860+`）：30 余条 `if (this->action == (ACTION_T)FileAtcion::xxx)`
  分派 `cat/copy/create/rm/rn/exist/size/merge/replace/compare/different/insert/checksum/crc/md5/
  find/list/swap/write/append/truncate/touch/stat/type…`；
- `Ccode::do_action`（`src/code/code.cpp:668-689`）：18 条 `else if` 分派
  `lang/tokenize/parse/store/check/ir/gen/verify/debug/selfhost/repair/actiongen/scan/opt/tree/tree_find/vcs`；
- 其余真实覆盖：`Curi::do_action`（`src/uri/uri.cpp:951`）、`Chttp::do_action`（`http.cpp:455`）、
  `Cftp::do_action`（`ftp.cpp:408`）、`Csmtp::do_action`（`smtp.cpp:372`）、`Cmy_sql::do_action`
  （`my_sql.cpp:499`）、`Cstock_db`（`stock_db.cpp:1078`）、`Crelation`（`relation.cpp:251`）、
  `Ckeywords`（`keywords.cpp:291`）、`Cmain`（`main.cpp:61`）。

模式统一：**先比较 `this->action` 位，再调用成员函数，最后 `set_main_ret(...)` 把结果交回 main**。
覆盖不改变“动作协议”（`deal_cmd` 六步），只改变“动作做什么”。

### 6.3 参数解析的覆盖点：set_action_parameter

`Object::set_action_parameter` 默认 0（`object.cpp:1008-1014`）；7 个包覆盖它把 `argv` 解析成
自己的字段：`Cfile`（`file.cpp:878`）、`Curi`（`uri.cpp:816`）、`Chttp`（`http.cpp:271`）、
`Cftp`（`ftp.cpp:314`）、`Csmtp`（`smtp.cpp:258`）、`Crelation`（`relation.cpp:226`）、
`Ccmos`（`cmos.cpp:166`）。

对应 `deal_cmd` step5（`object.cpp:1602-1607`）：参数解析失败即打印 action_help 并返回 -1，
所以覆盖参数解析器就同时获得了“自己的用法错误处理”。

### 6.4 deal_cmd 的覆盖：两种风格

全仓库 15 个类覆盖了 `deal_cmd(int, char**)`。代表两种风格：

1. **复用六步骨架**：`Cfile::deal_cmd`（`file.cpp:1227-1262`）把基类六步手动展开——
   检查输入、存 `cmd`、silent、用 `file_action` 表查动作、`set_action_parameter`、`do_action`。
   形状与 `Object::deal_cmd(argc,argv,action,count,min)`（`object.cpp:1579-1623`）完全同构，
   只是把手写动作表 `file_action` 传进去。
2. **整体重写入口**：`Ccode::deal_cmd`（`code.cpp:690+`）先处理 `help`/`--json`，再把
   `vcs` 的剩余参数塞进 `s_args` 后直接 `do_action()`，绕开通用六步——因为 code 包有
   子命令树，需要自己的路由。

结论：覆盖 `deal_cmd` 是“换掉协议的第一行”，但只要保持 `return` 语义与 `set_main_ret`，
外部调用者看不出差异。

### 6.5 动作表：把字符串变成位

- `ACTION_T` 是 `unsigned long long`（`src/action/action_type.h:4`），位 0 保留给 none；
- `Action` 行包含 `action_class`、位值 `t`、关系 `r`、`action` 指针、名字、帮助
  （`action_type.h:34-45`）；
- 表以全零行收尾：`is_action_end()` 判断 `t==0 && action_class==0 && name==nullptr`
  （`object.cpp:1024-1028`）；
- `get_action()` 线性扫描找到名字对应位（`object.cpp:1043-1064`）；
- `is_action()` 支持 16 种关系（等/大于/位与/位或…，`object.cpp:975-993`）；
- `deal_action()` 遍历表，位命中就调用 `do_action(a[i].action)`（`object.cpp:995-1006`）——
  这是“数据驱动分派”的入口，但包类普遍选择自己覆盖 `do_action` 而不是用 `deal_action`。
- 表来自 `*_action.i`（如 `src/file/file_action.i:8+`、`src/code/code_action.i`），
  一个翻译单元包含一次（`file_action.i:5` 注释）。

### 6.6 覆盖机制的两条定律与一个代价

**定律 1：覆盖不改变协议**——返回值仍是 `<0 不做/失败、==0 成功、>0 结果/失败`；`do_action`
必须自己 `set_main_ret` 才能让 main 拿到退出码；`deal_cmd` 覆盖仍要保证 help/错误路径可用。

**定律 2：覆盖是局部替换**——基类默认“什么都不做”（-1/0），子类只覆写自己关心的动词；
未覆盖的动词保持安全无操作。因此“给任意类增加能力”= 覆写对应 virtual，不需要修改基类。

**代价：动作**新增**仍是半开闭**——`do_action` 用 `if/else if` 链而非查表函数指针，新增一个动作要同时改：
枚举（`*Atcion`）、动作表行（`*_action.i`）、`do_action` 分支、帮助文本、测试。也就是：
> 对“覆盖”开放，对“新增动作”仍需改类。

### 6.7 迭代 5 结论

1. `Object` 的行为扩展靠 61 个 virtual 动词，默认无操作；
2. 包类通过覆盖 `do_action`（13 处）与 `set_action_parameter`（7 处）实现各自命令集；
3. `deal_cmd` 有“复用六步”与“整体重写”两种覆盖风格，`Cfile` 属前者、`Ccode` 属后者；
4. 动作表把字符串映射成位，但包类普遍绕过 `deal_action` 直接写 `do_action` 分支——
   简单直接，代价是新增动作需五处同改（半开闭）。

## 7. 迭代 6：递归调度——一条命令如何被整棵家族树接住

迭代 3-5 讲的是“怎么长”（add）与“怎么改”（override）。本迭代讲“**怎么找**”：命令进入对象后，
如何沿着 family 一路下沉，直到某个对象认领它。这是“任意类可以调用任意类”的运行时通路。

### 7.1 dispatch_cmd：三步路由

`Object::dispatch_cmd(argc, argv)`（`object.cpp:1546-1577`）的逻辑只有三段：

```text
① argc<2            → 返回错误（:1549）
② argv[1]=="runme"  → dispatch_runme(argv[2], &cmd)   // 特殊通道（:1550）
③ isMe(argv[1])     → this->deal_cmd(argc-1, &argv[1]) // 自己认领（:1552-1559）
④ 否则 family 非空  → 对每个成员 o 递归 o->dispatch_cmd(argc, argv)（:1561-1574）
⑤ 全都没接住         → 返回 -1（:1576）
```

注意两个细节：
- 递归时 **argv 原样传递**（`o->dispatch_cmd(argc, argv)`，`:1571`），所以每个成员看到的是
  同一条命令词；谁认领谁执行，不会逐层改写命令。
- 递归**没有 visited 集合、没有深度上限**（`:1561-1574`）。迭代 3 说过 `addMe(this)` 合法，
  所以“自己挂自己”会让这条递归无限展开——这是“我就是你”最危险的用法。

### 7.2 dispatch_runme：先问自己，再问家族

`Object::dispatch_runme(myname, p)`（`object.cpp:1422-1442`）：

```text
ret = this->runme(myname, p);
if (ret != -1) return ret;      // 自己认领就结束
if (family.empty()) return -2;  // 空家族：明确返回 -2
遍历 family：递归 dispatch_runme；ret != -1 就返回（:1437-1439）
```

返回值是三态语义的细化：`-1` 表示“没找到/不处理”，`-2` 表示“家族为空”，其余为处理结果。
这与“命令下行”不同：`dispatch_cmd` 用 `deal_cmd` 认领，`dispatch_runme` 用 `runme` 认领。

### 7.3 runme：文本名 → virtual 方法的大分派表

`Object::runme(void *myname, void *p)`（`object.cpp:1449-1498`）是 40 余条字符串比较：

```cpp
if (strcmp(myname,"go")==0) return this->go(p);
if (strcmp(myname,"task")==0) return this->task(p);
if (strcmp(myname,"help")==0) return this->help(p);
...
if (strcmp(myname,"execute")==0) { if (p) return this->execute(p); else return this->execute(); }
if (strcmp(myname,"system")==0) { if (p) return system((char*)p); AT_LINE; return -1; }
return -1;  // 不认识的动词
```

因此任何对象都能被一个**字符串**调用其能力（`help`/`task`/`past`/`future`/`secure`/`system`…），
而子类覆盖同名 virtual 就改变该词的语义。

实测：`runme` **没有任何包级覆盖**（全仓库 4 处 `::runme(` 中 3 处属于 `Udata`/`Cmyfunc`/
`Ctree_func` 等其它类，另 1 处是 `Object` 定义）。这意味着：
> 想给所有对象新增一个文本动词，必须改 `Object::runme` 本身——这条扩展轴是关闭的。

### 7.4 transfer：显式转交（“我就是你”的直接语法）

`Object::transfer(myname, p, o)`（`object.cpp:1444-1448`）：

```cpp
if (o) return o->runme(myname, p);  // 有目标：目标执行
return this->runme(myname, p);      // 无目标：自己执行
```

它是唯一一个“把调用权显式交给另一个对象”的 API；`transfer` 本身 virtual，但**0 处包级覆盖**
（全仓库唯一命中是定义本身）。结论：接口在，使用面还没打开。

### 7.5 跨类执行的活样本：Ccode ↔ Cpath 的回调

代码生成器 `Ccode::create_cmd`（`src/code/code.cpp:232-247`）里有一行被注释标为
“Cross-class execute method”：

```cpp
p.s_url = argv[argc];
p.list_s(0);
p.execute((Object *)this);   // code.cpp:246：Ccode 把自己交给 Cpath
```

`Cpath::execute(Object *o)`（`src/path/path.cpp:274-286`）的覆盖实现是：

```cpp
for (it = name_list.begin(); it != name_list.end(); ++it) {
    ...
    ret = o->execute((void*)*it);   // path.cpp:282：用传入对象的 execute 回调整它
    if (ret != 0) break;
}
```

于是形成闭环：**Ccode 把 `this` 交给 Cpath → Cpath 用 `o->execute((void*)word)` 回调 Ccode →
Object::execute(void*) 转发到 `Ccode::func`（`code.cpp:109-117`）→ `create_action` 生成代码**
（`code.cpp:75-107`）。两个不同类没有继承关系，却通过 `execute(Object*)`/`execute(void*)`
互相调用对方的 virtual——这正是“我就是你，你中有我”在运行时的具体形态。

### 7.6 现实检查：递归路由在测试路径里没有被走到

- `dispatch_cmd` 全仓库只有一个调用点：`src/code/code.cpp:973`，位于 `#if CODE_TEST` 的测试 main；
- 验证 harness 直接调用 `c.deal_cmd(argc, argv)`（`ai/code-package/validation/harness_main.cpp:16`），
  根本不经过 `dispatch_cmd`/`dispatch_runme`。

所以今天的 `code_cli.exe` 走的是“单对象 deal_cmd”，不是“家族树递归认领”。
递归调度是**已实现但未被生产入口使用**的能力（与迭代 4 的 add_objects 处境相同）。
这解释了为什么“任意类扩展任意类”在文档里成立、在日常执行里却感受不到：缺的不是机制，是入口。

### 7.7 迭代 6 结论

1. 对象宇宙有三张调度网：**命令网**（`dispatch_cmd`→`deal_cmd`）、**文本动词网**
   （`runme`→virtual）、**显式转交**（`transfer`→`runme`）；
2. 前两张网都能沿 family 递归，“任意类认领任意命令”理论成立；
3. 三张网都有“半开闭”问题：`runme`/`transfer` 无包级覆盖、`dispatch_cmd` 无生产入口；
4. 递归无环检测 + 允许自引用 = 灵活但危险的组合，使用前必须保证 family 是树/无环；
5. 真正跨类互调的活样本是 `Ccode ↔ Cpath` 的 `execute(Object*)` 回调，而不是 `dispatch_cmd`。

## 8. 迭代 7：身份与别名——“我就是你”的名字层实现

“任意类扩展任意类”能成立，前提之一是**对象可被指认**。Object 的身份不是单层，而是四层：
地址、id、uuid、name/alias。每层解决不同粒度的“我是谁”，也各自打开一种“我就是你”。

### 8.1 四重身份

| 层 | 字段/方法 | 生命周期 | 证据 |
| --- | --- | --- | --- |
| 地址 | `this`；`where()` 默认返回 `this` | 进程内、对象存活期 | `object.cpp:1097-1100` |
| 进程序号 | `id`（`object_id` 全局自增） | 进程内、创建顺序 | `object.cpp:91-94`、`my_id()` `:837-840` |
| 全局存在 | `uuid`（`Ouuid` 基类的 GUID 字符串） | 跨进程（可持久化重建） | `object.h:174`、`uuid.h:21-27`、`my_uuid()` `:842-845` |
| 语言称呼 | `name` + `alias` | 可被 `load_row` 改写 | `object.cpp:101-105`、`:880-881` |

`myName()`（`object.cpp:173-181`）一次打印五者：`name/alias/id/uuid/at:<指针>`，
说明作者把它们视为同一个“身份包”的五个切面。

### 8.2 isMe：用 name 或 alias 认领

`Object::isMe` 有两套重载（`object.cpp:324-349`）：

```cpp
int isMe(char *identifier) {
    if (this->name  == identifier) return (int)this->name.length();
    if (this->alias == identifier) return (int)this->alias.length();
    return 0;   // 0 = 不是我；>0 = 是我（返回长度当“匹配强度”）
}
int isMe(int id) { ... }   // 按进程 id 认领
```

语义要点：
- **name 是个体名**：构造器把 name 改成 `"Object"+id`（`object.cpp:101-105`），实例级唯一；
- **alias 是角色名**：包类在 `my_init` 里把 alias 设成包词（`Cfile alias="file"`，
  `file.cpp:74-75`；`Ccode alias="code"`，`code.cpp:18-19`），**同类实例共享同一个 alias**；
- 因此任意 `Cfile` 实例都响应 `"file"`——这就是名字层的“我就是你”：**一个词（alias）可以指向
  任意一个扮演该角色的实例**；
- 返回值是长度（>0 为真），不是 bool；空 name/alias 会返回 0。

### 8.3 operator==：两种相等观

`object.h:457-466`：

```cpp
bool operator==(char *identifier) { return 0 != this->isMe(identifier); }  // 名字相等
bool operator==(string identifier) {...}                                   // 名字相等
bool operator==(int id)            { return 0 != this->isMe(id); }         // 进程 id 相等
bool operator==(Object *o)         { return this->uuid == o->uuid; }       // uuid 相等
```

- `obj == "file"` → 角色匹配（可能多个实例都成立）；
- `obj == other_obj` → **uuid 相等**，与 name/地址无关。也就是说：重建后 uuid 不变，它就“还是它”；
  两个实例 name 相同但 uuid 不同，`==` 为假。

`operator!=` 完全对应取反（`object.h:462-466`）。这套比较算子让“身份”可以直接参与逻辑判断，
而不必到处写 `isMe`。

### 8.4 指针三连：get_class / where / who

- `get_class()` 返回 `this`（`object.cpp:1092-1095`）——“我的类对象就是我自己”；
- `where()` 返回 `this`（`:1097-1100`）——空间身份即地址；
- `who()` 打印身份并返回 `this`（`:1102-1106`）——自我介绍。
三者都是 `virtual`（`object.h:390-392`），意味着子类可以改写“我在哪/我是谁”的答案
（例如代理对象把 `where()` 指回被代理者），但默认全部指向 `this`。

### 8.5 身份在链路中的用途

1. **命令认领**：`dispatch_cmd` 用 `this->isMe(argv[1])` 判断“这条命令是不是叫我”
   （`object.cpp:1552-1559`），命中后把 `argv[1]` 之后的参数交给 `deal_cmd`；
2. **家族寻址**：`execute(Object* o, obj_name, fun_name, ...)` 用 `op->isMe(obj_name)` 在
   `o->family` 里找执行者（`:520-533`）；
3. **持久化重建**：`load_row(class_name, name, uuid, action, payload)` 重建对象时
   **恢复 name 与 uuid**（`:874-898`，赋值在 `:880-881`），所以“存在”能跨进程延续——uuid 是
   唯一不随进程重启而变的身份；
4. **关系判等**：`operator==(Object*)` 用 uuid 比较（`object.h:461`），关系表/去重可据此工作。

### 8.6 边界与风险

- `id` 的全局计数器 `object_id` 是 `static`/进程级（`object.cpp:91`），重启归零；
  **不要**用 id 当持久身份，持久身份只能用 uuid。
- `name` 可被 `load_row` 覆盖（`:880`），`alias` 是类级词；两者都可被程序改写，
  因此“名字相等”不等于“同一个对象”。
- `where()`/`get_class()` 返回裸指针，一旦对象被 delete，对外仍是悬垂地址——
  身份不含生命周期保证（与迭代 3 的 family 引用问题同源）。

### 8.7 迭代 7 结论

1. Object 身份是四层的：地址（在哪）、id（进程内序号）、uuid（跨进程存在）、name/alias（可被调用）；
2. `isMe` 同时认 name 与 alias：**alias 让“一个词”代表“一类存在”**，这是“我就是你”的名字机制；
3. `operator==(Object*)` 用 uuid 判等：重建后仍是同一个“它”；
4. 身份可被重写（name/uuid 可 load、where 可覆盖），但生命周期不被身份保证——
   “我是谁”与“我还活着”在 Object 里是两件事。

## 9. 迭代 8：关系网——“你中有我”的第二张图

迭代 3-6 讲的 family 是**组成关系**（我拥有谁、谁能被我调度）；本迭代讲的 `l_relation` 是
**语义关系**（我与谁是什么关系）。两张图叠加，才构成“你中有我，我中有你”的完整图景。

### 9.1 关系的第一性设计：类型 + 参数

`Orelation`（`src/relation/relation.h:48-60`）只有两个字段：

```cpp
class Orelation {
public:
    RelationType type;   // 关系类型（时间/人际/逻辑/数学/代码/位置）
    void * parameter;    // 关系数据（可指向 Cparameter、对象、任意数据）
    int set(void* p, RelationType t=RelationType::none);
};
```

`RelationType` 一级枚举有 7 个值：`none/time/human/logic/mathematics/code/positional`
（`relation.h:6-15`）。`parameter` 是 `void*`，把“关系的内容”留给使用者解释。

> 诚实说明：`HumanRelation`（朋友/家庭/组织/敌人/主仆…）、`MathRelation`（交/并/补）、
> `CodeRelation`（树/依赖/调用/成员/友元）三套二级枚举已经声明（`relation.h:19-44`），
> 但 `Orelation` 只存一级 `type`，二级语义没有接进存储结构——**词汇先行，结构未落**。

### 9.2 存储结构：一端是引用，另一端是“人质”

```cpp
class ObjectRelation {          // object.h:154-162
public:
    void * obj;                 // 目标对象指针
    Orelation * relation;       // 关系对象指针
};
typedef std::list<ObjectRelation *> LIST_OBJ_RELATION;  // object.h:162
```

每个 `Object` 通过 `Osetting::l_relation` 持有自己**发出**的关系列表（`object.h:239`）。
`add_relation(target, r)` 用 `new ObjectRelation(target, r)` 包装后入表（`object.cpp:183-196`），
只做空指针检查，不查重、不校验类型、不建立反向索引。

关系是**单向**的：A 的 `l_relation` 里有 B，不代表 B 的 `l_relation` 里有 A；
“反向查询”靠遍历实现（见 9.4）。

### 9.3 两层所有权：ObjectRelation 归 Object，Orelation 归创建者

这是对象宇宙里少见的“双层所有权”设计，必须分清：

| 层 | 谁分配 | 谁释放 | 证据 |
| --- | --- | --- | --- |
| `ObjectRelation` 包装 | `add_relation` 内 `new` | `Object::clear_relation()` 逐个 `delete` | `object.cpp:187`、`:198-218` |
| `Orelation` 本体 | 创建者（如 `Crelation::new_relation` 内 `new`，并记入 `owned`） | 创建者（`Crelation::clear()` 删除 `owned`） | `relation.cpp:102-106`、`:164-168` |

`Crelation::~Crelation()` 先 `this->clear()` 再让基类析构释放 `ObjectRelation`
（`relation.cpp:16-18`，注释写明顺序原因）——**先释放关系本体，再释放包装**，
避免 `ObjectRelation::relation` 成为悬垂指针。

### 9.4 查询：正查、计数、反查

- `relation_of(target, type)`：线性扫 `l_relation`，返回第一个匹配的 `Orelation*`
  （`object.cpp:218-231`）；参数可为 `nullptr`/`none` 当通配。
- `relation_count()`：直接返回 `l_relation.size()`（`:232-235`），是**发出关系数**，不含收到数。
- `relation_source(target, type, out, depth)`：**反向查询**（`:237-263`）——
  ① 扫自己的 `l_relation`，若某关系的目标 == target，把自己加入结果（每个源只算一次，
  `break` 见 `:258`）；② 递归自己的 `family` 找更多源；③ **深度上限 128**
  （`:239` `if (depth > 128) return 0;`，注释 “family can be cyclic”）。
  这正是迭代 3 提到的环风险——关系反查加了保险，`dispatch_cmd` 没加。
- `relation_source(target, type)`：上面函数的便捷版，取第一个源（`:264-270`）。

反查的复杂度是 O(子树大小)，因为**没有反向索引**：B 想知道“谁指着我”，只能从根往下扫。
这是“你中有我”的代价——关系可反查，但反查不是常数时间。

### 9.5 关系命令：Crelation 包如何用这套结构

`Crelation`（`src/relation/relation.cpp`）把关系变成命令行能力：

1. `find_target()`：在**自己的 family** 里按 `isMe(s_target)` 找目标（`relation.cpp:88-100`）——
   先有组合（family），才能建立语义关系；目标不在家族内就报错；
2. `new_relation(type)`：`new Orelation` 并记入 `owned`（`:102-106`）；
3. `add()`：解析类型名 → 找目标 → 拒绝自关系（`target == this`，`:117`）→
   `add_relation` → 非 silent 时打印 `relation: 源 -> 目标 (类型)`（`:110-125`）；
4. `list()`：遍历自己的 `l_relation`，打印每条关系的目标与类型（`:127-140`）。

结论：**关系是“先组合、后关联”**——先在 family 里拥有对方，再在 relation 里标注语义。
没有 family 这条关系命令连目标都找不到。

### 9.6 序列化：关系行 (uuid, type, value_uuid)

`object_export.h:22-37` 的 `export_relations(src, out)` 把 `l_relation` 导出成
`RelationRow{src.uuid, relation_type_name(type), target.uuid}`；类型名互转在
`src/relation/relation_row.h:28-47`（`relation_type_name` / `relation_type_from_name`）。
重建方向可参考 `Crelation::load_relations`（`relation.cpp:55-86`）：按 uuid 找回对象，
`new_relation` 后 `add_relation`。这类设计保证：**关系可以离开进程、以数据形式存在**。

### 9.7 深度思考：两张图的区别就是“你”的两种地位

| 维度 | family（组成） | l_relation（语义） |
| --- | --- | --- |
| 语义 | 我拥有你，你是我的部分 | 我与你是某种关系，你仍是“他者” |
| 方向 | 双向登记（family/exist_family） | 单向（A→B ≠ B→A） |
| 调度 | 沿 family 可递归认领命令 | 不参与调度，只参与查询 |
| 所有权 | 引用（不删对象） | 双层所有权（包装/本体分离） |
| 查询 | 线性遍历 | 正查 O(n)、反查 O(子树) |
| 环风险 | 无环检测（危险） | 反查有 128 深度上限（安全） |

更深一层：
- **family 让“你”成为“我”的一部分（我是你）**；
- **relation 让“你”保持为“我”之外的存在（你中有我，但你仍是你）**；
- 两者叠加，对象才能既“由他者构成”，又“与他者关联”——这是现实里“关系”与“构成”
  两种本体论在代码里的分工。

风险清单：关系不去重、不校验语义（`parameter` 无类型）、不自动对称、无反向索引；
二级关系枚举（Human/Math/Code）未接入存储。使用关系网前要接受这些“手工管理”成本。

### 9.8 迭代 8 结论

1. 关系 = 一级类型 + `void*` 参数，`ObjectRelation` 包装后进入对象的 `l_relation`；
2. 双层所有权：包装归 Object（`clear_relation`），本体归创建者（`Crelation::owned`），析构顺序有讲究；
3. 查询三件套：`relation_of` 正查、`relation_count` 计数、`relation_source` 反查（深度 128 保护）；
4. 关系必须先有 family（目标从家族里找），即“先拥有、后关联”；
5. 两张图分工：family 是“我是你”，relation 是“你中有我”——前者调度，后者查询。

## 10. 迭代 9：持久化重建——宇宙可以被摊平成三张表，再折叠回来

如果 add/override/dispatch 是对象宇宙的“运行态”，本迭代讲的是它的“存储态”：
如何把一个由 `addMe` 拼出来的对象图，摊平成可存进 SQL/文本的行，再靠 uuid 折叠回原样。

### 10.1 三张表：对象行、关系行、家庭边

持久化层刻意拆成三份**互不依赖对象内存**的纯数据结构：

| 数据 | 结构/格式 | 证据 |
| --- | --- | --- |
| 对象行 | `O\|uuid\|name\|class_name\|action\|payload`（文本）；SQL 为 `INSERT INTO organization(...)` | `object_snapshot.h:9-16`、`object_row.h:42-60` |
| 关系行 | `R\|source_uuid\|type\|target_uuid`（`RelationRow`） | `object_snapshot.h:13`、`relation_row.h:14-25` |
| 家庭边 | `P\|parent_uuid\|child_uuid\|nextsibling_uuid` | `object_snapshot.h:14`、`object_export.h:39-58` |

关键设计：**对象不再直接互相引用，而用 uuid 互相引用**。对象图因此退化成“一张对象表 + 两张边表”，
可以写进任何关系库/文本文件；这正是“你中有我”能被保存的前提——先摊平，再靠 uuid 指认。

### 10.2 payload：只存“重建所需的最小集”

`object_payload.h:8-13` 的注释写得很清楚：

> Only fields that are needed to rebuild an object are written:
> coord {x,y,z}, time {start,at,end}, action. Caches, pointers and container addresses are
> deliberately excluded.

对应实现 `object_payload.h:77-97`：payload 是一个小 JSON
`{"coord":{...},"time":{...},"action":N}`；`payload_parse` 反向解析成 `PayloadState`
（`:24-75`）。`Object::payload()` 只是把字段填进去（`object.cpp:847-852`）。

因此 payload **不含**：`uuid/name/class_name`（在对象行里）、`alias`（由类 `my_init` 决定）、
`family`/`l_relation`（在边表里）、`action_table`/`ex_func`（运行态行为，不序列化）。
边界清晰：**数据可存，指针与缓存不可存**。

### 10.3 类工厂：让“类名”重新长成“对象”

重建的入口不是 `new`，而是按名字造对象：

- `REGISTER_OBJECT_CLASS(cls)`（`object_def.h:24-27`）在静态初始化期把 `#cls` 与
  `new cls()` 的工厂函数登记进 `class_map()`；
- `class_map()` 是函数内 `static map`（`object.cpp:1768-1772`，注释说明规避静态初始化顺序问题）；
- `create_by_name(name)` 查表并调用工厂（`:1783-1790`）；
- 实例：`Cobject` 自注册（`object.cpp:1794`）、`Ccode` 自注册（`src/code/code.cpp:8`
  `REGISTER_OBJECT_CLASS(Ccode)//Round 005: constructible by name`）。

所以“类”在运行期表现为一个字符串键 + 工厂函数，这是动态扩展的底层开关：
只要类自注册，持久化数据里的 `class_name` 就能复活出正确类型。

### 10.4 重建顺序：行 → 家族 → 关系

| 步骤 | 方法 | 作用 | 证据 |
| --- | --- | --- | --- |
| 1 | `load_row(class_name,name,uuid,action,payload)` | 工厂造对象，回填 name/uuid/action/payload(coord+time)；类未注册返回 nullptr | `object.cpp:874-898` |
| 2 | `load_family(child_uuids, by_uuid, &missing)` | 按 uuid 表逐个 `addMe`，缺失计数，重建 family 顺序 | `object.cpp:854-872` |
| 3 | `Crelation::load_relations(rows, by_uuid, &missing)` | 按 `RelationRow` 找 target，`new_relation` + `add_relation` 重建关系 | `relation.cpp:55-86` |

注意三个“如实”的限制：
1. `load_row` **不恢复 alias**（alias 由 `my_init` 决定），也不恢复 action_table；
2. family 顺序靠调用方传入的 uuid 序列保证，`load_family` 只负责逐个 `addMe`；
3. 关系重建依赖 `by_uuid` 映射，找不到目标/类型名非法时只累加 `missing`，不中断（容错）。

### 10.5 文本快照与重复策略：数据先行的细节

`object_snapshot.h` 用一行一条记录承载整个宇宙：
`O|...` 对象、`R|...` 关系、`P|...` 家庭边（`:9-16`）；`snapshot_to_text` 负责输出（`:50-75`），
`snapshot_from_text` 负责解析（`:157-195`）。解析细节：`split_fields` 只切前 n-1 个 `|`，
最后一个字段保留剩余内容（`:143-155`），所以 payload 里可以含 `|`。

重复策略被显式定义（Round 046/047 注释）：
- 对象 uuid 重复：**首个胜出**，重复计数（`duplicate_uuid_count` `:79-90`）；
- 关系三元组重复：**允许多重边**，只计数（`:95-108`）；
- 家庭边 `(parent,child)` 重复：**首个胜出**，后到丢弃（`:110-141`）。

这些规则让“同一份快照导入两次”结果可预测——持久化不仅要能存，还要对脏数据有确定语义。

### 10.6 当前实现边界：持久化是“可测试的离线层”，不是运行入口

实测调用点：
- `src/` 内只有 `load_row`/`load_family`/`load_relations` 的定义，没有生产调用；
- 序列化函数（`payload`、`export_*`、`snapshot_*`）在 `src/` 内没有调用者；
- 真正的使用者是离线测试：`ai/object-factory/miniworld_test.cpp`（payload 解析、`load_family`
  挂 2 个缺 1 个、导出/重建链路）与 `ai/object-factory/e2e_roundtrip_test.cpp`
  （payload 往返还原）。

结论与迭代 4/6 相同：**机制已实现并通过离线测试，但尚未接入 `code_cli` 的运行时**。
“宇宙可保存”目前是一个经测试验证的能力，而不是一个日常自动发生的事实。

### 10.7 思维含义：存在 = 身份 + 状态 + 两张边表

把迭代 7-9 串起来，Object 的“可重建存在”由四样东西定义：

```text
uuid（我是谁） + payload（我此刻的坐标/时间/动作） + family 边（我由谁组成）
              + relation 边（我与谁相关） + class_name（我是什么类）
```

重建 = 用 class_name 造壳 → 用 uuid/name 认领身份 → 用 payload 还状态 → 用边表重连他者。
这就是“我就是你，你中有我”的可持久化版本：**我可以在进程死后，靠数据重新变成“我”，
并重新长出“我的”与“我的关系”**。

### 10.8 迭代 9 结论

1. 持久化把对象图摊平成三张表：对象行、关系行、家庭边，全部用 uuid 交叉引用；
2. payload 只存重建必需的最小集（coord/time/action），指针与缓存被刻意排除；
3. 类工厂（`REGISTER_OBJECT_CLASS` + `class_map` + `create_by_name`）让“类名”能复活对象；
4. 重建顺序：`load_row` → `load_family` → `load_relations`，缺失目标容错计数；
5. 快照重复策略明确（对象/家庭边首个胜出，关系允许多重边）；
6. 与现实差距：这一层有离线测试（`ai/object-factory`）但无运行时入口——机制完备，接线未做。

## 11. 思维起点：五公理与“我就是你”的公式（第 10 迭代收口）

十个迭代走完，可以把 Object 宇宙压缩成五条公理与一个公式。它们不是设计口号，而是本文件每条
代码证据的归纳；反过来说，任何一条公理都能指回 §2-§10 的行号。

### 11.1 五公理

**公理 1（存在即槽位）**：现实的任何东西，只要能回答“我是谁/何时/在哪/和谁有关/由谁组成/
什么状态/能做什么/记得什么”，就能落进 `Osetting` 的通用字段（`object.h:174-246`）。
字段固定、内容可空——槽位不变，存在者可变。

**公理 2（关系即图）**：对象图由两种边组成——`family`（组成：我拥有谁）与 `l_relation`
（语义：我与谁相关）。两种边都用 uuid/指针连接，前者可递归调度，后者可反向查询
（`object.cpp:237-263` 带 128 深度保护）。

**公理 3（行为即协议）**：Object 提供 61 个 virtual 动词，默认“什么都不做”；子类用覆盖
实现独特功能（§6）。覆盖不改变协议（返回值语义、`deal_cmd` 六步），只替换协议内的动作。

**公理 4（扩展即挂载）**：`addMe` 是唯一写入原语；`add_objects`/`add_global_objects` 是它的
批量封装，把“一个包/整个世界”挂进任意对象的 family（§4-§5）。**挂对象 = 挂它的整棵子树**。

**公理 5（持久即摊平）**：对象图可摊平成三张表（对象/关系/家庭边），用 uuid 交叉引用；
重建靠类工厂 + payload + 边表（§10）。摊平是“可保存”的代价，也是“可迁移”的前提。

### 11.2 “我就是你，你中有我”的公式

```text
alias      : 一个词可以指任何一个扮演该角色的实例      （名字层：我就是你）
family     : 我拥有你 → 你在我的树里，可被我调度        （组成层：我中有你）
l_relation : 我与你是某种关系，你仍在他者位置           （语义层：你中有我，你仍是你）
execute/transfer : A 把 this 交给 B，B 回调 A 的 virtual（执行层：互为对方）
uuid       : 进程死后靠数据重建，仍然是“我”             （存在层：我仍是我）
```

组合起来即：**我是由我的类库（family）与被调用出的行为（virtual）构成的；我的类库可以装入
任何其他对象，因此“我”的边界由 add 决定，而不是由继承决定。** 这就是“我就是你，你中有我，
我中有你”在 `src/object` 里的精确含义。

### 11.3 十条最该记住的代码事实

| # | 事实 | 证据 |
| --- | --- | --- |
| 1 | `addMe` 一次写两本账（family + exist_family） | `object.cpp:272-279` |
| 2 | 删除不对称，干净拆除必须由子对象 `remove_exist_family()` 发起 | `object.cpp:291-308` |
| 3 | 析构不反向清理，子对象先死会在父侧留悬垂指针 | `object.cpp:150-151` |
| 4 | `add_objects` 由模板 + 代码生成器生产，非手写 | `temp_def.h:10`、`code.cpp:97-105` |
| 5 | 62 个全局对象只在测试 main 挂载过，生产入口未接线 | `code.cpp:971`、`harness_main.cpp:16` |
| 6 | 61 个 virtual 动词是行为扩展面；`do_action` 是主覆盖点 | `object.h:387-446`、`file.cpp:794`、`code.cpp:668` |
| 7 | `dispatch_cmd` 沿 family 递归无环检测；`relation_source` 有 128 深度保护 | `object.cpp:1561-1574` vs `:239` |
| 8 | `isMe` 认 name 或 alias；`operator==(Object*)` 比 uuid | `object.cpp:324-349`、`object.h:461` |
| 9 | 关系双层所有权：包装归 Object，本体归创建者 | `object.cpp:198-218`、`relation.cpp:102-106` |
| 10 | payload 只存 coord/time/action，指针与缓存不序列化 | `object_payload.h:8-13` |

## 12. 对 file-class 的落地：把思维起点变成可做之事

### 12.1 对 file 包的重新理解

`file` 包在此框架下不是“一个文件命令类”，而是：

```text
Cfile（存在槽位：name/alias/时间/空间/family/action）
  ├─ 行为：覆盖 my_init/func/create/do_action/set_action_parameter/deal_cmd（§6 的局部替换）
  ├─ 命令：file_action.i 动作表 + deal_cmd 六步（§3.3/§6.4）
  ├─ 组成：CfileMeta/CfileText/CfileDir/CfileHash/CfilePath 等 worker（当前是局部变量/组合，
  │        未挂进 Cfile 的 family——这是本框架允许但 file 包未用的扩展位）
  └─ 身份：alias="file" 让任意实例响应 "file"（§8.2）
```

也就是说：file 包**已经用满了“覆盖”这条轴，但几乎没有用“挂载”这条轴**。它的 worker 类
（`CfileMeta`、`CfileText`…）目前以局部对象/成员方式被 new 出来调用，而不是 `addMe` 进 family；
因此 `dispatch_cmd` 的家族认领、`execute` 的家族寻址、`transfer` 的转交对 file 都是**未使用的潜力**。

### 12.2 三个可执行实验（不改主路径，只在验证目录做）

| 实验 | 做法 | 验证的公理/机制 |
| --- | --- | --- |
| E1 家族认领 | 测试 main 里 `Cfile f; CfileMeta m; f.addMe(&m); m.alias="meta"; f.dispatch_cmd(argc, {..,"meta",..})`（需把 `dispatch_cmd` 的 argv 前移规则对齐） | 公理 4 + §7 `dispatch_cmd` 递归 |
| E2 家族执行 | `f.addMe(&m); f.execute(&f, "meta", "stat", ...)`，观察 `execute(Object*,obj_name,fun_name)` 是否在 family 中找到 m 并调用其 `func` | §3.2 家族寻址执行 |
| E3 快照往返 | 用 `object_snapshot` 把 `{f,m}` + family 边导出文本，再用 `load_row`/`load_family` 在新进程重建 | 公理 5 + §10 |

这三个实验都只依赖已实现的 `src/object` 能力，不需要改 Object 基类；它们能把本文件的
“思维起点”从阅读题变成可观察行为。

### 12.3 若要真正让“任意类扩展任意类”在 file 上生效，还差三步接线

1. **入口接线**：让 `code_cli`/`file.exe` 的 main 在 `deal_cmd` 之前调用一次
   `add_global_objects()`（或按需挂载子集），否则 §5 的全局类库永远不会进入运行态；
2. **层级接线**：给 `Cfile` 增加 `addMe(worker)` 的初始化路径，并在 `dispatch_cmd` 层暴露
   “包内子命令”（例如 `file meta stat x`），让 family 递归真正被使用；
3. **持久化接线**：把 `object_snapshot`/`object_row` 接到 file 包的“保存/加载”命令上，
   让文件对象的时空/关系状态可导出（这是一个新动作，需要按 §6.6 的五处同改推进）。

### 12.4 边界：这份文档不承诺什么

- 不承诺“任意类扩展任意类”今天已经在运行路径上生效：§5.3/§6.6/§10.6 列出的入口缺口是真实存在的；
- 不承诺线程安全：`family`/`l_relation` 是无锁 `std::list`，`execute(...,new_thread)` 会脱离
  线程（`object.cpp:574-591`），并发读写不在本文件保证范围；
- 不承诺生命周期安全：family 只存引用，裸指针身份（§8.6）与无环检测缺失（§7.1）都是使用约束；
- 不把“命名先行、实现后补”的预留动词（url/audio/video/secure…）当作已实现能力。

## 13. 十迭代总表（完成）

| 迭代 | 主题 | 结论一句话 | 落点 |
| --- | --- | --- | --- |
| 1 | 现实→Object | 八维存在字段落进通用槽位 | §2 |
| 2 | 公共功能 | 五份可覆盖协议（生命周期/执行/动作/内存/命令） | §3 |
| 3 | addMe | 一次 add 两本账；引用账本非所有权池 | §4 |
| 4 | add_objects | 模板生成挂载函数；挂对象=挂世界；入口未接线 | §5 |
| 5 | 覆盖 | 61 个 virtual 动词；覆盖不改变协议；动作新增半开闭 | §6 |
| 6 | 递归调度 | 命令/文本动词/转交三张网；无环检测缺失 | §7 |
| 7 | 身份 | 地址/id/uuid/name+alias 四层；alias 是“我就是你” | §8 |
| 8 | 关系 | 组成 vs 语义两张图；双层所有权；反查 128 深度 | §9 |
| 9 | 持久化 | 三张表摊平 + 类工厂折叠；离线可测、运行未接 | §10 |
| 10 | 收口 | 五公理 + file-class 落地三实验 | §11-§12 |

> 本文件到此完成。它是 file-class 的**思维起点**：先读它理解“为什么 Object 能装下现实、
> 为什么 add 能让任意类互为对方”，再读 01-13 的具体 API/CLI/缺陷/优化。

## 14. 进度表

| 迭代 | 状态 | 落点 |
| --- | --- | --- |
| 1 现实→Object | ✅ 完成 | §2 |
| 2 公共功能 | ✅ 完成 | §3 |
| 3 addMe 双向链表 | ✅ 完成 | §4 |
| 4 add_objects 生成链 | ✅ 完成 | §5 |
| 5 覆盖机制 | ✅ 完成 | §6 |
| 6 递归调度 | ✅ 完成 | §7 |
| 7 身份/别名 | ✅ 完成 | §8 |
| 8 关系网 | ✅ 完成 | §9 |
| 9 持久化重建 | ✅ 完成 | §10 |
| 10 收口与接入 file-class | ✅ 完成 | §11-§13 |

---

*本文档按迭代增量生长；每个“✅”都对应一次可复核的代码阅读与一次 commit。*
