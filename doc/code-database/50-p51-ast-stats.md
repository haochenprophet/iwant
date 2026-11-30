# 50 P51：`parse` AST 节点分类统计

> 前置：P50 第八轮回归（`49-p50-regression-8.md`）。维护轮小步增强：AST 输出附节点类型计数。
> 验证：编译 0 warning；`smoke.ps1` **326/326 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 统计方法 | `CcodeParser::node_stats`（递归累计节点 kind） | `src/code/code_parser.{h,cpp}` |
| 输出 | `dump` 末尾追加：`ast_stats Program=.. VarDecl=.. Binary=.. If=.. While=.. For=.. DoWhile=.. Switch=.. FunctionDecl=.. Call=.. Return=.. Assign=.. Index=.. ArraySize=.. Break=.. Continue=.. ForIn=.. Param=.. Block=.. ExprStmt=.. Empty=..` + `ast_total=..` | 同上 |
| 兼容 | 原 AST 缩进树与 `ast_nodes=.. errors=..` 不变 | 同上 |

## 2. 实测

```powershell
code_cli.exe parse samples\sample.cpp knowledge\cpp.kdb
...
ast_stats Program=1 VarDecl=2 Binary=... If=1 While=1 ...
ast_total=...
ast_nodes=35 errors=0
```

```powershell
code_cli.exe parse samples\functions.cpp knowledge\cpp.kdb
ast_stats ... FunctionDecl=1 ... Call=1 ...
```

## 3. 测试（326 项中 ast_stats 相关 5 项）

- `sample.cpp`：stats 行存在、`VarDecl>=1`、`Binary>=1`
- `functions.cpp`：`FunctionDecl=1`、`Call>=1`

## 4. 限制 / 下一步（P52）

- 固定字段只列常用节点类型；其他（如 Error）只计入 `ast_total`。
- Python AST 复用同一统计（FunctionDecl/If/While/ForIn 等字段可用）。
- P52：低频维护：全量门禁复核 + 截止检查；如无漂移保持现状；到 2026-12-02 18:00 汇总结束。
