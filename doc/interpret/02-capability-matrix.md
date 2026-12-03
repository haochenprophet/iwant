# 能力矩阵（object-cosmos 验证总表）

> 本表只列**有门禁证据**的能力。行号/轮次对应 @@ai/kb/30-object-cosmos.md@@。
> 最近更新：Round 078（2026-12-01）

## 1. 门禁总览

| 门禁 | 脚本 | 当前结果 |
| --- | --- | ---: |
| 主门禁（最小世界） | @@ai/object-factory/build_miniworld.ps1@@ | **227/227** |
| 词表门禁（解释器） | @@ai/object-factory/build_keywords.ps1@@ | **111/111** |
| 警告门禁 | @@ai/object-factory/warn_gate.ps1@@ | 0 new / 2 白名单 |
| 错误门禁 | @@ai/object-factory/error_gate.ps1@@ | 270 files / 0 旁路 |

## 2. 能力矩阵

| 能力 | 证据 | 轮次 |
| --- | --- | --- |
| 类注册表 / create_by_name | 主门禁 | 004-006 |
| 关系写入/反查/SQL 导出 | 主门禁（relation 断言） | 018-020 |
| 对象序列化（payload/rows/family/snapshot/SQL） | 主门禁 | 028-041 |
| 磁盘往返（无 DB） | 主门禁 | 043 |
| 值层（Cvalue） | 主门禁 + 词表门禁 | 051 |
| 上下文/作用域 | 词表门禁 | 052 |
| 表达式求值 | 词表门禁 | 053 |
| 词表按名取用 + 未知词降级 | 词表门禁 | 054 |
| 语句层 if 执行 | 词表门禁 | 055 |
| 源码 → 词法 → 语法 → 树 → 执行 | 词表门禁 | 063 |
| if/else/while/for/break/continue | 词表门禁 | 064-066 |
| 函数/参数/return | 词表门禁 | 068 |
| 递归 | 词表门禁 | 069 |
| switch / 数组下标 | 词表门禁 | 070 |
| Python 缩进分支（if/while） | 词表门禁 | 072 |
| 语言随树传递（exec_tree） | 词表门禁 | 073 |
| 预算超限显式失败 | 词表门禁 + 探针 | 074 |
| 错误传播（if/while/switch/binary） | 词表门禁 | 075 |
| raise/throw 报错 | 词表门禁 | 076 |
| 错误只能经 error() | error_gate | 077 |
| 警告零新增 + 白名单 | warn_gate | 056-061 |

## 3. 未验证（不得声称支持）

指针/引用、结构体/类、多参数函数、闭包、预处理器、超预算以外的资源限制、SQL 前端、DB 适配。

## 4. 统计口径（Round 079）

| 指标 | 值 | 口径 |
| --- | --- | --- |
| 包 | 99 | src/ 下含 .cpp 的目录 |
| 类定义 | 3,133 | 'class X' 正则（census） |
| 类定义（严格） | 3,146 | 含基类声明的正则（dep_graph） |
| my_init | 3,083 | 实现数 |
| 已注册类 | 58 | REGISTER_OBJECT_CLASS（1.85%） |
| miniworld 断言 | **210 静态 / 227 运行时** | 循环内 check 会重复计数 |
| 词表门禁断言 | 111 | 运行时 |
| 依赖边 | 30 | 跨包类定义引用 |

**注意**：census 的 assertions 是**静态调用点**，门禁输出的是**运行时次数**；
两者不等时先看循环，不要当成 bug。

## 5. 如何重跑

@@@@@@powershell
powershell -File ai/object-factory/build_miniworld.ps1
powershell -File ai/object-factory/build_keywords.ps1      # 约 2-3 分钟
powershell -File ai/object-factory/warn_gate.ps1 -Log <干净构建日志>
powershell -File ai/object-factory/error_gate.ps1
@@@@@@

> 警告门禁必须使用**清缓存后的全量构建日志**（R64），增量日志会因缓存而"零警告"。
