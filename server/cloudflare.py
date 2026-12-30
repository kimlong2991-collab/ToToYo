#!/usr/bin/env python3
"""Puts the published files of the game (skins, maps, pictures) on Cloudflare, free plan: a Worker that only has files.

  cloudflare.py setup     asks for the token, makes everything ready and sends the files
  cloudflare.py sync      sends what is new. Runs by itself after every Publish
  cloudflare.py off       phones take all files from this server again
  cloudflare.py status

Only what Python brings is used. The token is in token.json, only root can read it. The game server gets nothing but
ready.txt: the address, and which files are there and were checked. Accounts and matches never leave this server.
"""
import base64
import fcntl
import getpass
import hashlib
import json
import os
import re
import secrets
import sys
import time
import urllib.error
import urllib.request

API = os.environ.get("TOTOYO_CF_API", "https://api.cloudflare.com/client/v4")
HOME = os.environ.get("TOTOYO_HOME", "/opt/totoyo")
PLACE = os.path.join(HOME, "cloudflare")
PUBLISHED = os.path.join(HOME, "data", "published")
WORKER = "totoyo-files"
LARGEST = 25 * 1024 * 1024  # of one file on Cloudflare. Larger ones stay on this server
AGENT = {"User-Agent": "ToToYo-server"}
WAIT = float(os.environ.get("TOTOYO_CF_WAIT", "6"))


class Problem(Exception):
    pass


def path(name):
    return os.path.join(PLACE, name)


def read_json(name):
    try:
        with open(path(name)) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def write(name, text, mode):
    next_one = path(name + ".new")
    if os.path.exists(next_one):
        os.remove(next_one)
    with os.fdopen(os.open(next_one, os.O_WRONLY | os.O_CREAT | os.O_EXCL, mode), "w") as f:
        os.fchmod(f.fileno(), mode)
        f.write(text)
    os.replace(next_one, path(name))


def call(method, where, token, data=None, kind="application/json"):
    """One question to Cloudflare. Tries again when the net or Cloudflare has a bad moment."""
    if data is not None and not isinstance(data, bytes):
        data = json.dumps(data).encode()
    head = {"Authorization": "Bearer " + token, **AGENT}
    if data is not None:
        head["Content-Type"] = kind
    for turn in range(4):
        try:
            with urllib.request.urlopen(urllib.request.Request(API + where, data, head, method=method), timeout=300) as r:
                return json.loads(r.read() or b"{}").get("result")
        except urllib.error.HTTPError as e:
            text = e.read()[:2000].decode("utf-8", "replace")
            try:
                errors = json.loads(text).get("errors") or []
                why = "; ".join("%s (%s)" % (x.get("message"), x.get("code")) for x in errors) or text[:200]
            except (ValueError, AttributeError):
                why = text[:200]
            if (e.code == 429 or e.code >= 500) and turn < 3:
                time.sleep(WAIT * (turn + 1))
                continue
            problem = Problem("Cloudflare says %d: %s" % (e.code, " ".join(why.split())))
            problem.code = e.code
            raise problem
        except (urllib.error.URLError, OSError, ValueError) as e:
            if turn == 3:
                raise Problem("Cloudflare does not answer: %s" % e)
            time.sleep(WAIT * (turn + 1))


def form(parts):
    """multipart/form-data. parts: name, filename or None, type, text"""
    edge = "totoyo" + secrets.token_hex(16)
    out = []
    for name, filename, kind, data in parts:
        file = '; filename="%s"' % filename if filename else ""
        out.append(('--%s\r\nContent-Disposition: form-data; name="%s"%s\r\nContent-Type: %s\r\n\r\n' % (edge, name, file, kind)).encode())
        out += [data, b"\r\n"]
    out.append(("--%s--\r\n" % edge).encode())
    return b"".join(out), "multipart/form-data; boundary=" + edge


def listed():
    """The files of the update that phones have now: sum and size."""
    out = {}
    try:
        with open(os.path.join(PUBLISHED, "content-1.txt"), encoding="utf-8") as f:
            for line in f:
                m = re.match(r"file=([0-9a-f]{64}) (\d+) ", line)
                if m:
                    out[m.group(1)] = int(m.group(2))
    except OSError:
        raise Problem("Nothing is published yet")
    return out


