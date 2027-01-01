#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the production transport via synthetic TLS servers on loopback."""
from contextlib import ExitStack
from http.server import BaseHTTPRequestHandler, HTTPServer
import os
from pathlib import Path
import ssl
import subprocess
import tempfile
import threading

HERE = Path(__file__).resolve().parent
NET = HERE.parents[1] / "direct" / "net"
DATA = bytes(i % 251 for i in range(131073))


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def handle(self):
        try:
            super().handle()
        except (BrokenPipeError, ConnectionResetError, ssl.SSLEOFError):
            pass  # Deliberate rejection before GET, before body, or during a write.

    def do_GET(self):
        name = self.path.partition("?")[0].strip("/")
        if name in ("redirect", "loop", "drop"):
            self.send_response(302)
            locations = {"redirect": "/ok", "loop": "/loop", "drop": "http://127.0.0.1/"}
            self.send_header("Location", locations[name])
            body = b"redirect body must not reach the writer"
        else:
            status = {"missing": 404, "no-content": 204, "unexpected-range": 206}.get(name, 200)
            self.send_response(status)
            body = b"" if name in ("empty", "no-content") else DATA
        if name == "webpage":
            self.send_header("Content-Type", "Text/HTML; charset=UTF-8")
        if name == "chunked":
            self.send_header("Transfer-Encoding", "chunked")
            chunks = (body[:1], body[1:16384], body[16384:])
            body = b"".join(b"%x\r\n" % len(c) + c + b"\r\n" for c in chunks) + b"0\r\n\r\n"
        else:
            self.send_header("Content-Length", str(len(body) + (name == "partial")))
        self.end_headers()
        self.wfile.write(body)


def serve(stack, directory, name, address, trusted):
    # Each certificate is valid for one day and lives only in the temp folder.
    key, cert = directory / (name + ".key"), directory / (name + ".pem")
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                    "-keyout", key, "-out", cert, "-days", "1", "-subj", "/CN=" + name,
                    "-addext", "subjectAltName=IP:" + address], check=True, stderr=subprocess.PIPE)
    if trusted:
        with (directory / "romfs" / "cacert.pem").open("ab") as bundle:
            bundle.write(cert.read_bytes())
    server = stack.enter_context(HTTPServer(("127.0.0.1", 0), Handler))
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert, key)
    server.socket = ctx.wrap_socket(server.socket, server_side=True)
    thread = threading.Thread(target=server.serve_forever, args=(0.05,), daemon=True)
    thread.start()
    stack.callback(thread.join, 2)
    stack.callback(server.shutdown)
    return str(server.server_port)


def main():
    with tempfile.TemporaryDirectory() as temp, ExitStack() as stack:
        work = Path(temp)
        (work / "romfs").mkdir()
        client = work / "client"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra",
                        "-Werror", "-I", NET, HERE / "client.cc", NET / "net.cc",
                        "-lcurl", "-o", client], check=True, cwd=work)
        good = serve(stack, work, "good", "127.0.0.1", True)
        untrusted = serve(stack, work, "unknown", "127.0.0.1", False)
        mismatch = serve(stack, work, "wrong", "127.0.0.2", True)
        # A proxy environment must not route local test requests elsewhere.
        env = dict(os.environ, HTTPS_PROXY="http://127.0.0.1:1", https_proxy="http://127.0.0.1:1",
                   NO_PROXY="", no_proxy="")
        subprocess.run([client, good, untrusted, mismatch], cwd=work, env=env, check=True, timeout=30)


if __name__ == "__main__":
    main()
