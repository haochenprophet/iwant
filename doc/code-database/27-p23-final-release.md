# 27 P23：最终全量回归与阶段发布（P0–P22）

> 时间：2026-11-30 14:27（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P18（182）之后新增 P19–P22，重跑全套门禁并发布 code 包阶段版本。
> 结论：**全部通过；code 断言 182 → 222，file 保持 60/12/39。**

## 1. 证据表（P18 vs P23）

| 门禁 | P18 | P23 | 变化 |
| --- | --- | --- | --- |
| file 编译 | ok | ok | 无 |
| file smoke | 60/60 | 60/60 | 无 |
| file security | 12/12 | 12/12 | 无 |
| file bat | 39/39 | 39/39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| code smoke | 182/182 | **222/222** | +40 |
| 生成表变体 | cmp 构建+运行 | **build_gen ok** | 无回归 |
| coding demo | 18/18 | 18/18 | 无 |
| file_action_check | errors=0 | errors=0 | 无 |
| kb_check | errors=0/0 | errors=0/0 | 无 |
| command_catalog | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7（keywords 15） | 数据变化 |

## 2. 新增 40 项断言（P19–P22）

| 阶段 | 新增 | 覆盖 |
| --- | ---: | --- |
| P20 Python 知识 | +12 | `lang/tokenize/scan`（37 关键字、`#` 注释、两文件扫描） |
| P21 左值赋值 | +15 | `arr[0]=`、统一 Assign、`assign_function`、生成/编译/verify |
| P22 for 循环 | +13 | `For` AST、IR、C++ 原生 for、Python while 翻译、编译/verify |

## 3. code 包阶段总表（P0–P22）

| 阶段 | 能力 | 断言 |
| --- | --- | ---: |
| P0–P2 | 知识/词法/解析 | 22 |
| P3 | Store 校验/导出 | 35 |
| P4 | 语义检查 | 45 |
| P5 | IR + cpp/py 生成 | 66 |
| P6 | 外部编译器验证 | 75 |
| P7 | 六阶段 trace | 90 |
| P8 | 自举 B1 词→类 | 103 |
| P9 | 修复环 A/B | 112 |
| P10 | 动作表 B3 | 127 |
| P11 | kdb↔SQL 同步 | 128 |
| P12 | 第一轮回归 | 128 |
| P13 | 函数/调用/数组 | 150 |
| P14 | 目录扫描 | 158 |
| P15 | B4 生成表变体 | 163 |
| P16 | JSON 存储 | 177 |
| P17 | 三格式一致性 | 182 |
| P18 | 第二轮回归 | 182 |
| P19 | 开发者手册 | 182 |
| P20 | Python 知识 | 194 |
| P21 | 左值赋值 | 209 |
| P22 | for 循环 | **222** |

## 4. 兼容性

- file 包 P19–P22 零改动，四套门禁不变。
- `Ccode` 旧生成命令不受影响；新语法只影响 parse/check/gen 对新样例的处理。
- `cpp.kdb` 关键字 14→15（新增 `for`），相关 store/lang/单测断言已同步。

## 5. 已知限制（更新）

| 限制 | 说明 |
| --- | --- |
| 未连 MySQL | 离线 SQL 校验 |
| 语言子集 | 无 do-while/break/continue/for-range；无指针/结构体/类 |
| Python | 仅词法/扫描；缩进语法未解析 |
| 作用域 | 无局部作用域 |
| POSIX | 进程分支仅编译 |

## 6. 版本

- commit：`Add final release regression report`
- tag：`code-package-p23`
- 远端：本轮推送 ≤3 次；失败则保留本地，恢复后 `git push origin master --tags`

## 7. 后续（维护轮）

P24：`break/continue`（循环控制）→ P25：文档校订/技能卡更新 → P26：Python 缩进语法预研
（若时间允许，提供实验分支与设计，不改默认行为）。
