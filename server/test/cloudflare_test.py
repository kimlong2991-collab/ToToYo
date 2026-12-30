#!/usr/bin/env python3
"""Plays Cloudflare and checks cloudflare.py: python3 test/cloudflare_test.py"""
import base64, email, hashlib, json, os, shutil, subprocess, sys, tempfile, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
TOKEN, ACCOUNT = "t" * 40, "a" * 32
store, session, live, seen = {}, {}, {}, {"uploads": 0, "deploys": 0, "fail": 0, "enabled": False, "subdomain": None}


class Cloud(BaseHTTPRequestHandler):
    def log_message(self, *_): pass
    def reply(self, code, result=None, error=None):
        data = json.dumps({"success": code < 400, "result": result, "errors": [{"code": 10000, "message": error}] if error else []}).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def body(self): return self.rfile.read(int(self.headers.get("Content-Length") or 0))
    def parts(self):
        m = email.message_from_bytes(b"Content-Type: " + self.headers["Content-Type"].encode() + b"\r\n\r\n" + self.body())
        return [(p.get_param("name", header="content-disposition"), p.get_filename(), p.get_content_type(), p.get_payload().encode()) for p in m.get_payload()]
    def handle_one(self, method):
        p, who = self.path, self.headers.get("Authorization", "")
        if self.headers.get("User-Agent", "").startswith("Python"): return self.reply(403, error="1010")
        if p.startswith("/files/"):
            data = live.get(p[6:]) if seen["enabled"] else None
            self.send_response(200 if data else 404); self.send_header("Content-Length", str(len(data or b""))); self.end_headers()
            if method == "GET" and data: self.wfile.write(data)
            return
        base = "/accounts/%s/workers" % ACCOUNT
        if p == base + "/assets/upload?base64=true":
            if who != "Bearer up": return self.reply(401, error="wrong key")
            seen["uploads"] += 1
            if seen["uploads"] == 1: self.body(); return self.reply(503, error="a bad moment")
            for name, filename, kind, data in self.parts():
                raw = base64.b64decode(data, validate=True)
                assert name == filename and kind == "application/octet-stream" and session["sizes"][name] == len(raw)
                store[name] = raw; session["left"].discard(name)
            return self.reply(202, {}) if session["left"] else self.reply(201, {"jwt": "done"})
        if who != "Bearer " + TOKEN: self.body(); return self.reply(403, error="Authentication error")
        if p.startswith("/accounts?"): return self.reply(200, [{"id": ACCOUNT, "name": "me"}])
        if p == base + "/scripts": return self.reply(200, [])
        if p == base + "/subdomain":
            if method == "PUT": seen["subdomain"] = json.loads(self.body())["subdomain"]
            return self.reply(200, {"subdomain": seen["subdomain"]}) if seen["subdomain"] else self.reply(404, error="no subdomain")
        if p.endswith("/assets-upload-session"):
            m = json.loads(self.body())["manifest"]
            assert all(k[0] == "/" and len(v["hash"]) == 32 and v["size"] <= 25 << 20 for k, v in m.items())
            new = [v["hash"] for v in m.values() if v["hash"] not in store]
            session.update(manifest=m, left=set(new), sizes={v["hash"]: v["size"] for v in m.values()})
            return self.reply(200, {"jwt": "up" if new else "done", "buckets": [new[i:i + 2] for i in range(0, len(new), 2)]})
        if p == base + "/scripts/totoyo-files" and method == "PUT":
            (name, _, kind, data), = self.parts()
            if seen["fail"]: return self.reply(400, error="broken on purpose")
            assert name == "metadata" and kind == "application/json" and json.loads(data)["assets"]["jwt"] == "done" and not session["left"]
            live.clear(); live.update({k: store[v["hash"]] for k, v in session["manifest"].items()}); seen["deploys"] += 1
            return self.reply(200, {})
        if p == base + "/scripts/totoyo-files/subdomain": seen["enabled"] = json.loads(self.body())["enabled"]; return self.reply(200, {"enabled": True})
        self.reply(404, error="what is " + p)
    def do_GET(self): self.handle_one("GET")
    def do_HEAD(self): self.handle_one("HEAD")
    def do_POST(self): self.handle_one("POST")
    def do_PUT(self): self.handle_one("PUT")


server = ThreadingHTTPServer(("127.0.0.1", 0), Cloud)
threading.Thread(target=server.serve_forever, daemon=True).start()
root = "http://127.0.0.1:%d" % server.server_port
home = tempfile.mkdtemp()
pub = home + "/data/published"; os.makedirs(pub)


def publish(*files):
    lines = ["totoyo-content=1", "revision=1", "title=x"]
    for i, data in enumerate(files):
        s = hashlib.sha256(data).hexdigest()
        with open("%s/%s.bin" % (pub, s), "wb") as f: f.write(data)
        lines.append("file=%s %d name%d.bin" % (s, len(data), i))
    with open(pub + "/content-1.txt", "w") as f: f.write("\n".join(lines) + "\n")


def run(what, token=TOKEN):
    env = dict(os.environ, TOTOYO_HOME=home, TOTOYO_CF_API=root, TOTOYO_CF_URL=root + "/files", TOTOYO_CF_WAIT="0.02")
    code = "import sys,getpass,runpy; getpass.getpass=lambda *_:%r; sys.argv=['c',%r]; runpy.run_path(%r, run_name='__main__')" % (token, what, HERE + "/../cloudflare.py")
    r = subprocess.run([sys.executable, "-c", code], env=env, capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return r.returncode, r.stdout + r.stderr


def ready():
    with open(home + "/cloudflare/ready.txt") as f: return f.read()


count = 0
def ok(name, good, more=""):
    global count
    count += 1
    if not good: print("BAD", name, more); shutil.rmtree(home); sys.exit(1)


A, B, C, D = b"a" * 1000, os.urandom(70000), b"\r\n--x\r\n" * 9, os.urandom(3000)
BIG = b"b" * ((25 << 20) + 1)
publish(A, B, C, BIG)
ok("sync before setup", run("sync")[0] == 1)
ok("wrong token", run("setup", "w" * 40)[0] == 1 and not os.path.exists(home + "/cloudflare/token.json"))
code, out = run("setup")
ok("setup", code == 0 and "3 files" in out and TOKEN not in out, out)
ok("files are the same", sorted(live.values()) == sorted([A, B, C]))
ok("large file stays", ready().count("file=") == 3 and "error=\n" in ready())
ok("token is locked", os.stat(home + "/cloudflare/token.json").st_mode & 0o777 == 0o600 and TOKEN not in ready())
n = seen["deploys"]
ok("nothing new", run("sync")[0] == 0 and seen["deploys"] == n)
publish(A, D)
ok("new update", run("sync")[0] == 0 and seen["deploys"] == n + 1 and len(live) == 4, ready())
publish(A, D, b"third")
seen["fail"] = 1
code, out = run("sync")
ok("trouble", code == 1 and "broken on purpose" in ready() and ready().count("file=") >= 2, ready())
seen["fail"] = 0
ok("again after trouble", run("sync")[0] == 0 and "error=\n" in ready() and len(live) == 3, ready())
ok("off", run("off")[0] == 0 and not os.path.exists(home + "/cloudflare/ready.txt") and not os.path.exists(home + "/cloudflare/token.json"))
shutil.rmtree(home)
print("cloudflare: %d checks passed" % count)
