# 30 P27：文档链接一致性检查

> 前置：P26 第三轮回归（`29-p26-regression-3.md`）。本轮给文档加自动断链门禁。
> 验证：`doc_links=ok files=34 links=38`；`smoke.ps1` **239/239 PASS**。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 链接检查 | 扫描指定 Markdown，解析 `[text](path)`，相对路径按文档目录解析；跳过 http(s)/锚点/模板占位 | `ai/code-package/tools/doc_links_check.py` |
| 扫描范围 | `doc/code-database/*.md`（30 篇）+ `ai/kb/25-*.md` + 技能卡 + `AGENTS.md`，共 34 文件 | 同上 |
| 门禁 | smoke 增加 1 项：脚本退出 0（239） | `validation/smoke.ps1` |

## 2. 实测

```powershell
python ai\code-package\tools\doc_links_check.py
doc_links=ok files=34 links=38
```

- 未发现断链，无需修复。
- 脚本对断链输出逐条 `doc_link_broken: <file> -> <target>` 并退出 1。

## 3. 设计决定

1. **只查相对链接**：外部 URL 不联网校验（离线环境稳定）；锚点（`#...`）当前不检查。
2. **解析容错**：`utf-8-sig` 读入（BOM 兼容）；目标含 `{` 视为模板占位跳过。
3. **低耦合**：只依赖标准库与文件系统，可作为 CI 独立步骤。
4. **范围可扩**：`FILES` 列表增加路径即可覆盖更多文档树。

## 4. 限制 / 下一步（P28）

- 未校验代码引用（`path:line`）、图片路径、锚点是否存在。
- 扫描范围暂限 code 相关文档；file 包文档（`doc/file/file-class/*`）可后续纳入。
- P28：**Python 缩进语法设计（预研）**：
  - lexer 增加 `indent/dedent/newline` 虚 token，parser 增加块栈模式；
  - 明确 `def/if/elif/else/while/for/return` 的 Python 语法；保留 C-like 路径不回归；
  - 产出设计文档 + 实验分支方案（不改变默认行为），并跑既有门禁证明零回归。
