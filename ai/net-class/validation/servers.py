#!/usr/bin/env python3
"""Local protocol servers for the net-class validation suite.

Modes: ftp, smtp, https.  Each prints ``port=<n>`` then serves forever (or
until --once).  This is a test fixture, not a production server.
"""
import argparse
import os
import socket
import ssl
import sys
import threading
import time


def log(msg):
    print(msg, flush=True)


def safe_rel(path):
    path = path.replace("\\", "/").lstrip("/")
    parts = [p for p in path.split("/") if p not in ("", ".")]
    if any(p == ".." for p in parts):
        raise ValueError("path traversal")
    return os.path.join(*parts) if parts else ""


class FtpServer:
    def __init__(self, root, cert=None, key=None, implicit=False):
        self.root = os.path.abspath(root)
        os.makedirs(self.root, exist_ok=True)
        self.cwd = ""
        self.data_listener = None
        self.cert = cert
        self.key = key
        self.implicit = implicit

    def wrap(self, conn):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(self.cert, self.key)
        return ctx.wrap_socket(conn, server_side=True)

    def serve(self, once=False):
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", 0))
        srv.listen(1)
        log("port=%d" % srv.getsockname()[1])
        while True:
            conn, _ = srv.accept()
            try:
                if self.implicit and self.cert:
                    conn = self.wrap(conn)
                self.handle(conn)
            except Exception as exc:
                log("ftp error=%s" % exc)
            finally:
                try:
                    conn.close()
                except Exception:
                    pass
            if once:
                break

    def handle(self, conn):
        conn.settimeout(30)
        conn.sendall(b"220 iwant-test-ftp ready\r\n")
        buf = b""
        while True:
            try:
                chunk = conn.recv(4096)
            except socket.timeout:
                return
            if not chunk:
                return
            buf += chunk
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.rstrip(b"\r").decode("utf-8", "replace")
                if not line:
                    continue
                parts = line.split(" ", 1)
                cmd = parts[0].upper()
                arg = parts[1] if len(parts) > 1 else ""
                if cmd == "AUTH" and arg.upper() == "TLS" and self.cert:
                    conn.sendall(b"234 Proceed with TLS\r\n")
                    conn = self.wrap(conn)
                    buf = b""
                    continue
                if not self.dispatch(conn, cmd, arg):
                    return

    def pasv_socket(self):
        if self.data_listener:
            self.data_listener.close()
        self.data_listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.data_listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.data_listener.bind(("127.0.0.1", 0))
        self.data_listener.listen(1)
        self.data_listener.settimeout(10)
        return self.data_listener.getsockname()[1]

    def transfer(self, conn, payload, code=226, text="Transfer complete"):
        if not self.data_listener:
            conn.sendall(b"425 Use PASV or EPSV first\r\n")
            return
        conn.sendall(b"150 Opening data connection\r\n")
        try:
            data, _ = self.data_listener.accept()
            try:
                data.sendall(payload)
            finally:
                data.close()
        finally:
            self.data_listener.close()
            self.data_listener = None
        conn.sendall(("%d %s\r\n" % (code, text)).encode())

    def local_path(self, arg):
        rel = safe_rel(arg)
        base = self.cwd.replace("/", os.sep)
        return os.path.join(self.root, base, rel)

    def dispatch(self, conn, cmd, arg):
        if cmd == "USER":
            conn.sendall(b"331 Password required\r\n")
        elif cmd == "PASS":
            conn.sendall(b"230 Logged in\r\n")
        elif cmd == "SYST":
            conn.sendall(b"215 UNIX Type: L8\r\n")
        elif cmd == "FEAT":
            conn.sendall(b"211-Features:\r\n EPSV\r\n PASV\r\n SIZE\r\n UTF8\r\n211 End\r\n")
        elif cmd == "OPTS":
            conn.sendall(b"200 OK\r\n")
        elif cmd == "TYPE":
            conn.sendall(b"200 Type set\r\n")
        elif cmd == "PWD":
            conn.sendall(('257 "/%s"\r\n' % self.cwd).encode())
        elif cmd == "CWD":
            rel = safe_rel(arg)
            self.cwd = rel.replace(os.sep, "/")
            conn.sendall(b"250 Directory changed\r\n")
        elif cmd == "CDUP":
            self.cwd = os.path.dirname(self.cwd).replace(os.sep, "/")
            conn.sendall(b"250 Directory changed\r\n")
        elif cmd == "EPSV":
            port = self.pasv_socket()
            conn.sendall(("229 Entering Extended Passive Mode (|||%d|)\r\n" % port).encode())
        elif cmd == "PASV":
            port = self.pasv_socket()
            conn.sendall(("227 Entering Passive Mode (127,0,0,1,%d,%d)\r\n" % (port // 256, port % 256)).encode())
        elif cmd == "LIST" or cmd == "NLST":
            path = self.local_path(arg) if arg else os.path.join(self.root, self.cwd)
            lines = []
            try:
                names = sorted(os.listdir(path))
            except OSError:
                names = []
            for name in names:
                full = os.path.join(path, name)
                if cmd == "NLST":
                    lines.append(name + "\r\n")
                else:
                    try:
                        size = os.path.getsize(full)
                    except OSError:
                        size = 0
                    kind = "d" if os.path.isdir(full) else "-"
                    lines.append("%srw-r--r-- 1 owner group %8d Jan 01 00:00 %s\r\n" % (kind, size, name))
            self.transfer(conn, "".join(lines).encode())
        elif cmd == "RETR":
            try:
                with open(self.local_path(arg), "rb") as f:
                    payload = f.read()
            except OSError:
                conn.sendall(b"550 No such file\r\n")
                return True
            self.transfer(conn, payload)
        elif cmd == "STOR":
            if not self.data_listener:
                conn.sendall(b"425 Use PASV or EPSV first\r\n")
                return True
            conn.sendall(b"150 Opening data connection\r\n")
            data, _ = self.data_listener.accept()
            target = self.local_path(arg)
            os.makedirs(os.path.dirname(target) or self.root, exist_ok=True)
            with open(target, "wb") as f:
                while True:
                    chunk = data.recv(8192)
                    if not chunk:
                        break
                    f.write(chunk)
            data.close()
            self.data_listener.close()
            self.data_listener = None
            conn.sendall(b"226 Transfer complete\r\n")
        elif cmd == "DELE":
            try:
                os.remove(self.local_path(arg))
                conn.sendall(b"250 Deleted\r\n")
            except OSError:
                conn.sendall(b"550 Delete failed\r\n")
        elif cmd == "MKD":
            try:
                os.makedirs(self.local_path(arg), exist_ok=True)
                conn.sendall(b"257 Created\r\n")
            except OSError:
                conn.sendall(b"550 MKD failed\r\n")
        elif cmd == "RMD":
            try:
                os.rmdir(self.local_path(arg))
                conn.sendall(b"250 Removed\r\n")
            except OSError:
                conn.sendall(b"550 RMD failed\r\n")
        elif cmd == "SIZE":
            try:
                conn.sendall(("213 %d\r\n" % os.path.getsize(self.local_path(arg))).encode())
            except OSError:
                conn.sendall(b"550 No such file\r\n")
        elif cmd == "NOOP":
            conn.sendall(b"200 OK\r\n")
        elif cmd == "QUIT":
            conn.sendall(b"221 Bye\r\n")
            return False
        else:
            conn.sendall(b"502 Command not implemented\r\n")
        return True


class SmtpServer:
    def __init__(self, root, cert=None, key=None, implicit=False):
        self.root = os.path.abspath(root)
        os.makedirs(self.root, exist_ok=True)
        self.count = 0
        self.cert = cert
        self.key = key
        self.implicit = implicit

    def wrap(self, conn):
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(self.cert, self.key)
        return ctx.wrap_socket(conn, server_side=True)

    def serve(self, once=False):
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", 0))
        srv.listen(1)
        log("port=%d" % srv.getsockname()[1])
        while True:
            conn, _ = srv.accept()
            try:
                if self.implicit and self.cert:
                    conn = self.wrap(conn)
                self.handle(conn)
            except Exception as exc:
                log("smtp error=%s" % exc)
            finally:
                try:
                    conn.close()
                except Exception:
                    pass
            if once:
                break

    def handle(self, conn):
        conn.settimeout(30)
        conn.sendall(b"220 iwant-test-smtp ready\r\n")
        buf = b""
        data_mode = False
        message = []
        while True:
            try:
                chunk = conn.recv(4096)
            except socket.timeout:
                return
            if not chunk:
                return
            buf += chunk
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = raw.rstrip(b"\r")
                text = line.decode("utf-8", "replace")
                if data_mode:
                    if line == b".":
                        data_mode = False
                        self.count += 1
                        path = os.path.join(self.root, "smtp-%d.eml" % self.count)
                        with open(path, "wb") as f:
                            f.write(b"\r\n".join(message) + b"\r\n")
                        log("message=%s bytes=%d" % (path, os.path.getsize(path)))
                        message = []
                        conn.sendall(b"250 Queued\r\n")
                    else:
                        if line.startswith(b".."):
                            line = line[1:]
                        message.append(line)
                    continue
                parts = text.split(" ", 1)
                cmd = parts[0].upper()
                arg = parts[1] if len(parts) > 1 else ""
                if cmd == "EHLO":
                    caps = "250-iwant-test-smtp\r\n250-SIZE 1000000\r\n250-8BITMIME\r\n"
                    if self.cert:
                        caps += "250-STARTTLS\r\n"
                    caps += "250-AUTH PLAIN LOGIN\r\n250 HELP\r\n"
                    conn.sendall(caps.encode())
                elif cmd == "HELO":
                    conn.sendall(b"250 iwant-test-smtp\r\n")
                elif cmd == "STARTTLS":
                    if not self.cert:
                        conn.sendall(b"502 STARTTLS not available\r\n")
                    else:
                        conn.sendall(b"220 Ready to start TLS\r\n")
                        conn = self.wrap(conn)
                        buf = b""
                        continue
                elif cmd == "AUTH":
                    if arg.upper().startswith("PLAIN"):
                        conn.sendall(b"235 Authentication successful\r\n")
                    elif arg.upper().startswith("LOGIN"):
                        conn.sendall(b"334 VXNlcm5hbWU6\r\n")
                        self.login_step = 1
                    else:
                        conn.sendall(b"504 Unsupported AUTH\r\n")
                elif cmd == "MAIL":
                    conn.sendall(b"250 Sender OK\r\n")
                elif cmd == "RCPT":
                    conn.sendall(b"250 Recipient OK\r\n")
                elif cmd == "DATA":
                    data_mode = True
                    conn.sendall(b"354 End data with <CR><LF>.<CR><LF>\r\n")
                elif cmd == "RSET":
                    message = []
                    conn.sendall(b"250 Reset\r\n")
                elif cmd == "VRFY":
                    conn.sendall(b"250 User exists\r\n")
                elif cmd == "NOOP":
                    conn.sendall(b"250 OK\r\n")
                elif cmd == "QUIT":
                    conn.sendall(b"221 Bye\r\n")
                    return
                else:
                    # AUTH LOGIN continuation lines arrive as bare base64.
                    if getattr(self, "login_step", 0) in (1, 2):
                        if self.login_step == 1:
                            self.login_step = 2
                            conn.sendall(b"334 UGFzc3dvcmQ6\r\n")
                        else:
                            self.login_step = 0
                            conn.sendall(b"235 Authentication successful\r\n")
                    else:
                        conn.sendall(b"500 Command not recognized\r\n")


class HttpsServer:
    def __init__(self, root, cert, key):
        self.root = os.path.abspath(root)
        self.cert = cert
        self.key = key

    def serve(self, once=False):
        import http.server
        os.chdir(self.root)
        httpd = http.server.HTTPServer(("127.0.0.1", 0), http.server.SimpleHTTPRequestHandler)
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(self.cert, self.key)
        httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)
        log("port=%d" % httpd.server_port)
        if once:
            httpd.handle_request()
        else:
            httpd.serve_forever()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["ftp", "smtp", "https"])
    ap.add_argument("--root", default=".")
    ap.add_argument("--cert", default="cert.pem")
    ap.add_argument("--key", default="key.pem")
    ap.add_argument("--implicit-tls", action="store_true")
    ap.add_argument("--once", action="store_true")
    args = ap.parse_args()
    if args.mode == "ftp":
        FtpServer(args.root, args.cert, args.key, args.implicit_tls).serve(args.once)
    elif args.mode == "smtp":
        SmtpServer(args.root, args.cert, args.key, args.implicit_tls).serve(args.once)
    else:
        HttpsServer(args.root, args.cert, args.key).serve(args.once)


if __name__ == "__main__":
    main()
