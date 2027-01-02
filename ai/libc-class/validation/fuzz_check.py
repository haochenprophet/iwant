#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Deterministic CLI fuzz: random scripts, arithmetic checks, scanner/checker
inputs, policy denials and malformed input must never crash the libc CLI."""
import argparse
import json
import random
import subprocess
import sys

PASS = 0
FAIL = 0
RNG = random.Random(20270101)


def check(name, ok, detail=""):
    global PASS, FAIL
    if ok:
        PASS += 1
    else:
        FAIL += 1
        if FAIL <= 10:
            print("FAIL  %s  [%s]" % (name, detail))


def run(exe, args, timeout=10):
    try:
        r = subprocess.run([exe] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout)
        return r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired:
        return -99, "", "timeout"


def rand_expr(depth=0):
    if depth > 2 or RNG.random() < 0.4:
        return str(RNG.randint(-50, 50))
    op = RNG.choice(["+", "-", "*", "%"])
    a = rand_expr(depth + 1)
    b = rand_expr(depth + 1)
    if op == "%":
        b = str(RNG.randint(1, 20))
    return "(%s %s %s)" % (a, op, b)


def _c_tokens(expr):
    toks = []
    i = 0
    while i < len(expr):
        c = expr[i]
        if c.isspace():
            i += 1
        elif c in "+-*%()":
            toks.append(c)
            i += 1
        elif c.isdigit():
            j = i
            while j < len(expr) and expr[j].isdigit():
                j += 1
            toks.append(int(expr[i:j]))
            i = j
        else:
            raise ValueError("bad expr token")
    return toks


def eval_expr(expr):
    """Evaluate generated expression with C truncating % semantics."""
    toks = _c_tokens(expr)
    pos = [0]

    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else None

    def atom():
        t = peek()
        if t in ("-", "+"):
            pos[0] += 1
            v = atom()
            return -v if t == "-" else v
        if t == "(":
            pos[0] += 1
            v = add()
            if peek() != ")":
                raise ValueError("missing )")
            pos[0] += 1
            return v
        if isinstance(t, int):
            pos[0] += 1
            return t
        raise ValueError("bad atom")

    def mul():
        v = atom()
        while peek() in ("*", "%"):
            op = peek()
            pos[0] += 1
            r = atom()
            if op == "*":
                v = v * r
            else:
                q = int(v / r) if r != 0 else 0
                v = v - q * r
        return v

    def add():
        v = mul()
        while peek() in ("+", "-"):
            op = peek()
            pos[0] += 1
            r = mul()
            v = v + r if op == "+" else v - r
        return v

    out = add()
    if pos[0] != len(toks):
        raise ValueError("trailing tokens")
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--rounds", type=int, default=50)
    a = ap.parse_args()
    exe = a.exe

    # 1. arithmetic/program differential
    for i in range(a.rounds):
        exprs = []
        vars_ = {}
        lines = []
        for k in range(RNG.randint(1, 4)):
            name = "v%d" % k
            e = rand_expr()
            exprs.append(e)
            vars_[name] = eval_expr(e)
            lines.append("let %s = %s;" % (name, e))
        last = sorted(vars_.keys())[-1]
        lines.append("print %s;" % last)
        script = "\n".join(lines)
        rc, out, err = run(exe, ["exec", "--json", "--script", script])
        try:
            j = json.loads(out)
        except Exception:
            j = {}
        check("fuzz arith rc", rc == 0 and j.get("status") == 0 and str(vars_[last]) + "\n" == j.get("output"),
              "script=%s rc=%s out=%s err=%s" % (script.replace("\n", " "), rc, out[:80], err[:80]))

    # 2. random scanner/checker inputs (arbitrary ASCII) must return valid JSON
    alphabet = list("abcXYZ_0123()\"'/*;,%.-+ \n\tabs printf strlen fread")
    atoms = ["abs", "printf", "strlen", "fread", "fwrite", "gets", "sqrt", "time", "fabs", "xabs",
             "(", ")", "\"", "'", "/*", "*/", "//", ";", ",", " ", "\n", "42", "fopen", "remove"]
    for i in range(a.rounds):
        text = "".join(RNG.choice(atoms) for _ in range(RNG.randint(1, 20)))
        rc, out, err = run(exe, ["scan", "--text", text, "--json"])
        try:
            j = json.loads(out)
        except Exception:
            j = None
        check("fuzz scan json", rc == 0 and isinstance(j, dict) and j.get("count") == len(j.get("matches", [])),
              "text=%r rc=%s err=%s" % (text, rc, err[:80]))
        rc, out, err = run(exe, ["check", "--text", text, "--json"])
        try:
            j = json.loads(out)
        except Exception:
            j = None
        check("fuzz check json", rc in (0, 1) and isinstance(j, dict) and j.get("calls") == j.get("callable", 0) + j.get("unbound", 0),
              "text=%r rc=%s out=%s err=%s" % (text, rc, out[:80], err[:80]))

    # 3. malformed scripts: no crash, error reported, exit 1
    bad = ["let", "let x =", "print", "print (", "1 + * 2", "\"unterminated", "/* unclosed", "@@@",
           "let 1 = 2;", "print unknown_fn(1);", "print bytes(-1);", "let a = 1; print a / 0;"]
    for s in bad:
        rc, out, err = run(exe, ["exec", "--script", s])
        check("fuzz malformed", rc == 1 and (len(err) > 0 or "line" in out), "script=%r rc=%s err=%s" % (s, rc, err[:80]))

    # 4. policy denials must stay closed under random call spellings
    dangerous = ['fopen("/tmp/x", "rb")', 'fopen("/tmp/x", "wb")', 'remove("/tmp/x")', 'rename("/tmp/a", "/tmp/b")',
                 'getenv("PATH")', 'tmpfile()', 'system("true")', 'gets("x")']
    for call in dangerous:
        script = "let r = %s; print r;" % call
        rc, out, err = run(exe, ["exec", "--script", script])
        check("fuzz policy deny", rc == 1 and ("denies" in err or "denied" in err or "unknown" in err),
              "call=%s rc=%s err=%s" % (call, rc, err[:100]))

    # 5. allow flags must open only the requested capability
    rc, out, err = run(exe, ["exec", "--allow-env", "--script", 'print len(getenv("PATH")) > 0;'])
    check("fuzz allow env", rc == 0 and out.strip() == "true", "rc=%s out=%r err=%s" % (rc, out, err[:80]))
    rc, out, err = run(exe, ["exec", "--script", 'print len(getenv("PATH")) > 0;'])
    check("fuzz env default denied", rc == 1, "rc=%s out=%r" % (rc, out))

    # 6. random expressions as CLI --int typed args / resolve calls
    for i in range(a.rounds):
        v = RNG.randint(-10**6, 10**6)
        rc, out, err = run(exe, ["call", "abs", "--int", str(v)])
        check("fuzz call abs", rc == 0 and out.strip() == str(abs(v)), "v=%s rc=%s out=%r" % (v, rc, out))
        rc, out, err = run(exe, ["resolve", "abs", "--int", str(v)])
        check("fuzz resolve abs", rc == 0 and "abs" in out, "v=%s rc=%s err=%s" % (v, rc, err[:80]))

    # 7. R11: direct function-name dispatch and dynamic libc_call stay safe
    for v in (0, 7, -13, 123456):
        rc, out, err = run(exe, ["libc_add", "--int", str(v), "--int", str(-v)])
        check("fuzz direct libc_add", rc == 0 and out.strip() == "0", "v=%s rc=%s out=%r err=%s" % (v, rc, out, err[:80]))
        rc, out, err = run(exe, ["libc_call", "--str", "libc_add", "--int", str(v), "--int", str(v)])
        check("fuzz dynamic libc_call", rc == 0 and out.strip() == str(2 * v), "v=%s rc=%s out=%r" % (v, rc, out))
        rc, out, err = run(exe, ["exec", "--script", 'print libc_call("libc_add", %d, %d);' % (v, -v)])
        check("fuzz script dynamic", rc == 0 and out == "0\n", "v=%s rc=%s out=%r" % (v, rc, out))
    rc, out, err = run(exe, ["exec", "--script", 'libc_call("remove", "/tmp/iwant_fuzz_r11_never");'])
    check("fuzz dynamic danger", rc == 1 and "errno=1" in err and "libc_call" in err, "rc=%s err=%s" % (rc, err[:100]))
    rc, out, err = run(exe, ["no_such_runtime_function"])
    check("fuzz unknown direct", rc == 2 and "unknown libc command" in err, "rc=%s err=%s" % (rc, err[:100]))
    rc, out, err = run(exe, ["functions", "--json"])
    try:
        j = json.loads(out)
    except Exception:
        j = {}
    check("fuzz functions json", rc == 0 and j.get("count", 0) >= 6 and
          any(f.get("alias") == "libc_call" for f in j.get("functions", [])), out[:100])

    print("LIBC_FUZZ_CLI pass=%d fail=%d" % (PASS, FAIL))
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
