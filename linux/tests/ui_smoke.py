#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""End-to-end check of nox-qt, the desktop interface, without a display (Qt's offscreen platform).

The program opens a fake NMDC hub in its own window, says a line, waits for the hub to send it back, and
reports what the windows show (the program's own --smoke-hub self-test), including the private chat the hub
starts with a private message, the answer to it, the menu of a user, and what the settings say about private
messages. Also: the picture it takes, that the
hub is remembered for the next start, that SIGTERM closes it as a click on the close button does, and that a
second copy on the same profile hands its links over to the first and ends (a copy with another profile does not).

    python3 ui_smoke.py --ui ~/nox-build/bin/nox-qt
"""
import argparse
import json
import os
import io
import re
import shutil
import signal
import ssl
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer, ThreadingHTTPServer

# The test folder is in the source tree: it must not get a __pycache__.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from daemon_smoke import Checks, FakeNmdcHub, wait_for  # noqa: E402

NICK = "WinTester"
SAY = "hello from the window, see http://example.org/page."
WELCOME_PM = "a private word from the bot, see http://example.org/pm."
PM_SAY = "an answer in private"
HUBLIST_XML = """<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Hublist Name="Test" Registered="1">
<Hubs>
<Hub Name="Alpha Hub" Address="adc://alpha.example.org:1511" Description="the first one" Users="80" Country="SE" Shared="1099511627776" Minshare="0" Minslots="0" Maxhubs="0" Maxusers="500" Reliability="100" Rating="A"/>
<Hub Name="Beta Hub" Address="dchub://beta.example.org:411" Description="the second one" Users="20" Country="DE" Shared="1073741824" Minshare="0" Minslots="1" Maxhubs="5" Maxusers="100" Reliability="95" Rating="B"/>
<Hub Name="Gamma Hub" Address="adcs://gamma.example.org:1511" Description="the third one" Users="120" Country="US" Shared="2199023255552" Minshare="1048576" Minslots="2" Maxhubs="10" Maxusers="1000" Reliability="99" Rating="A"/>
<Hub Name="Delta Hub" Address="adc://delta.example.org:1511" Description="the fourth one" Users="50" Country="NL" Shared="536870912000" Minshare="0" Minslots="0" Maxhubs="0" Maxusers="200" Reliability="90" Rating="C"/>
</Hubs>
</Hublist>
"""


GEOIP_FIXTURE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "test", "dcpp", "data", "geoip", "GeoIP2-Country-Test.mmdb")


def geoip_server(folder):
    """A local HTTPS server that has the country database the way MaxMind and a hosting site serve it (the program is told
    to trust its throwaway certificate). Returns (server, certificate file) or (None, None) without the openssl program."""
    openssl = shutil.which("openssl")
    if not openssl or not os.path.exists(GEOIP_FIXTURE):
        return None, None

    def command(*args):
        subprocess.run([openssl, *args], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    ca, ca_key = os.path.join(folder, "ca.pem"), os.path.join(folder, "ca.key")
    command("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=Nox test CA",
            "-addext", "basicConstraints=critical,CA:TRUE", "-keyout", ca_key, "-out", ca)
    key, request, cert, extension = [os.path.join(folder, "server" + suffix) for suffix in (".key", ".csr", ".pem", ".ext")]
    command("req", "-new", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=localhost", "-keyout", key, "-out", request)
    with open(extension, "w") as out:
        out.write("subjectAltName=DNS:localhost,IP:127.0.0.1\nbasicConstraints=CA:FALSE\nextendedKeyUsage=serverAuth\n")
    command("x509", "-req", "-in", request, "-CA", ca, "-CAkey", ca_key, "-CAcreateserial", "-days", "1", "-extfile", extension, "-out", cert)

    database = open(GEOIP_FIXTURE, "rb").read()
    archive = io.BytesIO()
    with tarfile.open(fileobj=archive, mode="w:gz") as tar:
        entry = tarfile.TarInfo("GeoLite2-Country_20261010/GeoLite2-Country.mmdb")
        entry.size = len(database)
        tar.addfile(entry, io.BytesIO(database))
    files = {"/GeoLite2-Country.mmdb": database, "/GeoLite2-Country.tar.gz": archive.getvalue(),
             "/not-a-database.mmdb": b"this is not a country database\n" * 100}

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            body = files.get(self.path.split("?")[0])
            if body is None:
                self.send_response(404)
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, key)
    server.socket = context.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, ca


# The platform of Qt that the program runs on (--platform).
platform = "offscreen"


def run_ui(exe, profile, home, *args, timeout=60, env_extra=None):
    # NOX_SMOKE_TRACE makes a self-test say each check as it is made: when the program hangs, the end of its output
    # names the one it was at.
    # (The texts that are looked for are the English ones, whatever the language of the computer.)
    env = dict(os.environ, HOME=home, LANGUAGE="en", QT_QPA_PLATFORM=platform, NOX_SMOKE_TRACE="1", **(env_extra or {}))
    try:
        return subprocess.run([exe, "--config", profile, "--nick", NICK, "--passive", *args], env=env, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired as hung:
        # A hang is a failure to report (with what the program said last), not a reason to stop the whole test.
        said = hung.stderr.decode("utf-8", "replace") if isinstance(hung.stderr, bytes) else (hung.stderr or "")
        return subprocess.CompletedProcess(hung.cmd, -1, "", "TIMED OUT after %d seconds. The end of what it said:\n%s" % (timeout, said[-1500:]))


def main():
    global platform
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", required=True, help="the nox-qt program")
    parser.add_argument("--keep", help="a folder to copy the pictures of the windows into")
    parser.add_argument("--plugin", help="the package of a plugin to install, use and remove (the SDK's example, packed by the build; "
                                         "default: test/hello.dcext2 of the build folder, next to bin/)")
    parser.add_argument("--platform", default=platform, help="run on this platform of Qt instead of %(default)s: xcb or wayland, on a display that nobody "
                                                             "works on (Xvfb, weston --backend=headless)")
    options = parser.parse_args()
    platform = options.platform
    exe = os.path.abspath(options.ui)
    plugin = options.plugin or os.path.join(os.path.dirname(exe), "..", "test", "hello.dcext2")
    plugin = os.path.abspath(plugin) if os.path.exists(plugin) else ""

    checks = Checks()
    root = tempfile.mkdtemp(prefix="nox-qt-smoke-")
    profile = os.path.join(root, "profile") + os.sep
    home = os.path.join(root, "home")
    os.makedirs(home)
    hub = FakeNmdcHub(welcome_pm=WELCOME_PM)
    hub_b = FakeNmdcHub()
    hub_c = FakeNmdcHub()
    url = "dchub://127.0.0.1:%d" % hub.port
    report_path = os.path.join(root, "report.json")
    shot_path = os.path.join(root, "window.png")
    try:
        # 1. Open the hub, say a line, take the picture.
        done = run_ui(exe, profile, home, "--smoke-hub", url, "--smoke-say", SAY, "--smoke-pm", PM_SAY, "--smoke-menu", "FakeBot", "--smoke-users", "1",
                      "--smoke-report", report_path, "--smoke-shot", shot_path, "--smoke-timeout", "30")
        checks.check(done.returncode == 0, "the self-test ends well", "exit %s: %s" % (done.returncode, done.stderr[-400:]))
        report = json.load(open(report_path, encoding="utf-8")) if os.path.exists(report_path) else {}
        checks.check(report.get("ok") is True, "the report says ok", report.get("why", "no report"))
        checks.check(report.get("platform") == platform, "ran on the %s platform" % platform, str(report.get("platform")))
        checks.check(report.get("hubName") == "FakeHub", "the hub's name is the tab's title", str(report.get("hubName")))
        nicks = [u["nick"] for u in report.get("users", [])]
        checks.check("FakeBot" in nicks, "the hub's users are listed", str(nicks))
        chat = "\n".join(report.get("chat", []))
        checks.check("<FakeBot> hello from the hub" in chat, "the hub's chat line is shown", chat[-300:])
        checks.check(SAY in chat, "the line we said comes back from the hub and is shown", chat[-300:])
        checks.check(any(c.endswith(SAY) and "] <" in c and "<FakeBot>" not in c for c in report.get("chat", [])),
                     "our line is shown with our nick", chat[-300:])
        checks.check(any(("<" + NICK + ">") in c for c in report.get("chat", [])), "and the nick is the one we chose", chat[-300:])
        checks.check(len(hub.chat) == 1 and hub.chat[0].endswith("> " + SAY), "the hub got the line once", str(hub.chat))
        checks.check(hub.nicks == [NICK], "one connection was made, with the nick asked for", str(hub.nicks))
        checks.check("Connected" in report.get("summary", "") and "user" in report.get("summary", ""), "the summary names the state and users",
                     report.get("summary", ""))
        errors = [line for line in report.get("log", []) if " ERROR " in line]
        checks.check(not errors, "no errors in the log", "; ".join(errors[:3]))
        png = open(shot_path, "rb").read() if os.path.exists(shot_path) else b""
        pms = report.get("privateChats", [])
        pm = pms[0] if pms else {}
        pm_text = "\n".join(pm.get("chat", []))
        checks.check(len(pms) == 1 and pm.get("nick") == "FakeBot", "the private message of the hub opens one private chat with its sender", str(pms)[:300])
        checks.check(WELCOME_PM in pm_text and "<FakeBot>" in pm_text, "the private chat shows what the user wrote", pm_text[-300:])
        checks.check(PM_SAY in pm_text and "<" + NICK + ">" in pm_text, "and what we answered, with our nick", pm_text[-300:])
        menu = report.get("menu", {})
        checks.check(menu.get("unreadBefore") == 1, "the message that opened the chat was unread until the user looked", str(menu.get("unreadBefore")))
        checks.check(pm.get("unread") == 0, "and \"Send private message\" in the menu shows the chat that is open (nothing is unread)", str(pm.get("unread")))
        checks.check(report.get("hubsText") == "1/0/0", "the status bar counts hubs, not the private chats that are open", str(report.get("hubsText")))
        checks.check(pm.get("hub") == url, "the chat is with the user in the hub it came through", str(pm.get("hub")))
        checks.check(len(hub.pms) == 1 and hub.pms[0] == "$To: FakeBot From: " + NICK + " $<" + NICK + "> " + PM_SAY,
                     "the hub got our private message once, addressed to the user", str(hub.pms))
        checks.check(WELCOME_PM not in chat and PM_SAY not in chat, "the private messages are not in the chat of the hub", chat[-300:])
        actions = menu.get("actions", [])
        for wanted in ("Send private message", "Copy", "Add To Favorites", "Ignore chat", "Grant extra slot"):
            checks.check(wanted in actions, "the menu of a user has: " + wanted, str(actions))
        checks.check(menu.get("copy", [])[:1] == ["Nick"] and menu.get("clipboard") == "FakeBot", "Copy > Nick puts the nick on the clipboard", str(menu.get("clipboard")))
        checks.check(menu.get("favorite") == ["Add To Favorites", "Remove From Favorites"], "a favorite user can be added and removed again", str(menu.get("favorite")))
        checks.check(menu.get("ignore") == ["Ignore chat", "Un-ignore chat"], "a user can be ignored and un-ignored again", str(menu.get("ignore")))
        checks.check(png[:8] == b"\x89PNG\r\n\x1a\n" and len(png) > 8000, "the picture of the window is a real PNG", "%d bytes" % len(png))
        checks.check(os.path.exists(profile + "qt-ui.ini"), "the window's place is saved with the profile")
        settings = open(profile + "NoxDCPlusPlus.xml", encoding="utf-8").read() if os.path.exists(profile + "NoxDCPlusPlus.xml") else ""
        checks.check(">" + NICK + "<" in settings, "the nick is saved in the profile", settings[:200])
        checks.check("IncomingConnections" not in settings and "AutoDetectIncomingConnection" not in settings,
                     "--passive leaves the profile's connection settings as they were", settings[:400])

        # 2. The hub is remembered: the next start has it open without being asked, and does not open a second one.
        hub.nicks.clear()
        done = run_ui(exe, profile, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        report = json.load(open(report_path, encoding="utf-8")) if os.path.exists(report_path) else {}
        checks.check(done.returncode == 0 and report.get("ok") is True, "the second start works", "exit %s" % done.returncode)
        checks.check(report.get("hubs") == [url], "the hub of last time is open once", str(report.get("hubs")))
        checks.check(len(hub.nicks) == 1, "and connected once", str(hub.nicks))

        # 3. A second copy on the profile hands over its links and ends, and the first goes on; a copy with another
        # profile folder is not the one a link is for; SIGTERM closes the first as the close button does.
        hub.nicks.clear()
        env = dict(os.environ, HOME=home, LANGUAGE="en", QT_QPA_PLATFORM=platform)
        first = subprocess.Popen([exe, "--config", profile, "--nick", NICK, "--passive"], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            wait_for(lambda: len(hub.nicks) >= 1, 30, "the remembered hub to connect")
            checks.check(True, "a plain start opens the remembered hub")
            second = run_ui(exe, profile, home)
            checks.check(second.returncode == 0 and "already using" not in second.stderr and first.poll() is None,
                         "a second copy on the profile ends at once, without an error, and the first goes on", "exit %s: %s" % (second.returncode, second.stderr[-200:]))
            second = run_ui(exe, profile, home, "dchub://127.0.0.1:%d" % hub_b.port, "file:///etc/hostname")
            wait_for(lambda: len(hub_b.nicks) >= 1, 30, "the link of the second copy to be opened by the first")
            checks.check(second.returncode == 0 and hub_b.nicks == [NICK] and first.poll() is None,
                         "the link that a second copy was given is opened by the first", "exit %s: %s %s" % (second.returncode, hub_b.nicks, second.stderr[-200:]))
            checks.check("not a link" in second.stderr and hub.nicks == [NICK], "what is not a link is ignored, and the hub that was open is not opened again", second.stderr[-200:] + str(hub.nicks))
            second = run_ui(exe, profile, home, "--connect", "dchub://127.0.0.1:%d" % hub_b.port)
            checks.check(second.returncode == 0 and hub_b.nicks == [NICK], "the hub of --connect goes to the first too (an open hub is shown, not opened again)", "exit %s: %s" % (second.returncode, hub_b.nicks))
            profile_two = os.path.join(root, "profile-two") + os.sep
            third = subprocess.Popen([exe, "--config", profile_two, "--nick", NICK, "--passive", "dchub://127.0.0.1:%d" % hub_c.port], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
            try:
                wait_for(lambda: len(hub_c.nicks) >= 1, 30, "the link of a first start to be opened")
                checks.check(hub_c.nicks == [NICK] and len(hub_b.nicks) == 1 and third.poll() is None,
                             "a copy with another profile folder opens its own link, and does not hand it to the first", str(hub_c.nicks))
            finally:
                if third.poll() is None:
                    third.send_signal(signal.SIGTERM)
                    try:
                        third.wait(timeout=20)
                    except subprocess.TimeoutExpired:
                        third.kill()
                        third.wait()
            first.send_signal(signal.SIGTERM)
            try:
                code = first.wait(timeout=20)
            except subprocess.TimeoutExpired:
                first.kill()
                code = None
            checks.check(code == 0, "SIGTERM closes the window and ends the program", "exit %s" % code)
        finally:
            if first.poll() is None:
                first.kill()
                first.wait()

        # 4. And the profile is free again.
        done = run_ui(exe, profile, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        checks.check(done.returncode == 0, "the profile can be used again", "exit %s: %s" % (done.returncode, done.stderr[-200:]))

        # 4a. A crash leaves CrashLog.txt in the profile, with the version and the stack, and the program ends by the signal as
        # it would without it. (The signal is sent here; an error of the program's own does the same.)
        hub.nicks.clear()
        crashing = subprocess.Popen([exe, "--config", profile, "--nick", NICK, "--passive"], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            wait_for(lambda: len(hub.nicks) >= 1, 30, "the hub to connect")
            crashing.send_signal(signal.SIGSEGV)
            _, said = crashing.communicate(timeout=20)
        finally:
            if crashing.poll() is None:
                crashing.kill()
                crashing.wait()
        if "Sanitizer" in said:
            checks.check(True, "the crash log is skipped: a program built with a sanitizer tells of a crash itself")
        else:
            crash_path = profile + "CrashLog.txt"
            crash = open(crash_path, encoding="utf-8").read() if os.path.exists(crash_path) else ""
            checks.check(crashing.returncode == -signal.SIGSEGV, "a crash ends the program by its signal", "exit %s" % crashing.returncode)
            checks.check(re.match(r"NoxDC\+\+ has crashed on %s at \d\d:\d\d:\d\d\.\n" % time.strftime("%Y-%m-%d"), crash) is not None and "NoxDC++ version: " in crash
                         and "Signal: 11 (Segmentation fault)\n" in crash and "\nSystem: " in crash and crash.endswith("Information about the crash has been written.\n"),
                         "and CrashLog.txt says when, which version and which signal", crash[:600])
            checks.check(re.search(r"^nox-qt\(main\+0x[0-9a-f]+\) \[0x[0-9a-f]+\]$", crash, re.M) is not None and "libQt6Core" in crash,
                         "with the stack, where the functions of the program have their names", crash[-1500:])
            checks.check(os.path.exists(crash_path) and os.stat(crash_path).st_mode & 0o777 == 0o600 and crash_path in said, "it is for the user alone, and the terminal says where it is", said[-300:])
            done = run_ui(exe, profile, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
            checks.check(done.returncode == 0 and open(crash_path, encoding="utf-8").read() == crash, "the next start is a normal one, and the log stays", "exit %s: %s" % (done.returncode, done.stderr[-200:]))

        # 4b. --import brings the settings of DC++ over before the profile is read, and says what it copied; a folder
        # without settings of DC++ is said so, and the program goes on. (On a display it asks: here it answers for itself.)
        old_dc = os.path.join(root, "dc-old") + os.sep
        os.makedirs(old_dc)
        open(old_dc + "DCPlusPlus.xml", "w", encoding="utf-8", newline="").write(
            '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<DCPlusPlus><Settings><Description type="string">imported from dc++</Description></Settings></DCPlusPlus>\n')
        imported = os.path.join(root, "imported") + os.sep
        done = run_ui(exe, imported, home, "--import", old_dc, "--smoke-import-auto", "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        saved = open(imported + "NoxDCPlusPlus.xml", encoding="utf-8").read() if os.path.exists(imported + "NoxDCPlusPlus.xml") else ""
        checks.check(done.returncode == 0 and "imported from dc++" in saved, "--import copies the settings of DC++ into the new profile, and the program starts",
                     "exit %s: %s" % (done.returncode, done.stderr[-300:]))
        checks.check("Copied from" in done.stderr and os.listdir(old_dc) == ["DCPlusPlus.xml"], "and says what it copied, leaving the folder of DC++ as it was", done.stderr[-300:])
        missing = os.path.join(root, "no-dc") + os.sep
        os.makedirs(missing)
        done = run_ui(exe, os.path.join(root, "imported-none") + os.sep, home, "--import", missing, "--smoke-import-auto", "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        checks.check(done.returncode == 0 and "no DC++ settings" in done.stderr, "--import with a folder that has no settings says so, and the program goes on", "exit %s: %s" % (done.returncode, done.stderr[-300:]))

        # 5. The settings decide whether a private message gets a window: with the "open a window" settings off it is
        # shown in the chat of the hub it came through; with "ignore" on, it is not shown at all (a note says so).
        def with_settings(name, values):
            folder = os.path.join(root, name) + os.sep
            run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
            path = folder + "NoxDCPlusPlus.xml"
            xml = open(path, encoding="utf-8").read()
            # The window of the first run's private message would be restored (as in the Windows program): not wanted here.
            xml = re.sub(r'<Window Id="PM"\s*/>|<Window Id="PM">.*?</Window>', "", xml, flags=re.S)
            lines = "".join("\n\t\t<%s type=\"int\">1</%s>" % (key, key) if value else "\n\t\t<%s type=\"int\">0</%s>" % (key, key) for key, value in values.items())
            open(path, "w", encoding="utf-8", newline="").write(xml.replace("<Settings>", "<Settings>" + lines, 1))
            done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-say", SAY, "--smoke-users", "1", "--smoke-report", report_path)
            report = json.load(open(report_path, encoding="utf-8")) if os.path.exists(report_path) else {}
            return done, report, "\n".join(report.get("chat", []))

        done, report, chat = with_settings("popups-off", { "PopupPMs": 0, "PopupHubPms": 0, "PopupBotPms": 0 })
        checks.check(done.returncode == 0 and report.get("privateChats") == [], "with the settings off a private message opens no window",
                     "exit %s: %s" % (done.returncode, str(report.get("privateChats"))[:200]))
        checks.check("Private message from FakeBot: " + WELCOME_PM in chat, "and is shown in the chat of the hub", chat[-300:])
        done, report, chat = with_settings("ignore-bots", { "IgnoreHubPms": 1, "IgnoreBotPms": 1 })
        checks.check(done.returncode == 0 and report.get("privateChats") == [], "with ignoring on a private message of a hub or bot opens no window",
                     "exit %s: %s" % (done.returncode, str(report.get("privateChats"))[:200]))
        checks.check("Ignored message from FakeBot: " + WELCOME_PM in "\n".join(report.get("status", [])) and "Ignored message" not in chat,
                     "and the status row (not the chat) says it was ignored", str(report.get("status"))[-300:])

        # 5a. The balloons of the notifications (the status bar tells them here: there is no tray): with the settings on,
        # a private message that opens a window, the message, and the chat say so; with the default settings the first two do not.
        done, report, chat = with_settings("balloons-on", { "BalloonPM": 1, "BalloonPMWindow": 1, "BalloonMainChat": 1 })
        balloons = "\n".join(report.get("balloons", []))
        checks.check(done.returncode == 0 and "Private message window opened" in balloons and WELCOME_PM in balloons, "a private message that opens a window is told (balloon setting on)", balloons[-300:])
        checks.check("Private message received" in balloons and "Main chat message received" in balloons, "and so are the message and the chat of the hub", balloons[-300:])
        done, report, chat = with_settings("balloons-default", {})
        balloons = "\n".join(report.get("balloons", []))
        checks.check(done.returncode == 0 and "Private message" not in balloons, "with the default settings a private message is not told", balloons[-300:])

        # 5b. A hub that asks for a password: the one saved with the favorite hub is sent without a question (a box
        # that waits for the user would hold this run until the timeout), and the chat says so.
        locked = FakeNmdcHub(password="swordfish pw")
        try:
            locked_url = "dchub://127.0.0.1:%d" % locked.port
            folder = os.path.join(root, "locked") + os.sep
            os.makedirs(folder)
            open(folder + "Favorites.xml", "w", encoding="utf-8", newline="").write(
                '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<Favorites>\n\t<Hubs>\n'
                '\t\t<Hub Name="Locked" TabText="" Description="" Password="swordfish pw" Server="%s" Encoding="" Group="" Nick=""/>\n'
                '\t</Hubs>\n\t<Users/>\n\t<UserCommands/>\n\t<FavoriteDirs/>\n</Favorites>\n' % locked_url)
            done = run_ui(exe, folder, home, "--smoke-hub", locked_url, "--smoke-users", "1", "--smoke-report", report_path, "--smoke-timeout", "30")
            report = json.load(open(report_path, encoding="utf-8")) if os.path.exists(report_path) else {}
            chat = "\n".join(report.get("chat", []))
            checks.check(done.returncode == 0 and report.get("ok") is True, "a hub with a password is joined without asking for it",
                         "exit %s: %s" % (done.returncode, report.get("why", done.stderr[-200:])))
            checks.check(locked.passwords == ["swordfish pw"], "the favorite's password is what the hub got, once", str(locked.passwords))
            checks.check("Stored password sent..." in chat, "and the chat says the stored password was sent", chat[-300:])
            checks.check("<FakeBot> hello from the hub" in chat, "and the hub's chat comes in after it", chat[-300:])
        finally:
            locked.close()

        # 5c. The windows that were open when the program ended come back, in their order, with the one that was in front
        # in front (hubs, private chats, file lists, text windows and the windows of the View menu).
        folder = os.path.join(root, "restore") + os.sep
        notes = os.path.join(root, "restore-notes.txt")
        open(notes, "w", encoding="utf-8", newline="").write("notes\n")
        done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-peer", "FakeBot", "--smoke-users", "1", "--smoke-report", report_path,
                      "--smoke-windows", "Queue,FavHubs,FinishedDL,OwnList,Users,ADLSearch,Notepad,SystemLog,Stats,Text:" + notes)
        first_windows = json.load(open(report_path, encoding="utf-8")).get("windows", []) if os.path.exists(report_path) else []
        checks.check(done.returncode == 0 and len(first_windows) >= 12, "windows to restore: the first run has hub, chat, queue, favorites, finished, own list, users, ADL search, notepad, system log, statistics and text open",
                     "exit %s: %s" % (done.returncode, first_windows))
        done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        second_windows = json.load(open(report_path, encoding="utf-8")).get("windows", []) if os.path.exists(report_path) else []
        checks.check(done.returncode == 0 and [w.lstrip("*") for w in second_windows] == [w.lstrip("*") for w in first_windows],
                     "windows to restore: they all come back, in the same order", "%s != %s" % (first_windows, second_windows))
        checks.check([w for w in second_windows if w.startswith("*")] == [w for w in first_windows if w.startswith("*")],
                     "windows to restore: and the one that was in front is in front", "%s != %s" % (first_windows, second_windows))
        done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        third_windows = json.load(open(report_path, encoding="utf-8")).get("windows", []) if os.path.exists(report_path) else []
        checks.check(done.returncode == 0 and third_windows == second_windows, "windows to restore: and again the next time", "%s != %s" % (second_windows, third_windows))
        os.remove(notes)
        done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", report_path)
        gone_windows = json.load(open(report_path, encoding="utf-8")).get("windows", []) if os.path.exists(report_path) else []
        checks.check(done.returncode == 0 and not any(w.lstrip("*").startswith("text ") for w in gone_windows) and len(gone_windows) == len(third_windows) - 1,
                     "windows to restore: a text file that is gone is left out", str(gone_windows))

        # 6. The settings dialog: every page is made and shown with the title and the place of the Windows dialog, the
        # dialogs the pages open are made, the help pages are there, and OK writes every page back without changing a
        # setting (the preferred port mapper is stored as the first one the program offers, as in the Windows dialog).
        def settings_smoke(name, values=None):
            folder = os.path.join(root, name) + os.sep
            shots = os.path.join(root, name + "-shots")
            if values:
                run_ui(exe, folder, home, "--smoke-settings", os.path.join(root, name + "-first"))
                path = folder + "NoxDCPlusPlus.xml"
                xml = open(path, encoding="utf-8").read()
                lines = "".join("\n\t\t<%s type=\"%s\">%s</%s>" % (key, kind, value, key) for key, (kind, value) in values.items())
                open(path, "w", encoding="utf-8", newline="").write(xml.replace("<Settings>", "<Settings>" + lines, 1))
            done = run_ui(exe, folder, home, "--smoke-settings", shots)
            if options.keep and os.path.isdir(shots):
                shutil.copytree(shots, os.path.join(options.keep, name), dirs_exist_ok=True)
            path = os.path.join(shots, "settings.json")
            return done, (json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {})

        top = ["Personal information", "Connectivity", "Downloads", "Sharing", "Appearance", "Notifications", "History", "Advanced", "Experimental", "Plugins"]
        expected_tree = ["Personal information", "Connectivity", "  Manual configuration", "  Bandwidth limiting", "  Proxy", "Downloads",
                         "  Favorites", "  Queue", "Sharing", "  Filtering", "Appearance", "  Styles / User matching", "  Tabs", "  Windows",
                         "Notifications", "History", "  Logs", "Advanced", "  Experts only", "  User commands", "  Security & certificates",
                         "  Search types", "Experimental", "Plugins"]
        assert [t for t in expected_tree if not t.startswith(" ")] == top
        allowed = {"Mapper", "Mapper6"}
        done, report = settings_smoke("settings-default")
        checks.check(len(report.get("pages", [])) == 24 and report.get("tree") == expected_tree, "the settings dialog has the 24 pages of the Windows dialog, in its order",
                     str(report.get("tree"))[:300])
        checks.check(all(page.get("ok") for page in report.get("pages", [])), "each page is made and its title is Settings > ... as in the Windows dialog",
                     str([page["title"] for page in report.get("pages", []) if not page.get("ok")]))
        checks.check(all(page.get("pageHelp", "").startswith("IDH_") for page in report.get("pages", [])), "each page has the id of its help page")
        checks.check(report.get("pages") and not any(page.get("scrollsSideways", True) for page in report["pages"]), "the settings dialog is as wide as its pages need",
                     str([(page["name"], page.get("pageMinimumWidth"), page.get("dialogWidth")) for page in report.get("pages", []) if page.get("scrollsSideways")]))
        checks.check(report.get("pages") and all(page.get("narrowBoxes") == 0 for page in report["pages"]), "the boxes for numbers are wide enough for a port",
                     str([(page["name"], page.get("narrowBoxes")) for page in report.get("pages", []) if page.get("narrowBoxes")]))
        checks.check(report.get("namedControls", 0) > 200 and report.get("nameless") == [], "a screen reader has a name for each control of the pages and their dialogs",
                     "%s: %s" % (report.get("namedControls"), "; ".join(report.get("nameless", [])))[:2000])
        checks.check(report.get("tooLarge") == [], "each dialog of the settings can be made small enough for a small screen", "; ".join(report.get("tooLarge", ["?"])))
        checks.check(all(d.get("ok") for d in report.get("dialogs", [])) and len(report.get("dialogs", [])) >= 8, "the dialogs of the pages and the help pages are made",
                     str([d for d in report.get("dialogs", []) if not d.get("ok")]))
        checks.check(len(report.get("interaction", [])) >= 7 and all(d.get("ok") for d in report.get("interaction", [])),
                     "what the user changes on the Notifications, Logs and connectivity pages is saved by OK, and the addresses to bind to are those of the computer", str(report.get("interaction"))[:300])
        changes = [c for c in report.get("roundTripChanges", []) if c["setting"] not in allowed]
        checks.check(done.returncode == 0 and not changes, "OK with nothing changed leaves every setting as it was", "exit %s: %s" % (done.returncode, str(changes)[:300]))
        languages = report.get("languages", [])
        checks.check(len(languages) > 40 and languages[0] == "Default" and "de: German (Deutsch)" in languages and "en: English (United States)" in languages and report.get("language") == "Default",
                     "the languages of the Windows program can be chosen", "%d: %s" % (len(languages), languages[:12]))

        # The language: the one of the settings is used for the windows, for what Qt says itself and for the core.
        def in_language(name, code, menu_nick="FakeBot"):
            folder = os.path.join(root, name) + os.sep
            os.makedirs(folder)
            with open(folder + "NoxDCPlusPlus.xml", "w", encoding="utf-8", newline="") as file:
                file.write('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus>\n\t<Settings>\n\t\t<Language type="string">%s</Language>\n'
                           '\t</Settings>\n</NoxDCPlusPlus>\n' % code)
            shots = ["--smoke-shot", os.path.join(options.keep, "language-%s.png" % code), "--smoke-shot-extra", os.path.join(options.keep, "language-%s" % code)] if options.keep else []
            done = run_ui(exe, folder, home, "--smoke-hub", url, "--smoke-menu", menu_nick, "--smoke-users", "1", "--smoke-report", report_path, *shots)
            return done, (json.load(open(report_path, encoding="utf-8")) if os.path.exists(report_path) else {})

        done, report = in_language("german", "de")
        actions = report.get("menu", {}).get("actions", [])
        checks.check(done.returncode == 0 and report.get("language") == "de" and report.get("menuBar", [])[:1] == ["&Datei"] and "Private Nachricht senden" in actions,
                     "with German in the settings the windows are in German", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("menuBar"), actions[:8]))
        checks.check(report.get("texts") == ["Einstellungen...", "Freigegeben: %1"], "and so are texts that the Windows program has with other marks around the words", str(report.get("texts")))
        done, report = in_language("hebrew", "he")
        checks.check(done.returncode == 0 and report.get("language") == "he" and report.get("rightToLeft") is True and "&File" not in report.get("menuBar", ["&File"]),
                     "with Hebrew they are laid out from right to left", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("rightToLeft"), report.get("menuBar")))
        done, report = in_language("english", "C")
        checks.check(done.returncode == 0 and report.get("language") == "" and report.get("menuBar", [])[:1] == ["&File"] and report.get("rightToLeft") is False,
                     "and in English with English there", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("menuBar"), report.get("rightToLeft")))

        # the same with values that are not the defaults
        done, report = settings_smoke("settings-values", {
            "LogDirectory": ("string", os.path.join(root, "logs") + os.sep),
            "TimeStampsFormat": ("string", "%H:%M:%S"),
            "BufferSize": ("int", 2048),
            "SettingsSaveInterval": ("int", 17),
            "AutoFollow": ("int", 0),
            "MaxPMWindows": ("int", 23),
            "MinimizeToTray": ("int", 1),
            "LogMainChat": ("int", 0),
            "SetMinislotSize": ("int", 128),
            "AutoSearchInterval": ("int", 180),
            "HubLastLogLines": ("int", 42),
            "SearchHistory": ("int", 7),
            "MinMessageLines": ("int", 2),
        })
        changes = [c for c in report.get("roundTripChanges", []) if c["setting"] not in allowed]
        checks.check(done.returncode == 0 and len(report.get("pages", [])) == 24 and not changes, "and with values that are not the defaults",
                     "exit %s: %s %s" % (done.returncode, str(changes)[:300], str([d for d in report.get("interaction", []) + report.get("dialogs", []) + report.get("pages", []) if not d.get("ok")])[:400]))

        # 7. The windows that are tabs: favorite hubs (list, groups, move, properties, remove), public hubs (a list fetched
        # from a local server, sort, filter, connect, add to favorites). The program drives its own windows
        # (--smoke-frames) and says what it found; the pictures are kept for a look.
        hublist = HUBLIST_XML.encode("utf-8")

        class HubListHandler(BaseHTTPRequestHandler):
            def do_GET(self):
                self.send_response(200)
                self.send_header("Content-Type", "text/xml")
                self.send_header("Content-Length", str(len(hublist)))
                self.end_headers()
                self.wfile.write(hublist)

            def log_message(self, *args):
                pass

        server = HTTPServer(("127.0.0.1", 0), HubListHandler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            folder = os.path.join(root, "frames") + os.sep
            shots = os.path.join(root, "frames-shots")
            hub.pms.clear()
            # The country database comes from a local HTTPS server (never from the internet).
            geo_server, geo_ca = geoip_server(root)
            geo_args = ["--smoke-geo-url", "https://127.0.0.1:%d" % geo_server.server_address[1]] if geo_server else []
            checks.check(geo_server is not None, "the local server of the country database is up (openssl and the test database are there)")
            plugin_args = ["--smoke-plugin", plugin] if plugin else []
            checks.check(bool(plugin), "the package of the example plugin is there (the build packs it as test/hello.dcext2)")
            done = run_ui(exe, folder, home, "--smoke-frames", shots, "--smoke-hublist", "http://127.0.0.1:%d/hublist.xml" % server.server_address[1],
                          "--smoke-frames-hub", url, *geo_args, *plugin_args, timeout=180, env_extra={"SSL_CERT_FILE": geo_ca} if geo_ca else None)
            if geo_server:
                geo_server.shutdown()
            path = os.path.join(shots, "frames.json")
            report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
            if not report:
                # A sanitizer report starts at its first line; the end of it is only the legend of the shadow bytes.
                found = [i for i in (done.stderr.find("runtime error"), done.stderr.find("ERROR: AddressSanitizer")) if i >= 0]
                detail = done.stderr[min(found):min(found) + 2500] if found else done.stderr[-1600:]
                checks.check(False, "the windows that are tabs ran their self-test", "exit %s: %s" % (done.returncode, detail))
            for entry in report.get("checks", []):
                checks.check(entry["ok"], entry["name"], entry.get("detail", ""))
            checks.check(any(p.endswith("> a word in private") and p.startswith("$To: FakeBot From: " + NICK) for p in hub.pms),
                         "hub commands: the hub got the text of /pm, addressed to the user", str(hub.pms))
            away = [p for p in hub.pms if p.startswith("$To: Alice From: " + NICK) and "> smokeaway" in p]
            checks.check(len(away) == 1, "away: the hub got the away message once, addressed to the user who wrote", str(hub.pms))
            # The message outbox: what was queued while the user was away goes out once he is back, in order; what was
            # canceled, or refused, never does.
            sent = [p for p in hub.pms if p.startswith("$To: Bob From: " + NICK)]
            words = [next((w for w in ("outboxfirst", "outboxlater", "outboxsecond", "outboxcancel", "outboxthird", "outboxfourth")
                           if p.endswith("> " + w)), None) for p in sent]
            checks.check(words == ["outboxfirst", "outboxsecond", "outboxthird", "outboxfourth"],
                         "outbox: the hub got the messages in the order they were written, and none of those that were refused or canceled", str(sent))
            if options.keep and os.path.isdir(shots):
                shutil.copytree(shots, options.keep, dirs_exist_ok=True)
        finally:
            server.shutdown()
    finally:
        hub.close()
        hub_b.close()
        hub_c.close()
        shutil.rmtree(root, ignore_errors=True)

    print("%s: %d check(s) failed" % ("FAILED" if checks.failed else "OK", checks.failed))
    return 1 if checks.failed else 0


if __name__ == "__main__":
    sys.exit(main())
