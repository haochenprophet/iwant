# template-library：iwant 代码生成公式库

> 本目录把 iwant 生成器里的**字符串公式**提炼成可查询的模板库。
> 机器目录：[template_formulas.json](template_formulas.json)（由 `ai/tools/template_formula_catalog.py` 生成）。
> 引擎与验证：[src/class/class.cpp](../../src/class/class.cpp)（Cclass）、
> [src/template/temp_def.h](../../src/template/temp_def.h)、
> [ai/class-class/validation](../../ai/class-class/validation)、
> 文档 [doc/class-class/01-class-template-engine.md](../../doc/class-class/01-class-template-engine.md)。
> 研究：`ai/kb/41-codegen-macros.md`、`ai/kb/src-study/02-code-generation.md`。

## 1. 公式分层

| 层 | 宏（示例） | 文件 | 作用 |
| --- | --- | --- | --- |
| 类模板 | `CLASS_H_TEMP`、`CLASS_CPP_TEMP` | `src/template/temp_def.h` | `code class <tag>` 生成空类骨架 |
| **spec 类模板** | `CLASS_H_TEMP_SPEC`、`CLASS_CPP_TEMP_SPEC` | 同上（新增） | 带 `[base_spec]/[members]/[funcs]/[ctor_inits]/[method_defs]` 的类 |
| 测试 main | `MAIN_TEMP` | 同上 | `code main create_main <tag>` 追加测试 main |
| 全局/注册 | `GLOBAL_CLASS_TEMP`、`ADD_ME_TEMP` | 同上 | g_code.i / g_code_func.i 的单行公式 |
| 包胶水 | `G_CODE_H/I/FUNC_I_DEFINE(_PACKAGE)`、`G_CODE_ALL_H`、`G_CODE_ADD_OBJECT*` | `src/code/code.h` | Ccode 生成 `g_code.*` |
| 扩展公式 | `CG_CLASS_H_TEMP`、`CG_CLASS_CPP_TEMP`、`CG_G_CODE_*_PACKAGE`、`CG_ACTION_*_PACKAGE`、`CG_MAKEFILE_PACKAGE` | `src/code/code_generate.h` | 可被独立展开器消费的更灵活公式 |
| 语法 | `CLASS_SYNTAX`、`MAKE_SYNTAX` | `src/syntax/syntax_def.h` | 语法说明（[template_spec] 等） |

`template_formulas.json` 每条记录：`name`、`file`、`category`（class/main/global/package-glue/extended/spec-class/syntax/other）、
`placeholders`（`[tag]` 等）、`printf_slots`（`%s` 个数）、`value`（展开后的字符串）。

当前统计：**47 条公式**（class 2、spec-class 2、global 5、package-glue 12、extended 10、syntax 9、other 7）。

## 2. 公式的两种消费方式

1. **C++ 引擎**（真实构建产物）：
   - `Cclass::deal_cmd` 用 `CLASS_H_TEMP/CLASS_CPP_TEMP` + `Object::replace_temp` 生成 `<tag>.h/.cpp`；
   - `Cclass::create_spec` 用 `CLASS_H_TEMP_SPEC/CLASS_CPP_TEMP_SPEC` 解析 spec 并生成成员/方法；
   - `Cmain` 用 `MAIN_TEMP` 追加 main；
   - `Ccode` 用 `G_CODE_*` 生成包胶水。
2. **展开器**（独立验证/扩展）：
   - `ai/tools/code_macro_gen.py` 解析 `CG_*` 宏 + JSON spec → 生成整包（13 文件 / 8 断言）；
   - `ai/tools/iwant_selfgen.py` 使用等价的类/胶水模板生成 `src/iwant`；
   - `ai/tools/selfgen_engine_loop.py` 调用真实 `class_gen.exe`（Cclass）生成 → 编译 → 断言（三阶段）。

## 3. specs/

自生成循环的 `template_spec` 输入文件：

| 文件 | 内容 |
| --- | --- |
| `specs/selfgen_stage1.spec` | `class selfgen_box { int value; }` |
| `specs/selfgen_stage2.spec` | 字段 + 方法 + 内联方法体 |
| `specs/selfgen_stage3.spec` | 字段 + `std::string` + 内联方法体 |

语法（Cclass `create_spec` 支持子集）：

```text
class <Name> [: <base>[, <base>...]] {
    <type> <field> [= default];
    <ret> <method>(<params>);
    <ret> <method>(<params>) { return ...; }
}
```

- 基类缺省 `public Object`；多个基类自动加 `public`；
- 字段默认值：数字 `0`，`string` `""`，显式 `= expr` 原样使用；
- 方法无内联体时：非 `void` 生成 `return 0;`，`void` 生成空体；
- 生成文件：`<Name>.h` / `<Name>.cpp`；已存在不覆盖（幂等）。

## 4. 命令

```powershell
# 重新生成公式目录（47 条）
python ai/tools/template_formula_catalog.py

# 真实 Cclass 引擎验证（13 断言）
powershell -File ai/class-class/validation/build.ps1
& ai/class-class/validation/class_test.exe

# 真实引擎自生成循环（三阶段，生成→编译→断言）
python ai/tools/selfgen_engine_loop.py

# 扩展宏展开演示（13 文件 / 8 断言）
python ai/tools/code_macro_gen.py --out $env:TEMP\macro_demo --build
```

## 5. 扩展方法

1. 在 `src/template/temp_def.h`（类级）或 `src/code/code_generate.h`（包级）新增 `#define` 公式；
   占位符统一 `[lower]/[UPPER]` 或 `%s` 风格；
2. 在 `Cclass`/`Ccode` 中消费公式（或加入 `code_macro_gen.py` 的展开表）；
3. 在 `specs/` 增加 spec 文件，并在 `selfgen_engine_loop.py` 增加阶段；
4. 跑 §4 的验证；`template_formula_catalog.py` 会自动收录新宏；
5. 提交公式、spec、验证结果（history）与文档。
