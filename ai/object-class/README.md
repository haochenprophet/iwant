# ai/object-class — Object 类库工作区（object-R1）

> 目标：学习并增强 `src/object`：任何类 `public Object` 获得基本调用；通过 `add` 把其他类与 func 动态挂入类库；`name`/`where`/`uuid`（+id）在时空内定位；修复历史审计中的真实缺陷。
> 文档：[doc/object-class/README.md](../../doc/object-class/README.md)、[01 学习/架构](../../doc/object-class/01-object-library.md)、[02 本轮 API](../../doc/object-class/02-object-add-and-space-time.md)、[04 验证](../../doc/object-class/04-validation.md)；KB：[49-object-dynamic-extension.md](../kb/49-object-dynamic-extension.md)。
> 历史基线：[ai/kb/16-object.md](../kb/16-object.md)、[ai/kb/src-study/01-core-object-model.md](../kb/src-study/01-core-object-model.md)、[doc/file/file-class/14-object-universe-origin.md](../../doc/file/file-class/14-object-universe-origin.md)。

## 目录

| 路径 | 内容 |
| --- | --- |
| `validation/check.py` | Linux 真源码门禁：`object.cpp` + `object_expr.cpp` + `data.cpp` + 最小 `global/g_code.i`/uuid 桩；normal/`--asan`/`--debug`；`object.cpp` 单独 `-Werror` |
| `validation/object_core_test.cpp` | 134 断言：身份/家族/函数库/定位/时空/分派/排序/动作/工厂 |
| `validation/stub/` | 桩边界：`global/g_code.i`、确定性 `uuid/uuid.h` |
| `object_matrix.json` + `tools/object_matrix.py` | 24 能力/129 测试引用/10 修复/7 限制的校验矩阵 |
| `notes/00-object-study.md` | 逐行学习笔记（含旧结论 vs 现状、限制） |
| `PROGRESS.md` | 本轮记录 |

## 快速验证

```bash
python3 ai/object-class/validation/check.py
python3 ai/object-class/validation/check.py --asan
python3 ai/object-class/validation/check.py --debug
python3 ai/object-class/tools/object_matrix.py --check
python3 ai/object-expression/validation/check.py
```
