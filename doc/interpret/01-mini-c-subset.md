# 迷你 C 子集（解释器交付说明）

> 本文件描述 iwant 解释器当前**已验证**的最小 C 子集、知识文件格式、用法与限制。
> 证据来自可重复门禁：@@ai/object-factory/build_keywords.ps1@@（59/59 断言）。

## 1. 组成

| 部件 | 位置 | 作用 |
| --- | --- | --- |
| 知识文件 | @@doc/interpret/knowledge/c_min.kw@@ | 关键字表 + 运算符优先级 |
| 词法 | @@src/code/code_lexer.cpp@@ | 源码 → token（关键字由知识文件判定） |
| 语法 | @@src/code/code_parser.cpp@@ | token → CodeNode（C 子集） |
| 关键字树 | @@src/keywords/keyword_tree.cpp@@ | CodeNode → Ckeyword_node（绑定执行器） |
| 执行 | @@src/keywords/keyword_exec.cpp@@ | 遍历并求值 |

## 2. 知识文件格式

@@@@@@
language c                 # 语言名（"py"/"python" 走另一套语义）
keyword if                 # 关键字，逐行列出
operator = 1 right         # 运算符 + 优先级 + 结合性
@@@@@@

@@#@@ 开头为注释；空行忽略。

## 3. 用法

@@@@@@cpp
CcodeLexer lexer;
lexer.knowledge.load((char *)"doc/interpret/knowledge/c_min.kw");
lexer.scan((char *)"prog.c", tokens);

CcodeParser parser;
parser.knowledge.load((char *)"doc/interpret/knowledge/c_min.kw");
parser.parse_tokens(tokens);

Ckeyword_tree tree;
tree.build(parser.root);

Ckeyword_exec exec;
exec.exec(tree.root);
@@@@@@

## 4. 已验证子集

| 语法 | 状态 | 证据 |
| --- | --- | --- |
| 赋值 / 四则 / 比较 | ✅ | x=1+2; |
| if / else / 嵌套 | ✅ | x==5 / a==3 |
| while | ✅ | n==3 |
| for（三段式） | ✅ | s==6 |
| break / continue | ✅ | k==3 / t==4 |
| 块作用域（C 语义） | ✅ | 块内首次赋值出块即失 |
| 函数定义 / 调用 / 参数 / return | ✅ | f()==3、g(2)==3（Round 068） |
| 多参数函数（2-3 个 int） | ✅ | add(2,3)==5、sub(4,9)==-5（Round 080） |
| 默认参数 | ✅ | inc(1)==3、inc(1,10)==11（Round 082） |
| 递归 | ✅ | fact(5)==120、sum(100)==5050（深度 100） |
| switch / case / default | ✅ | case 2 → x==20（Round 070） |
| 数组声明 / 下标读写 | ✅ | int a[3]; a[0]+a[1]==12 |

## 5. 未支持清单（未验证即未支持）

| 语法 | 状态 | 说明 |
| --- | --- | --- |
| 指针 / 引用 | ❌ | 类型文本可带 * / &，但执行层无 & 与 * 解引用（Round 083 确认） |
| 结构体 / 类 | ❌ | 未测 |
| 多参数函数 | ❌ | 只测了零参、单参 |
| 闭包 / lambda | ❌ | 未测 |
| 预处理器 / 头文件 | ❌ | 词法层未覆盖 |
| raise / throw | ✅ | 解析 + 执行报错（Round 076） |
| assert | ✅ | assert 1 通过、assert 0 报错（Round 083） |
| 超预算行为 | ✅ | max_depth 256；超限返回非 0、不产生结果（Round 074） |

> 规则 R73：未测语法不得声称支持。要新增支持，按第 7 节步骤执行并补门禁断言。

## 6. Python 分支（缩进语义）

| 项 | 值 |
| --- | --- |
| 知识文件 | @@doc/interpret/knowledge/py_min.kw@@（language py） |
| 词法 | 按 knowledge.language 自动选择 scan_python |
| 已验证 | if 块内赋值 y==2、while i==3 |
| 推荐用法 | @@tree.build(root, "py"); exec.exec_tree(tree);@@（语言随树传递） |
| 兜底用法 | @@exec.language = "py"; exec.exec(tree.root);@@ |

**注意**：@@Ccontext::language@@ 与 knowledge 是**两个开关**。
不设置 @@exec.language@@ 时，执行器按 C 语义给块压栈，Python 块内首次赋值的变量会丢失
（门禁里有一条断言专门记录这个行为）。这是**静默语义错误**，不是崩溃。

## 7. 运行预算

| 预算 | 默认值 | 来源 |
| --- | ---: | --- |
| 最大深度 | 256 | Ccontext 构造（parent 继承） |
| 最大步数 | 1,000,000 | 同上 |

已验证递归深度 100；**超预算（如 sum(300)）返回非 0 且不写结果**（Round 074 门禁断言）。

## 8. 如何扩展

1. 在 @@c_min.kw@@ 增加 @@keyword@@ / @@operator@@ 行；
2. 若解析器缺对应文法分支，在 @@code_parser.cpp@@ 增加 @@parse_*@@；
3. 增加门禁断言（@@ai/object-factory/keywords_table_test.cpp@@）；
4. 更新本文件的"已验证子集"表。

> 规则 R73：未测语法不得声称支持。
