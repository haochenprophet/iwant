# Object 通用调用表达式解析器

> 源码：`src/object/object_expr.h/.cpp`　测试：`ai/object-expression/validation`
> 上游计划：[doc/cstdio-class/02-libc-classization-plan.md](../../doc/cstdio-class/02-libc-classization-plan.md)

## 能力

`Object` 现在自带：

```cpp
int parse_call_expression(const std::string &text, Cexpr_node &out,
                          std::string *error = nullptr) const;
int eval_call_expression(const std::string &text, Cexpr_result &result,
                         const std::vector<Cexpr_value> &positional = {});
virtual bool can_call_expression(const std::string &alias,
                                 const std::vector<Cexpr_value> &args) const;
virtual int invoke_call_expression(const std::string &alias,
                                   const std::vector<Cexpr_value> &args,
                                   Cexpr_result &result);
```

- 所有 `Object` 子类继承解析/求值能力。
- 任何子类只要重写 `can_call_expression` + `invoke_call_expression`，就成为可调用对象。
- `Clibc` 已作为 libc 的 dispatcher 重写这两个虚函数，可解析 `strlen("x")`、`printf("%d", abs(-7))`。

## 语法

```text
expression := alias '(' [arg (',' arg)*] ')'
arg        := "string" | 'string' | number | true | false | null
            | nested_call | $1 | ${1} | '(' arg ')'
```

已处理：

- 括号平衡、嵌套调用
- 双引号/单引号字符串及转义（`\n`、`\t`、`\"`、`\xHH` 等）
- `//` 行注释、`/* ... */` 块注释
- 顶层逗号切分（字符串/注释/括号内逗号不切）
- `$1` / `${1}` 位置参数（1-based）
- 尾随垃圾、未闭合字符串/注释、裸标识符、未知 alias 的显式错误

## 示例

```cpp
Object root;
Clibc libc;
root.addMe(&libc);

Cexpr_result r;
root.eval_call_expression("strlen(\"hello\")", r);        // r.value.i == 5
root.eval_call_expression("printf(\"%d\", abs(-7))", r);  // r.output == "7"
root.eval_call_expression("strlen($1)", r, {Cexpr_value::makeString("hi")});
```

## 边界

- 目前只支持“字面量 + 嵌套调用 + 位置参数”，不支持变量、算术、数组下标、成员访问、lambda（变量/脚本由 `ClibcInterpreter` 在 R6 提供）。
- `printf` 的 `%n$` POSIX 位置格式尚未接入；当前“位置参数”指 `$1` 表达式占位。
- 值层已共享扩展：`cexpr_uint` / `cexpr_bytes` / `cexpr_handle` 与 `Cexpr_result.outputs`（R2 super-libc）；`Clibc` 注册表由 `src/libc` 提供（R3 起扩大覆盖，安全策略/扫描器在 R5+）。

## 验证

```powershell
powershell -File ai/object-expression/validation/build.ps1
& ai/object-expression/validation/object_expr_test.exe
# EXPR pass=21 fail=0 (R2; Linux: see ai/libc-class/validation/libc_check.py in R9)
```
