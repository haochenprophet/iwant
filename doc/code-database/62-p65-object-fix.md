# 62 P65：object 包平台守卫修复（跨包类源码优化）

> 前置：P63 包级审计发现 `src/object/object.cpp` 两处 `#ifdef WINDOWS_OS`；P64 规则文件。
> 本轮按授权修复该**真实可移植性缺陷**，并用预处理输出做可重复验证。
> 验证：编译 0 warning；`smoke.ps1` **359/359 PASS**；`preprocess_check=ok`。

## 1. 缺陷与修复

```cpp
// src/object/object.cpp（修复前）
#ifdef WINDOWS_OS
	this->register_signal(SIGBREAK);
	this->register_signal(SIGABRT_COMPAT);
#endif
...
#ifdef WINDOWS_OS
case SIGBREAK:
case SIGABRT_COMPAT:
#endif

// 修复后
#if WINDOWS_OS
...
#endif
```

**为什么是缺陷**：`WINDOWS_OS` 在 iwant 中始终被定义为 `0/1`（平台宏），非 Windows 构建时 `WINDOWS_OS=0`。
`#ifdef` 只判断"是否定义"，因此在 Linux 上仍为真 → 会编译 `SIGBREAK`/`SIGABRT_COMPAT`（MinGW 专有），
导致非 Windows 构建失败或引入错误信号。`#if WINDOWS_OS` 才正确按平台裁剪。

## 2. 验证工具（新）

`tools/preprocess_check.py`：
- 用 `python -m ziglang c++ -E` 预处理 `object.cpp`（预定义 `ALL_H_INCLUDE/G_CODE_I` 跳过全量头，避免缺 SDK 头）
- 断言：
  - `WINDOWS_OS=0` → 输出不含 `register_signal(21)`（SIGBREAK）/`register_signal(6)`（SIGABRT_COMPAT）
  - `WINDOWS_OS=1` → 两者都存在
  - 源文件不再出现 `#ifdef WINDOWS_OS`
- smoke 增门禁 → 359 断言

实测：

```
preprocess_check=ok windows_only=2 linux_excluded=1 windows_included=1
```

## 3. 限制（如实）

- `object.cpp` 依赖 `mysql.h` 等第三方头，本机无 SDK 头，**无法做完整编译/链接验证**；
  预处理验证只能证明平台分支裁剪正确。完整编译验证需补 `mysql` 等 stub 或安装 SDK。
- 本轮未改 `object.h`；包级审计其余发现（math/instruction 缩进、TEST 宏存量）按建议后续分批处理。

## 4. 下一轮 code class / code database 优化建议（P66 推荐）

### code class
1. 建立**stub 头集合**（`mysql.h` 等最小声明）用于跨包 `-fsyntax-only` 扫描，把"可编译验证"扩展到 object/sql 等包；
2. `CcodeScan/CcodeOptimize` 只读 helper 标 `const`；`CcodeParser::dump` 拆 `dump_ast/dump_stats`；
3. math/instruction 缩进格式化：每包一批 + `package_class_audit.py` 前后对比。

### code database
1. `code_v3_package_profile.sql`：包名/文件数/类数/issues/采集时间，把 P63 审计入库为看板；
2. `kdb_sql_sync.py` 支持 `opt_rule` 的 kdb↔SQL 往返（P64 已有 kdb 导出，补 SQL 侧）；
3. `capability.json` 增 `rules` 数组并纳入 `opt_rules_check.py`。

**P66 建议**：先补 `package_profile` 表 + P63 审计数据导入工具（code database 闭环），
再做第十一轮全量回归与阶段总结；若时间允许继续 stub 化跨包编译验证。

## 5. 版本

- commit：`Fix object.cpp platform guards`
- tag：`code-package-p65`
