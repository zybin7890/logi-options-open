import base64
import json
import os
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class Dav(BaseHTTPRequestHandler):
    path_to_file = "/dav/My%20Mouse.bin?version=1"
    sync_path = "/dav/settings.logi"
    auth = "Basic " + base64.b64encode(b"sample-user:sample-password").decode("ascii")

    def log_message(self, *args):
        pass

    def respond(self, status, data=b"", **headers):
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name, value)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if data:
            self.wfile.write(data)

    def accept_request(self):
        if self.path == "/sink":
            self.server.forwarded += 1
            self.respond(200, b"redirect was followed")
            return False
        if self.headers.get("Authorization") != self.auth:
            self.server.challenges += 1
            self.respond(401, **{"WWW-Authenticate": 'Basic realm="fixture"'})
            return False
        if self.path == "/redirect":
            self.respond(307, Location="/sink")
            return False
        return True

    def do_GET(self):
        if not self.accept_request():
            return
        if self.path in (self.path_to_file, self.sync_path):
            entry = self.server.files.get(self.path)
            if entry is None:
                self.respond(404)
            else:
                self.respond(200, entry[0], ETag=entry[1])
        elif self.path in ("/weak", "/missing-etag", "/multiple-tags"):
            tags = {"/weak": {"ETag": 'W/"v1"'}, "/multiple-tags": {"ETag": '"v1", "v2"'}}
            self.respond(200, b"package", **tags.get(self.path, {}))
        elif self.path == "/large-stream":
            self.send_response(200)
            self.end_headers()
            try:
                self.wfile.write(b"z" * (4 * 1024 * 1024 + 1))
            except OSError:
                pass
        else:
            self.respond(400)

    def do_PUT(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if not self.accept_request():
            return
        if self.path not in (self.path_to_file, self.sync_path):
            self.server.unexpected_put += 1
            self.respond(400)
            return
        match = self.headers.get("If-Match")
        absent = self.headers.get("If-None-Match")
        if self.path == self.path_to_file:
            self.server.conditions.append((match, absent))
        entry = self.server.files.get(self.path)
        if self.headers.get("Content-Type") != "application/octet-stream":
            self.respond(415)
        elif absent == "*" and match is None and entry is None:
            self.server.files[self.path] = (body, '"v1"')
            self.respond(201)
        elif match is not None and entry is not None and match == entry[1] and absent is None:
            self.server.gen += 1
            self.server.files[self.path] = (body, f'"v{self.server.gen}"')
            self.respond(204)
        else:
            self.respond(412)


def main():
    if len(sys.argv) < 2:
        raise SystemExit("Usage: webdav_loopback_linux.py <cloud-sync-test-exe> [logi-cli]")
    test_exe = sys.argv[1]
    cli_exe = sys.argv[2] if len(sys.argv) >= 3 else None

    with ThreadingHTTPServer(("127.0.0.1", 0), Dav) as server:
        server.files = {}
        server.gen = 1
        server.conditions = []
        server.forwarded = server.unexpected_put = server.challenges = 0
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            subprocess.run([test_exe, "--webdav", str(server.server_port)], timeout=25, check=True)
            expected = [(None, "*"), (None, "*"), ('"v1"', None), ('"v1"', None)]
            if (server.conditions != expected or server.forwarded or server.unexpected_put
                    or not server.challenges
                    or server.files[Dav.path_to_file][0] != bytes([1, 97, 0, 2, 3])):
                raise RuntimeError("WebDAV request sequence or final server state was incorrect")

            # Also verify logi-cli cloud-sync end-to-end against 127.0.0.1 WebDAV!
            if cli_exe:
                with tempfile.TemporaryDirectory(prefix="logi-cli-dav-") as td:
                    env = os.environ.copy()
                    env["XDG_CONFIG_HOME"] = td
                    env["LOGI_SYNC_SECRETS_PATH"] = os.path.join(td, ".sync-secrets")
                    cfg = os.path.join(td, "mappings.ini")
                    with open(cfg, "w", encoding="utf-8") as f:
                        f.write("[global]\n0053=MouseBack\n")
                    url = f"http://127.0.0.1:{server.server_port}/dav/settings.logi"
                    subprocess.run([
                        cli_exe, "cloud-sync", "configure",
                        "--config", cfg,
                        "--provider", "webdav",
                        "--url", url,
                        "--user", "sample-user",
                        "--password-stdin",
                    ], input="sample-password\n", text=True, env=env, check=True)
                    out = subprocess.check_output([
                        cli_exe, "cloud-sync", "sync", "--config", cfg
                    ], text=True, env=env)
                    res = json.loads(out)
                    if res["status"] != "conflict" or res["applied"]:
                        raise RuntimeError(f"Expected initial CLI cloud-sync conflict, got {res}")
                    out = subprocess.check_output([
                        cli_exe, "cloud-sync", "sync", "--config", cfg, "--mode", "prefer_remote"
                    ], text=True, env=env)
                    res = json.loads(out)
                    if res["status"] != "downloaded" or not res["applied"]:
                        raise RuntimeError(f"Expected CLI cloud-sync download with prefer_remote, got {res}")
                    out = subprocess.check_output([
                        cli_exe, "cloud-sync", "sync", "--config", cfg
                    ], text=True, env=env)
                    res = json.loads(out)
                    if res["status"] != "unchanged":
                        raise RuntimeError(f"Expected post-download CLI cloud-sync unchanged, got {res}")
        finally:
            server.shutdown()
            thread.join()
    print("PASS: WebDAV loopback + logi-cli cloud-sync end-to-end verification")


if __name__ == "__main__":
    main()
