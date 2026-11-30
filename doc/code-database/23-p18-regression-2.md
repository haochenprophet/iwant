# 23 P18：第二轮全量回归与阶段发布

> 时间：2026-11-30 14:09（Asia/Shanghai）　环境：Windows + Zig clang + Python 3.12
> 目的：P12 之后新增 P13–P17 共 54 项断言，重跑全套门禁确认无回归。
> 结论：**全部通过；code 断言 128 → 182，file 保持 60/12/39。**

## 1. 证据表（P12 vs P18）

| 门禁 | P12 实测 | P18 实测 | 变化 |
| --- | --- | --- | --- |
| file 编译 | `[build] ok` | `[build] ok` | 无 |
| file smoke | 60/60 | 60/60 | 无 |
| file security | 12/12 | 12/12 | 无 |
| file bat | 39/39 | 39/39 | 无 |
| code 编译 | 0 warning | 0 warning | 无 |
| code smoke | 128/128 | **182/182** | +54 |
| coding demo | 18/18 | 18/18 | 无 |
| file_action_check | errors=0 | errors=0 | 无 |
| kb_check | errors=0 warnings=0 | errors=0 warnings=0 | 无 |
| command_catalog | errors=0 | errors=0 | 无 |
| kdb↔SQL 单测 | 7/7 | 7/7 | 无 |

## 2. 新增 54 项断言的来源

| 阶段 | 新增断言 | 覆盖 |
| --- | ---: | --- |
| P13 函数/调用/数组 | 22 | AST/arity/IR/生成 C++ 编译/生成 Python 编译/verify |
| P14 目录扫描 | 8 | 文件数/错误数/清单/空目录/缺失目录/未知语言 |
| P15 B4 生成动作表 | 5 | compat 构建/变体运行/diff 三方一致 |
| P16 JSON 存储 | 14 | 导出/导入/往返/格式/负例（坏 JSON/缺字段/重复运算符） |
| P17 三格式一致性 | 5 | kdb→json→kdb 一致、SQL 往返、差异检测 |

## 3. 兼容性确认

- file 包本轮零改动，四套门禁不变。
- `Ccode` 旧生成命令（legacy 3 动作）继续走 `code_action.i`；生成表变体只在 `-DCODE_ACTION_USE_GEN=1` 时替换。
- 新命令均在 `argv[1]` 命中白名单时路由，未命中走原逻辑。

## 4. 现存限制（无变化）

| 限制 | 说明 |
| --- | --- |
| 未连 MySQL | 离线 SQL 文本校验；DDL 未在真实实例执行 |
| 语言子集 | 无指针/结构体/类/字符串运算/数组赋值 |
| 作用域 | 无局部作用域，函数内变量仍进全局符号表 |
| POSIX 进程 | 仅编译，未在 Linux 运行 |
| 自举范围 | B1/B3/B4 可行性已通；默认表仍手写 |

## 5. 版本

- 本轮 commit：`Add second full regression report and release tag`
- tag：`code-package-p18`
- 远端：P17 推送因网络失败（本地领先），本轮继续重试；恢复后 `git push origin master --tags`

## 6. 下一步

P19：**code 包开发者手册整合**：把 `doc/code-database/07`–`23` 的 17 篇实现日志提炼成一份
`DEVELOPER-GUIDE.md`（架构图、命令表、扩展步骤、测试门禁、坑位清单），并在 README/kb25 中互链。
