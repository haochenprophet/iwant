# class 包：模板引擎与 spec 驱动代码生成

> 对象：`src/class`（Cclass）、`src/template/temp_def.h`（公式）、`src/syntax/syntax_def.h`（语法）、
> `src/main`（Cmain）与 `src/code`（Ccode）的关系；
> 验证：`ai/class-class/validation`（13 断言 + `class_gen.exe`）；
> 自迭代：`ai/tools/selfgen_engine_loop.py`；公式库：`ai/template-library/`。

## 1. 引擎归属（不再混淆）

`batch/code.exe` 是一个**统一调度器**：`src/code/code.cpp` 的 `CODE_TEST` 入口执行
`add_global_objects()` 后 `dispatch_cmd(argc, argv)`，按 `argv[1]` 分派命令对象：

| 命令 | 类 | 源码 | 生成物 |
| --- | --- | --- | --- |
| `class` | `Cclass` | `src/class/class.cpp` | `<tag>.h/.cpp`（模板公式） |
| `main` | `Cmain` | `src/main/main.cpp` | 向 `<tag>.cpp` 追加测试 main |
| `code` | `Ccode` | `src/code/code.cpp` | `g_code.h/i/func.i` 包胶水 |

`src/template/temp_def.h` 提供公式；`src/syntax/syntax_def.h` 提供 `CLASS_SYNTAX` 说明；
`src/class/class.h` 中的 `template_spec/decl_spec/base_list/member_list/func_list` 是
**name-first 扩展点**——原实现只做 `[tag]/[TAG]` 替换，本次已实现其解析与生成。

## 2. 两种使用模式

### 2.1 tag 模式（兼容 batch 清单）

```text
code class demo
code main create_main demo
```

`Cclass::deal_cmd` 对每个 tag：`is_definable` 校验 → `create()`（`replace_temp(1)`）→
不存在才写 `demo.h/demo.cpp`；`Cmain` 用 `is_exist_func(...,"main")` 去重后追加 `MAIN_TEMP`。

### 2.2 template_spec 模式（本次新增）

```text
class widget : public Object {
    int x;
    double price = 1.5;
    int get(int v);
    void reset();
}
```

传给 `Cclass::deal_cmd` 的 argv 中直接是 spec 字符串（或经 `class_gen.exe` 从 `.spec` 文件读入）。
`Cclass::create_spec` 解析并填充：

| 解析项 | 结果 |
| --- | --- |
| 类名 | `widget` → 类 `Cwidget`、文件 `widget.h/.cpp` |
| 基类 | `: public Object`；缺省自动 `public Object`；多基类自动补 `public A, public B` |
| 字段 | `int x;`、`double price = 1.5;` 原样声明；构造初始化 `this->x = 0;`、`this->price = 1.5;` |
| 方法声明 | `int get(int v);`、`void reset();` |
| 方法内联体 | `int get() { return this->id; }` → 生成 `int Cnode::get() { return this->id; }` |
| 方法默认体 | 非 void → `return 0;`；void → 空体 |

生成公式：`CLASS_H_TEMP_SPEC` / `CLASS_CPP_TEMP_SPEC`（`src/template/temp_def.h`），
占位符 `[TAG] [tag] [base_spec] [members] [funcs] [ctor_inits] [method_defs]`。
已存在文件不覆盖（幂等）。

## 3. API（src/class/class.h）

```cpp
class Cclass : public Cfile {
public:
    string class_name, base_spec, member_text, func_text, ctor_inits, method_defs;
    int is_spec(const char *s) const;      // 含 { } 判为 spec
    int create_spec(const char *spec);     // 解析并填 temp/cpp_temp
    int write_spec_files();                // 写 <class_name>.h/.cpp（不存在才写）
    int create(void *p);                   // 旧 tag 模式
    int deal_cmd(int argc, char *argv[]);  // 两种模式入口
};
```

## 4. 验证

```powershell
powershell -File ai/class-class/validation/build.ps1
& ai/class-class/validation/class_test.exe     # CLASSGEN pass=13 fail=0
```

覆盖：tag 模式、spec 基类/字段/方法、内联方法体、多基类、幂等；`class_gen.exe` 为
独立 CLI（`class_gen <spec_file...>`），供自迭代调用。

## 5. 自生成循环（真实引擎）

```powershell
python ai/tools/selfgen_engine_loop.py
# stage 1/fields: generate=ok build=ok run=ok pass=2 fail=0
# stage 2/methods: pass=2
# stage 3/inline-bodies: pass=3
```

每阶段：`class_gen.exe`（真实 Cclass）读取 `ai/template-library/specs/*.spec` →
生成 `.h/.cpp` → Zig clang + 最小 Object 桩编译 → 运行断言 → 写
`ai/class-class/selfgen_history.json`。这是"生成→验证→再生成"的积分闭环，
后续可接入 `src/code` 的 `gen/selfhost/actiongen/repair` 与 `code.kdb` 规格库。

## 6. 扩展点与限制

- 解析器是**子集**：支持字段/方法声明/内联体/单/多基类；不支持模板参数、构造/析构自定义、
  运算符重载、嵌套类、预处理指令、方法体外置定义；
- 生成头文件固定 `namespace n_<tag>`/`using namespace`，包名与类标签一致；
- 生成物默认依赖 `object/object.h`；跨包基类需调用方自行 include；
- 未接入动作表生成（`CG_ACTION_*` 宏由 `code_macro_gen.py` 演示，尚未进 Cclass）；
- 旧 `member_list/func_list/base_list` 字段保留以兼容，但新逻辑用字符串文本生成；
- 自迭代目前是"能力递增的已验证阶段"，不是开放式自我修改；生产写回仍需复核/回滚门禁。

## 7. 相关

- 公式库：[ai/template-library/README.md](../../ai/template-library/README.md)
- 生成机制全解：[ai/kb/41-codegen-macros.md](../../ai/kb/41-codegen-macros.md)
- 全库深读：[ai/kb/42-src-deep-study.md](../../ai/kb/42-src-deep-study.md)
