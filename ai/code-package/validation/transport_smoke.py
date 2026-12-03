#!/usr/bin/env python3
"""P166/P167 transport smoke: export-bundle + http(s)/ftp clone end to end.

The static bundle protocol is exercised against the local servers shipped by the
net-class suite:
  - http  : python -m http.server serving the bundle parent directory,
  - https : ai/net-class/validation/servers.py https (self-signed certificate; --insecure),
  - ftp   : ai/net-class/validation/servers.py ftp (passive mode, random port).
Run after `build.ps1`:  python ai/code-package/validation/transport_smoke.py
"""
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
EXE = os.environ.get("CODE_CLI_EXE") or os.path.join(HERE, "code_cli.exe")
SERVERS = os.path.join(ROOT, "ai", "net-class", "validation", "servers.py")
TRANSPORT_SERVERS = os.path.join(HERE, "transport_servers.py")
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


def run(args, cwd=None, timeout=90):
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


def server_start(args, env_tmp):
    proc = subprocess.Popen([sys.executable] + args, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, cwd=env_tmp)
    port = None
    deadline = time.time() + 20
    while time.time() < deadline:
        line = proc.stdout.readline()
        if not line:
            break
        m = re.search(r"port=(\d+)", line)
        if m:
            port = int(m.group(1))
            break
    return proc, port


