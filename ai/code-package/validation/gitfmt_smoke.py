#!/usr/bin/env python3
"""P172 git-style print layer smoke: compare vcs output shapes with the real git commands.

The vcs machine lines stay the validation contract; code_vcs.exe defaults to the git style
layer (--machine switches back). This suite runs the same operation sequence in a vcs repo and
a git repo and compares the printed structure (labels, entry lines, stat numbers, diff headers),
normalizing object names because vcs uses SHA-256 and git SHA-1.
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
EXE = os.environ.get("CODE_VCS_EXE") or os.path.join(HERE, "code_vcs.exe")
MATRIX = os.path.join(HERE, "gitfmt_matrix.json")
GIT = shutil.which("git")
PASS = 0
FAIL = 0

# CI runners have no git identity; both sides of the comparison must be able to
# commit, so pin one when the environment does not provide it.
for _key, _value in (("GIT_AUTHOR_NAME", "iwant-smoke"),
                     ("GIT_AUTHOR_EMAIL", "smoke@example.com"),
                     ("GIT_COMMITTER_NAME", "iwant-smoke"),
                     ("GIT_COMMITTER_EMAIL", "smoke@example.com")):
    if not os.environ.get(_key):
        os.environ[_key] = _value


def check(name, ok, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
        print("PASS  " + name)
    else:
        FAIL += 1
        print("FAIL  %s   %s" % (name, detail))


def run(args, cwd, exe=None):
    return subprocess.run((exe or [EXE]) + args, cwd=cwd, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=120)


def out(r):
    return r.stdout.decode("utf-8", "replace")


def norm(text):
    text = re.sub(r"\b[0-9a-f]{7,64}\b", "<oid>", text)
    return text.replace("\r\n", "\n")


def has_labels(text, labels):
    return all(label in text for label in labels)


def entries(text, pattern):
    return [line.strip() for line in text.splitlines() if re.match(pattern, line.strip())]


def matrix():
    with open(MATRIX, "r", encoding="utf-8") as f:
        return json.load(f)


def main():
    if GIT is None:
        print("gitfmt=fail reason=git not found")
        return 1
    if not os.path.exists(EXE):
        print("gitfmt=fail reason=code_vcs.exe not found (run build_vcs.ps1)")
        return 1
    work = tempfile.mkdtemp(prefix="vcs-gitfmt-",
                            dir=os.environ.get("IWANT_TMP") or None)
    try:
        v = os.path.join(work, "vcs")
        g = os.path.join(work, "git")
        os.makedirs(v)
        os.makedirs(g)
        # ---------------- init ----------------
        r = run(["init", "."], v)
        check("init exit", r.returncode == 0, out(r))
        check("init line", re.search(r"^Initialized empty iwant code repository in .+\.code/$",
                                     norm(out(r)), re.M) is not None, out(r))
        gr = run(["init", "-q", "."], g, [GIT])
        check("init git reference", gr.returncode == 0, out(gr))
        # ---------------- status: empty / untracked ----------------
        r = run(["status"], v)
        o = out(r)
        check("status unborn labels", has_labels(o, ["On branch master", "No commits yet",
                                                     "nothing to commit"]), o)
        for repo, name in ((v, "a.txt"), (g, "a.txt")):
            with open(os.path.join(repo, name), "w", encoding="utf-8") as f:
                f.write("hello\n")
        for repo in (v, g):
            os.makedirs(os.path.join(repo, "src"), exist_ok=True)
        for repo, name in ((v, "src/b.txt"), (g, "src/b.txt")):
            with open(os.path.join(repo, name), "w", encoding="utf-8") as f:
                f.write("world\n")
        vo = out(run(["status"], v))
        go = out(run(["status"], g, [GIT]))
        check("status untracked labels", has_labels(vo, ["Untracked files:", "a.txt", "src/b.txt"]), vo)
        check("status untracked matches git", has_labels(go, ["Untracked files:", "a.txt"])
              and has_labels(vo, ["nothing added to commit but untracked files present"]), go)
        # ---------------- add (silent) ----------------
        r = run(["add", "."], v)
        gr = run(["add", "."], g, [GIT])
        check("add silent like git", r.returncode == 0 and out(r).strip() == ""
              and out(gr).strip() == "", out(r) + out(gr))
        vo = out(run(["status"], v))
        go = out(run(["status"], g, [GIT]))
        check("status staged labels", has_labels(vo, ["Changes to be committed:", "new file:   a.txt",
                                                      "new file:   src/b.txt"]), vo)
        check("status staged entry set matches git",
              entries(vo, r"new file:") == entries(go, r"new file:"), vo + "\n---git---\n" + go)
        # ---------------- commit ----------------
        r = run(["commit", "-m", "first commit"], v)
        gr = run(["commit", "-m", "first commit"], g, [GIT])
        vo = out(r)
        go = out(gr)
        check("commit header", re.search(r"^\[master \(root-commit\) <oid>\] first commit$",
                                         norm(vo), re.M) is not None, vo)
        check("commit header matches git", norm(vo).splitlines()[:1] == norm(go).splitlines()[:1],
              vo + "\n---git---\n" + go)
        check("commit stat line matches git",
              entries(norm(vo), r"\d+ files? changed") == entries(norm(go), r"\d+ files? changed"),
              vo + "\n---git---\n" + go)
        check("commit create mode lines match git",
              entries(norm(vo), r"create mode") == entries(norm(go), r"create mode"),
              vo + "\n---git---\n" + go)
        # ---------------- status clean / modified ----------------
        vo = out(run(["status"], v))
        go = out(run(["status"], g, [GIT]))
        check("status clean matches git",
              has_labels(vo, ["On branch master", "nothing to commit, working tree clean"]), vo)
        check("status clean labels match git", has_labels(go, ["nothing to commit, working tree clean"]), go)
        with open(os.path.join(v, "a.txt"), "w", encoding="utf-8") as f:
            f.write("hello2\n")
        with open(os.path.join(g, "a.txt"), "w", encoding="utf-8") as f:
            f.write("hello2\n")
        vo = out(run(["status"], v))
        go = out(run(["status"], g, [GIT]))
        check("status modified labels", has_labels(vo, ["On branch master",
                                                        "Changes not staged for commit:",
                                                        "modified:   a.txt",
                                                        "no changes added to commit"]), vo)
        check("status modified entry matches git",
              entries(vo, r"modified:") == entries(go, r"modified:"), vo + "\n---git---\n" + go)
        # ---------------- diff ----------------
        vo = out(run(["diff"], v))
        go = out(run(["diff"], g, [GIT]))
        check("diff git headers", has_labels(vo, ["diff --git a/a.txt b/a.txt", "--- a/a.txt",
                                                  "+++ b/a.txt", "@@"]) and "vcs_" not in vo, vo)
        check("diff git headers match git",
              [l for l in vo.splitlines() if l.startswith(("diff --git", "--- a/", "+++ b/", "@@"))]
              == [l for l in go.splitlines() if l.startswith(("diff --git", "--- a/", "+++ b/", "@@"))],
              vo + "\n---git---\n" + go)
        # ---------------- porcelain ----------------
        vo = out(run(["status", "--porcelain"], v))
        go = out(run(["status", "--porcelain"], g, [GIT]))
        check("status porcelain matches git", vo.splitlines() == go.splitlines(), vo + "\n---git---\n" + go)
        # ---------------- commit2 ----------------
        run(["add", "a.txt"], v)
        run(["add", "a.txt"], g, [GIT])
        vo = out(run(["commit", "-m", "second"], v))
        go = out(run(["commit", "-m", "second"], g, [GIT]))
        check("commit2 header", re.search(r"^\[master <oid>\] second$", norm(vo), re.M) is not None, vo)
        check("commit2 stat line matches git",
              entries(norm(vo), r"\d+ files? changed") == entries(norm(go), r"\d+ files? changed"),
              vo + "\n---git---\n" + go)
        # ---------------- batch 2: log / branch / tag / rev-list ----------------
        run(["branch", "dev"], v)
        run(["tag", "v1.0"], v)
        run(["branch", "dev"], g, [GIT])
        run(["tag", "v1.0"], g, [GIT])

        vo = out(run(["log"], v))
        go = out(run(["log"], g, [GIT]))
        subjects_v = [line.strip() for line in vo.splitlines() if line.startswith("    ")]
        subjects_g = [line.strip() for line in go.splitlines() if line.startswith("    ")]
        check("log commit blocks", vo.count("\ncommit ") + vo.startswith("commit ") ==
              go.count("\ncommit ") + go.startswith("commit "), vo + "\n---git---\n" + go)
        check("log subjects match git", subjects_v == subjects_g, str(subjects_v) + " vs " + str(subjects_g))
        check("log author and date lines", has_labels(vo, ["Author:", "Date:   "])
              and has_labels(go, ["Author:", "Date:   "]), vo)
        vo = out(run(["log", "--oneline"], v))
        go = out(run(["log", "--oneline"], g, [GIT]))
        on_v = [line.split(" ", 1)[1] for line in vo.splitlines() if " " in line]
        on_g = [line.split(" ", 1)[1] for line in go.splitlines() if " " in line]
        check("log oneline matches git", on_v == on_g, vo + "\n---git---\n" + go)

        def branch_names(text):
            names = []
            for line in text.splitlines():
                line = line.strip()
                if line.startswith("* "):
                    line = line[2:]
                if line and not line.startswith("("):
                    names.append(line.split()[0])
            return sorted(names)

        vo = out(run(["branch"], v))
        go = out(run(["branch"], g, [GIT]))
        check("branch list matches git", branch_names(vo) == branch_names(go),
              vo + "\n---git---\n" + go)
        check("branch current marker", "* " in vo, vo)

        vo = out(run(["tag"], v))
        go = out(run(["tag"], g, [GIT]))
        check("tag list matches git", sorted(vo.split()) == sorted(go.split()), vo + "\n---git---\n" + go)

        vo = out(run(["rev-list"], v))
        go = out(run(["rev-list", "HEAD"], g, [GIT]))
        check("rev-list count matches git",
              len(vo.split()) == len(go.split()) and all(re.fullmatch(r"[0-9a-f]{7,64}", x) for x in vo.split()),
              vo + "\n---git---\n" + go)
        vo = out(run(["rev-list", "--max-count", "1"], v))
        go = out(run(["rev-list", "--max-count", "1", "HEAD"], g, [GIT]))
        check("rev-list max-count matches git", len(vo.split()) == len(go.split()) == 1, vo)
        vo = out(run(["rev-list", "--oneline"], v))
        check("rev-list oneline abbreviates",
              all(re.fullmatch(r"[0-9a-f]{7}", x) for x in vo.split()), vo)

        # ---------------- batch 3: checkout / merge / cherry-pick / rebase ----------------
        vo = out(run(["checkout", "dev"], v))
        go = out(run(["checkout", "dev"], g, [GIT]))
        check("checkout switched", has_labels(vo, ["Switched to branch 'dev'"]) and
              has_labels(go, ["Switched to branch 'dev'"]), vo + "\n---git---\n" + go)
        vo = out(run(["checkout", "dev"], v))
        go = out(run(["checkout", "dev"], g, [GIT]))
        check("checkout already on", has_labels(vo, ["Already on 'dev'"]) and
              has_labels(go, ["Already on 'dev'"]), vo + "\n---git---\n" + go)
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "dev2.txt"), "w", encoding="utf-8") as f:
                f.write("dev2\n")
            run(["add", "dev2.txt"], repo, exe_list)
            run(["commit", "-m", "dev2"], repo, exe_list)
        run(["checkout", "master"], v)
        run(["checkout", "master"], g, [GIT])
        vo = out(run(["merge", "dev"], v))
        go = out(run(["merge", "dev"], g, [GIT]))
        check("merge fast-forward", has_labels(vo, ["Updating ", "Fast-forward"]) and
              has_labels(go, ["Updating ", "Fast-forward"]), vo + "\n---git---\n" + go)
        vo = out(run(["merge", "dev"], v))
        go = out(run(["merge", "dev"], g, [GIT]))
        check("merge up to date", has_labels(vo, ["Already up to date."]) and
              has_labels(go, ["Already up to date."]), vo + "\n---git---\n" + go)
        # cherry-pick: a commit made on dev, applied to master
        run(["checkout", "dev"], v)
        run(["checkout", "dev"], g, [GIT])
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "pick.txt"), "w", encoding="utf-8") as f:
                f.write("pick\n")
            run(["add", "pick.txt"], repo, exe_list)
            run(["commit", "-m", "cherry work"], repo, exe_list)
        run(["checkout", "master"], v)
        run(["checkout", "master"], g, [GIT])
        pick_v = out(run(["rev-parse", "dev"], v)).strip().split("=")[-1]
        pick_g = out(run(["rev-parse", "dev"], g, [GIT])).strip()
        vo = out(run(["cherry-pick", pick_v], v))
        go = out(run(["cherry-pick", pick_g], g, [GIT]))
        check("cherry-pick header", re.search(r"^\[master <oid>\] cherry work$", norm(vo), re.M) is not None
              and re.search(r"^\[master <oid>\] cherry work$", norm(go), re.M) is not None,
              vo + "\n---git---\n" + go)
        # rebase: diverge dev and master, replay dev on master
        run(["checkout", "dev"], v)
        run(["checkout", "dev"], g, [GIT])
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "reb.txt"), "w", encoding="utf-8") as f:
                f.write("reb\n")
            run(["add", "reb.txt"], repo, exe_list)
            run(["commit", "-m", "reb dev"], repo, exe_list)
        run(["checkout", "master"], v)
        run(["checkout", "master"], g, [GIT])
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "main.txt"), "w", encoding="utf-8") as f:
                f.write("main\n")
            run(["add", "main.txt"], repo, exe_list)
            run(["commit", "-m", "reb master"], repo, exe_list)
        vo = out(run(["rebase", "dev"], v))
        go = out(run(["rebase", "dev"], g, [GIT]))
        check("rebase success message",
              has_labels(vo, ["Successfully rebased and updated refs/heads/master."]) and
              has_labels(go, ["Successfully rebased and updated refs/heads/master."]),
              vo + "\n---git---\n" + go)
        # conflict merge: both branches change a.txt differently
        run(["checkout", "master"], v)
        run(["checkout", "master"], g, [GIT])
        run(["branch", "side"], v)
        run(["branch", "side"], g, [GIT])
        run(["checkout", "side"], v)
        run(["checkout", "side"], g, [GIT])
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "a.txt"), "w", encoding="utf-8") as f:
                f.write("side version\n")
            run(["add", "a.txt"], repo, exe_list)
            run(["commit", "-m", "side"], repo, exe_list)
        run(["checkout", "master"], v)
        run(["checkout", "master"], g, [GIT])
        for repo, exe_list in ((v, None), (g, [GIT])):
            with open(os.path.join(repo, "a.txt"), "w", encoding="utf-8") as f:
                f.write("master version\n")
            run(["add", "a.txt"], repo, exe_list)
            run(["commit", "-m", "master side"], repo, exe_list)
        vo = out(run(["merge", "side"], v))
        go = out(run(["merge", "side"], g, [GIT]))
        check("merge conflict", has_labels(vo, ["CONFLICT (content): Merge conflict in a.txt",
                                               "Automatic merge failed"]) and
              has_labels(go, ["CONFLICT (content): Merge conflict in a.txt",
                              "Automatic merge failed"]), vo + "\n---git---\n" + go)
        run(["merge", "--abort"], v)
        run(["merge", "--abort"], g, [GIT])

        # ---------------- batch 4: remote / clone / push / fetch / reflog / reset ----------------
        net_v = os.path.join(work, "net-vcs")
        net_g = os.path.join(work, "net-git")
        run(["clone", v, net_v], work)
        run(["clone", g, net_g], work, [GIT])
        rem_v = os.path.join(work, "remote-vcs")
        rem_g = os.path.join(work, "remote-git.git")
        run(["init", "--bare", rem_g], work, [GIT])
        vo = out(run(["remote", "add", "net", rem_v], net_v))
        go = out(run(["remote", "add", "net", rem_g], net_g, [GIT]))
        check("remote add silent", vo.strip() == "" and go.strip() == "", vo + go)
        vo = out(run(["remote"], net_v))
        check("remote list", "net" in vo.split(), vo)
        vo = out(run(["remote", "-v"], net_v))
        check("remote verbose", "(fetch)" in vo and "(push)" in vo and "net" in vo, vo)
        vo = out(run(["push", "net", "master"], net_v))
        go = out(run(["push", "net", "master"], net_g, [GIT]))
        check("push new branch", "To " in vo and "-> master" in vo
              and "To " in go and "-> master" in go, vo + "\n---git---\n" + go)
        vo = out(run(["push", "net", "master"], net_v))
        go = out(run(["push", "net", "master"], net_g, [GIT]))
        check("push up-to-date", "Everything up-to-date" in vo and "Everything up-to-date" in go,
              vo + "\n---git---\n" + go)
        vo = out(run(["fetch", "net"], net_v))
        go = out(run(["fetch", "net"], net_g, [GIT]))
        v_from = "From " in vo
        g_from = "From " in go
        check("fetch output category", v_from == g_from, vo + "\n---git---\n" + go)
        vo = out(run(["reflog"], net_v))
        check("reflog shape", all(re.match(r"^[0-9a-f]{7,64} HEAD@\{\d+\}: .+$", line)
                                 for line in vo.splitlines() if line.strip()), vo)
        run(["commit", "--allow-empty", "-m", "second?"], net_v)
        vo = out(run(["reset", "--hard", "HEAD"], net_v))
        go = out(run(["reset", "--hard", "HEAD"], net_g, [GIT]))
        check("reset hard message", "HEAD is now at " in vo and "HEAD is now at " in go,
              vo + "\n---git---\n" + go)
        # clone output shape (fresh destinations)
        vo = out(run(["clone", v, os.path.join(work, "clone-vcs2")], work))
        go = out(run(["clone", g, os.path.join(work, "clone-git2")], work, [GIT]))
        check("clone output", vo.startswith("Cloning into '") and "done." in vo
              and go.startswith("Cloning into '") and "done." in go, vo + "\n---git---\n" + go)

        # ---------------- batch 5: hash-object/cat-file/rev-parse/ls-files/read-tree/write-tree ----------------
        b5v = os.path.join(work, "b5-vcs")
        b5g = os.path.join(work, "b5-git")
        os.makedirs(b5v)
        os.makedirs(b5g)
        run(["init", "."], b5v)
        run(["init", "-q", "."], b5g, [GIT])
        for repo, exe_list in ((b5v, None), (b5g, [GIT])):
            for name, content in (("a.txt", "hello\n"), ("src/b.txt", "world\n")):
                os.makedirs(os.path.join(repo, os.path.dirname(name)) or repo, exist_ok=True)
                with open(os.path.join(repo, name), "w", encoding="utf-8") as f:
                    f.write(content)
            run(["add", "."], repo, exe_list)
            run(["commit", "-m", "b5"], repo, exe_list)
        vo = out(run(["hash-object", "a.txt"], b5v)).strip()
        check("hash-object single hex", re.fullmatch(r"[0-9a-f]{64}", vo) is not None, vo)
        vo = out(run(["hash-object", "a.txt"], b5g, [GIT])).strip()
        check("hash-object git shape", re.fullmatch(r"[0-9a-f]{40}", vo) is not None, vo)
        vo = out(run(["write-tree"], b5v)).strip()
        go = out(run(["write-tree"], b5g, [GIT])).strip()
        check("write-tree single hex", re.fullmatch(r"[0-9a-f]{64}", vo) is not None and
              re.fullmatch(r"[0-9a-f]{40}", go) is not None, vo + " / " + go)
        v_list = sorted(out(run(["ls-files"], b5v)).split())
        g_list = sorted(out(run(["ls-files"], b5g, [GIT])).split())
        check("ls-files paths", v_list == g_list, str(v_list) + " vs " + str(g_list))
        v_stage = out(run(["ls-files", "--stage"], b5v)).splitlines()
        g_stage = out(run(["ls-files", "--stage"], b5g, [GIT])).splitlines()
        check("ls-files stage shape",
              [line.split("\t")[-1] for line in v_stage if "\t" in line] ==
              [line.split("\t")[-1] for line in g_stage if "\t" in line],
              "\n".join(v_stage) + "\n---git---\n" + "\n".join(g_stage))
        vo = out(run(["rev-parse", "HEAD"], b5v)).strip()
        go = out(run(["rev-parse", "HEAD"], b5g, [GIT])).strip()
        check("rev-parse single hex", re.fullmatch(r"[0-9a-f]{64}", vo) is not None and
              re.fullmatch(r"[0-9a-f]{40}", go) is not None, vo + " / " + go)
        vo = out(run(["rev-parse", "--short", "HEAD"], b5v)).strip()
        check("rev-parse short", re.fullmatch(r"[0-9a-f]{7}", vo) is not None, vo)
        vo = out(run(["cat-file", "-t", "HEAD"], b5v)).strip()
        go = out(run(["cat-file", "-t", "HEAD"], b5g, [GIT])).strip()
        check("cat-file type", vo == go == "commit", vo + " / " + go)
        vo = out(run(["cat-file", "-p", "HEAD"], b5v))
        go = out(run(["cat-file", "-p", "HEAD"], b5g, [GIT]))
        check("cat-file payload", vo.startswith("tree ") and go.startswith("tree ") and
              "iwant <iwant@localhost>" in vo, vo[:200] + "\n---git---\n" + go[:200])
        vo = out(run(["read-tree"], b5v))
        go = out(run(["read-tree", "HEAD"], b5g, [GIT]))
        check("read-tree silent", vo.strip() == "" and go.strip() == "", vo + "\n---git---\n" + go)

        # ---------------- batch 6: maintenance + submodule + help ----------------
        m6v = os.path.join(work, "m6-vcs")
        m6g = os.path.join(work, "m6-git")
        os.makedirs(m6v)
        os.makedirs(m6g)
        run(["init", "."], m6v)
        run(["init", "-q", "."], m6g, [GIT])
        for repo, exe_list in ((m6v, None), (m6g, [GIT])):
            with open(os.path.join(repo, "a.txt"), "w", encoding="utf-8") as f:
                f.write("hello\n")
            run(["add", "."], repo, exe_list)
            run(["commit", "-m", "m6"], repo, exe_list)
        for cmd, git_cmd in (("pack", None), ("verify", None), ("repack", None), ("gc", ["gc"])):
            vo = out(run([cmd], m6v)) if git_cmd is None else out(run(["gc"], m6v))
            check("maintenance silent " + cmd, vo.strip() == "", vo)
        go = out(run(["gc"], m6g, [GIT]))
        check("git gc silent reference", go.strip() == "", go)
        check("pack writes container", os.path.isfile(os.path.join(m6v, ".code", "objects.pack")))
        vo = out(run(["pack-refs"], m6v))
        go = out(run(["pack-refs", "--all"], m6g, [GIT]))
        check("pack-refs silent", vo.strip() == "" and go.strip() == "", vo + "\n---git---\n" + go)
        vo = out(run(["unpack"], m6v))
        check("unpack silent", vo.strip() == "", vo)
        with open(os.path.join(m6v, ".gitmodules"), "w", encoding="utf-8") as f:
            f.write('[submodule "alpha"]\n\tpath = libs/alpha\n\turl = https://example.com/alpha.git\n'
                    '[submodule "beta"]\n\tpath = tools/beta\n\turl = ../beta.git\n')
        vo = out(run(["submodule"], m6v))
        check("submodule paths", sorted(vo.split()) == ["libs/alpha", "tools/beta"], vo)
        vo = out(run(["help"], m6v))
        vm = out(run(["--machine", "help"], m6v))
        check("help output matches machine table", vo == vm and len(vo.splitlines()) > 20, vo[:200])

    finally:
        if not os.environ.get("IWANT_KEEP_TMP"):
            shutil.rmtree(work, ignore_errors=True)
    m = matrix()
    done = [i for i in m["items"] if i.get("status") == "done"]
    pending = [i for i in m["items"] if i.get("status") != "done"]
    check("matrix done=33", len(done) == 33 and len(pending) == 0, str(len(done)))
    print("gitfmt=ok commands=%d pending=%d matrix=%d" % (len(done), len(pending), len(m["items"]))
          if FAIL == 0 else
          "gitfmt=fail commands=%d pending=%d matrix=%d" % (len(done), len(pending), len(m["items"])))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
