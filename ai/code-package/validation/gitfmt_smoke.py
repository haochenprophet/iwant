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
                            dir=os.environ.get("IWANT_TMP", os.path.join(ROOT, "..", "iwant_tmp")))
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

    finally:
        if not os.environ.get("IWANT_KEEP_TMP"):
            shutil.rmtree(work, ignore_errors=True)
    m = matrix()
    done = [i for i in m["items"] if i.get("status") == "done"]
    pending = [i for i in m["items"] if i.get("status") != "done"]
    check("matrix done=9", len(done) == 9, str(len(done)))
    print("gitfmt=ok commands=%d pending=%d matrix=%d" % (len(done), len(pending), len(m["items"]))
          if FAIL == 0 else
          "gitfmt=fail commands=%d pending=%d matrix=%d" % (len(done), len(pending), len(m["items"])))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