def bin_of(name):
    return os.path.join(PUBLISHED, name + ".bin")


def usable(files):
    out = {}
    for name, size in files.items():
        try:
            if 0 < size <= LARGEST and os.path.getsize(bin_of(name)) == size:
                out[name] = size
        except OSError:
            pass
    return out


def tell(url, names, error=""):
    write("ready.txt", "url=%s\ntime=%d\nerror=%s\n%s" % (url, time.time(), " ".join(error.split())[:200], "".join("file=%s\n" % n for n in sorted(names))), 0o644)


def told():
    try:
        with open(path("ready.txt")) as f:
            lines = f.read().split("\n")
    except OSError:
        return "", set(), ""
    first = {k: v for k, v in (x.split("=", 1) for x in lines[:3] if "=" in x)}
    return first.get("url", ""), {x[5:] for x in lines if x.startswith("file=")}, first.get("error", "")


def there(url, name, size, whole):
    ask = urllib.request.Request("%s/%s.bin" % (url, name), headers={"Accept-Encoding": "identity", **AGENT}, method="GET" if whole else "HEAD")
    with urllib.request.urlopen(ask, timeout=60) as r:
        if whole:
            return hashlib.sha256(r.read(LARGEST + 1)).hexdigest() == name
        long = r.headers.get("Content-Length")
        return r.status == 200 and (long is None or int(long) == size)


def check(url, files, fresh):
    """Every file must be there before a phone is sent to it. A new address needs a minute or two."""
    small = sorted(fresh or files, key=files.get)[:3]
    missing = sorted(files)
    end = time.time() + WAIT * 40
    why = ""
    while missing:
        name = missing[0]
        try:
            if there(url, name, files[name], name in small):
                missing.pop(0)
                continue
            why = "a file is not the same"
        except (urllib.error.URLError, OSError, ValueError) as e:
            why = str(e)
        if time.time() > end:
            raise Problem("The files are not ready at %s: %s" % (url, why))
        time.sleep(WAIT)


def send(token, account, files):
    base = "/accounts/%s/workers" % account
    # Cloudflare knows a file by 32 signs. Our own names are its SHA-256, so the first half of that is good for it.
    by_hash = {name[:32]: name for name in files}
    answer = call("POST", "%s/scripts/%s/assets-upload-session" % (base, WORKER), token,
                  {"manifest": {"/%s.bin" % name: {"hash": name[:32], "size": size} for name, size in files.items()}})
    pass_word = answer["jwt"]
    buckets = answer.get("buckets") or []
    for i, bucket in enumerate(buckets):
        parts = []
        for one in bucket:
            if one not in by_hash:
                raise Problem("Cloudflare asked for a file that does not exist here")
            with open(bin_of(by_hash[one]), "rb") as f:
                parts.append((one, one, "application/octet-stream", base64.b64encode(f.read())))
        data, kind = form(parts)
        got = call("POST", base + "/assets/upload?base64=true", pass_word, data, kind) or {}
        pass_word = got.get("jwt") or pass_word
        print("  sent %d of %d" % (i + 1, len(buckets)), flush=True)
    about = {"compatibility_date": "2026-01-01", "assets": {"jwt": pass_word, "config": {"html_handling": "none", "not_found_handling": "none"}}}
    data, kind = form([("metadata", None, "application/json", json.dumps(about).encode())])
    call("PUT", "%s/scripts/%s" % (base, WORKER), token, data, kind)
    return len(buckets)


def address(token, account):
    base = "/accounts/%s/workers" % account
    try:
        name = (call("GET", base + "/subdomain", token) or {}).get("subdomain")
    except Problem as e:
        if getattr(e, "code", 0) != 404:
            raise
        name = None
    if not name:
        name = "totoyo-" + secrets.token_hex(3)
        name = (call("PUT", base + "/subdomain", token, {"subdomain": name}) or {}).get("subdomain") or name
    if not re.match(r"^[a-z0-9-]+$", name):
        raise Problem("Cloudflare gave a strange address")
    return "https://%s.%s.workers.dev" % (WORKER, name)


