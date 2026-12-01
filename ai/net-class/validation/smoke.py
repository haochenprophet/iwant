#!/usr/bin/env python3
"""End-to-end smoke tests for the net-class validation build.

Run after `build.ps1`:  python ai/net-class/validation/smoke.py
"""
import os
import re
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
EXE = os.path.join(HERE, "net_class_test.exe")
SERVERS = os.path.join(HERE, "servers.py")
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


def run(args, timeout=30):
    return subprocess.run([EXE] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          timeout=timeout)


def text(data):
    return data.decode("utf-8", "replace")


def wait_marker(path, pattern, timeout=10):
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            with open(path, "r", errors="replace") as f:
                content = f.read()
            m = re.search(pattern, content)
            if m:
                return m
        except OSError:
            pass
        time.sleep(0.05)
    return None


def start_process(args, marker, cwd=None):
    out = tempfile.NamedTemporaryFile(prefix="iwant-net-", suffix=".log", delete=False)
    out.close()
    p = subprocess.Popen(args, cwd=cwd, stdout=open(out.name, "wb"),
                         stderr=subprocess.STDOUT)
    m = wait_marker(out.name, marker)
    if not m:
        p.terminate()
        try:
            p.wait(timeout=3)
        except Exception:
            p.kill()
        raise RuntimeError("server did not start: %s\n%s" % (args, open(out.name, errors="replace").read()))
    return p, m, out.name


def stop_process(p):
    if p and p.poll() is None:
        p.terminate()
        try:
            p.wait(timeout=3)
        except Exception:
            p.kill()


