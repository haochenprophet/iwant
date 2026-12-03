#!/usr/bin/env python3
"""P166 transport smoke: export-bundle + http(s):// / ftp:// clone end to end.

The static bundle protocol is exercised against two local servers that the net-class
suite already ships:
  - http: python -m http.server serving the bundle parent directory,
  - ftp : ai/net-class/validation/servers.py (passive mode, random port).
Run after `build.ps1`:  python ai/code-package/validation/transport_smoke.py
"""
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
EXE = os.environ.get("CODE_CLI_EXE") or os.path.join(HERE, "code_cli.exe")
SERVERS = os.path.join(ROOT, "ai", "net-class", "validation", "servers.py")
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


def run(args, cwd=None, timeout=60):
    return subprocess.run([EXE] + args, cwd=cwd, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=timeout)


def text(data):
    return data.decode("utf-8", "replace")


def free_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def wait_port(port, timeout=15):
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            c = socket.create_connection(("127.0.0.1", port), timeout=0.5)
            c.close()
            return True
        except OSError:
            time.sleep(0.05)
    return False


def read_text(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def head_of(cwd):
    if not os.path.isdir(cwd):
        return ""
    r = run(["vcs", "rev-parse", "HEAD"], cwd=cwd)
    m = re.search(r"vcs_rev=([0-9a-f]{64})", text(r.stdout))
    return m.group(1) if m else ""


def main():
    work = tempfile.mkdtemp(prefix="vcs-transport-",
                            dir=os.environ.get("IWANT_TMP", os.path.join(ROOT, "..", "iwant_tmp")))
    http_proc = None
    ftp_proc = None
    try:
        src = os.path.join(work, "src")
        os.makedirs(src)
        r = run(["vcs", "init", "."], cwd=src)
        check("init repo", r.returncode == 0, text(r.stdout))
        with open(os.path.join(src, "a.txt"), "w", encoding="utf-8") as f:
            f.write("hello")
        r = run(["vcs", "add", "a.txt"], cwd=src)
        check("add file", r.returncode == 0, text(r.stdout))
        r = run(["vcs", "commit", "-m", "one"], cwd=src)
        check("commit file", r.returncode == 0, text(r.stdout))
        src_head = head_of(src)
        check("source head", bool(src_head), src_head)

        bundle = os.path.join(work, "bundle")
        r = run(["vcs", "export-bundle", bundle], cwd=src)
        out = text(r.stdout)
        m = re.search(r"vcs_export_bundle=ok dir=(\S+) files=(\d+)", out)
        check("export bundle", r.returncode == 0 and m is not None and m.group(2) != "0", out)
        check("bundle manifest", os.path.isfile(os.path.join(bundle, "MANIFEST")),
              os.path.join(bundle, "MANIFEST"))
        manifest = read_text(os.path.join(bundle, "MANIFEST"))
        check("manifest lists head", "HEAD" in manifest.split(), manifest[:200])

        # ---------------- http ----------------
        port = free_port()
        http_proc = subprocess.Popen(
            [sys.executable, "-m", "http.server", str(port), "--bind", "127.0.0.1",
             "--directory", work],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        check("http server up", wait_port(port), str(port))
        dest = os.path.join(work, "clone-http")
        r = run(["vcs", "clone", "http://127.0.0.1:%d/bundle" % port, dest])
        out = text(r.stdout)
        check("http clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
        check("http clone transport", "vcs_clone_transport=ok" in out and "scheme=http" in out, out)
        check("http clone file", read_text(os.path.join(dest, "a.txt")) == "hello",
              read_text(os.path.join(dest, "a.txt")))
        check("http clone head", head_of(dest) == src_head, "%s != %s" % (head_of(dest), src_head))
        check("http clone origin", "remote.origin.url=http://127.0.0.1:%d/bundle" % port
              in read_text(os.path.join(dest, ".code", "config")),
              read_text(os.path.join(dest, ".code", "config")))
        missing = os.path.join(work, "clone-missing")
        r = run(["vcs", "clone", "http://127.0.0.1:%d/nobundle" % port, missing])
        out = text(r.stdout)
        check("http missing bundle fails", r.returncode == 1 and "manifest not found" in out, out)
        http_proc.terminate()
        http_proc = None

        # ---------------- ftp ----------------
        ftp_proc = subprocess.Popen(
            [sys.executable, SERVERS, "ftp", "--root", work],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        ftp_port = None
        deadline = time.time() + 15
        while time.time() < deadline:
            line = ftp_proc.stdout.readline()
            if not line:
                break
            m = re.search(r"port=(\d+)", line)
            if m:
                ftp_port = int(m.group(1))
                break
        check("ftp server up", ftp_port is not None, str(ftp_port))
        if ftp_port:
            dest = os.path.join(work, "clone-ftp")
            r = run(["vcs", "clone", "ftp://127.0.0.1:%d/bundle" % ftp_port, dest])
            out = text(r.stdout)
            check("ftp clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
            check("ftp clone transport", "vcs_clone_transport=ok" in out and "scheme=ftp" in out, out)
            check("ftp clone file", read_text(os.path.join(dest, "a.txt")) == "hello",
                  read_text(os.path.join(dest, "a.txt")))
            check("ftp clone head", head_of(dest) == src_head, "%s != %s" % (head_of(dest), src_head))
        ftp_proc.terminate()
        ftp_proc = None
    finally:
        for proc in (http_proc, ftp_proc):
            if proc is not None:
                try:
                    proc.terminate()
                    proc.wait(timeout=5)
                except Exception:
                    pass
        if not os.environ.get("IWANT_KEEP_TMP"):
            shutil.rmtree(work, ignore_errors=True)
    print("transport=ok pass=%d fail=%d" % (PASS, FAIL) if FAIL == 0 else
          "transport=fail pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
