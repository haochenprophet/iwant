#!/usr/bin/env python3
"""path-class validation smoke: real src/path workers vs Python path references.

Windows expectations come from ntpath, POSIX expectations from posixpath.
Cases that the implementation defines differently are kept in the explicit
"our contract" tables so a failing case always names the rule it violates.
"""
import ntpath
import os
import posixpath
import urllib.parse as up
import shutil
import subprocess
import sys
import tempfile
import shutil
import fnmatch

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "path_test.exe")
PASS = 0
FAIL = 0


def run(*args, **kwargs):
    r = subprocess.run([EXE] + list(args), stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=60,
                       cwd=kwargs.get("cwd"), env=kwargs.get("env"))
    return r.returncode, r.stdout.decode("utf-8", "replace")


def runc(cwd, *args, **kwargs):
    return run(*args, cwd=cwd, **kwargs)


def check(name, ok, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
        print("PASS  " + name)
    else:
        FAIL += 1
        print("FAIL  %s   %s" % (name, detail))


def value(action, path=None, *more, **kwargs):
    args = (action,) if path is None else (action, path)
    rc, out = run(*args, *more, **kwargs)
    if rc != 0:
        return "<exit %d>" % rc
    return out.strip()


def compare(name, got, want):
    check(name, got == want, "got=%r want=%r" % (got, want))


def main():
    if not os.path.exists(EXE):
        print("SMOKE fail=1 reason=path_test.exe missing (run build.ps1)")
        return 1

    # ---------------- detect ----------------
    for path in ("C:\\a\\b", "\\\\server\\share\\x", "a\\b", "C:/a/b", "\\\\?\\C:\\a"):
        compare("detect windows " + path, value("detect", path), "windows")
    for path in ("/a/b", "a/b", "./a", "/", "//x"):
        compare("detect posix " + path, value("detect", path), "posix")

    # ---------------- is_url (our contract) ----------------
    for path in ("http://example.com/a", "file:///C:/a.txt", "ftp://host/pub", "mailto:user@example.com"):
        compare("is_url true " + path, value("isurl", path), "1")
    for path in ("C:\\a", "/a/b", "a/b", "a:b", ""):
        compare("is_url false " + path, value("isurl", path), "0")

    # ---------------- windows: reference ntpath ----------------
    win_cases = [
        "C:\\a\\b.txt",
        "C:\\a\\b",
        "C:\\a",
        "C:\\a\\",
        "a\\b",
        "a",
        "C:/a\\b.txt",
        "\\\\server\\share\\x\\y.md",
        "\\\\?\\C:\\a\\b.txt",
        "\\\\server\\share",
        "relative\\dir\\file.tar.gz",
    ]
    for path in win_cases:
        compare("win abs " + path, value("abs", path), "1" if ntpath.isabs(path) else "0")
        compare("win dirname " + path, value("dirname", path), ntpath.dirname(path))
        compare("win basename " + path, value("basename", path), ntpath.basename(path))
        stem, ext = ntpath.splitext(ntpath.basename(path))
        compare("win ext " + path, value("ext", path), ext)
        compare("win stem " + path, value("stem", path), stem)

    # ---------------- posix: reference posixpath ----------------
    posix_cases = ["/a/b.txt", "/a/b", "/a", "/", "a/b", "a", "//a/b", "./a/b", "../x/y.md"]
    for path in posix_cases:
        compare("posix abs " + path, value("abs", path), "1" if posixpath.isabs(path) else "0")
        compare("posix dirname " + path, value("dirname", path), posixpath.dirname(path))
        compare("posix basename " + path, value("basename", path), posixpath.basename(path))
        stem, ext = posixpath.splitext(posixpath.basename(path))
        compare("posix ext " + path, value("ext", path), ext)
        compare("posix stem " + path, value("stem", path), stem)

    # ---------------- normalize (round 2) ----------------
    win_norm = ["C:\\a\\..\\b", "C:/a//b", "C:\\a\\..\\..\\b",
                "\\\\server\\share\\..\\x", "\\\\?\\C:\\a\\..\\b",
                "\\\\?\\UNC\\server\\share\\a\\..\\b", "a\\..\\b", "..\\a",
                "C:\\a\\\\", "\\a\\\\..\\b", "C:a\\..\\b", "C:\\", "\\", ".", "a\\..\\\\"]
    for path in win_norm:
        compare("norm win " + path, value("norm", path, "windows"), ntpath.normpath(path))
    pos_norm = ["/a/../b", "/a//b", "//a/../b", "///a", "a/../b", "../a", "/a/./b/", "/..", "a//", "/", "//", ".", "a/.."]
    for path in pos_norm:
        compare("norm posix " + path, value("norm", path, "posix"), posixpath.normpath(path))

    # ---------------- join (round 2) ----------------
    win_join = [("C:\\a", "b"), ("C:\\a", "..\\b"), ("a", "b"), ("C:\\a", "b/c"),
                ("a\\b", "c"), ("C:\\a", "\\x"), ("C:\\a", "D:\\x"), ("C:\\a", "")]
    for base, ref in win_join:
        compare("join win %r + %r" % (base, ref), value("join", base, ref, "windows"),
                ntpath.join(base, ref))
    pos_join = [("/a", "b"), ("a", "b"), ("/a", "/b"), ("a/b", "c"), ("a/", "b"), ("/a", "")]
    for base, ref in pos_join:
        compare("join posix %r + %r" % (base, ref), value("join", base, ref, "posix"),
                posixpath.join(base, ref))

    # ---------------- relative (round 2) ----------------
    win_rel = [("C:\\a\\b", "C:\\a"), ("C:\\a", "C:\\a\\b"),
               ("C:\\a\\b\\c", "C:\\a\\d"), ("C:\\a\\b", "C:\\a\\b")]
    for target, base in win_rel:
        compare("rel win %r <- %r" % (target, base), value("relpath", target, base, "windows"),
                ntpath.relpath(target, base))
    pos_rel = [("/a/b", "/a"), ("/a", "/a/b"), ("a/b", "a/c"), ("/a/b", "/a/b")]
    for target, base in pos_rel:
        compare("rel posix %r <- %r" % (target, base), value("relpath", target, base, "posix"),
                posixpath.relpath(target, base))

    # ---------------- windows classification (round 3) ----------------
    drive_cases = {
        "C:\\a": "C:",
        "C:a": "C:",
        "C:": "C:",
        "\\\\server\\share\\x": "\\\\server\\share",
        "\\x": "",
        "a\\b": "",
        "/a/b": "",
    }
    for path, want in drive_cases.items():
        compare("hasdrive " + path, value("hasdrive", path), "1" if want else "0")
        compare("drive " + path, value("drive", path), want)

    rooted_cases = {"\\x": "1", "C:\\x": "0", "\\\\server\\share\\x": "0",
                    "a": "0", "/a": "0"}
    for path, want in rooted_cases.items():
        compare("rooted " + path, value("rooted", path), want)

    unc_cases = {"\\\\server\\share\\x": "1", "\\\\?\\UNC\\server\\share\\x": "1",
                 "\\\\?\\C:\\a": "0", "C:\\a": "0", "\\x": "0"}
    for path, want in unc_cases.items():
        compare("unc " + path, value("unc", path), want)

    extended_cases = {"\\\\?\\C:\\a": "1", "\\\\?\\UNC\\server\\share\\x": "1",
                      "\\\\.\\pipe\\x": "0", "C:\\a": "0"}
    for path, want in extended_cases.items():
        compare("extended " + path, value("extended", path), want)

    device_cases = {"\\\\.\\pipe\\x": "1", "\\\\?\\C:\\a": "0", "C:\\a": "0"}
    for path, want in device_cases.items():
        compare("device " + path, value("device", path), want)

    driverel_cases = {"C:a": "1", "C:a\\b": "1", "C:\\a": "0", "\\a": "0", "a\\b": "0"}
    for path, want in driverel_cases.items():
        compare("driverel " + path, value("driverel", path), want)

    # ntpath.normcase parity (Windows)
    for path in ("C:/A/B.TXT", "\\\\Server\\Share\\X", "a\\B"):
        compare("normcase " + path, value("normcase", path), ntpath.normcase(path))

    # case-insensitive equal (Windows) and exact equal (POSIX)
    equal_cases = [("C:\\A\\B", "c:/a/b", "1"), ("C:\\a", "C:\\a\\", "1"),
                   ("C:\\a", "D:\\a", "0"), ("C:\\a", "/a", "0")]
    for a, b, want in equal_cases:
        compare("equal win %r %r" % (a, b), value("equal", a, b), want)
    compare("equal posix same", value("equal", "/a/b", "/a/b"), "1")
    compare("equal posix case", value("equal", "/a/B", "/a/b"), "0")

    # Win32 trailing dot/space policy (our contract; extended/device bypass it)
    trim_cases = {
        "C:\\a.\\b ": "C:\\a\\b",
        "C:\\a...\\b": "C:\\a\\b",
        "a.\\b ": "a\\b",
        "\\\\?\\C:\\a.": "\\\\?\\C:\\a.",
        "\\\\.\\pipe\\x.": "\\\\.\\pipe\\x.",
        "C:\\": "C:\\",
        ".\\a": "a",
    }
    for path, want in trim_cases.items():
        compare("trim " + path, value("trim", path), want)

    # ---------------- POSIX specifics + component API (round 4) ----------------
    posix_comps = {
        "/a//b/./c": ["a", "b", "c"],
        "/a/b/": ["a", "b"],
        "//a/b": ["a", "b"],
        "a//b": ["a", "b"],
        "./a": ["a"],
        "a\\b": ["a\\b"],          # backslash is a normal byte on POSIX
        "/..": [".."],
        "..": [".."],
    }
    for path, want in posix_comps.items():
        got = [line for line in value("comps", path, "posix").splitlines() if line != ""]
        check("posix comps " + path, got == want, "got=%r want=%r" % (got, want))

    count_cases = {"/a/b/c": "3", "/": "0", "a/b": "2", "//a": "1", "a//b/": "2"}
    for path, want in count_cases.items():
        compare("count " + path, value("count", path), want)
    at_cases = [("/a/b/c", "0", "a"), ("/a/b/c", "2", "c"), ("/a/b/c", "3", ""),
                ("/a/b/c", "-1", "")]
    for path, index, want in at_cases:
        compare("at %s[%s]" % (path, index), value("at", path, index), want)

    parent_cases = {"/": "/", "//": "//", "/a": "/", "/a/b": "/a", "a": "", "a/b": "a",
                    "C:\\a": "C:\\", "\\\\server\\share\\x": "\\\\server\\share"}
    for path, want in parent_cases.items():
        compare("parent " + path, value("parent", path), want)
    ancestors_cases = {
        "/a/b/c": ["/a/b", "/a", "/"],
        "/a": ["/"],
        "a/b/c": ["a/b", "a"],
        "/": [],
        "": [],
    }
    for path, want in ancestors_cases.items():
        got = [line for line in value("ancestors", path).splitlines() if line != ""] if path else []
        check("ancestors " + repr(path), got == want, "got=%r want=%r" % (got, want))

    # POSIX normalize root clamp / // root (posixpath parity)
    for path in ("/..", "/../..", "//..", "/a/../../b"):
        compare("norm posix root " + path, value("norm", path, "posix"), posixpath.normpath(path))

    # POSIX equality is exact (no case folding, no trailing-slash folding)
    compare("equal posix slash", value("equal", "/a/", "/a"), "0")
    compare("equal posix dot", value("equal", "/a/./b", "/a/b", "posix"), "0")

    # backslash is literal on POSIX: no separator conversion
    compare("posix backslash literal norm", value("norm", "/a\\b", "posix"), "/a\\b")
    compare("posix backslash literal count", value("count", "a\\b", "posix"), "1")

    # ---------------- stage 2 round 16: safety and error contracts ----------------
    fixture8 = tempfile.mkdtemp(prefix="pathsafe-")
    try:
        f8 = os.path.join(fixture8, "f.txt")
        with open(f8, "w", encoding="utf-8") as f:
            f.write("x")
        long_component = os.path.join(fixture8, "a" * 256)
        rc, out = run("mkdir", long_component)
        check("validate component length", rc == 1 and "component too long" in out, out)
        long_total = "/".join(["b" * 100] * 50)
        rc, out = run("touch", long_total)
        check("validate total path length", rc == 1 and "path too long" in out, out)
        rc, out = run("mkdir", "")
        check("validate empty path", rc == 1, out)

        rc, out = run("tree", f8)
        check("tree file error", rc == 1 and "not a directory" in out, out)
        rc, out = run("list-detail", f8)
        check("list-detail file error", rc == 1 and "not a directory" in out, out)
        rc, out = run("find", fixture8)
        check("find missing pattern", rc == 1 and "error" in out, out)

        rc, help_out = run("cli", "help")
        required = ["normalize", "stat", "mkdir", "remove-tree", "rename", "find",
                    "tree", "du", "show", "disk-free", "symlink", "set-times"]
        missing = [w for w in required if w not in help_out]
        action_rows = [line for line in help_out.splitlines() if " :" in line]
        check("help covers actions", rc == 0 and not missing and len(action_rows) >= 60,
              "missing=%r rows=%d" % (missing, len(action_rows)))
        rc, out = run("cli", "set-readonly")
        check("cli missing argument", rc == 1 and "missing argument" in out, out)
        rc, out = run("cli", "no-such")
        check("cli unknown action code", rc == 1 and "unknown action" in out, out)
        no_arg = subprocess.run([os.path.join(HERE, "path_cli.exe")],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        check("cli no args usage", no_arg.returncode == 2 and
              b"usage" in no_arg.stdout, no_arg.stdout.decode("utf-8", "replace"))
    finally:
        shutil.rmtree(fixture8, ignore_errors=True)

    # ---------------- stage 2 round 15: find / tree / du / list-detail ----------------
    fixture7 = tempfile.mkdtemp(prefix="pathwalk-")
    try:
        def wf(rel, size):
            full = os.path.join(fixture7, rel)
            os.makedirs(os.path.dirname(full), exist_ok=True)
            with open(full, "w", encoding="utf-8") as f:
                f.write("x" * size)
            return full

        wf("root.txt", 3)
        wf(os.path.join("sub", "a.txt"), 2)
        wf(os.path.join("sub", "b.md"), 4)
        wf(os.path.join("sub", "deep", "c.TXT"), 5)
        os.makedirs(os.path.join(fixture7, "empty"), exist_ok=True)

        def names(out):
            return sorted(os.path.basename(line.strip()) for line in out.splitlines()
                          if line.strip() and not line.startswith("error="))

        rc, out = run("find", fixture7, "*.txt")
        check("find basename pattern", rc == 0 and names(out) == ["a.txt", "root.txt"], out)
        rc, out = run("find", fixture7, "*.txt", "--ci")
        check("find case-insensitive", rc == 0 and names(out) == ["a.txt", "c.TXT", "root.txt"], out)
        rc, out = run("find", fixture7, "sub/*.md")
        check("find relative path pattern", rc == 0 and names(out) == ["b.md"], out)
        rc, out = run("find", fixture7, "**/*.txt")
        check("find double-star pattern", rc == 0 and names(out) == ["a.txt", "root.txt"], out)
        rc, out = run("find", os.path.join(fixture7, "nope"), "*.txt")
        check("find bad root", rc == 1 and "not a directory" in out, out)

        rc, out = run("tree", fixture7, "1")
        tree_lines = [line for line in out.splitlines() if line.strip()]
        check("tree depth 1", rc == 0 and tree_lines == ["empty/", "root.txt", "sub/"], str(tree_lines))
        rc, out = run("tree", fixture7, "3")
        check("tree depth 3", rc == 0 and any("c.TXT" in line for line in out.splitlines()), out)

        rc, out = run("du", fixture7)
        kv = dict(line.split("=", 1) for line in out.splitlines() if "=" in line)
        check("du bytes", rc == 0 and kv.get("bytes") == "14", out)
        check("du files", kv.get("files") == "4", out)

        rc, out = run("list-detail", fixture7)
        detail = {}
        for line in out.splitlines():
            parts = line.split(" ", 2)
            if len(parts) == 3:
                detail[parts[2]] = (parts[0], parts[1])
        check("list-detail entries", rc == 0 and detail.get("root.txt") == ("file", "3")
              and detail.get("sub") == ("dir", "0") and detail.get("empty") == ("dir", "0"), out)

        rc, out = run("cli", "du", fixture7)
        check("cli du", rc == 0 and "bytes=14" in out, out)
    finally:
        shutil.rmtree(fixture7, ignore_errors=True)

    # ---------------- stage 2 round 14: modify actions ----------------
    fixture6 = tempfile.mkdtemp(prefix="pathmod-")
    try:
        a = os.path.join(fixture6, "a.txt")
        b = os.path.join(fixture6, "b.txt")
        c = os.path.join(fixture6, "c.txt")
        with open(a, "w", encoding="utf-8") as f:
            f.write("AAA")
        rc, out = run("rename", a, b)
        check("rename moves", rc == 0 and not os.path.exists(a) and os.path.exists(b), out)
        rc, out = run("rename", a, c)
        check("rename missing fails", rc == 1 and "not found" in out, out)
        with open(c, "w", encoding="utf-8") as f:
            f.write("CCC")
        rc, out = run("rename", b, c)
        check("rename existing fails", rc == 1 and "already exists" in out, out)
        rc, out = run("rename", b, c, "--force")
        check("rename force replaces", rc == 0 and open(c, encoding="utf-8").read() == "AAA", out)

        d1 = os.path.join(fixture6, "d1")
        d2 = os.path.join(fixture6, "d2")
        os.makedirs(d1)
        rc, out = run("rename", d1, d2)
        check("rename dir", rc == 0 and os.path.isdir(d2) and not os.path.exists(d1), out)

        rc, out = run("set-readonly", c, "1")
        stat1 = {}
        rc2, text = run("stat", c)
        for line in text.splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                stat1[k] = v
        check("set-readonly on", rc == 0 and stat1.get("readonly") == "1", out + "|" + text)
        rc, out = run("set-readonly", c, "0")
        check("set-readonly off", rc == 0 and (lambda s: s.get("readonly") == "0")((lambda t: dict(l.split("=",1) for l in t.splitlines() if "=" in l))(run("stat", c)[1])), out)

        rc, out = run("set-hidden", c, "1")
        hidden_stat = dict(l.split("=", 1) for l in run("stat", c)[1].splitlines() if "=" in l)
        check("set-hidden on", rc == 0 and hidden_stat.get("hidden") == "1", out)
        rc, out = run("set-hidden", c, "0")

        rc, out = run("set-times", c, "1234567890")
        check("set-times mtime", rc == 0 and int(dict(l.split("=",1) for l in run("stat", c)[1].splitlines() if "=" in l).get("mtime", "0")) == 1234567890, out)

        target = os.path.join(fixture6, "target.txt")
        with open(target, "w", encoding="utf-8") as f:
            f.write("T")
        link = os.path.join(fixture6, "link.txt")
        rc, out = run("symlink", target, link)
        if rc == 0:
            link_stat = dict(l.split("=",1) for l in run("stat", link)[1].splitlines() if "=" in l)
            target_read = value("readlink", link)
            check("symlink created", os.path.exists(link) and link_stat.get("link") == "1", out)
            check("symlink readlink", os.path.normcase(os.path.abspath(target_read)) ==
                  os.path.normcase(os.path.abspath(target)), target_read)
        else:
            check("symlink privilege message", "symlink" in out or "privilege" in out, out)

        rc, out = run("cli", "rename", os.path.join(fixture6, "nope"), os.path.join(fixture6, "x"))
        check("cli rename error", rc == 1 and "not found" in out, out)
    finally:
        shutil.rmtree(fixture6, ignore_errors=True)

    # ---------------- stage 2 round 13: delete actions ----------------
    fixture5 = tempfile.mkdtemp(prefix="pathdel-")
    try:
        rf = os.path.join(fixture5, "f.txt")
        with open(rf, "w", encoding="utf-8") as f:
            f.write("x")
        rc, out = run("remove-file", rf)
        check("remove-file deletes", rc == 0 and not os.path.exists(rf), out)
        rc, out = run("remove-file", rf)
        check("remove-file missing fails", rc == 1 and "not found" in out, out)
        d0 = os.path.join(fixture5, "d0")
        os.makedirs(d0)
        rc, out = run("remove-file", d0)
        check("remove-file on dir fails", rc == 1 and "is a directory" in out, out)

        de = os.path.join(fixture5, "empty")
        os.makedirs(de)
        rc, out = run("remove-dir", de)
        check("remove-dir empty", rc == 0 and not os.path.exists(de), out)
        dn = os.path.join(fixture5, "nonempty")
        os.makedirs(dn)
        with open(os.path.join(dn, "x.txt"), "w", encoding="utf-8") as f:
            f.write("x")
        rc, out = run("remove-dir", dn)
        check("remove-dir non-empty fails", rc == 1 and "not empty" in out, out)
        rc, out = run("remove-dir", os.path.join(fixture5, "nope"))
        check("remove-dir missing fails", rc == 1 and "not found" in out, out)

        tree = os.path.join(fixture5, "tree")
        os.makedirs(os.path.join(tree, "a", "b"))
        for p in (os.path.join(tree, "t1.txt"), os.path.join(tree, "a", "t2.txt"),
                  os.path.join(tree, "a", "b", "t3.txt")):
            with open(p, "w", encoding="utf-8") as f:
                f.write("x")
        rc, out = run("remove-tree", tree)
        check("remove-tree recursive", rc == 0 and not os.path.exists(tree), out)

        rc, out = run("remove-tree", "C:\\")
        check("remove-tree refuses drive root", rc == 1 and "filesystem root" in out, out)
        rc, out = run("remove-tree", ".")
        check("remove-tree refuses dot", rc == 1 and "refuse" in out, out)
        rc, out = run("remove-tree", fixture5, "1")
        check("remove-tree weird args still safe", rc in (0, 1), out)

        # junction safety: if mklink /J works, removing the junction keeps the target
        target = os.path.join(fixture5, "junction-target")
        os.makedirs(target)
        with open(os.path.join(target, "keep.txt"), "w", encoding="utf-8") as f:
            f.write("keep")
        link_parent = os.path.join(fixture5, "link-parent")
        os.makedirs(link_parent)
        link = os.path.join(link_parent, "j")
        made = subprocess.run(["cmd", "/c", "mklink", "/J", link, target],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if made.returncode == 0 and os.path.exists(link):
            rc, out = run("remove-tree", link)
            check("remove-tree junction not followed",
                  rc == 0 and not os.path.exists(link) and os.path.isfile(os.path.join(target, "keep.txt")), out)
        else:
            print("SKIP  junction fixture unavailable on this system")

        rc, out = run("cli", "remove-file", os.path.join(fixture5, "nope"))
        check("cli remove-file error", rc == 1 and "not found" in out, out)
    finally:
        shutil.rmtree(fixture5, ignore_errors=True)

    # ---------------- stage 2 round 12: create actions ----------------
    fixture4 = tempfile.mkdtemp(prefix="pathcreate-")
    try:
        file_path = os.path.join(fixture4, "seed.txt")
        with open(file_path, "w", encoding="utf-8") as f:
            f.write("keep")

        d1 = os.path.join(fixture4, "d1")
        rc, out = run("mkdir", d1)
        check("mkdir creates", rc == 0 and os.path.isdir(d1) and out.startswith("ok="), out)
        rc, out = run("mkdir", d1)
        check("mkdir existing fails", rc == 1 and "already exists" in out, out)
        rc, out = run("mkdir", os.path.join(fixture4, "no", "parent"))
        check("mkdir missing parent fails", rc == 1 and "parent" in out, out)

        chain = os.path.join(fixture4, "a", "b", "c")
        rc, out = run("mkdirs", chain)
        check("mkdirs recursive", rc == 0 and os.path.isdir(chain), out)
        rc, out = run("mkdirs", chain)
        check("mkdirs idempotent", rc == 0, out)
        rc, out = run("mkdirs", file_path)
        check("mkdirs over file fails", rc == 1 and "not a directory" in out, out)

        tnew = os.path.join(fixture4, "t-new.txt")
        rc, out = run("touch", tnew)
        check("touch creates empty", rc == 0 and os.path.isfile(tnew) and os.path.getsize(tnew) == 0, out)
        old = 1000
        os.utime(file_path, (old, old))
        rc, out = run("touch", file_path)
        check("touch keeps content", rc == 0 and open(file_path, encoding="utf-8").read() == "keep", out)
        check("touch updates mtime", os.stat(file_path).st_mtime > old + 1,
              str(os.stat(file_path).st_mtime))

        e = os.path.join(fixture4, "empty.txt")
        rc, out = run("create-empty", e)
        check("create-empty creates", rc == 0 and os.path.isfile(e), out)
        rc, out = run("create-empty", e)
        check("create-empty existing fails", rc == 1 and "already exists" in out, out)
        rc, out = run("create-empty", file_path)
        check("create-empty keeps existing", open(file_path, encoding="utf-8").read() == "keep", out)

        rc, out1 = run("temp-path", fixture4)
        rc2, out2 = run("temp-path", fixture4, "probe")
        check("temp unique paths", rc == 0 and rc2 == 0 and out1 != out2
              and not os.path.exists(out1) and not os.path.exists(out2), out1 + "|" + out2)
        check("temp under dir", os.path.dirname(out1) == fixture4 and os.path.basename(out2).startswith("probe"),
              out1 + "|" + out2)

        rc, out = run("cli", "mkdir", os.path.join(fixture4, "cli-d"))
        check("cli mkdir", rc == 0 and os.path.isdir(os.path.join(fixture4, "cli-d")), out)
    finally:
        shutil.rmtree(fixture4, ignore_errors=True)

    # ---------------- stage 2 round 11: stat/query/show ----------------
    fixture3 = tempfile.mkdtemp(prefix="pathstat-")
    try:
        fpath = os.path.join(fixture3, "f.txt")
        with open(fpath, "w", encoding="utf-8") as f:
            f.write("abc")
        dpath = os.path.join(fixture3, "d")
        os.makedirs(dpath)
        missing = os.path.join(fixture3, "nope")

        def kv(action, *args):
            out = {}
            rc, text = run(action, *args)
            for line in text.splitlines():
                if "=" in line:
                    k, v = line.split("=", 1)
                    out[k] = v
            return out

        st_file = kv("stat", fpath)
        sfs = os.stat(fpath)
        compare("stat type file", st_file.get("type"), "file")
        compare("stat size", st_file.get("size"), str(sfs.st_size))
        compare("stat mtime", st_file.get("mtime"), str(int(sfs.st_mtime)))
        compare("stat link", st_file.get("link"), "0")
        compare("size action", value("size", fpath), str(sfs.st_size))
        compare("mtime action", value("mtime", fpath), str(int(sfs.st_mtime)))
        compare("type action file", value("type", fpath), "file")
        compare("type action dir", value("type", dpath), "dir")
        compare("type action missing", value("type", missing), "missing")

        show = kv("show", fpath)
        compare("show type", show.get("type"), "file")
        compare("show size", show.get("size"), str(sfs.st_size))
        check("show absolute", os.path.normcase(show.get("absolute", "")) ==
              os.path.normcase(os.path.abspath(fpath)), str(show))
        check("show url", show.get("url", "").startswith("file://"), str(show))
        check("show volume", show.get("volume", "") != "", str(show))

        drive = os.path.splitdrive(os.path.abspath(fpath))[0]
        compare("volume action", os.path.normcase(value("volume", fpath)),
                os.path.normcase(drive + "\\"))
        free = shutil.disk_usage(fixture3).free
        got_free = int(value("disk-free", fpath))
        check("disk free near", abs(got_free - free) <= max(64 * 1024 * 1024, int(free * 0.01)),
              "%d vs %d" % (got_free, free))

        compare("is-link file", value("is-link", fpath), "0")
        rc, out = run("readlink", fpath)
        check("readlink non-link", rc == 1 and "not a link" in out, out)

        rc, out = run("cli", "stat", fpath)
        check("cli stat", rc == 0 and "type=file" in out, out)
    finally:
        shutil.rmtree(fixture3, ignore_errors=True)

    # ---------------- glob matching + legacy list fixes (round 8) ----------------
    for pattern, text in (("*.txt", "a.txt"), ("*", ".hidden"), ("a?c", "abc"),
                          ("*.cpp", "x"), ("a*b*c", "aXXbYYc"), ("?", "a"),
                          ("a*", "a")):
        compare("glob match %r %r" % (pattern, text),
                value("match", pattern, text), "1" if fnmatch.fnmatchcase(text, pattern) else "0")
    compare("glob ci", value("match", "*.TXT", "a.txt", "ci"), "1")

    match_path_cases = [
        ("src/**/*.cpp", "src/a/b/c.cpp", "windows", 1),
        ("**/*.txt", "x/y/z.txt", "windows", 1),
        ("a/**/b", "a/b", "windows", 1),
        ("a/**", "a/b/c", "windows", 1),
        ("a/*", "a/b/c", "windows", 0),
        ("C:/src/**/*.h", "C:\\src\\inc\\x.h", "windows", 1),
        ("src/**", "src/a/b", "posix", 1),
        ("a/*.txt", "a/b.txt", "posix", 1),
    ]
    for pattern, text, flavor, want in match_path_cases:
        compare("glob path %r %r" % (pattern, text),
                value("matchpath", pattern, text, flavor), str(want))
    compare("glob path ci", value("matchpath", "A/**/B", "a/x/b", "windows", "ci"), "1")

    ext_cases = [
        ("a.txt", ".txt,.md", 1), ("a.md", "txt;md", 1), ("a.cpp", ".txt,.md", 0),
        ("a.TXT", ".txt", 1), ("noext", ".txt", 0),
    ]
    for path, exts, want in ext_cases:
        compare("ext %r %r" % (path, exts), value("hasext", path, exts), str(want))

    fixture2 = tempfile.mkdtemp(prefix="pathlist-")
    try:
        os.makedirs(os.path.join(fixture2, "sub"))
        for name in ("a.txt", "b.md", ".hidden.txt", os.path.join("sub", "c.txt")):
            with open(os.path.join(fixture2, name), "w", encoding="utf-8") as f:
                f.write("x")

        def listed(*args):
            rc, out = run("list", *args)
            names = []
            for line in out.splitlines():
                line = line.strip()
                if not line or line.startswith("error="):
                    continue
                names.append(os.path.basename(line))
            return sorted(names)

        compare("list all files", listed(fixture2), sorted(["a.txt", "b.md", ".hidden.txt"]))
        compare("list term filter", listed(fixture2, ".txt"), sorted(["a.txt", ".hidden.txt"]))
        compare("list recursive", listed(fixture2, ".txt", "1"),
                sorted(["a.txt", ".hidden.txt", "c.txt"]))
    finally:
        shutil.rmtree(fixture2, ignore_errors=True)

    # ---------------- filesystem resolution (round 7) ----------------
    fixture = tempfile.mkdtemp(prefix="pathfs-")
    try:
        os.makedirs(os.path.join(fixture, "sub"))
        with open(os.path.join(fixture, "a.txt"), "w", encoding="utf-8") as f:
            f.write("x")
        with open(os.path.join(fixture, "sub", "b.txt"), "w", encoding="utf-8") as f:
            f.write("y")

        rc, out = run("cwd", cwd=fixture)
        lines = [line for line in out.splitlines() if line != ""]
        check("fs cwd", rc == 0 and len(lines) >= 2 and
              os.path.normcase(lines[-1]) == os.path.normcase(fixture),
              "%r vs %r" % (lines, fixture))

        home = value("home")
        compare("fs home", os.path.normcase(home), os.path.normcase(os.path.expanduser("~")))
        temp = value("temp")
        compare("fs temp", os.path.normcase(temp.rstrip("\\/")),
                os.path.normcase(os.path.normpath(tempfile.gettempdir())))

        abs_cases = ["sub\\b.txt", ".", "sub\\..\\a.txt", "nope\\x.txt"]
        for rel in abs_cases:
            want = os.path.normcase(os.path.abspath(os.path.join(fixture, rel)))
            got = value("abspath", rel, cwd=fixture)
            compare("fs abspath %r" % rel, os.path.normcase(got), want)

        exist = os.path.join(fixture, "a.txt")
        sub = os.path.join(fixture, "sub")
        compare("fs canon existing", os.path.normcase(value("canon", exist)),
                os.path.normcase(os.path.realpath(exist)))
        missing = os.path.join(fixture, "sub", "..", "nope", "x.txt")
        compare("fs canon missing", os.path.normcase(value("canon", missing)),
                os.path.normcase(os.path.abspath(os.path.normpath(missing))))

        compare("fs exists file", value("exists", exist), "1")
        compare("fs exists missing", value("exists", os.path.join(fixture, "nope")), "0")
        compare("fs isfile", value("isfile", exist), "1")
        compare("fs isfile dir", value("isfile", sub), "0")
        compare("fs isdir", value("isdir", sub), "1")
        compare("fs isdir file", value("isdir", exist), "0")

        compare("fs within file-in-dir", value("within", os.path.join(sub, "b.txt"), sub), "1")
        compare("fs within son-of-dir", value("within", sub, fixture), "1")
        compare("fs within equal", value("within", sub, sub), "1")
        compare("fs within reverse", value("within", fixture, sub), "0")
        compare("fs within boundary", value("within", fixture + "x", fixture), "0")

        compare("fs same dotdot", value("same", os.path.join(fixture, "sub", "..", "a.txt"), exist), "1")
        compare("fs same different", value("same", exist, sub), "0")

        compare("fs expanduser tilde", os.path.normcase(value("expanduser", "~")),
                os.path.normcase(os.path.expanduser("~")))
        compare("fs expanduser child", value("expanduser", "~/x"),
                os.path.expanduser("~/x"))

        env2 = dict(os.environ)
        env2["PATHTEST_VAR"] = "abc"
        compare("fs expandenv set", value("expandenv", "x/%PATHTEST_VAR%/y", env=env2), "x/abc/y")
        compare("fs expandenv missing", value("expandenv", "x/%NO_SUCH_PATH_VAR%/y", env=env2),
                "x/%NO_SUCH_PATH_VAR%/y")
        compare("fs expand tilde", os.path.normcase(value("expand", "~\\x", env=env2)),
                os.path.normcase(os.path.normpath(os.path.expanduser("~\\x"))))
    finally:
        shutil.rmtree(fixture, ignore_errors=True)

    # ---------------- FTP / HTTP path semantics (round 6) ----------------
    def rfc_remove_dot_segments(path):
        inp = path
        out = []
        while inp:
            if inp.startswith("../"):
                inp = inp[3:]
            elif inp.startswith("./"):
                inp = inp[2:]
            elif inp.startswith("/./"):
                inp = "/" + inp[3:]
            elif inp == "/.":
                inp = "/"
            elif inp.startswith("/../"):
                inp = "/" + inp[4:]
                if out:
                    out.pop()
            elif inp == "/..":
                inp = "/"
                if out:
                    out.pop()
            elif inp in (".", ".."):
                inp = ""
            else:
                i = inp.find("/", 1) if inp.startswith("/") else inp.find("/")
                if i == -1:
                    i = len(inp)
                out.append(inp[:i])
                inp = inp[i:]
        return "".join(out)

    ftp_path_cases = [
        ("ftp://user:pass@host:21/pub/file.txt;type=i", "/pub/file.txt"),
        ("ftp://host/a/b;type=d", "/a/b"),
        ("ftp://host", ""),
        ("ftps://host/pub/x", "/pub/x"),
    ]
    for url, want in ftp_path_cases:
        compare("ftp path of " + url, value("ftppath", url), want)

    ftp_abs_cases = {"/pub": "1", "pub": "0", "": "0"}
    for path, want in ftp_abs_cases.items():
        compare("ftp abs " + repr(path), value("ftpabs", path), want)

    ftp_norm_cases = {
        "/pub/./a/../b": "/pub/b",
        "//pub//a": "/pub/a",
        "/pub/a/": "/pub/a/",
        "/": "/",
        "pub/a": "pub/a",
        "/pub//a/../b/": "/pub/b/",
        "/../a": "/a",
    }
    for path, want in ftp_norm_cases.items():
        compare("ftp norm " + path, value("ftpnorm", path), want)

    ftp_parent_cases = {
        "/a/b": "/a/",
        "/a": "/",
        "/": "/",
        "a/b": "a",
        "a": "",
        "/a/b/": "/a/",   # CDUP semantics: containing directory
    }
    for path, want in ftp_parent_cases.items():
        compare("ftp parent " + path, value("ftpparent", path), want)

    # HTTP path: raw extraction + RFC 3986 remove_dot_segments (empty segments kept)
    compare("http path raw", value("httppath", "http://h/a/../b?x=1#f"), "/a/../b")
    http_norm_cases = ["/a/b/../c", "/a/./b", "/a/../../b", "/a/b/..", "/..", "/a//b", "a/../b", "/a/../"]
    for path in http_norm_cases:
        want = rfc_remove_dot_segments(path)
        if want == "":
            want = "/"
        compare("http norm " + path, value("httpnorm", path), want)
    compare("http norm empty", value("httpnorm", ""), "/")

    # query preservation
    compare("with query", value("withquery", "http://h/a?x=1#f"), "/a?x=1")
    compare("without query", value("withquery", "http://h/a"), "/a")

    # encoded slash policy: %2F is literal text with the _ex API, separator by default
    compare("encoded slash kept", value("urlfs2", "/C:/a%2Fb", "windows"), "C:\\a%2Fb")
    compare("encoded slash default", value("fspath", "/C:/a%2Fb", "windows"), "C:\\a\\b")

    # ---------------- URL/URI path bridge (round 5) ----------------
    def fields(action, *args):
        out = {}
        rc, text = run(action, *args)
        for line in text.splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                out[k] = v
        return out

    url = "http://user@example.com:8080/a%20b/c?x=1#frag"
    u = up.urlsplit(url)
    got = fields("urlpath", url)
    compare("url scheme", got.get("scheme"), u.scheme)
    compare("url authority", got.get("authority"), u.netloc)
    compare("url path raw", got.get("path"), u.path)
    compare("url path decoded", got.get("decoded"), up.unquote(u.path))
    compare("url strip query fragment", got.get("strip"),
            up.urlunsplit((u.scheme, u.netloc, u.path, "", "")))

    file_url_cases = [
        ("file:///C:/a%20b/c.txt", "windows", "C:\\a b\\c.txt"),
        ("file://server/share/x%20y", "windows", "\\\\server\\share\\x y"),
        ("file:///a%20b/c", "posix", "/a b/c"),
    ]
    for url, flavor, want in file_url_cases:
        compare("file url -> path %s (%s)" % (url, flavor), value("urlfile", url, flavor), want)

    # round trip: fs path -> file url -> fs path
    round_trip = [("C:\\a b\\c.txt", "windows"), ("\\\\server\\share\\x y", "windows"),
                  ("/a b/c", "posix")]
    for fspath, flavor in round_trip:
        file_url = value("fileurl", fspath, flavor)
        back = value("urlfile", file_url, flavor)
        compare("file url round trip %r" % (fspath,), (file_url.startswith("file://"), back),
                (True, fspath))

    # url path component <-> fs path
    compare("url path -> fs win", value("fspath", "/C:/a%20b/c.txt", "windows"), "C:\\a b\\c.txt")
    compare("url path -> fs posix", value("fspath", "/a%20b", "posix"), "/a b")
    compare("fs -> url path win", value("urlpathfrom", "C:\\a b\\c.txt", "windows"),
            "/C:/a%20b/c.txt")
    compare("fs -> url path posix", value("urlpathfrom", "/a b/c", "posix"), "/a%20b/c")

    # percent encoding parity with urllib.parse.quote (RFC 3986 pchar safe set)
    for decoded, flavor in (("/a b/c#d?e", "posix"), ):
        want = up.quote(decoded, safe="/:@!$&'()*+,;=")
        compare("percent encode parity %r" % (decoded,), value("urlpathfrom", decoded, flavor), want)

    # RFC 3986 section 5.4 reference resolution vs urllib.parse.urljoin
    base = "http://a/b/c/d;p?q"
    for ref in ("g", "./g", "g/", "/g", "//g", "?y", "#s", "../g", "../../g",
                "g?y", ";x", "g;x?y#s", ".", ".."):
        want = up.urljoin(base, ref)
        got = value("resolve", base, ref)
        compare("resolve %r" % ref, got, want)

    # ---------------- roots / components (our contract) ----------------
    root_cases = {
        "C:\\a\\b": "C:\\",
        "C:/a/b": "C:\\",
        "\\a": "\\",
        "\\\\server\\share\\x": "\\\\server\\share\\",
        "\\\\?\\C:\\a": "\\\\?\\C:\\",
        "a\\b": "",
        "/a/b": "/",
        "//a/b": "//",
    }
    for path, want in root_cases.items():
        compare("root " + path, value("root", path), want)

    comps_cases = {
        "C:\\a\\b": ["a", "b"],
        "C:/a//b/./c": ["a", "b", "c"],
        "\\\\server\\share\\a\\b": ["a", "b"],
        "\\\\?\\C:\\a\\b": ["a", "b"],
        "/a//b/./c": ["a", "b", "c"],
        "//a/b": ["a", "b"],
        "a/": ["a"],
    }
    for path, want in comps_cases.items():
        got = [line for line in value("comps", path).splitlines() if line != ""]
        check("comps " + path, got == want, "got=%r want=%r" % (got, want))

    # ---------------- split contract ----------------
    rc, out = run("split", "C:\\a\\b.txt")
    check("split exits 0", rc == 0)
    fields = {}
    for line in out.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            fields[k] = v
    check("split root", fields.get("root") == "C:\\", str(fields))
    check("split drive", fields.get("drive") == "C:", str(fields))
    check("split absolute", fields.get("absolute") == "1", str(fields))
    check("split base", fields.get("base") == "b.txt", str(fields))
    check("split ext", fields.get("ext") == ".txt", str(fields))
    check("split comps", fields.get("comps") == "a|b.txt", str(fields))

    rc, out = run("split", "\\\\?\\C:\\a\\b")
    fields = dict(line.split("=", 1) for line in out.splitlines() if "=" in line)
    check("split extended flag", fields.get("extended") == "1", str(fields))
    check("split extended root", fields.get("root") == "\\\\?\\C:\\", str(fields))

    # ---------------- separator conversion ----------------
    compare("sep windows backslash", value("sep", "a/b\\c"), "a\\b\\c")
    compare("sep windows slash", value("sep", "a/b\\c", "/"), "a/b/c")
    compare("sep posix untouched", value("sep", "/a\\b", "/", "posix"), "/a\\b")

    # ---------------- matrix ----------------
    # ---------------- Cpath operator overloads (pure path algebra) ----------------
    add_cases = [
        (("C:\\a", "b"), "C:\\a\\b"),
        (("C:\\a\\", "x"), "C:\\a\\x"),
        (("", "x"), "x"),
        (("/a", "b"), "/a/b"),
        (("/a", "/b"), "/b"),
        (("C:\\a", "..\\b"), "C:\\a\\..\\b"),
    ]
    for args, want in add_cases:
        compare("op+ %r" % (args,), value("opadd", *args), want)
    compare("op+ chained", value("opchain", "C:\\a", "b", "c"), "C:\\a\\b\\c")

    sub_cases = [
        (("C:\\a\\sub", "sub"), "C:\\a"),
        (("C:\\a\\b\\c", "b\\c"), "C:\\a"),
        (("C:\\a\\b", "x"), "C:\\a\\b"),
        (("/a/b", "b"), "/a"),
        (("/a", "a"), "/"),
    ]
    for args, want in sub_cases:
        compare("op- %r" % (args,), value("opsub", *args), want)

    compare("op= replaces text", value("opset", "C:\\old", "C:\\new"), "C:\\new")
    compare("op= copy assignment", value("opcopy", "C:\\old", "C:\\new"), "C:\\new")

    # ---------------- command object CLI (round 9) ----------------
    CLI = os.path.join(HERE, "path_cli.exe")

    def cli(*args):
        r = subprocess.run([CLI] + list(args), stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60)
        return r.returncode, r.stdout.decode("utf-8", "replace").strip()

    rc, out = cli("normalize", "C:\\a\\..\\b")
    compare("cli normalize", out, value("norm", "C:\\a\\..\\b", "windows"))
    rc, out = cli("join", "C:\\a", "b")
    compare("cli join", out, value("join", "C:\\a", "b", "windows"))
    rc, out = cli("url-to-path", "file:///C:/a%20b/c.txt")
    compare("cli url-to-path", out, value("urlfile", "file:///C:/a%20b/c.txt"))
    rc, out = cli("ftp-norm", "//pub//a")
    compare("cli ftp-norm", out, value("ftpnorm", "//pub//a"))
    rc, out = cli("has-ext", "a.TXT", ".txt,.md")
    compare("cli has-ext", out, "1")
    rc, out = cli("match-path", "src/**/*.cpp", "src/a/b/c.cpp")
    compare("cli match-path", out, "1")
    rc, out = cli("split", "C:\\a\\b.txt")
    check("cli split root", rc == 0 and "root=C:\\" in out, out)
    rc, out = cli("help")
    check("cli help usage", rc == 0 and "usage: path_cli" in out, out)
    rc, out = cli("no-such-action", "x")
    check("cli unknown action", rc == 1 and "unknown action" in out, out)
    rc, out = cli("normalize")
    check("cli missing argument", rc == 1 and "missing argument" in out, out)
    rc, out = run("cli", "normalize", "C:\\a\\..\\b")
    check("harness cli branch", rc == 0 and out.strip() == value("norm", "C:\\a\\..\\b", "windows"), out)

    proc = subprocess.run([sys.executable, os.path.join(HERE, "actions_check.py")],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    check("actions_check", proc.returncode == 0 and b"actions_check=ok" in proc.stdout,
          proc.stdout.decode("utf-8", "replace"))

    print("SMOKE pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