def make_cert():
    d = tempfile.mkdtemp(prefix="iwant-tls-")
    cert = os.path.join(d, "cert.pem")
    key = os.path.join(d, "key.pem")
    conf = os.path.join(d, "openssl.cnf")
    with open(conf, "w", encoding="ascii") as f:
        f.write("[req]\ndistinguished_name=dn\nx509_extensions=v3\nprompt=no\n"
                "[dn]\nCN=localhost\n[v3]\nsubjectAltName=@alt\n"
                "[alt]\nDNS.1=localhost\nIP.1=127.0.0.1\n")
    openssl = shutil.which("openssl")
    if not openssl:
        return d, None, None
    subprocess.run([openssl, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                    "-keyout", key, "-out", cert, "-days", "1", "-config", conf],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return d, (cert if os.path.exists(cert) else None), (key if os.path.exists(key) else None)


def main():
    if not os.path.exists(EXE):
        print("missing build output: " + EXE)
        return 2

    # ---------------- URI ----------------
    r = run(["uri", "parse", "http://user:pass@example.com:8080/a/b?x=1#f"])
    out = text(r.stdout)
    check("uri parse scheme", "scheme=http" in out, out)
    check("uri parse host", "host=example.com" in out, out)
    check("uri parse port", "port=8080" in out, out)
    check("uri parse query", "query=x=1" in out, out)
    check("uri parse fragment", "fragment=f" in out, out)

    r = run(["uri", "normalize", "HTTP://EXAMPLE.COM:80/a/./b/../c/%7euser"])
    check("uri normalize", text(r.stdout).strip() == "uri=http://example.com/a/c/~user",
          text(r.stdout))

    r = run(["uri", "encode", "a b/c", "--component", "query"])
    check("uri encode", text(r.stdout).strip() == "text=a%20b/c", text(r.stdout))
    r = run(["uri", "decode", "a%20b%2Fc"])
    check("uri decode", text(r.stdout).strip() == "a b/c", text(r.stdout))
    r = run(["uri", "query", "http://h/?a=1&b=hello%20world", "b"])
    check("uri query", text(r.stdout).strip() == "hello world", text(r.stdout))
    r = run(["uri", "build", "--scheme", "https", "--host", "example.com",
             "--path", "/a", "--query", "x=1", "--fragment", "f"])
    check("uri build", text(r.stdout).strip() == "uri=https://example.com/a?x=1#f", text(r.stdout))
    r = run(["uri", "valid", "http://exa mple.com/"])
    check("uri invalid", r.returncode == 1, "rc=%d" % r.returncode)

    vectors = [
        ("g:h", "g:h"), ("g", "http://a/b/c/g"), ("./g", "http://a/b/c/g"),
        ("g/", "http://a/b/c/g/"), ("/g", "http://a/g"), ("//g", "http://g"),
        ("?y", "http://a/b/c/d;p?y"), ("g?y", "http://a/b/c/g?y"),
        ("#s", "http://a/b/c/d;p?q#s"), ("g#s", "http://a/b/c/g#s"),
        ("g?y#s", "http://a/b/c/g?y#s"), (";x", "http://a/b/c/;x"),
        ("g;x", "http://a/b/c/g;x"), ("g;x?y#s", "http://a/b/c/g;x?y#s"),
        ("", "http://a/b/c/d;p?q"), (".", "http://a/b/c/"), ("./", "http://a/b/c/"),
        ("..", "http://a/b/"), ("../", "http://a/b/"), ("../g", "http://a/b/g"),
        ("../..", "http://a/"), ("../../", "http://a/"), ("../../g", "http://a/g"),
        ("../../../g", "http://a/g"), ("../../../../g", "http://a/g"),
        ("/./g", "http://a/g"), ("/../g", "http://a/g"), ("g.", "http://a/b/c/g."),
        (".g", "http://a/b/c/.g"), ("g..", "http://a/b/c/g.."),
        ("..g", "http://a/b/c/..g"), ("./../g", "http://a/b/g"),
        ("./g/.", "http://a/b/c/g/"), ("g/./h", "http://a/b/c/g/h"),
        ("g/../h", "http://a/b/c/h"), ("g;x=1/./y", "http://a/b/c/g;x=1/y"),
        ("g;x=1/../y", "http://a/b/c/y"), ("g?y/./x", "http://a/b/c/g?y/./x"),
        ("g?y/../x", "http://a/b/c/g?y/../x"), ("g#s/./x", "http://a/b/c/g#s/./x"),
        ("g#s/../x", "http://a/b/c/g#s/../x"),
    ]
    bad = []
    for ref, expect in vectors:
        r = run(["uri", "resolve", "http://a/b/c/d;p?q", ref])
        got = text(r.stdout).strip()
        if got != "uri=" + expect:
            bad.append("%r -> %r (want %r)" % (ref, got, "uri=" + expect))
    check("uri rfc3986 resolution vectors", not bad, "; ".join(bad[:5]))

    # ---------------- HTTP builtin server + client ----------------
    http_proc = None
    try:
        http_proc, m, _ = start_process([EXE, "http", "serve", "--port", "0"],
                                        r"listening=http://[^:]+:(\d+)/")
        port = m.group(1)
        base = "http://127.0.0.1:" + port
        r = run(["http", "get", base + "/"])
        check("http get root", r.returncode == 0 and b"iwant http server" in r.stdout,
              text(r.stdout) + text(r.stderr))
        r = run(["http", "get", "--include", base + "/"])
        check("http header CRLF", b"\r\r\n" not in r.stdout, repr(r.stdout[:120]))
        r = run(["http", "get", base + "/chunked"])
        check("http chunked", b"alpha" in r.stdout and b"gamma" in r.stdout, text(r.stdout))
        r = run(["http", "post", base + "/echo", "hello world", "--content-type", "text/plain"])
        check("http post echo", r.returncode == 0 and b"hello world" in r.stdout,
              text(r.stdout) + text(r.stderr))
        r = run(["http", "get", base + "/status/404", "--fail"])
        check("http --fail 404", r.returncode == 1, "rc=%d" % r.returncode)
        r = run(["http", "head", base + "/"])
        check("http head", r.returncode == 0 and b"HTTP/1.1 200" in r.stdout, text(r.stdout))
        r = run(["http", "get", base + "/redirect?to=/echo", "--include"])
        check("http redirect follow", r.returncode == 0 and b"HTTP/1.1 200" in r.stdout,
              text(r.stdout) + text(r.stderr))
        outfile = os.path.join(tempfile.gettempdir(), "iwant-http-body.txt")
        if os.path.exists(outfile):
            os.remove(outfile)
        r = run(["http", "get", base + "/", "--output", outfile])
        check("http output file", os.path.exists(outfile) and b"saved=" in r.stdout, text(r.stdout))
    finally:
        stop_process(http_proc)

    # static file server
    static_dir = tempfile.mkdtemp(prefix="iwant-http-static-")
    with open(os.path.join(static_dir, "hello.txt"), "w", encoding="ascii") as f:
        f.write("static hello")
    http_proc = None
    try:
        http_proc, m, _ = start_process([EXE, "http", "serve", static_dir, "--port", "0"],
                                        r"listening=http://[^:]+:(\d+)/")
        base = "http://127.0.0.1:" + m.group(1)
        r = run(["http", "get", base + "/hello.txt"])
        check("http static get", b"static hello" in r.stdout, text(r.stdout))
        r = run(["http", "get", base + "/../hello.txt"])
        check("http static traversal blocked", r.returncode != 0 or b"403" in r.stdout,
              "rc=%d %s" % (r.returncode, text(r.stdout)))
    finally:
        stop_process(http_proc)
        shutil.rmtree(static_dir, ignore_errors=True)

    # ---------------- HTTPS ----------------
    tls_dir, cert, key = make_cert()
    https_ok = cert is not None and key is not None
    if https_ok:
        https_root = os.path.join(tls_dir, "www")
        os.makedirs(https_root, exist_ok=True)
        with open(os.path.join(https_root, "hello.txt"), "w", encoding="ascii") as f:
            f.write("https hello")
        https_proc = None
        try:
            https_proc, m, _ = start_process([sys.executable, SERVERS, "https",
                                              "--root", https_root, "--cert", cert, "--key", key],
                                             r"port=(\d+)")
            base = "https://127.0.0.1:" + m.group(1)
            r = run(["http", "get", base + "/hello.txt", "--insecure"])
            check("https insecure get", b"https hello" in r.stdout, text(r.stdout) + text(r.stderr))
            r = run(["http", "get", base + "/hello.txt"])
            check("https verify rejects self-signed", r.returncode == 1, "rc=%d" % r.returncode)
        finally:
            stop_process(https_proc)
    else:
        check("https certificate fixture", False, "openssl not available")

    # ---------------- FTP ----------------
    ftp_dir = tempfile.mkdtemp(prefix="iwant-ftp-")
    with open(os.path.join(ftp_dir, "hello.txt"), "w", encoding="ascii") as f:
        f.write("ftp hello")
    ftp_proc = None
    try:
        ftp_args = [sys.executable, SERVERS, "ftp", "--root", ftp_dir]
        if cert and key:
            ftp_args += ["--cert", cert, "--key", key]
        ftp_proc, m, _ = start_process(ftp_args, r"port=(\d+)")
        base = "ftp://127.0.0.1:" + m.group(1)
        r = run(["ftp", "list", base + "/"])
        check("ftp list", r.returncode == 0 and b"hello.txt" in r.stdout, text(r.stdout))
        if cert and key:
            r = run(["ftp", "list", base + "/", "--tls", "--insecure"])
            check("ftp explicit TLS list", r.returncode == 0 and b"hello.txt" in r.stdout,
                  text(r.stdout) + text(r.stderr))
        local = os.path.join(ftp_dir, "got.txt")
        r = run(["ftp", "get", base + "/hello.txt", local])
        check("ftp get", r.returncode == 0 and os.path.exists(local) and
              open(local, encoding="ascii").read() == "ftp hello", text(r.stdout) + text(r.stderr))
        up = os.path.join(ftp_dir, "up.txt")
        with open(up, "w", encoding="ascii") as f:
            f.write("uploaded")
        r = run(["ftp", "put", base + "/up.txt", up])
        check("ftp put", r.returncode == 0 and os.path.exists(os.path.join(ftp_dir, "up.txt")),
              text(r.stdout) + text(r.stderr))
        r = run(["ftp", "pwd", base + "/"])
        check("ftp pwd", r.returncode == 0 and "pwd=/" in text(r.stdout), text(r.stdout))
        r = run(["ftp", "mkdir", base + "/newdir"])
        check("ftp mkdir", r.returncode == 0 and os.path.isdir(os.path.join(ftp_dir, "newdir")),
              text(r.stdout) + text(r.stderr))
    finally:
        stop_process(ftp_proc)
        shutil.rmtree(ftp_dir, ignore_errors=True)

    # ---------------- SMTP ----------------
    smtp_dir = tempfile.mkdtemp(prefix="iwant-smtp-")
    smtp_proc = None
    try:
        smtp_args = [sys.executable, SERVERS, "smtp", "--root", smtp_dir]
        if cert and key:
            smtp_args += ["--cert", cert, "--key", key]
        smtp_proc, m, _ = start_process(smtp_args, r"port=(\d+)")
        base = "smtp://127.0.0.1:" + m.group(1)
        r = run(["smtp", "send", base, "--from", "a@example.com", "--to", "b@example.com,c@example.com",
                 "--subject", "hello", "--body", "line1\n.dot\nline3"])
        check("smtp send", r.returncode == 0 and b"smtp=OK" in r.stdout, text(r.stdout) + text(r.stderr))
        emls = sorted([n for n in os.listdir(smtp_dir) if n.startswith("smtp-")])
        data = open(os.path.join(smtp_dir, emls[0]), "rb").read() if emls else b""
        check("smtp dot-stuffing", b"\r\n.dot\r\n" in data, repr(data[:200]))
        r = run(["smtp", "send", base, "--from", "a@example.com", "--to", "b@example.com",
                 "--body", "auth", "--user", "u", "--pass", "p"])
        check("smtp auth plain", r.returncode == 0, text(r.stdout) + text(r.stderr))
        if cert and key:
            r = run(["smtp", "send", base, "--from", "a@example.com", "--to", "b@example.com",
                     "--body", "starttls", "--starttls", "--insecure"])
            check("smtp starttls", r.returncode == 0, text(r.stdout) + text(r.stderr))
        r = run(["smtp", "verify", base, "b@example.com"])
        check("smtp verify", r.returncode == 0 and b"verify=OK" in r.stdout, text(r.stdout))
    finally:
        stop_process(smtp_proc)
        shutil.rmtree(smtp_dir, ignore_errors=True)

    if cert and key:
        smtps_dir = tempfile.mkdtemp(prefix="iwant-smtps-")
        smtps_proc = None
        try:
            smtps_proc, m, _ = start_process([sys.executable, SERVERS, "smtp",
                                              "--root", smtps_dir, "--cert", cert, "--key", key,
                                              "--implicit-tls"], r"port=(\d+)")
            base = "smtps://127.0.0.1:" + m.group(1)
            r = run(["smtp", "send", base, "--from", "a@example.com", "--to", "b@example.com",
                     "--body", "smtps", "--insecure"])
            check("smtps implicit TLS", r.returncode == 0, text(r.stdout) + text(r.stderr))
        finally:
            stop_process(smtps_proc)
            shutil.rmtree(smtps_dir, ignore_errors=True)
    shutil.rmtree(tls_dir, ignore_errors=True)

    print("\nSMOKE pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
