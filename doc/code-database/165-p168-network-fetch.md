# 165 — P168：网络 fetch（bundle 下载 + 共享导入内核）

> 轮次：P168（循环目标第 1 轮，推荐项：网络 fetch）｜写域：本文、`code_vcs_transport.h/.cpp`（download_bundle/cmd_fetch_url）、`code_vcs_remote.h/.cpp`（fetch_import 重构 + 委派）、`code_vcs_help.cpp`、`transport_smoke.py`、README/状态计数｜状态：冻结于 smoke 638/638 + transport 41/41

## 1. 背景

网络 clone 完成后，下一步是网络 **fetch**：本地已有仓库、远端是 http(s)/ftp bundle，要求只下载对象并更新 `refs/remotes/<name>/*`，不改工作区。

## 2. 设计

1. **抽出共享导入内核** `Ccode_vcs_remote::fetch_import(name, remote_code, sync_tags, prune, heads, objects, tags, pruned)`：
   - 把 P118 本地 fetch 的核心（remote heads/tags 枚举、tag 冲突检查、对象扫描与拷贝（含 P132 pack 解码）、`refs/remotes/<name>/<branch>` 原子更新、`--tags` 标签写入、`--prune` 陈旧 ref 删除、`vcs_fetch=ok ...` 输出）原样移入；
   - `cmd_fetch` 本地路径分支改为 locate 后调用该内核；输出字节不变。
2. **抽出共享下载函数** `Ccode_vcs_transport::download_bundle(url, opt, tmp_root, files, scheme)`：URL 解析、创建临时 `.code`、GET/RETR `MANIFEST`、逐文件下载与路径校验（P166/P167 的 TLS 错误面保留）；clone 与 fetch 共用。
3. **网络 fetch** `Ccode_vcs_transport::cmd_fetch_url(name, url, opt, sync_tags, prune, vcs)`：
   - 临时目录 `<repo>/.code/net-fetch-tmp` 下载 bundle；
   - 调 `fetch_import(name, tmp/.code, ...)`（对象导入与 tracking refs 走同一逻辑）；
   - 完成后清理并打印 `vcs_fetch_transport=ok remote=<name> url=<url> files=N scheme=http|https|ftp heads=H objects=O tags=T pruned=P`。
4. `Ccode_vcs_remote::cmd_fetch`：解析 `--tags/--prune/--insecure/--user/--password`，远程 URL 为 http(s)/ftp 时委派 transport；本地路径分支完全不变。

## 3. 使用

```powershell
# 上游：提交新内容后重新导出（覆盖旧 bundle）
vcs export-bundle E:\serve\repo
# 下游（origin 为 http(s)/ftp URL 的 clone）：
vcs fetch origin
vcs fetch origin --tags
vcs fetch --insecure origin        # 自签名 https
vcs fetch --user u:p origin        # ftp 凭据
```

## 4. 验证（实测）

- `transport_smoke.py` **41/41**（P167 的 29 项 + 12 项网络 fetch）：
  - 源仓库二次提交并重新导出 bundle 后，http/https/ftp 克隆仓库 `vcs fetch origin` 退出 0、出现 `vcs_fetch=ok` 与 `vcs_fetch_transport=ok scheme=...`；
  - `refs/remotes/origin/master` 更新为新的源 HEAD；工作区 HEAD 不变（fetch 不 checkout）；
  - `--tags` 拉取标签且 `refs/tags/v2` 指向新 HEAD；https 需 `--insecure`（自签名）仍成功。
- `build.ps1` 0 error / 0 warning（64 源）；`smoke.ps1` **638/638**（本地 fetch 行为零回归）；
- `help_consistency=ok commands=36`、`capability_commands=ok commands=35`、`tools_check=ok checkers=18`、`capability 35/35/0/0`
- `vcs help` 的 fetch 行更新为 `fetch <remote> [--tags] [--prune] [--insecure] [--user u[:p]]  fetch a local or http(s)/ftp remote`

## 5. 限制（如实）

- 网络 fetch 仍是“整 bundle 下载”而非增量：对象落地后由 `fetch_import` 跳过已有 oid，但网络传输没有 negotiation/范围请求；
- 只支持 fetch 到已配置 remote 的 URL；无 refspec/通配；
- push 仍无网络实现（下一轮目标）；FTPS/SFTP 没有；
- 临时目录 `<repo>/.code/net-fetch-tmp` 失败时清理，成功删除；并发 fetch 同一仓库会冲突（无锁）。

## 6. 验证现状

- 64 源 0/0、smoke **638/638**、transport **41/41**、checkers=18、capability 35（35/0/0）、docs 01–165
- tag `code-package-p168`
