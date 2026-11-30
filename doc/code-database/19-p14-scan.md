# 19 P14：CcodeScan 项目级扫描

> 前置：P13 函数/调用/数组（`18-p13-parser-functions.md`）。本轮完成 P14：目录级扫描与统计。
> 验证：编译 0 warning；`smoke.ps1` **158/158 PASS**（新增 8 项 scan 断言）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeScan` | 递归遍历目录（深度上限 64、跳过 junction/reparse），按语言过滤扩展名 | `src/code/code_scan.{h,cpp}` |
| 逐文件统计 | 行数/字节数/token 数/parse_errors；汇总 | 同上 |
| 清单输出 | 可选 `list_out`：`file=<path> lines=.. bytes=.. tokens=.. errors=..` | 同上 |
| 动作 | `scan=BIT16`：`code scan <dir> <cpp|py> [list_out]` | `code_action.h/.i` |
| 语言过滤 | cpp：`.cpp/.h/.hpp/.c`；py：`.py` | 同上 |

## 2. 实测

```powershell
code_cli.exe scan <dir> cpp out.txt
scan_language=cpp scan_files=3 scan_tokens=... scan_lines=... scan_bytes=... scan_errors=... list=out.txt
```

清单（节选）：

```
file=...\sample.cpp lines=11 bytes=... tokens=50 errors=0
file=...\functions.cpp lines=8 bytes=... tokens=... errors=0
file=...\bad.cpp lines=5 bytes=... tokens=... errors=2
```

负例：

```
code_cli scan <missing-dir> cpp   → Error:can not open the directory (exit 1)
code_cli scan <dir> rust          → Error:unsupported language (exit 1)
code_cli scan <empty-dir> cpp     → scan_files=0 (exit 0)
```

## 3. 设计决定

1. **与词法/语法复用**：每文件调用 `CcodeLexer::scan` + `CcodeParser::parse_tokens`，统计口径一致。
2. **语言知识可选**：`CODE_KDB` 设置时加载词表，否则按默认优先级解析；扫描不强制依赖库。
3. **安全遍历**：深度上限 64；Windows 跳过 `FILE_ATTRIBUTE_REPARSE_POINT`；POSIX 跳过符号链接目录。
4. **统计与文件分离**：汇总到 stdout，明细可选写文件，便于 CI 采集与人工排查。
5. **失败语义**：目录不可读/语言不支持 → 退出 1；单文件打不开只计数并继续（不中断全局扫描）。

## 4. 测试（158 项中 scan 相关 8 项）

- 3 文件临时目录 → `scan_files=3`、`scan_errors>=1`
- 清单存在且 3 行 `file=`
- 空目录 → `scan_files=0` 退出 0
- 缺失目录 → `can not open the directory` 退出 1
- 未知语言 → `unsupported language` 退出 1

## 5. 本轮修复

- smoke.ps1 编辑时把 `$env:CODE_INC` 行与 `$script:pass = 0` 拼成一行导致解析错误；已拆行并复跑通过（属测试脚本缺陷，非产品代码）。

## 6. 限制 / 下一步（P15）

- 仅两个语言族（cpp/py）扩展名映射；更多语言待扩展。
- 不做跨文件语义分析（仅单文件 parse）；项目级符号表是后续工作。
- 性能：逐文件顺序扫描，暂无并行/缓存；大项目可后续加。
- P15：**B4 可行性验证**：用 `CcodeActionGen` 生成动作表，通过编译开关替换真实 `code_action.i` 做"生成表 vs 手写表"差异报告与运行验证；不改默认行为。
