#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""End-to-end check of noxdcppd against a throwaway profile and a fake NMDC hub.

Covers: refusing to run without an account, creating accounts, the profile lock, the web server (browser UI
and API login), a hub connection with its chat, a clean stop by signal and by the web API, and the hub being
connected again at the next start.

    python3 daemon_smoke.py --daemon ~/nox-build/bin/noxdcppd
"""
import argparse
import http.client
import json
import os
import shutil
import signal
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

PASSWORD = "correct horse battery"


class FakeNmdcHub:
    """Just enough of an NMDC hub for a client to log in, see a topic and a chat line."""

    def __init__(self, welcome_pm=None, password=None):
        # welcome_pm: a private message from FakeBot to send to everybody who logs in (after the nick list).
        # password: when set, the hub asks for it after the nick ($GetPass) and refuses ($BadPass) a different one.
        self.welcome_pm = welcome_pm
        self.password = password
        self.passwords = []
        self.pms = []
        self.listener = socket.socket()
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listener.bind(("127.0.0.1", 0))
        self.listener.listen(5)
        self.port = self.listener.getsockname()[1]
        self.connections = 0
        self.nicks = []
        self.chat = []
        self.open = []
        self.lock = threading.Lock()
        threading.Thread(target=self.accept, daemon=True).start()

    def accept(self):
        while True:
            try:
                conn, _ = self.listener.accept()
            except OSError:
                return
            with self.lock:
                self.connections += 1
                self.open.append(conn)
            threading.Thread(target=self.serve, args=(conn,), daemon=True).start()

    def serve(self, conn):
        try:
            conn.sendall(b"$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=FakeHub|")
            data = b""
            while True:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                data += chunk
                while b"|" in data:
                    line, data = data.split(b"|", 1)
                    text = line.decode("latin-1")
                    if text.startswith("$ValidateNick "):
                        nick = text.split(" ", 1)[1]
                        with self.lock:
                            self.nicks.append(nick)
                        if self.password is not None:
                            conn.sendall(b"$GetPass|")
                        else:
                            conn.sendall(("$HubName FakeHub|$Hello %s|<FakeBot> hello from the hub|" % nick).encode())
                    elif text.startswith("$MyPass "):
                        given = text.split(" ", 1)[1]
                        with self.lock:
                            self.passwords.append(given)
                            nick = self.nicks[-1] if self.nicks else ""
                        if given == self.password:
                            conn.sendall(("$HubName FakeHub|$Hello %s|<FakeBot> hello from the hub|" % nick).encode())
                        else:
                            conn.sendall(b"$BadPass|")
                    elif text.startswith("$GetNickList"):
                        # A hub tells about every user it lists: the nick list, the operators, and each user's info (a user without
                        # a connection speed is a bot).
                        conn.sendall(b"$NickList FakeBot$$|$OpList FakeBot$$|$MyINFO $ALL FakeBot desc$ $\x01$$0$|")
                        if self.welcome_pm:
                            with self.lock:
                                nick = self.nicks[-1] if self.nicks else ""
                            conn.sendall(("$To: %s From: FakeBot $<FakeBot> %s|" % (nick, self.welcome_pm)).encode())
                    elif text.startswith("$Search "):
                        # A search of the client: results for "needle" (two users have one of the files, one of the
                        # results is a directory, one has no free slot, one does not match) and for the hash of the
                        # shared file. The users come first: a result of a user the client does not know is dropped.
                        terms = text.rsplit("?", 1)[-1]
                        port = self.port
                        shared = "B" * 38 + "A"

                        def result(nick, path, size, slots, tth):
                            return "$SR %s %s\x05%d %s\x05TTH:%s (127.0.0.1:%d)|" % (nick, path, size, slots, tth, port)

                        answer = "$Hello Helper|$MyINFO $ALL Helper desc$ $LAN(T3)\x01$$1000$|"
                        if terms == "needle":
                            answer += result("FakeBot", "Music\\needle song.mp3", 1048576, "3/3", shared)
                            answer += result("Helper", "Other\\needle song.mp3", 1048576, "1/2", shared)
                            answer += "$SR FakeBot Music\\needle folder 2/3\x05FakeHub (127.0.0.1:%d)|" % port
                            answer += result("FakeBot", "Music\\needle zero.txt", 100, "0/3", "C" * 38 + "A")
                            answer += result("FakeBot", "Music\\unrelated.bin", 5, "3/3", "D" * 38 + "A")
                        elif terms == "TTH:" + shared:
                            answer += result("FakeBot", "Music\\needle song.mp3", 1048576, "3/3", shared)
                            answer += result("Helper", "Other\\needle song.mp3", 1048576, "1/2", shared)
                        conn.sendall(answer.encode("latin-1"))
                    elif text.startswith("$To:"):
                        # A private message of the client: a real hub would pass it on to the user it names.
                        with self.lock:
                            self.pms.append(text)
                    elif text.startswith("<"):
                        # A chat line: a hub sends it to everybody, the sender included.
                        with self.lock:
                            self.chat.append(text)
                            targets = list(self.open)
                        for other in targets:
                            try:
                                other.sendall(line + b"|")
                            except OSError:
                                pass
                        # What a test can ask of the hub: "!join Nick" (a user logs in), "!part Nick" (leaves),
                        # "!pm Nick text" (a private message from that user to the one who said this),
                        # "!redirect address" (the hub sends the client elsewhere), "!op Nick" (a user becomes an
                        # operator), "!as Nick text" (a line of chat from a nick that is not in the list, as a hub's
                        # own bot writes it: the client knows the sender as a hidden user).
                        said = text.split("> ", 1)[1] if "> " in text else ""
                        if said.startswith("!join "):
                            who = said[6:]
                            conn.sendall(("$Hello %s|$MyINFO $ALL %s desc$ $LAN(T3)\x01$$1000$|" % (who, who)).encode("latin-1"))
                        elif said.startswith("!op "):
                            conn.sendall(("$OpList %s$$|" % said[4:]).encode("latin-1"))
                        elif said.startswith("!as "):
                            who, _, what = said[4:].partition(" ")
                            conn.sendall(("<%s> %s|" % (who, what)).encode("latin-1"))
                        elif said.startswith("!pm "):
                            # A private message from a user (who must be in the hub) to the one who said this.
                            who, _, what = said[4:].partition(" ")
                            conn.sendall(("$To: %s From: %s $<%s> %s|" % (nick, who, who, what)).encode("latin-1"))
                        elif said.startswith("!part "):
                            conn.sendall(("$Quit %s|" % said[6:]).encode("latin-1"))
                        elif said.startswith("!redirect "):
                            conn.sendall(("$ForceMove %s|" % said[10:]).encode("latin-1"))
                        # A hub with bad intentions: "!flood 1000" (so many lines at once), "!long 1000" (one line with so many
                        # characters), "!names 1000" (so many new names of the hub), "!describe Nick 1000" (a user with a
                        # description of so many characters).
                        elif said.startswith("!flood "):
                            conn.sendall("".join("<FakeBot> flood line %d with some words|" % i for i in range(int(said[7:]))).encode())
                        elif said.startswith("!long "):
                            conn.sendall(b"<FakeBot> " + (b"words and " * (int(said[6:]) // 10)) + b"the end|")
                        elif said.startswith("!names "):
                            conn.sendall("".join("$HubName Name %d %s|" % (i, "long " * 200) for i in range(int(said[7:]))).encode() + b"$HubName FakeHub|")
                        elif said.startswith("!describe "):
                            who, _, many = said[10:].partition(" ")
                            conn.sendall(("$MyINFO $ALL %s %s$ $LAN(T3)\x01$$1000$|" % (who, "long " * (int(many) // 5))).encode("latin-1"))
        except OSError:
            return

    def close(self):
        self.listener.close()
        with self.lock:
            for conn in self.open:
                try:
                    conn.close()
                except OSError:
                    pass


class Api:
    def __init__(self, port):
        self.port = port
        self.token = None

    def request(self, method, path, body=None):
        conn = http.client.HTTPSConnection("127.0.0.1", self.port, context=ssl._create_unverified_context(), timeout=20)
        headers = {}
        if self.token:
            headers["Authorization"] = "Bearer " + self.token
        payload = None
        if body is not None:
            payload = json.dumps(body)
            headers["Content-Type"] = "application/json"
        try:
            conn.request(method, path, payload, headers)
            response = conn.getresponse()
            raw = response.read()
        finally:
            conn.close()
        try:
            data = json.loads(raw) if raw else None
        except ValueError:
            data = raw.decode("utf-8", "replace")
        return response.status, data


class Daemon:
    def __init__(self, exe, profile, home, tls_port, plain_port):
        self.exe, self.profile, self.home = exe, profile, home
        self.tls_port, self.plain_port = tls_port, plain_port
        self.process = None
        self.lines = []

    def args(self, *extra):
        return [self.exe, "--config", self.profile, "--downloads", os.path.join(self.profile, "Downloads"), *extra]

    def env(self):
        return dict(os.environ, HOME=self.home, LANGUAGE="en")

    def run_once(self, *extra, stdin=None):
        return subprocess.run(self.args(*extra), input=stdin, capture_output=True, text=True, env=self.env(), timeout=120)

    def start(self, *extra):
        self.lines = []
        self.process = subprocess.Popen(
            self.args("--web-tls-port", str(self.tls_port), "--web-plain-port", "0", "--verbose", *extra),
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, env=self.env())
        threading.Thread(target=self.pump, daemon=True).start()

    def pump(self):
        for line in self.process.stderr:
            self.lines.append(line.rstrip("\n"))

    def saw(self, text):
        return any(text in line for line in list(self.lines))

    def stop(self, sig=signal.SIGTERM):
        if self.process and self.process.poll() is None:
            self.process.send_signal(sig)
        return self.process.wait(timeout=90)


def wait_for(condition, seconds, what):
    end = time.time() + seconds
    while time.time() < end:
        result = condition()
        if result:
            return result
        time.sleep(0.2)
    raise AssertionError("timed out waiting for " + what)


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Checks:
    def __init__(self):
        self.failed = 0

    def check(self, ok, what, detail=""):
        print("%s  %s%s" % ("PASS" if ok else "FAIL", what, ("  [%s]" % detail) if detail and not ok else ""))
        if not ok:
            self.failed += 1
        return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--daemon", required=True, help="the noxdcppd program")
    options = parser.parse_args()
    exe = os.path.abspath(options.daemon)

    checks = Checks()
    root = tempfile.mkdtemp(prefix="noxdcppd-smoke-")
    profile = os.path.join(root, "profile") + os.sep
    home = os.path.join(root, "home")
    os.makedirs(home)
    hub = FakeNmdcHub()
    daemon = Daemon(exe, profile, home, free_port(), 0)
    hub_url = "dchub://127.0.0.1:%d" % hub.port
    try:
        out = daemon.run_once("--version")
        checks.check(out.returncode == 0 and "noxdcppd" in out.stdout, "--version", out.stdout + out.stderr)

        out = daemon.run_once()
        checks.check(out.returncode == 1 and "--add-admin" in out.stderr, "refuses to run without an administrator", out.stderr)

        out = daemon.run_once("--add-admin", "boss", stdin="short\n")
        checks.check(out.returncode == 1 and "at least" in out.stderr, "refuses a short password", out.stderr)
        out = daemon.run_once("--add-admin", "bad name", stdin=PASSWORD + "\n")
        checks.check(out.returncode == 1, "refuses a bad user name", out.stderr)
        out = daemon.run_once("--add-admin", "boss", stdin=PASSWORD + "\n")
        checks.check(out.returncode == 0 and os.path.getsize(profile + "web-users.json") > 0, "creates an administrator", out.stderr)
        out = daemon.run_once("--add-admin", "boss", stdin=PASSWORD + "\n")
        checks.check(out.returncode == 1 and "exists already" in out.stderr, "refuses a second account of the same name", out.stderr)
        users = open(profile + "web-users.json", encoding="utf-8").read()
        checks.check(PASSWORD not in users, "the password is not stored in the clear")

        # Passive mode and no detection: the test must not try to open ports on whatever network it runs on.
        with open(profile + "NoxDCPlusPlus.xml", "w", encoding="utf-8") as seed:
            seed.write('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus>\n\t<Settings>\n'
                       '\t\t<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection>\n'
                       '\t\t<IncomingConnections type="int">2</IncomingConnections>\n\t</Settings>\n</NoxDCPlusPlus>\n')

        # ---- first run
        daemon.start()
        wait_for(lambda: daemon.saw("Web UI:") or daemon.process.poll() is not None, 120, "the daemon to come up")
        checks.check(daemon.process.poll() is None and daemon.saw("Web UI:"), "starts and prints where the web UI is", "\n".join(daemon.lines[-15:]))

        again = daemon.run_once()
        checks.check(again.returncode == 2 and "another copy" in again.stderr, "a second copy on the profile is refused", again.stderr)

        api = Api(daemon.tls_port)
        status, page = api.request("GET", "/")
        checks.check(status == 200 and isinstance(page, str) and "<html" in page.lower(), "serves the browser UI", str(status))

        status, _ = api.request("POST", "/api/v1/sessions/authorize", {"username": "boss", "password": "wrong password"})
        checks.check(status in (400, 401, 403), "a wrong password is refused", str(status))
        status, info = api.request("POST", "/api/v1/sessions/authorize", {"username": "boss", "password": PASSWORD})
        token = info.get("auth_token") if isinstance(info, dict) else None
        checks.check(status == 200 and bool(token), "logs in", "%s %s" % (status, info))
        api.token = token

        status, hubs = api.request("GET", "/api/v1/hubs")
        checks.check(status == 200 and hubs == [], "no hubs at first", "%s %s" % (status, hubs))

        # The browser UI's folder browser (adding a share, choosing a download folder).
        browse = os.path.join(profile, "browse-test")
        os.makedirs(os.path.join(browse, "a folder"))
        with open(os.path.join(browse, "a file.txt"), "w", encoding="utf-8") as sample:
            sample.write("12345")
        status, items = api.request("POST", "/api/v1/filesystem/list_items", {"path": browse})
        names = sorted(item.get("name") for item in items) if isinstance(items, list) else []
        checks.check(status == 200 and names == ["a file.txt", "a folder"], "lists the files and folders of a folder", "%s %s" % (status, items))
        sizes = {item.get("name"): item.get("size") for item in items} if isinstance(items, list) else {}
        checks.check(sizes.get("a file.txt") == 5, "the listing has the size of a file", str(sizes))
        status, items = api.request("POST", "/api/v1/filesystem/list_items", {"path": browse, "directories_only": True})
        checks.check(status == 200 and [item.get("name") for item in items] == ["a folder"], "lists only the folders when asked", "%s %s" % (status, items))
        status, items = api.request("POST", "/api/v1/filesystem/list_items", {"path": os.path.join(browse, "missing")})
        checks.check(status == 400, "a folder that is not there is refused", "%s %s" % (status, items))

        status, created = api.request("POST", "/api/v1/hubs", {"hub_url": hub_url})
        checks.check(status == 200 and isinstance(created, dict) and created.get("id"), "opens a hub", "%s %s" % (status, created))
        hub_id = created["id"]
        hub_url = created["hub_url"]

        def hub_state():
            status, data = api.request("GET", "/api/v1/hubs/%d" % hub_id)
            if status == 200 and isinstance(data, dict):
                return str(data.get("connect_state", {}).get("str", "")).lower()
            return None
        try:
            wait_for(lambda: hub_state() == "connected", 40, "the hub to be connected")
            checks.check(True, "connects to the hub")
        except AssertionError:
            checks.check(False, "connects to the hub", "state %s\n%s" % (hub_state(), "\n".join(daemon.lines[-20:])))
        checks.check(len(hub.nicks) == 1, "the hub saw one login", str(hub.nicks))

        try:
            messages = wait_for(lambda: [m for m in (api.request("GET", "/api/v1/hubs/%d/messages/50" % hub_id)[1] or [])
                                         if "hello from the hub" in json.dumps(m)], 20, "the chat message")
            checks.check(True, "the hub's chat reaches the API")
        except AssertionError:
            checks.check(False, "the hub's chat reaches the API", str(api.request("GET", "/api/v1/hubs/%d/messages/50" % hub_id)))

        code = daemon.stop()
        checks.check(not daemon.saw("trying to map"), "a passive profile tries no port mapping")
        checks.check(code == 0 and daemon.saw("Stopped."), "stops cleanly on SIGTERM", "exit %s\n%s" % (code, "\n".join(daemon.lines[-10:])))
        settings = open(profile + "NoxDCPlusPlus.xml", encoding="utf-8").read() if os.path.exists(profile + "NoxDCPlusPlus.xml") else ""
        checks.check(hub_url in settings, "the open hub is remembered in the profile")
        # the web options on the command line are for that run only; the core saves a web setting only when it is not the default
        checks.check(not os.path.exists(profile + "web-server.json"), "command line web options are not saved to the profile")

        # ---- second run: the hub comes back by itself, and the web API can shut the program down
        before = hub.connections
        daemon.start()
        wait_for(lambda: daemon.saw("Web UI:") or daemon.process.poll() is not None, 120, "the second start")
        try:
            wait_for(lambda: hub.connections > before, 40, "the hub to be connected again")
            checks.check(True, "connects to the remembered hub at the next start")
        except AssertionError:
            checks.check(False, "connects to the remembered hub at the next start", "\n".join(daemon.lines[-20:]))

        api = Api(daemon.tls_port)
        status, info = api.request("POST", "/api/v1/sessions/authorize", {"username": "boss", "password": PASSWORD})
        api.token = info.get("auth_token") if isinstance(info, dict) else None
        status, _ = api.request("POST", "/api/v1/system/shutdown")
        checks.check(status in (200, 204), "the web API accepts a shutdown", str(status))
        try:
            code = daemon.process.wait(timeout=90)
        except subprocess.TimeoutExpired:
            code = None
        checks.check(code == 0, "the shutdown ends the program cleanly", "exit %s\n%s" % (code, "\n".join(daemon.lines[-10:])))

        # ---- the password can be changed, and the new one works
        out = daemon.run_once("--set-password", "boss", stdin="a different password\n")
        checks.check(out.returncode == 0, "changes a password", out.stderr)
        daemon.start()
        wait_for(lambda: daemon.saw("Web UI:") or daemon.process.poll() is not None, 120, "the third start")
        api = Api(daemon.tls_port)
        status, _ = api.request("POST", "/api/v1/sessions/authorize", {"username": "boss", "password": PASSWORD})
        checks.check(status in (400, 401, 403), "the old password no longer works", str(status))
        status, _ = api.request("POST", "/api/v1/sessions/authorize", {"username": "boss", "password": "a different password"})
        checks.check(status == 200, "the new password works", str(status))
        code = daemon.stop(signal.SIGINT)
        checks.check(code == 0, "stops cleanly on SIGINT", "exit %s" % code)
    except Exception as error:  # noqa: BLE001 - report whatever went wrong and clean up
        checks.check(False, "the run went on", repr(error))
        print("\n".join(daemon.lines[-30:]))
    finally:
        if daemon.process and daemon.process.poll() is None:
            daemon.process.kill()
            daemon.process.wait()
        hub.close()
        shutil.rmtree(root, ignore_errors=True)

    print("\n%s" % ("all checks passed" if not checks.failed else "%d check(s) FAILED" % checks.failed))
    return 1 if checks.failed else 0


if __name__ == "__main__":
    sys.exit(main())