def sync(first=False):
    key = read_json("token.json")
    if not key:
        raise Problem("Not connected. Run:  bash %s/install.sh cloudflare" % HOME)
    url, ready, error = told()
    now = listed()
    before = read_json("last.json")
    wanted = usable(now)
    if not wanted:
        raise Problem("There are no files to send")
    if not first and not error and url and before.get("now") == now and set(wanted) <= ready:
        return url, len(wanted), 0
    # The update before stays too: a phone may be in the middle of it.
    old = before.get("now", {}) if before.get("now") != now else before.get("old", {})
    files = {**usable(old), **wanted}
    try:
        sent = send(key["token"], key["account"], files)
        if first or not url:
            call("POST", "/accounts/%s/workers/scripts/%s/subdomain" % (key["account"], WORKER), key["token"], {"enabled": True, "previews_enabled": False})
            url = os.environ.get("TOTOYO_CF_URL") or address(key["token"], key["account"])
        print("  checking %d files at %s" % (len(files), url), flush=True)
        check(url, files, set(files) - ready)
    except Problem as e:
        # What was there before is still there: a new version only takes the place of the old one when it is complete.
        tell(url, ready & set(files) if url else [], str(e))
        raise
    tell(url, files)
    write("last.json", json.dumps({"now": now, "old": old}), 0o600)
    return url, len(wanted), sent


def setup():
    print("""
Files on Cloudflare: free, no bank card and no domain needed.

1. Make a free account at  https://dash.cloudflare.com/sign-up  and confirm the e-mail.
2. Open  https://dash.cloudflare.com/profile/api-tokens
3. "Create Token", then "Edit Cloudflare Workers" > "Use template".
4. Account Resources: your account.  Zone Resources: All zones.
5. "Continue to summary", "Create Token", then copy the token.
""")
    token = getpass.getpass("Paste the token here (hidden), then Enter: ").strip()
    if not re.match(r"^[A-Za-z0-9_.-]{30,200}$", token):
        raise Problem("This does not look like a token. Copy all of it and try again.")
    accounts = call("GET", "/accounts?per_page=20", token) or []
    if len(accounts) == 1:
        account = accounts[0]["id"]
    elif accounts:
        for i, a in enumerate(accounts):
            print("  %d  %s" % (i + 1, a.get("name")))
        number = input("Which account? Number: ").strip()
        if not number.isdigit() or not 1 <= int(number) <= len(accounts):
            raise Problem("There is no such number")
        account = accounts[int(number) - 1]["id"]
    else:
        account = input("Account ID (on the page Workers & Pages, right side): ").strip()
    if not re.match(r"^[0-9a-f]{32}$", account):
        raise Problem("This is no Account ID")
    call("GET", "/accounts/%s/workers/scripts" % account, token)  # may this token do it?
    write("token.json", json.dumps({"token": token, "account": account}), 0o600)
    print("The token works. Sending the files, this takes some minutes the first time ...", flush=True)
    url, count, _ = sync(first=True)
    print("Ready! %d files are on Cloudflare: %s" % (count, url))


def main():
    what = sys.argv[1] if len(sys.argv) == 2 else ""
    if what not in ("setup", "sync", "off", "status"):
        print(__doc__)
        return 2
    os.makedirs(PLACE, mode=0o755, exist_ok=True)
    with open(path("lock"), "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            if what == "setup":
                setup()
            elif what == "sync":
                url, count, sent = sync()
                if sent:
                    print("Sent. %d files are on Cloudflare: %s" % (count, url))
            elif what == "off":
                for name in ("ready.txt", "token.json", "last.json"):
                    if os.path.exists(path(name)):
                        os.remove(path(name))
                print("Off. Phones take all files from this server again.\nDelete the token at https://dash.cloudflare.com/profile/api-tokens, and the Worker %s if you like." % WORKER)
            else:
                url, ready, error = told()
                print("Files on Cloudflare: %s\nAddress: %s\nProblem: %s" % (len(ready), url or "not connected", error or "none"))
        except Problem as e:
            print("\n%s" % e, file=sys.stderr)
            return 1
        except (KeyboardInterrupt, EOFError):
            print("\nStopped.", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
