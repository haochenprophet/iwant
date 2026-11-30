# 10 P5：CcodeIR 与 CcodeGen（IR + C++/Python 生成）

> 前置：P4 语义检查（`09-p4-code-semantic.md`）。本轮完成 P5：AST → 归一化 IR → 目标语言源码。
> 验证：编译 0 warning；`smoke.ps1` **66/66 PASS**（新增 21 项：IR 5 + 生成 16）。

## 1. 本轮实现

| 组件 | 说明 | 文件 |
| --- | --- | --- |
| `CcodeIR` | 复用 `CcodeParser` AST，扁平化为 `ir:` 行（var/assign/binop/unop/if/while/return/ident/const…） | `src/code/code_ir.{h,cpp}` |
| `CcodeGen` | AST → C++/Python 源码，写文件并打印统计；未知目标报错 | `src/code/code_gen.{h,cpp}` |
| 动作 | `ir=BIT9`、`gen=BIT10` | `code_action.h/.i` |
| 命令 | `code ir <source> <kdb>`、`code gen <source> <kdb> <cpp|py> [out]` | `src/code/code.cpp` |

## 2. IR 实测

```powershell
code_cli.exe ir samples\sample.cpp knowledge\cpp.kdb
ir:var int x
ir:  binop +
ir:    const number 1
ir:    binop *
...
ir:if
ir:while
ir:return
ir_nodes=31 parse_errors=0
```

IR 是"目标语言无关"的中间层：后续接 `transform_rule/gen_rule` 时，IR 行可直接映射到模板。

## 3. 代码生成实测

```powershell
code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb cpp out.cpp
gen_target=cpp gen_lines=29 parse_errors=0 out=out.cpp
# out.cpp:
int main()
{
	int x = (1 + (2 * 3));
	if ((x > 3)) {
		x = (x - 1);
	} else {
		x = (x + 1);
	}
	while ((x < 10)) {
		x = (x + 1);
	}
	return x;
}

code_cli.exe gen samples\sample.cpp knowledge\cpp.kdb py out.py
gen_target=py gen_lines=17 ...
# out.py:
def main():
    x = (1 + (2 * 3))
    if (x > 3):
        x = (x - 1)
    else:
        x = (x + 1)
    while (x < 10):
        x = (x + 1)
    return x
```

**验证闭环**（smoke 内执行）：
- 生成的 `out.cpp` 用 `zig c++ -std=c++11 -c` 编译 → exit 0；
- 生成的 `out.py` 用 `python -m py_compile` → exit 0；
- 未知目标 `rust` → `Error:unsupported target`，退出 1。

## 4. 设计决定与限制

1. **表达式全括号化**：生成 `(a + (b * c))`，牺牲少量可读性换取"永不因优先级出错"；后续可加最小括号算法。
2. **IR 与生成共用 AST**：`CcodeIR`/`CcodeGen` 都复用 P2 的 `CcodeParser`，避免第二套语法实现。
3. **目标语言插件化**：`gen` 目前内置 cpp/py 两个分支；按方案下一步改为"目标语言模板表驱动"（`code_template`）。
4. **未覆盖**：函数定义/调用、数组、指针、结构体、类、字符串运算；只支持 C-like 子集。
5. **不做格式化优化**：行宽/空行/命名风格未处理；确定性输出已满足（同输入同输出）。

## 5. 下一步（P6）

- `CcodeVerify`（`verify=BIT11`）：`code verify <source> <kdb> <target>` → 生成临时文件 → 调外部编译器/解释器（`CreateProcessA`/`fork+exec`，禁止 `system()/popen()`）→ 结构化结果与超时。
- 修复环：编译失败 → 诊断行号 → 换生成策略（最小改动：括号/缩进/返回类型）→ 重试 ≤2 轮。
- 测试：verify cpp/py 通过；人为破坏产物 → verify 失败且含编译器错误；超时用例。
