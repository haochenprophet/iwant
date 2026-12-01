# 131 — P134：vcs 命令 × git 能力矩阵总览

> 轮次：P134（goal 第 29 轮）｜写域：本文、capability note、README 索引｜状态：冻结于 smoke 613/613
> 依据：P106 映射文档 [103](103-p106-git-vcs-map.md)、P107 审计 [104](104-p107-code-folder-audit.md)、P108–P133 各轮实现文档与 `vcs help`（79 行实测）。

## 1. 结论

- `vcs` 已实现 **37 个业务子命令**（+ help），覆盖 git 的主要 porcelain 与关键 plumbing 能力。
- 对象模型为 **SHA-256 + `.code` 私有布局**；与 git 的互操作通过 `import-git`（读 git SHA-1 pack）与 `export-git`（写标准 `.git` + index/worktree/packed-refs）双向完成。
- 尚未实现集中在：网络协议、packed 写侧、交互式/复杂拓扑操作、submodule/notes/bisect/worktree/LFS/hooks。

## 2. git 命令 × vcs 对照矩阵

### 2.1 Porcelain（面向用户）

| git | vcs 对应 | 状态 | 文档 | 备注 |
| --- | --- | --- | --- | --- |
| init | `init [--bare]` | implemented | 105,115 | `.code` 布局；bare 仓库 |
| add | `add <path>` | implemented | 105 | 冲突态逐路径解决（P114） |
| status | `status [--short\|--porcelain]` | implemented | 105,117 | 冲突码 UU/AA/DU/UD（P114） |
| commit | `commit -m [-a]` | implemented | 105,112 | merge 状态守卫 |
| log | `log` | implemented | 105,112 | 第一父链遍历 |
| diff | `diff [--cached]` | implemented | 105,117 | 二进制/16MiB 跳过、200 行上限 |
| branch | `branch [-d\|-D]` | implemented | 105,128 | 删除含 loose+packed（P131） |
| checkout | `checkout <ref>` | implemented | 106,112 | 脏拒绝、merge 守卫 |
| switch | `checkout`（含分支前移） | partial | 106 | 无独立 `switch` 子命令 |
| merge | `merge [--no-markers\|--abort\|--continue]` | implemented | 107,110,111 | git 风格标记/diff3（P116） |
| reset | `reset [--soft\|--mixed\|--hard]` | implemented | 116 | 基于 reflog 恢复 |
| remote | `remote add/list/remove` | implemented | 115,127 | 本地路径协议 |
| fetch | `fetch [--tags] [--prune]` | implemented | 115,127,129 | 统一 loose+packed refs 读；packed 对象可读（P132） |
| push | `push <remote> <branch> [--all\|--tags]` | implemented | 115,127,129 | non-ff 拒绝、`--force-with-lease`（P133） |
| clone | `clone <path> <dir>` | implemented | 115,129 | 物化工作区 |
| cherry-pick | `cherry-pick [--no-commit]` + continue/abort | implemented | 114 | author 保留 |
| rebase | `rebase <upstream>` + continue/abort | partial | 114 | 线性 first-parent 重放；无 -i/--onto |
| revert | — | planned | — | 无 |
| stash | — | planned | — | 无 |
| tag | `tag [-d]` | implemented | 105,128 | 轻量/annotated；删除含 packed |
| blame | — | planned | — | 无 |
| grep | — | planned | — | 无（包内 file grep 独立） |
| reflog | `reflog [--limit N]` | implemented | 116 | 读取 logs/HEAD + 分支 |
| gc | `gc [--dry-run\|--pack]` | implemented | 116,119,123 | 可达性清理 + repack 语义 |
| pack-refs | `pack-refs [--prune]` | implemented | 126,131 | `.code/packed-refs` 写侧 |
| fsck | `verify [--pack]` | partial | 116,118 | 校验对象/pack，不做完整连通性报告 |
| worktree | — | planned | — | 无 |
| submodule | — | planned | — | 无 |
| notes | — | planned | — | 无 |
| bisect | — | planned | — | 无 |
| archive | — | planned | — | 无 |
| bundle | `pack`/`unpack` | partial | 118,121 | VSPK 容器，非 git bundle 格式 |
| lfs | — | planned | — | 无 |

### 2.2 Plumbing（底层）

