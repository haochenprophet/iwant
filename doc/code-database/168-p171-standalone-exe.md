# 168 — P171：独立可执行 code_vcs.exe（试验用）

> 轮次：P171（用户要求：生成一个 code vcs exe 供试验）｜写域：本文、`build_vcs.ps1`、`vcs_main.cpp`、README｜状态：本地构建通过（0 warning），exe 不入库（.gitignore 的 *.exe）

## 1. 产物

| 文件 | 说明 |
| --- | --- |
| `ai/code-package/validation/vcs_main.cpp` | 直接 `Ccode_vcs::run()` 的 main（与 `harness_main.cpp` 的 `code_cli.exe vcs ...` 相对，去掉一层包装） |
| `ai/code-package/validation/build_vcs.ps1` | 复用 `sources.ps1` 的 64 源清单/编译参数，仅把 harness main 换成 `vcs_main.cpp`，链接 `ws2_32/secur32/crypt32`，输出 `code_vcs.exe` |
| `code_vcs.exe`（repo 根，已复制） | `E:\github\iwant\code_vcs.exe`，约 2.3 MB；`code_vcs.exe help` 有 84 行完整用法 |

构建：

```powershell
powershell -File ai/code-package/validation/build_vcs.ps1          # -> ai/code-package/validation/code_vcs.exe
copy ai/code-package/validation/code_vcs.exe .                    # 方便试验
```

## 2. 实测（新 exe 上完成）

- `init` → `add .` → `commit -m first commit`（`vcs_commit=ok sha=ebb549…`）
- `branch feature` + `checkout feature` + 修改 + `commit`（`sha=c34b77…`）
- `log`（`commits=1`）、`status`（`untracked=0 modified=0`）、`branch`（2 分支）、`diff`、`tag v1.0`
- `clone repo repo-copy`：工作区文件、HEAD、objects 完整复制，`hello.txt` 内容一致
- `help`：84 行

演示仓库：`E:\github\iwant_tmp\vcs-demo\repo`（master 首次提交、feature 分支有第二次提交、tag v1.0），
配套 `E:\github\iwant_tmp\vcs-demo\try_vcs.bat`（含 http clone 演示：`python -m http.server 8765` + `code_vcs.exe clone http://127.0.0.1:8765/repo repo-http-clone`）。

## 3. 命令面

与 `code_cli.exe vcs <cmd>` 完全一致（同一份 64 源构建）：

```
code_vcs.exe help
code_vcs.exe init [--bare] [dir]
code_vcs.exe add <path>... / commit -m <msg> / status [--porcelain] / log / diff [--cached]
code_vcs.exe branch / tag / checkout / merge / cherry-pick / rebase ...
code_vcs.exe remote add <name> <path|url> / fetch <remote> [--tags] [--prune]
code_vcs.exe push <remote> <branch> [--all|--tags] [--force-with-lease] [--insecure] [--user u[:p]]
code_vcs.exe clone <path|http(s)://|ftp://...> <dir> / export-bundle <dir>
code_vcs.exe import-git <git-dir> / export-git <dir> / pack / unpack / verify / gc / repack / pack-refs / submodule
```

## 4. 限制（如实）

- `code_vcs.exe` 是构建产物，按仓库规则**未提交**（`.gitignore` 忽略 `*.exe`）；换机需 `build_vcs.ps1` 重建
- 试验用途：与验证套件同源，未做安装/版本/日志配置；作者信息使用默认 `iwant <iwant@localhost>`
- 网络 clone/fetch/push 依赖对端是 `vcs export-bundle` 产物或可写 PUT/STOR 服务器（见 167 文档的支持矩阵）

## 5. 验证现状

- `build_vcs.ps1`：0 warning / 0 error（64 源）；新 exe 上 init/commit/branch/log/status/diff/tag/clone/help 实测通过
- 代码包门禁不受影响：`build.ps1`/`build_gen.ps1`/`smoke.ps1` 仍为 64 源、638/638
- tag `code-package-p171`
