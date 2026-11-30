# 21 P16：CcodeStore JSON 导入/导出

> 前置：P15 B4（`20-p15-b4-action-table.md`）。本轮完成 P16：知识库 JSON 通道，三格式（kdb/SQL/JSON）互通。
> 验证：编译 0 warning；`smoke.ps1` **177/177 PASS**（新增 14 项 JSON 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `export_json` | kdb 知识 → JSON（确定性：关键字/运算符排序，2 空格缩进） | `src/code/code_store.{h,cpp}` |
| `import_json` | 最小 JSON 解析器（对象/数组/字符串/数字，`\" \\ \n \t \r \/` 转义），校验后载入 | 同上 |
| 命令 | `code store <kdb> export-json <out.json>`、`code store <json> import-json <out.kdb>` | `code.cpp` store_cmd |
| 错误 | 语法错误/缺字段/重复运算符 → 明确 `json-error`，退出 1 | 同上 |

## 2. JSON 格式

```json
{
  "language": "cpp",
  "version": "cpp17",
  "keywords": ["bool", "char", "..."],
  "operators": [
    {"symbol": "+", "precedence": 12, "assoc": "left"},
    {"symbol": "=", "precedence": 2, "assoc": "right"}
  ]
}
```

## 3. 实测

```powershell
code_cli.exe store knowledge\cpp.kdb export-json cpp.json
store_export_json=cpp.json keywords=14 operators=14

code_cli.exe store cpp.json import-json back.kdb
store_import_json=cpp.json language=cpp version=cpp17 keywords=14 operators=14
store lang=cpp version=cpp17 keywords=14 operators=14 source=cpp.json
store_errors=0
store_export=back.kdb

code_cli.exe store back.kdb
store_errors=0
```

错误用例：

```
{"language": "cpp",        → json-error: expected '{'（BOM/截断）→ exit 1
{"language":"cpp"}         → 校验缺 version/keywords/operators → store_errors=3 → exit 1
重复 "+" operator          → json-error: duplicate operator:+ → exit 1
```

## 4. 本轮修复

- **UTF-8 BOM**：PowerShell `Set-Content -Encoding utf8` 写 BOM，`import_json` 首字符不是 `{` 误报；
  已在读入后跳过 `EF BB BF`（与 kdb/actiongen 加载器一致）。

## 5. 限制 / 下一步（P17）

- JSON 解析器是最小子集：不支持 `\uXXXX`、浮点 precedence、注释；字段顺序无关但类型严格。
- 只覆盖 store 的 language/version/keywords/operators；`token_type`/模板/模式等表未进 JSON。
- P17：**三格式一致性**：kdb ↔ JSON ↔ SQL 全链路校验（导出/导入/往返/差异），并加一致性脚本与 smoke 门禁。