| git | vcs 对应 | 状态 | 文档 | 备注 |
| --- | --- | --- | --- | --- |
| hash-object | `hash-object [-w]` | implemented | 105 | SHA-256 envelope |
| cat-file | `cat-file -t\|-p` | implemented | 105,118 | loose 优先 pack 回退 |
| rev-parse | `rev-parse` | implemented | 105 | refs 合并读（P130） |
| rev-list | `rev-list [--max-count N]` | implemented | 105 | 第一父链 |
| write-tree | `write-tree` | implemented | 105 | |
| read-tree | `read-tree [--index]` | implemented | 109 | git DIRC v2/v3 只读 |
| ls-files | `ls-files [--stage]` | implemented | 109 | |
| update-ref | — | partial | — | 内部 `update_ref_atomic`，无 CLI |
| symbolic-ref | — | partial | — | HEAD 读写内部实现 |
| commit-tree | — | planned | — | 无独立命令 |
| mktree | — | planned | — | 无 |
| unpack-objects | `unpack` | partial | 118 | VSPK 专用 |
| pack-objects | `pack`/`repack` | partial | 118,120,124 | VSPK v3（真实 zlib）；非 git pack 格式 |
| index-pack | `import-git` | implemented | 123,124 | 读 git SHA-1 pack/idx |
| fast-export/import | `export-git` | partial | 124,125 | 写标准 `.git`（objects/refs/index/worktree/packed-refs） |
| show-ref | `vcs help`/`branch`/`tag` | partial | — | 无独立 show-ref |

## 3. 轮次实现清单（P106–P133）

| 轮次 | 主题 | 关键交付 |
| --- | --- | --- |
| P106 | git 命令映射排程 | 103 文档：52 命令 + P0–P3 优先级 |
| P107 | code 目录审计 | 104：168 文件/83 类，stub 处置计划 |
| P108 | 对象存储/提交/分支/标签/检出 | `init/hash-object/cat-file/rev-parse/status/add/write-tree/commit/log/diff/rev-list/branch/tag/checkout` |
| P109 | index v2 读取 | `Ccode_vcs_index`、`read-tree`/`ls-files` |
| P110–P111 | merge 三路 + 引擎拆分 | `Ccode_vcs_odb`/`Ccode_vcs_refs` |
| P112–P114 | dir3/冲突态 + continue | stage 1/2/3、`merge --abort/--continue`、冲突码 |
| P115–P117 | tree/commit/merge worker + diff3 | 引擎拆分、`VCS_MERGE_CONFLICT_STYLE` |
| P118–P119 | remote/push/fetch/clone + reflog/reset/gc | `Ccode_vcs_remote`、`Ccode_vcs_gc` |
| P120 | status/diff worker | `Ccode_vcs_status`/`Ccode_vcs_diff` |
| P121–P124 | pack/unpack/verify + repack + deflate | `Ccode_vcs_pack`（VSPK v3，真实 zlib） |
| P125–P127 | 门禁恢复 + export-git/packed-refs | harness 宏、`Ccode_vcs_gitpack` |
| P128–P129 | index/worktree/packed-refs 导出 + pack-refs | DIRC v2 写出、`.code/packed-refs` |
| P130–P132 | remote refs 统一 + branch/tag 删除 + fetch prune/packed 对象 | delete_ref、packed-only 远端 |
| P133 | force-with-lease + roundtrip | `roundtrip.ps1` 固化 |

## 4. 未实现清单（P135+ 候选）

| 能力 | 原因 | 优先级 |
| --- | --- | --- |
| 网络协议（https/ssh） | 仅本地路径协议，需传输层与认证 | P1 |
| 远程写侧 packed | push 新对象仍写 loose（读侧已支持 packed） | P2 |
| 交互式 rebase / --onto / --skip | 线性重放已够用，拓扑操作复杂 | P2 |
| submodule / gitlink | 需 index 160000 与嵌套仓库 | P2 |
| notes / bisect / worktree / LFS / hooks | 与代码版本管理主目标正交 | P3 |
| SHA-1 全链路（原生 sha1 仓库） | 当前固定 SHA-256 对象库 | P3 |

## 5. 验证现状（P134 实测）

- `build.ps1`：0 error / 0 warning（39 源）
- `smoke.ps1`：**613/613 PASS**
- `roundtrip.ps1`：`roundtrip=ok steps=7`
- 文档：01–131；capability：35（supported=35, partial=0, planned=0）
- tag：`code-package-p134`
