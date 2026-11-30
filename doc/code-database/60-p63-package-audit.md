# 60 P63：包级类规范审计（全 package 类源码）

> 前置：P62 优化器 Pass 管线（`59-p62-pass-pipeline.md`）。按授权"优化 iwant 下所有 package 的 class 源码"，
> 先建立可重复审计工具，输出全仓类规范报告，再给出分阶段修复建议。
> 验证：编译 0 warning；`smoke.ps1` **353/353 PASS**（含审计门禁）。

## 1. 本轮实现

| 内容 | 说明 | 文件 |
| --- | --- | --- |
| 审计工具 | `tools/package_class_audit.py`：扫描 `src/*/` 全部 `.h/.hpp/.cpp`，统计类声明、include guard、TEST 宏、`#ifdef`、空格缩进（4 空格） | `ai/code-package/tools/` |
| 输出 | `package_class_audit=ok packages=… files=… classes=… issues=…` + 分类明细 + 按 issues 排序的 top 包；支持 `--json` | 同上 |
| 门禁 | smoke 增 2 项（工具退出 0、classes>=1） | `validation/smoke.ps1` |
| 工具修正 | 类声明正则补 `re.M`（否则 `classes=0`）；guard 识别 `# ifndef`（两个 `*_def.h` 宏头文件为误报） | 同上 |

## 2. 实测（全仓）

```
package_class_audit=ok packages=100 files=6239 classes=3118 issues=2512
package_class_issues guard_missing=0 test_missing=1442 ifdef=2 space_indent=1068
package_class_top math=979 instruction=951 keywords=261 sql=185 http=74 uri=10 object=5 command=4 stock=3 algorithm=2
```

| 类别 | 数量 | 说明 |
| --- | ---: | --- |
| guard_missing | 0 | 修正正则后无缺失头文件保护 |
| test_missing | 1442 | 大量历史词条类无 `//#define X_TEST` 保护（非本次引入） |
| ifdef | 2 | `src/object/object.cpp` 的 `#ifdef WINDOWS_OS`（与 AGENTS "禁 #ifdef" 冲突） |
| space_indent | 1068 | 历史文件空格缩进（math/instruction 为主） |

## 3. 发现与结论

1. **`code` 包不在 top issues 列表**：新增/维护的类文件规范（Tab、guard、TEST、命名）符合约定。
2. `object.cpp` 两处 `#ifdef WINDOWS_OS` 是**真实可移植性缺陷**：`WINDOWS_OS` 在非 Windows 构建中定义为 0，
   `#ifdef` 仍为真，会错误编译 `SIGBREAK` 分支；应改 `#if WINDOWS_OS`。
   但 `object.cpp` 依赖 `mysql.h`（本机无 SDK），当前无法完成"编译验证"，因此本轮只记录、不盲改。
3. 历史词条类（math/instruction/keywords）的 `test_missing/space_indent` 属存量风格问题，批量重构需独立分支与全量编译验证。

## 4. 下一轮 code class / code database 优化建议（P64 推荐）

### code class
1. **修 `object.cpp` 的 `#ifdef`**：先做 `-E`（预处理）验证（临时 stub `mysql.h` 等），再改 `#if WINDOWS_OS`，
   用预处理输出 diff 证明仅 SIGBREAK 分支随平台正确切换。
2. **const 审计**：工具增加"只读方法可加 const"启发式（`CcodeLexer::kind_name` 已是 static；`CcodeScan/CcodeOptimize` 的 helper 可 const）。
3. 对 math/instruction 做**分批格式化**（只改缩进，按包提交，每批跑审计对比 issues 下降）。

### code database
1. `opt_rule.enabled` 导出 JSON（`tools/opt_rules_export.py`），`opt` 支持 `CODE_OPT_RULE_FILE` 读取启用集合；
2. `kdb_sql_sync` 支持 `opt_rule` 的 kdb↔SQL 往返与校验；
3. 新增 `package_profile`（包名/文件数/类数/issues）表，把本轮审计结果入库，作为包优化进度看板数据。

**P64 建议**：先做 `opt_rules_export.py` + 优化器读取 JSON 规则文件（code class + code database 联动，易验证），
P65 再处理 `object.cpp` 的预处理验证修复与格式化批次。

## 5. 版本

- commit：`Add package class audit tool`
- tag：`code-package-p63`
