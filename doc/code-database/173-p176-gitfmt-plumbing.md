# 173 — P176：vcs 子命令 git 风格输出（第 5 批：hash-object/cat-file/rev-parse/ls-files/read-tree/write-tree）

> 轮次：P176（循环目标第 5 轮）｜写域：本文、`code_vcs_gitfmt.h/.cpp`（6 个渲染器 + stderr 静默）、`code_vcs.cpp`（分发）、`gitfmt_matrix.json`、`gitfmt_smoke.py`、README/状态计数｜状态：smoke **641/641**、gitfmt **25/33 done**

## 1. 本轮实现（git 形状对照）

| vcs | git 参照 | 输出形状（实测） |
| --- | --- | --- |
| `hash-object <file>` | `git hash-object` | 单行 64 位十六进制（vcs 用 SHA-256，git 为 SHA-1） |
| `hash-object -w` | 同 | 同上（写入对象库，不额外打印） |
| `write-tree` | `git write-tree` | 单行 tree oid |
| `ls-files` | `git ls-files` | 每行一个路径 |
| `ls-files --stage` | `git ls-files --stage` | `<mode> <oid> <stage>\t<path>` |
| `rev-parse <rev>` | `git rev-parse` | 单行完整 oid |
| `rev-parse --short <rev>` | 同 | 单行 7 位缩写（渲染层过滤 `--short`） |
| `cat-file -t <rev>` | `git cat-file -t` | 单行类型（`commit`/`tree`/`blob`/`tag`） |
| `cat-file -p <rev>` | `git cat-file -p` | 对象原始内容（保留空行；stderr 的 `vcs_cat=ok` 摘要被静默） |
| `read-tree` | `git read-tree HEAD` | 静默（成功无输出） |

实现要点：
- `gitfmt_field` 改为优先按 `" key="` 边界匹配（修 bug：`tree=` 曾在 `vcs_write_tree=ok` 内部误命中，导致 write-tree 打印 `ok`）；
- `cat-file` 渲染时用 `dup2` 把 stderr 临时重定向到 NUL（机器摘要在 stderr），`-t` 解析 `vcs_type=`，`-p` 直接输出捕获的原始 payload（保留 commit 头部与正文之间的空行）；
- `ls-files --stage` 由机器行重组为 git 的制表符格式；`read-tree` 静默执行。

## 2. 实测对照（gitfmt_smoke.py 新增 10 项，全部 PASS）

- `hash-object`：vcs 单行 64hex / git 单行 40hex（形状一致）
- `write-tree`：双方各自单行 oid
- `ls-files`：路径集合与 git 完全相同；`--stage` 的路径列与 tab 结构一致
- `rev-parse`：单行 oid；`--short` 为 7 位
- `cat-file -t`：双方均为 `commit`；`-p` 双方以 `tree ` 开头且 vcs 含 author 行
- `read-tree`：vcs 与 `git read-tree HEAD` 均静默

`gitfmt=ok commands=25 pending=8 matrix=33`

## 3. 门禁

- `build_vcs.ps1` 0 warning；`smoke.ps1` **641/641**
- checkers：help 36、tools 18、capability 35/35/0/0、doc links 无 broken
- 文档 01–173；`E:\github\iwant\code_vcs.exe` 已更新为第 5 批构建

## 4. 限制（如实）

- 哈希算法不同：vcs 为 SHA-256（64 位）、git 为 SHA-1（40 位），对照按“单行/十六进制/长度”形状校验
- `cat-file` 仅支持 `-t`/`-p`（无 `-s`/`-e`/`--batch`）；`ls-files` 无 `-o`/`--deleted` 等筛选
- `read-tree` 无 `-m/-u` 选项；`rev-parse` 无 `--verify`/`--git-dir` 等输出模式
- 输出里的作者/时间仍是 vcs 的固定身份（`iwant <iwant@localhost>`、1700000000）

## 5. 后续（剩 8 项）

- 第 6 批：`gc`/`pack`/`unpack`/`verify`/`repack`/`pack-refs`/`submodule`（git 对应：`gc`、`pack-objects`、`unpack-objects`、`fsck`、`repack`、`pack-refs`、`submodule`）
- 第 7 批：`help` 与收口（矩阵 33/33 后停止循环并给出总报告）
- 矩阵 25/33 done，pending=8

## 6. 验证现状

- 65 源 0/0、smoke **641/641**、gitfmt **25/33 done**、checkers=18、capability 35（35/0/0）、docs 01–173
- tag `code-package-p176`
