#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Smoke tests for the libc CLI (libc_action table + Clibc::deal_cmd)."""
import argparse
import json
import os
import subprocess
import sys
import tempfile

PASS = 0
FAIL = 0


def check(name, ok, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
    else:
        FAIL += 1
        print("FAIL  %s  [%s]" % (name, detail))


def run(exe, args):
    r = subprocess.run([exe] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    return r.returncode, r.stdout, r.stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    a = ap.parse_args()
    exe = a.exe

    rc, out, err = run(exe, ["help"])
    check("help rc", rc == 0, str(rc))
    check("help text", "list" in out and "exec" in out and "scan" in out and "call" in out, out[:80])

    rc, out, err = run(exe, ["list", "cstdio", "--callable", "--json"])
    check("list json rc", rc == 0, str(rc) + err)
    try:
        arr = json.loads(out)
    except Exception as e:
        arr = None
        check("list json parse", False, str(e))
    if isinstance(arr, list):
        check("list cstdio callable", len(arr) > 10 and all(x.get("callable") for x in arr) and
              any(x.get("alias") == "printf" for x in arr), str(len(arr)))

    rc, out, err = run(exe, ["list", "math", "--callable"])
    check("list text", rc == 0 and "printf" not in out and "sqrt" in out)

    rc, out, err = run(exe, ["describe", "abs", "--json"])
    try:
        d = json.loads(out)
    except Exception:
        d = {}
    check("describe abs json", rc == 0 and d.get("alias") == "abs" and len(d.get("signatures", [])) >= 2, out[:80])
    rc, out, err = run(exe, ["describe", "no_such_alias"])
    check("describe unknown", rc == 1 and "unknown alias" in err, stderr_s(err))

    rc, out, err = run(exe, ["resolve", "strlen", "--str", "hi"])
    check("resolve strlen", rc == 0 and "strlen" in out and "callable=true" in out, out + err)
    rc, out, err = run(exe, ["resolve", "abs", "--int", "-7"])
    check("resolve abs int", rc == 0 and "abs" in out, out + err)
    rc, out, err = run(exe, ["resolve", "abs", "--str", "x"])
    check("resolve abs mismatch", rc == 1 and "no matching overload" in err, out + err)

    rc, out, err = run(exe, ["call", "abs", "--int", "-7"])
    check("call abs", rc == 0 and out.strip() == "7", out + err)
    rc, out, err = run(exe, ["call", "strlen", "--str", "hello"])
    check("call strlen", rc == 0 and out.strip() == "5", out + err)
    rc, out, err = run(exe, ["call", "format", "--str", "%05d", "--int", "7"])
    check("call format", rc == 0 and out.strip() == '"00007"', out + err)
    rc, out, err = run(exe, ["call", "printf", "--str", "%s=%d", "--str", "x", "--int", "7"])
    check("call printf", rc == 0 and "x=7" in out and out.rstrip().endswith("3"), out + err)
    rc, out, err = run(exe, ["call", "sprintf", "--str", "%d", "--int", "5"])
    check("call sprintf adapted", rc == 0 and out.strip() == '"5"', out + err)
    rc, out, err = run(exe, ["call", "no_such_fn"])
    check("call unknown", rc == 1 and "call failed" in err, err)
    rc, out, err = run(exe, ["call", "strlen"])
    check("call arity fail", rc == 1 and "call failed" in err, err)
    rc, out, err = run(exe, ["call", "strlen", "hello"])
    check("call bad typed arg", rc == 2 and "typed argument" in err, err)
    rc, out, err = run(exe, ["call", "abs", "--int", "-7", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("call json", rc == 0 and j.get("status") == 0 and j.get("value", {}).get("value") == 7, out[:100])

    rc, out, err = run(exe, ["scan", "--text", 'printf("%d", strlen("hi"));', "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    m = j.get("matches", [])
    check("scan code json", rc == 0 and j.get("count") == 2 and [x["alias"] for x in m] == ["printf", "strlen"] and
          all(x["call"] for x in m), out[:120])
    rc, out, err = run(exe, ["scan", "--text", "int x = abs(-1);", "--mode", "code"])
    check("scan code text", rc == 0 and "abs call" in out, out + err)
    rc, out, err = run(exe, ["scan", "--text", '"call abs and strlen"', "--mode", "strings", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("scan strings", rc == 0 and j.get("count") == 2 and [x["alias"] for x in j.get("matches", [])] == ["abs", "strlen"], out[:120])
    rc, out, err = run(exe, ["scan", "--text", "abs(); xabs; abs", "--calls"])
    check("scan calls", rc == 0 and out.count("abs call") == 1, out + err)
    rc, out, err = run(exe, ["scan", "--text", "gets buf; abs", "--no-descriptors"])
    check("scan no descriptors", rc == 0 and "gets" not in out and "abs" in out, out + err)
    rc, out, err = run(exe, ["scan", "--mode", "bad"])
    check("scan bad mode", rc == 2, str(rc) + err)

    rc, out, err = run(exe, ["check", "--text", 'printf("%d", strlen("hi")); gets(buf);'])
    check("check text", rc == 0 and "calls=3 callable=2 unbound=1" in out and "UNBOUND" in out, out + err)
    rc, out, err = run(exe, ["check", "--text", 'printf("%d", strlen("hi")); gets(buf);', "--strict"])
    check("check strict fail", rc == 1, str(rc) + out)
    rc, out, err = run(exe, ["check", "--text", 'printf("x");', "--strict", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("check json", rc == 0 and j.get("calls") == 1 and j.get("unbound") == 0, out[:100])

    rc, out, err = run(exe, ["exec", "--script", "let x = abs(-7); print x;"])
    check("exec let/print", rc == 0 and out == "7\n", out + err)
    rc, out, err = run(exe, ["exec", "--script", 'printf("%d", 5);'])
    check("exec printf capture", rc == 0 and out == "5", out + err)
    rc, out, err = run(exe, ["exec", "--json", "--script", "let x = 2 + 3; print x;"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("exec json", rc == 0 and j.get("status") == 0 and j.get("output") == "5\n" and
          j.get("variables", {}).get("x", {}).get("value") == 5, out[:140])
    rc, out, err = run(exe, ["exec", "--script", 'let f = fopen("/tmp/iwant_cli_x", "rb");'])
    check("exec policy default", rc == 1 and "policy denies" in err and "fs-read" in err, out + err)
    rc, out, err = run(exe, ["exec", "--allow-fs-read", "--script", 'let f = fopen("/nonexistent-iwant-cli", "rb"); print type(f);'])
    check("exec allow fs-read", rc == 0 and out == "handle\n", out + err)
    rc, out, err = run(exe, ["exec", "--allow-fs-read", "--script", 'let f = fopen("/tmp/iwant_cli_deny.txt", "wb");'])
    check("exec write denied", rc == 1 and "write mode" in err, out + err)
    rc, out, err = run(exe, ["exec", "--allow-fs-write", "--script", 'remove("/tmp/iwant_cli_missing");'])
    check("exec allow fs-write", rc == 0, out + err)
    rc, out, err = run(exe, ["exec", "--trace", "--json", "--script", "print abs(-3);"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("exec trace", rc == 0 and any("abs" in t for t in j.get("trace", [])), out[:120])
    rc, out, err = run(exe, ["exec", "--script", "let a = 1;\nprint b;"])
    check("exec error position", rc == 1 and "2:7" in err and "undefined variable" in err, out + err)

    with tempfile.NamedTemporaryFile("w", suffix=".libc", delete=False) as f:
        f.write('let s = "hello"; print strlen(s);\n')
        path = f.name
    try:
        rc, out, err = run(exe, ["exec", "--file", path])
        check("exec file", rc == 0 and out == "5\n", out + err)
        rc, out, err = run(exe, ["scan", "--file", path, "--json"])
        check("scan file", rc == 0 and json.loads(out).get("count", 0) >= 1)
        rc, out, err = run(exe, ["check", "--file", path])
        check("check file", rc == 0 and "calls=1 callable=1 unbound=0" in out, out + err)
    finally:
        os.unlink(path)

    # R11: runtime functions, direct function-name dispatch, dynamic call
    rc, out, err = run(exe, ["functions", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    names = [f.get("alias") for f in j.get("functions", [])]
    check("functions json", rc == 0 and j.get("count", 0) >= 6 and "libc_add" in names and
          "libc_call" in names and "libc_version" in names and
          all(f.get("kind") == "runtime" for f in j.get("functions", [])), out[:160])
    rc, out, err = run(exe, ["functions"])
    check("functions text", rc == 0 and "fn libc_add" in out and "fn libc_call" in out, out[:160])
    rc, out, err = run(exe, ["libc_add", "--int", "2", "--int", "3"])
    check("direct function name", rc == 0 and out.strip() == "5", out + err)
    rc, out, err = run(exe, ["abs", "--int", "-7"])
    check("direct libc name", rc == 0 and out.strip() == "7", out + err)
    rc, out, err = run(exe, ["strlen", "--str", "hello"])
    check("direct libc strlen", rc == 0 and out.strip() == "5", out + err)
    rc, out, err = run(exe, ["libc_echo", "--str", "hi"])
    check("direct echo", rc == 0 and out.strip() == '"hi"', out + err)
    rc, out, err = run(exe, ["libc_call", "--str", "libc_add", "--int", "2", "--int", "3"])
    check("direct dynamic call", rc == 0 and out.strip() == "5", out + err)
    rc, out, err = run(exe, ["libc_call", "--str", "strlen", "--str", "hello"])
    check("direct dynamic libc", rc == 0 and out.strip() == "5", out + err)
    rc, out, err = run(exe, ["libc_call", "--str", "fopen", "--str", "/tmp/x", "--str", "rb", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("dynamic call dangerous denied", rc == 1 and j.get("err") == 1, out[:120] + err)
    rc, out, err = run(exe, ["describe", "libc_add", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("describe runtime", rc == 0 and j.get("alias") == "libc_add" and
          any(x.get("callable") for x in j.get("signatures", [])), out[:120])
    rc, out, err = run(exe, ["resolve", "libc_add", "--int", "1", "--int", "2"])
    check("resolve runtime", rc == 0 and "libc_add" in out, out + err)
    rc, out, err = run(exe, ["list", "runtime", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = []
    check("list runtime", rc == 0 and isinstance(j, list) and any(x.get("alias") == "libc_add" for x in j),
          out[:120])
    rc, out, err = run(exe, ["exec", "--script", "print libc_add(2, 3);"])
    check("script runtime call", rc == 0 and out == "5\n", out + err)
    rc, out, err = run(exe, ["exec", "--script", 'print libc_call("strlen", "hello");'])
    check("script dynamic call", rc == 0 and out == "5\n", out + err)
    rc, out, err = run(exe, ["exec", "--script", 'print libc_upper("abc");'])
    check("script upper", rc == 0 and out == "ABC\n", out + err)
    rc, out, err = run(exe, ["exec", "--script", 'libc_call("fopen", "/tmp/x", "rb");'])
    check("script dynamic denied", rc == 1 and "errno=1" in err and "libc_call" in err, out + err)

    rc, out, err = run(exe, ["policy"])
    check("policy text", rc == 0 and "allow=pure" in out and "deny  fs-read" in out, out[:100])
    rc, out, err = run(exe, ["policy", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("policy json", rc == 0 and j.get("flags", {}).get("pure") is True and
          j.get("flags", {}).get("fs-read") is False and j.get("flags", {}).get("env") is False, out[:120])

    rc, out, err = run(exe, ["nope"])
    check("unknown command", rc == 2 and "unknown libc command" in err, str(rc) + err)
    rc, out, err = run(exe, ["exec"])
    check("exec usage", rc == 2, str(rc) + err)
    rc, out, err = run(exe, ["scan"])
    check("scan usage", rc == 2, str(rc) + err)

    print("LIBC_CLI pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


def stderr_s(s):
    return s[:120]


if __name__ == "__main__":
    sys.exit(main())
