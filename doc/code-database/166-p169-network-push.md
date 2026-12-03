# 166 — P169：网络 push（http PUT / ftp STOR，bundle 读-改-写）

> 轮次：P169（循环目标第 2 轮，推荐项：网络 push）｜写域：本文、`code_vcs_transport.h/.cpp`（push/上传）、`code_vcs_remote.h/.cpp`（push_prepare + remote add 网络 URL）、`code_vcs_help.cpp`、`transport_smoke.py`/`transport_servers.py`、smoke/README 计数｜状态：冻结于 smoke 638/638 + transport 56/56

## 1. 目标与结论

| 能力 | 状态 |
| --- | --- |
| `vcs clone http(s)://|ftp://`（bundle+MANIFEST） | ✅ P166/P167 |
| `vcs fetch <remote>`（http(s)/ftp，对象 + tracking refs + tags/prune） | ✅ P168 |
| `vcs push <remote> <branch>`（http(s)/ftp，单分支） | **✅ 本轮 P169** |
| `vcs remote add <name> http(s)/ftp URL` | ✅ 本轮（此前只接受本地路径/`file://`） |
| 认证：Basic（`--user`）、ftp 登录、`--insecure` | ✅ clone/fetch/push 三命令均已支持 |

## 2. 设计（bundle 读-改-写）

```
1. download_bundle(url)            远端 bundle -> <.code>/net-push-tmp/.code
2. remote.push_prepare(...)        本地对象拷贝 + fast-forward / --force-with-lease 守卫
                                   + 远端 ref 锁写 + 远端 HEAD（与本地 push 同一内核）
3. write_bundle(tmp/.code, out)    生成新的 MANIFEST + clone 可见文件树
4. upload_bundle(...)              逐文件上传：http PUT 或 ftp STOR（MANIFEST 最后）
5. 清理临时目录；打印
   vcs_push_transport=ok remote=<n> url=<u> scheme=http|https|ftp branch=<b>
                         from=<old|none> to=<new> objects=N files=F uploaded=U
```

- **`Ccode_vcs_remote::push_prepare`**：新增共享内核——分支存在性/oid 解析、远端 old 值（loose+packed 读）、非快进拒绝、`--force-with-lease` 与本地 tracking ref 比对、可达对象拷贝（P132 pack 解码）、ref 原子更新、远端 HEAD 置位。
- **`write_bundle`**：与 `export-bundle` 同一过滤规则（HEAD/config/packed-refs/refs/**/objects/**/pack 对），输出 MANIFEST。
- **上传**：`transport_http_put`（ChttpClient `PUT`；200/201/204 成功；401/403 → `unauthorized or forbidden (check --user)`；405/501 → `remote is read-only (PUT not allowed)`）；`transport_ftp_put`（CftpClient `STOR`，文件先落临时文件）。MANIFEST 最后上传，读端要么看到旧 bundle 要么看到新 bundle 的完整文件集。
- **`remote add`**：http(s)/ftp URL 原样存储（不再被 P164 的 scheme 拒绝），clone/fetch/push 在各自入口解析。
- **选项**：`push <remote> <branch> [--force-with-lease] [--insecure] [--user u[:p]] [--password p]`；`--all/--tags` 的网络 push 暂不支持（明确报错）。

## 3. 验证（实测）

- `transport_smoke.py` **56/56**（P168 的 41 项 + 15 项网络 push）：
  - 可写 http fixture（`transport_servers.py`，PUT + Basic auth）：无凭据 push → `unauthorized` 失败；`--user tester:secret` push → `vcs_push_transport=ok scheme=http`；**新 clone 看到新提交 c.txt**、HEAD 一致；
  - 陈旧 clone push → `non-fast-forward` 失败；
  - 只读 `python -m http.server` push → `remote is read-only (PUT not allowed)` 失败；
  - **ftp STOR push** 成功，新 ftp clone 看到新提交 f.txt、HEAD 一致；
  - http/https/ftp fetch 与 clone 全链路保持（独立 bundle 目录，互不干扰）。
- `build.ps1` 0 error / 0 warning（64 源）；`smoke.ps1` **638/638**；`help_consistency=ok commands=36`；`tools_check=ok checkers=18`；`capability_commands=ok commands=35`；`capability 35/35/0/0`
- `vcs help`：push 行更新为 `push <remote> <branch> [--insecure] [--user u[:p]]  push a local or http(s)/ftp remote branch+HEAD`

## 4. 限制（如实）

- 网络 push 只支持**单分支**；`--all`/`--tags`、远程 ref 删除（push --delete）、远端 pack 折叠（P136）都未在网络路径实现；
- 上传是**整树重传**（files/uploaded 计数可见），没有增量/断点续传/压缩协商；大数据仓库代价高；
- 远端一致性靠“MANIFEST 最后上传”的弱保证：并发 push 无锁、上传中途失败可能留下部分新对象（无害，重试收敛）；
- https push 与 fetch 共用 ChttpClient 的 TLS 栈（自签名需 `--insecure`），本轮 e2e 只覆盖了 http push + https fetch，https push 未单独 e2e（同一代码路径）；
- FTP 每文件新建控制/数据连接。

## 5. 后续（网络功能收口评估）

1. 网络 `push --all/--tags` 与远端 ref 删除、`fetch --prune` 网络一致性（P170 候选）；
2. 增量传输（对象级跳过 + Range/STM 差异）与并发锁；
3. 凭据来源抽象（环境变量/配置，避免命令行明文）；
4. 明确不做的：FTPS/SFTP、git smart/dumb HTTP 协议互操作、证书 pinning。

## 6. 验证现状

- 64 源 0/0、smoke **638/638**、transport **56/56**、checkers=18、capability 35（35/0/0）、docs 01–166
- tag `code-package-p169`
