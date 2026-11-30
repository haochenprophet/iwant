# code 数据库 + C++ code 包：多语言代码智能总方案

> 目标：把 `database/code.sql`（MySQL 的 `code` 库）与 `src/code`（C++ 包）管理起来，
> 以 **database + package** 模式实现主流编程语言的**语法/语义识别、转换、生成、功能验证、调试**。
> 交付：现状审计、数据库设计（含可执行 DDL）、code 包全面优化、多语言流水线、知识库与技能卡。

## 文档地图

| 文档 | 内容 | 面向 |
| --- | --- | --- |
| [01-audit-and-vision.md](01-audit-and-vision.md) | **现状审计**：`code.sql` 7 表逐表解读、`src/code` 136 文件/66 空类/4 动作、`my_sql`/`stock_db` 范式、目标架构 | 先看 |
| [02-database-design.md](02-database-design.md) | **数据库设计 v2**：33 张表（语言/词法/语法/AST/语义/IR/转换/模板/验证/调试）、ER、关键查询、迁移、索引与治理 | DBA/后端 |
| [code_v2.sql](code_v2.sql) | **可执行 DDL**：MySQL 8.0，建库建表 + 16 语言种子 + 词法/IR 种子 | 直接执行 |
| [03-code-package-optimization.md](03-code-package-optimization.md) | **code 包全面优化**：从“脚手架”升级为“代码智能引擎”，类/worker/动作表/参数槽/DB 访问/分阶段 | C++ 开发 |
| [04-multilang-pipeline.md](04-multilang-pipeline.md) | **多语言流水线**：16 语言能力矩阵、8 阶段契约、转换/生成/验证/调试协议、能力分级 L0–L5 | 架构/算法 |
| `ai/kb/25-code-database-kb.md` | 知识库条目：事实、决策、路线图、查询速查 | 会话上下文 |
| `ai/skills/iwant-code-database/SKILL.md` | 技能卡：何时用、怎么连库、动作与门禁 | DSH 技能 |

## 一句话架构

```
MySQL `code` 库（语言/词法/语法/AST/语义/IR/模板/验证/调试 33 表）
        ↑↓ Cmy_sql（既有包）
CcodeStore（数据库访问 worker） → CcodeParser/CLexer/CSemantic/CIR/...
        ↑↓ Action 表 + deal_cmd 六步
命令行：code <project|file> <action> → 识别/转换/生成/验证/调试
        ↓
产物：AST JSON、IR、目标语言源码、验证报告、调试事件
```

**原则**：数据库是唯一事实源（语言、词法、语法、模板、规则都可数据驱动），C++ 包只是执行器；
新增一门语言 = 插数据 + 一个适配器类，不改主流程。
