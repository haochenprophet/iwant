#!/usr/bin/env python3
"""Writable HTTP fixture for P169 network push tests.

GET serves files under --root, PUT atomically writes them (parent directories are created).
Optional --user/--password require HTTP Basic auth on PUT only. Optional --cert/--key wrap TLS
(same self-signed certificate approach as the net-class servers).
Prints ``port=<n>`` then serves until killed.
"""
import argparse
import base64
import os
import ssl
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class Handler(BaseHTTPRequestHandler):
    server_version = "iwant-transport/1.0"

    def log_message(self, *args):
        pass

    def safe_path(self):
        path = self.path.split("?", 1)[0]
        parts = [p for p in path.replace("\\", "/").split("/") if p not in ("", ".")]
        if any(p == ".." for p in parts):
            raise ValueError("path traversal")
        return os.path.join(self.server.root, *parts) if parts else self.server.root

    def auth_ok(self):
        if not self.server.user:
            return True
        header = self.headers.get("Authorization", "")
        if not header.startswith("Basic "):
            return False
        try:
            decoded = base64.b64decode(header[6:]).decode("utf-8")
        except Exception:
            return False
        return decoded == self.server.user + ":" + self.server.password

    def do_GET(self):
        try:
            full = self.safe_path()
        except ValueError:
            self.send_error(400)
            return
        if not os.path.isfile(full):
            self.send_error(404)
            return
        with open(full, "rb") as f:
            data = f.read()
        self.send_response(200)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_PUT(self):
        if not self.auth_ok():
            self.send_error(401, "unauthorized")
            return
        try:
            full = self.safe_path()
        except ValueError:
            self.send_error(400)
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            self.send_error(400)
            return
        data = self.rfile.read(length)
        os.makedirs(os.path.dirname(full) or self.server.root, exist_ok=True)
        tmp = full + ".tmp"
        with open(tmp, "wb") as f:
            f.write(data)
        os.replace(tmp, full)
        self.send_response(201)
        self.send_header("Content-Length", "0")
        self.end_headers()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", required=True)
    ap.add_argument("--port", type=int, default=0)
    ap.add_argument("--user", default="")
    ap.add_argument("--password", default="")
    ap.add_argument("--cert", default=None)
    ap.add_argument("--key", default=None)
    args = ap.parse_args()
    root = os.path.abspath(args.root)
    os.makedirs(root, exist_ok=True)
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    server.root = root
    server.user = args.user
    server.password = args.password
    if args.cert and args.key:
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(args.cert, args.key)
        server.socket = ctx.wrap_socket(server.socket, server_side=True)
    print("port=%d" % server.server_address[1], flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
