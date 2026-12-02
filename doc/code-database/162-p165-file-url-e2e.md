# 162 — P165：file:// 远端全链路 e2e（push/clone）

> 轮次：P165（用户指示继续，外延第 62 轮）｜写域：本文、smoke +2 断言、README/状态计数｜状态：冻结于 smoke 637/637

## 1. 目的

P164 只是把 `file://` URL 解析成绝对路径、并拒绝网络 scheme；本轮验证 `file://` 在**真实读写链路上**与本地路径等价：

1. `src` 仓库：`init` → 写文件 → `add` → `commit`；
2. `vcs remote add origin file://<dst>`（落盘为本地绝对路径）；
3. `vcs push origin master` → 失败即止；成功输出 `vcs_push=ok ... objects=3`；
4. `dst` 侧 `vcs branch` 显示 `master <sha>`（远端真实收到提交）；
5. `vcs clone file://<src> clone1` → `vcs_clone=ok refs=1 objects=3 files=1`，克隆出的 `a.txt` 内容 `hello`、HEAD sha 与 src 一致。

## 2. 实现说明

- 本轮**无 C++ 改动**：P164 的 `code_vcs_remote_resolve_url` 已统一应用于 `remote add`/`fetch`/`push`/`clone` 四个入口，因此 `file://` 与裸路径行为一致。
- 排错记录（供后续参考）：在**空仓库**里执行 `push origin master` 报 `vcs_error: unknown branch: master` 属预期（push 推送的是本地分支，空仓库无 master）；正确姿势是在**有提交的源仓库**里配置远端再 push。
- `vcs remote -v` 不在命令面（仅 `remote` / `remote add` / `remote remove`）；已验证 `vcs remote` 列出即可。

## 3. 验证（实测）

- 手工 e2e：`push_exit=0`、`vcs_push=ok remote=origin branch=master from=none to=<sha> objects=3 packed=0`；dst `vcs_branch_line master <sha> *`；`clone_exit=0`、`clone_file=hello`、`clone_head=<sha>` 与 src 相同
- smoke 新增两条断言 → **635 → 637**：`vcs push file url`、`vcs clone file url`（夹具临时目录，不依赖网络与 git）
- `build.ps1` 0 error / 0 warning（47 源）；`help_consistency=ok commands=35`、`capability_commands=ok commands=34`、`doc_links` 无 broken

## 4. 限制（如实）

- 仍是**本地文件系统**语义（`file://` 与裸路径同一条代码路径），不涉及网络 I/O。
- HTTP(S)/SSH 传输未实现；`fetch` 的 file:// 路径由同一解析器覆盖，但本轮的 e2e 断言只覆盖 push 与 clone。
- 空仓库 push 的错误信息为 `unknown branch`（git 为 `src refspec master does not match any`），语义一致但措辞不同。

## 5. 后续

1. RFC 3986 更完整的 URL 处理（`file://host/path` 主机名、`%20` 解码）。
2. HTTP(S) 只读（需 socket/TLS 依赖或外部 git 子进程策略）。
3. 递归 submodule（P2）、SHA-1 全链路（P2）。

## 6. 验证现状

- build 47 源 0/0、smoke **637/637**、checkers=18、capability 35（35/0/0）、docs 01–162
- tag `code-package-p165`