def make_cert(work):
    d = os.path.join(work, "tls")
    os.makedirs(d, exist_ok=True)
    cert = os.path.join(d, "cert.pem")
    key = os.path.join(d, "key.pem")
    conf = os.path.join(d, "openssl.cnf")
    with open(conf, "w", encoding="ascii") as f:
        f.write("[req]\ndistinguished_name=dn\nx509_extensions=v3\nprompt=no\n"
                "[dn]\nCN=localhost\n[v3]\nsubjectAltName=@alt\n"
                "[alt]\nDNS.1=localhost\nIP.1=127.0.0.1\n")
    openssl = shutil.which("openssl")
    if not openssl:
        return None, None
    subprocess.run([openssl, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                    "-keyout", key, "-out", cert, "-days", "1", "-config", conf],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not (os.path.exists(cert) and os.path.exists(key)):
        return None, None
    return cert, key


def main():
    work = tempfile.mkdtemp(prefix="vcs-transport-",
                            dir=os.environ.get("IWANT_TMP") or None)
    procs = []
    try:
        src = os.path.join(work, "src")
        os.makedirs(src)
        r = run(["vcs", "init", "."], cwd=src)
        check("init repo", r.returncode == 0, text(r.stdout))
        with open(os.path.join(src, "a.txt"), "w", encoding="utf-8") as f:
            f.write("hello")
        check("add file", run(["vcs", "add", "a.txt"], cwd=src).returncode == 0)
        check("commit file", run(["vcs", "commit", "-m", "one"], cwd=src).returncode == 0)
        src_head = head_of(src)
        check("source head", bool(src_head), src_head)

        bundle = os.path.join(work, "bundle")
        r = run(["vcs", "export-bundle", bundle], cwd=src)
        out = text(r.stdout)
        m = re.search(r"vcs_export_bundle=ok dir=(\S+) files=(\d+)", out)
        check("export bundle", r.returncode == 0 and m is not None and m.group(2) != "0", out)
        check("bundle manifest", os.path.isfile(os.path.join(bundle, "MANIFEST")))
        manifest = read_text(os.path.join(bundle, "MANIFEST"))
        check("manifest lists head", "HEAD" in manifest.split(), manifest[:200])

        # ---------------- http ----------------
        port = free_port()
        http_proc = subprocess.Popen(
            [sys.executable, "-m", "http.server", str(port), "--bind", "127.0.0.1",
             "--directory", work], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        procs.append(http_proc)
        check("http server up", wait_port(port), str(port))
        dest = os.path.join(work, "clone-http")
        r = run(["vcs", "clone", "http://127.0.0.1:%d/bundle" % port, dest])
        out = text(r.stdout)
        check("http clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
        check("http clone transport", "vcs_clone_transport=ok" in out and "scheme=http" in out, out)
        check("http clone file", read_text(os.path.join(dest, "a.txt")) == "hello")
        check("http clone head", head_of(dest) == src_head, '%s != %s' % (head_of(dest), src_head))
        check("http clone origin", "remote.origin.url=http://127.0.0.1:%d/bundle" % port
              in read_text(os.path.join(dest, ".code", "config")))
        missing = os.path.join(work, "clone-missing")
        r = run(["vcs", "clone", "http://127.0.0.1:%d/nobundle" % port, missing])
        out = text(r.stdout)
        check("http missing bundle fails", r.returncode == 1 and "manifest not found" in out, out)

        # ---------------- https (self-signed; --insecure) ----------------
        cert, key = make_cert(work)
        if cert:
            https_proc, https_port = server_start(
                [SERVERS, "https", "--root", work, "--cert", cert, "--key", key], work)
            procs.append(https_proc)
            check("https server up", https_port is not None, str(https_port))
            if https_port:
                base = "https://127.0.0.1:%d/bundle" % https_port
                r = run(["vcs", "clone", base, os.path.join(work, "clone-https-fail")])
                out = text(r.stdout)
                check("https verify fails", r.returncode == 1 and
                      ("tls error" in out or "certificate" in out or "verify" in out), out)
                dest = os.path.join(work, "clone-https")
                r = run(["vcs", "clone", "--insecure", base, dest])
                out = text(r.stdout)
                check("https insecure clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
                check("https insecure transport", "scheme=https" in out, out)
                check("https insecure file", read_text(os.path.join(dest, "a.txt")) == "hello")
                check("https insecure head", head_of(dest) == src_head)
        else:
            # CI runners do not always ship an `openssl` binary on PATH; the
            # https cases need a self-signed fixture, so report a skip instead
            # of a failure (the http/ftp cases above still cover the transport).
            print("SKIP  https certificate fixture (openssl not available)")

        # ---------------- ftp ----------------
        ftp_proc, ftp_port = server_start([SERVERS, "ftp", "--root", work], work)
        procs.append(ftp_proc)
        check("ftp server up", ftp_port is not None, str(ftp_port))
        if ftp_port:
            dest = os.path.join(work, "clone-ftp")
            r = run(["vcs", "clone", "ftp://127.0.0.1:%d/bundle" % ftp_port, dest])
            out = text(r.stdout)
            check("ftp clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
            check("ftp clone transport", "vcs_clone_transport=ok" in out and "scheme=ftp" in out, out)
            check("ftp clone file", read_text(os.path.join(dest, "a.txt")) == "hello")
            check("ftp clone head", head_of(dest) == src_head)
            dest = os.path.join(work, "clone-ftp-user")
            r = run(["vcs", "clone", "--user", "tester:secret",
                     "ftp://127.0.0.1:%d/bundle" % ftp_port, dest])
            out = text(r.stdout)
            check("ftp clone user password", r.returncode == 0 and "vcs_clone=ok" in out, out)
            check("ftp clone user file", read_text(os.path.join(dest, "a.txt")) == "hello")

        # ---------------- fetch over the network (bundle diff import) ----------------
        with open(os.path.join(src, "b.txt"), "w", encoding="utf-8") as f:
            f.write("second")
        run(["vcs", "add", "b.txt"], cwd=src)
        run(["vcs", "commit", "-m", "two"], cwd=src)
        run(["vcs", "tag", "v2"], cwd=src)
        new_head = head_of(src)
        check("source head advanced", bool(new_head) and new_head != src_head, new_head)
        shutil.rmtree(bundle, ignore_errors=True)
        r = run(["vcs", "export-bundle", bundle], cwd=src)
        check("re-export bundle", r.returncode == 0, text(r.stdout))
        bundle_ftp = os.path.join(work, "bundle-ftp")
        if os.path.isdir(bundle_ftp):
            shutil.rmtree(bundle_ftp)
        shutil.copytree(bundle, bundle_ftp)
        check("ftp bundle copy", os.path.isdir(bundle_ftp))

        def tracking_head(cwd):
            r = run(["vcs", "rev-parse", "refs/remotes/origin/master"], cwd=cwd)
            m = re.search(r"vcs_rev=([0-9a-f]{64})", text(r.stdout))
            return m.group(1) if m else ""

        http_clone = os.path.join(work, "clone-http")
        r = run(["vcs", "fetch", "origin"], cwd=http_clone)
        out = text(r.stdout)
        check("http fetch", r.returncode == 0 and "vcs_fetch=ok" in out, out)
        check("http fetch transport", "vcs_fetch_transport=ok" in out and "scheme=http" in out, out)
        check("http fetch tracking", tracking_head(http_clone) == new_head, tracking_head(http_clone))
        check("http fetch no checkout", head_of(http_clone) == src_head)
        r = run(["vcs", "fetch", "origin", "--tags"], cwd=http_clone)
        out = text(r.stdout)
        check("http fetch tags", r.returncode == 0 and "vcs_fetch=ok" in out, out)
        r = run(["vcs", "rev-parse", "refs/tags/v2"], cwd=http_clone)
        check("http fetch tag ref", re.search(r"vcs_rev=" + new_head, text(r.stdout)) is not None,
              text(r.stdout))

        ftp_clone = os.path.join(work, "clone-ftp")
        run(["vcs", "remote", "remove", "origin"], cwd=ftp_clone)
        run(["vcs", "remote", "add", "origin", "ftp://127.0.0.1:%d/bundle-ftp" % ftp_port], cwd=ftp_clone)
        r = run(["vcs", "fetch", "origin"], cwd=ftp_clone)
        out = text(r.stdout)
        check("ftp fetch", r.returncode == 0 and "vcs_fetch_transport=ok" in out and "scheme=ftp" in out, out)
        check("ftp fetch tracking", tracking_head(ftp_clone) == new_head)

        https_clone = os.path.join(work, "clone-https")
        if os.path.isdir(https_clone):
            r = run(["vcs", "fetch", "--insecure", "origin"], cwd=https_clone)
            out = text(r.stdout)
            check("https fetch insecure", r.returncode == 0 and "scheme=https" in out, out)
            check("https fetch tracking", tracking_head(https_clone) == new_head, tracking_head(https_clone))

        # ---------------- push over the network ----------------
        # the writable http fixture (PUT) needs Basic auth; the net-class ftp fixture accepts
        # anonymous STOR, so both transports are exercised end to end
        wr_proc, wr_port = server_start(
            [TRANSPORT_SERVERS, "--root", work, "--user", "tester", "--password", "secret"], work)
        procs.append(wr_proc)
        check("http write server up", wr_port is not None, str(wr_port))
        wr_base = "http://127.0.0.1:%d/bundle" % wr_port

        run(["vcs", "reset", "--hard", "refs/remotes/origin/master"], cwd=http_clone)
        run(["vcs", "reset", "--hard", "refs/remotes/origin/master"], cwd=ftp_clone)
        run(["vcs", "remote", "remove", "origin"], cwd=http_clone)
        run(["vcs", "remote", "add", "origin", wr_base], cwd=http_clone)
        old_clone = os.path.join(work, "clone-http-old")
        r = run(["vcs", "clone", wr_base, old_clone])
        check("pre-push clone", r.returncode == 0, text(r.stdout))

        with open(os.path.join(http_clone, "c.txt"), "w", encoding="utf-8") as f:
            f.write("third")
        run(["vcs", "add", "c.txt"], cwd=http_clone)
        run(["vcs", "commit", "-m", "three"], cwd=http_clone)
        commit3 = head_of(http_clone)
        check("http push source commit", bool(commit3), commit3)
        r = run(["vcs", "push", "origin", "master"], cwd=http_clone)
        out = text(r.stdout)
        check("http push unauthorized fails", r.returncode == 1 and
              ("unauthorized" in out or "401" in out), out)
        r = run(["vcs", "push", "origin", "master", "--user", "tester:secret"], cwd=http_clone)
        out = text(r.stdout)
        check("http push", r.returncode == 0 and "vcs_push_transport=ok" in out and "scheme=http" in out, out)
        after = os.path.join(work, "clone-after-http-push")
        r = run(["vcs", "clone", wr_base, after])
        out = text(r.stdout)
        check("http push new clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
        check("http push file visible", read_text(os.path.join(after, "c.txt")) == "third")
        check("http push head visible", head_of(after) == commit3, "%s != %s" % (head_of(after), commit3))

        with open(os.path.join(old_clone, "d.txt"), "w", encoding="utf-8") as f:
            f.write("stale")
        run(["vcs", "add", "d.txt"], cwd=old_clone)
        run(["vcs", "commit", "-m", "stale"], cwd=old_clone)
        r = run(["vcs", "push", "origin", "master", "--user", "tester:secret"], cwd=old_clone)
        out = text(r.stdout)
        check("http push non-fast-forward", r.returncode == 1 and "non-fast-forward" in out, out)

        ro_clone = os.path.join(work, "clone-readonly")
        r = run(["vcs", "clone", "http://127.0.0.1:%d/bundle" % port, ro_clone])
        with open(os.path.join(ro_clone, "e.txt"), "w", encoding="utf-8") as f:
            f.write("readonly")
        run(["vcs", "add", "e.txt"], cwd=ro_clone)
        run(["vcs", "commit", "-m", "readonly"], cwd=ro_clone)
        r = run(["vcs", "push", "origin", "master"], cwd=ro_clone)
        out = text(r.stdout)
        check("http push read-only fails", r.returncode == 1 and "read-only" in out, out)

        with open(os.path.join(ftp_clone, "f.txt"), "w", encoding="utf-8") as f:
            f.write("ftp-push")
        run(["vcs", "add", "f.txt"], cwd=ftp_clone)
        run(["vcs", "commit", "-m", "ftp push"], cwd=ftp_clone)
        ftp_commit = head_of(ftp_clone)
        r = run(["vcs", "push", "origin", "master"], cwd=ftp_clone)
        out = text(r.stdout)
        check("ftp push", r.returncode == 0 and "vcs_push_transport=ok" in out and "scheme=ftp" in out, out)
        ftp_after = os.path.join(work, "clone-after-ftp-push")
        r = run(["vcs", "clone", "ftp://127.0.0.1:%d/bundle-ftp" % ftp_port, ftp_after])
        out = text(r.stdout)
        check("ftp push new clone", r.returncode == 0 and "vcs_clone=ok" in out, out)
        check("ftp push file visible", read_text(os.path.join(ftp_after, "f.txt")) == "ftp-push")
        check("ftp push head visible", head_of(ftp_after) == ftp_commit, "%s != %s" % (head_of(ftp_after), ftp_commit))

        # ---------------- multi-ref network push (--all / --tags) ----------------
        run(["vcs", "branch", "dev"], cwd=http_clone)
        run(["vcs", "tag", "t1"], cwd=http_clone)
        r = run(["vcs", "push", "origin", "--all", "--user", "tester:secret"], cwd=http_clone)
        out = text(r.stdout)
        check("http push all", r.returncode == 0 and "vcs_push=ok" in out and "refs=" in out, out)
        r = run(["vcs", "push", "origin", "--tags", "--user", "tester:secret"], cwd=http_clone)
        out = text(r.stdout)
        check("http push tags", r.returncode == 0 and "vcs_push=ok" in out, out)
        all_clone = os.path.join(work, "clone-after-http-all")
        r = run(["vcs", "clone", wr_base, all_clone])
        check("http push all clone", r.returncode == 0, text(r.stdout))
        r = run(["vcs", "branch"], cwd=all_clone)
        out = text(r.stdout)
        check("http push all branch visible", "dev" in out, out)
        r = run(["vcs", "fetch", "--tags", "origin"], cwd=all_clone)
        out = text(r.stdout)
        check("http push tags fetch", r.returncode == 0 and "vcs_fetch=ok" in out, out)
        r = run(["vcs", "tag"], cwd=all_clone)
        out = text(r.stdout)
        check("http push tags visible", "t1" in out, out)

        r = run(["vcs", "push", "origin", "--all", "--user", "tester:secret"], cwd=old_clone)
        out = text(r.stdout)
        check("http push all partial fail", r.returncode == 1 and "vcs_push=fail" in out and
              "vcs_push_ref=fail" in out, out)

        run(["vcs", "branch", "dev"], cwd=ftp_clone)
        r = run(["vcs", "push", "origin", "--all"], cwd=ftp_clone)
        out = text(r.stdout)
        check("ftp push all", r.returncode == 0 and "vcs_push=ok" in out, out)
        ftp_all = os.path.join(work, "clone-after-ftp-all")
        r = run(["vcs", "clone", "ftp://127.0.0.1:%d/bundle-ftp" % ftp_port, ftp_all])
        check("ftp push all clone", r.returncode == 0, text(r.stdout))
        r = run(["vcs", "branch"], cwd=ftp_all)
        out = text(r.stdout)
        check("ftp push all branch visible", "dev" in out, out)

        # ---------------- option errors ----------------
        r = run(["vcs", "clone", "--bogus", "http://127.0.0.1:1/x", os.path.join(work, "x")])
        out = text(r.stdout)
        check("clone unknown option fails", r.returncode == 1 and "unknown option: --bogus" in out, out)
        r = run(["vcs", "clone", "--user"])
        out = text(r.stdout)
        check("clone missing option value fails", r.returncode == 1 and "missing value" in out, out)
    finally:
        for proc in procs:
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
