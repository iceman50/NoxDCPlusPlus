#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""End-to-end check of noxdcpp, the desktop interface, without a display (Qt's offscreen platform).

The program opens a fake NMDC hub in its own window, says a line, waits for the hub to send it back, and
reports what the windows show (the program's own --smoke-hub self-test), including the private chat the hub
starts with a private message, the answer to it, the menu of a user, and what the settings say about private
messages. Also: the picture it takes, that the
hub is remembered for the next start, that SIGTERM closes it as a click on the close button does, and that a
second copy on the same profile hands its links over to the first and ends (a copy with another profile does not).

    python3 ui_smoke.py --ui ~/nox-build/bin/noxdcpp

The parts of the test have hubs and profiles of their own and run at the same time; --part runs only some of them.
"""
import argparse
import concurrent.futures
import hashlib
import importlib.util
import json
import mmap
import os
import io
import re
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import zipfile
from http.server import BaseHTTPRequestHandler, HTTPServer

# The test folder is in the source tree: it must not get a __pycache__.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402
from daemon_smoke import Checks, FakeNmdcHub, wait_for  # noqa: E402

NICK = "WinTester"
SAY = "hello from the window, see http://example.org/page."
WELCOME_PM = "a private word from the bot, see http://example.org/pm."
PM_SAY = "an answer in private"
# How Qt says what it has to say, and what it says when the program uses it in a wrong way ("QObject::connect: ...", "QPainter::begin: ...",
# "QSortFilterProxyModel: ..."). What it says of the desktop has names in small letters in front ("qt.qpa. ...").
QT_SAYS = "Qt %{type}: %{if-category}%{category}: %{endif}%{message}"
QT_COMPLAINS = re.compile(r"^Qt (?:warning|critical): (?!QStandardPaths)Q[A-Z]\w*:.*", re.M)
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
    """A local HTTPS server that has the country database the way MaxMind and a hosting site serve it. Returns (server, certificate file)
    or (None, None) without the openssl program."""
    if not shutil.which("openssl") or not os.path.exists(GEOIP_FIXTURE):
        return None, None
    with open(GEOIP_FIXTURE, "rb") as file:
        database = file.read()
    archive = io.BytesIO()
    with tarfile.open(fileobj=archive, mode="w:gz") as tar:
        entry = tarfile.TarInfo("GeoLite2-Country_20261010/GeoLite2-Country.mmdb")
        entry.size = len(database)
        tar.addfile(entry, io.BytesIO(database))
    return program.https_server(folder, {"/GeoLite2-Country.mmdb": database, "/GeoLite2-Country.tar.gz": archive.getvalue(),
                                         "/not-a-database.mmdb": b"this is not a country database\n" * 100})


def plugin_server(folder, package):
    """A local HTTPS server that has lists of plugins for the plugin browser, made with the tool that people make theirs with, and the package of the
    example plugin. Returns (server, certificate file, the public key of its plugins.xml), or nothing of it without the openssl program."""
    if not program.openssl() or not package:
        return None, None, None
    os.makedirs(folder)
    place = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "sdk", "dcapi2", "tools", "make-plugin-list.py")
    spec = importlib.util.spec_from_file_location("make_plugin_list", place)
    tool = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(tool)
    tool.openssl = program.openssl
    files = {}
    server, ca = program.https_server(folder, files)
    address = "https://127.0.0.1:%d/" % server.server_address[1]

    hello, later = tool.Path(folder) / "hello.dcext2", tool.Path(folder) / "hello-1.1.0.dcext2"
    shutil.copyfile(package, hello)
    with zipfile.ZipFile(hello) as source, zipfile.ZipFile(later, "w", zipfile.ZIP_DEFLATED) as out:
        for item in source.infolist():
            out.writestr(item.filename, source.read(item).replace(b"<Version>1.0.0<", b"<Version>1.1.0<") if item.filename == "info.xml" else source.read(item))
    data = hello.read_bytes()
    size, digest = 'Size="%d"' % len(data), hashlib.sha256(data).hexdigest()
    first, second = tool.entry(hello, address)[1], tool.entry(later, address)[1]
    here, elsewhere = ("pe-x64", "elf-x64") if program.WINDOWS else ("elf-x64", "pe-x64")

    def variant(number, name, **changes):
        """The entry of the example, as that of another plugin."""
        text = first.replace("3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0a14", "3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0b%02d" % number).replace("<Name>Hello<", "<Name>%s<" % name)
        for what, value in changes.items():
            old = {"platform": "<Platform>%s<" % here, "api": "<ApiVersion>2.0<", "digest": digest, "size": size, "file": "hello.dcext2", "scheme": "https://127", "version": "<Version>1.0.0<"}[what]
            assert old in text, old
            text = text.replace(old, value)
        return text

    def made(name, *entries):
        return ('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<PluginList Format="1">\n\t<Name>%s</Name>\n\t<Date>2027-01-01</Date>\n%s\n</PluginList>\n'
                % (name, "\n".join(entries))).encode("utf-8")

    def slow(handler):
        """Sends half of the package, and then nothing more."""
        handler.send_response(200)
        handler.send_header("Content-Length", str(len(data)))
        handler.end_headers()
        handler.wfile.write(data[:len(data) // 2])
        handler.wfile.flush()
        time.sleep(30)

    key = tool.Path(folder) / "plugins-key.pem"
    key.write_bytes(tool.run("genpkey", "-algorithm", "ed25519"))
    official = tool.sign(made("Plugins of the test", first, variant(1, "Elsewhere", platform="<Platform>%s<" % elsewhere), variant(2, "Future", api="<ApiVersion>3.0<")), key)
    files.update({
        "/hello.dcext2": data, "/hello-1.1.0.dcext2": later.read_bytes(), "/slow.dcext2": slow,
        "/plugins.xml": official, "/changed.xml": official.replace(b"a count of chat messages", b"a count of chat massages"),
        "/others/plugins.xml": made("Plugins of somebody", second, variant(3, "Another file", digest="0" * 64), variant(4, "Too short", size='Size="%d"' % (len(data) - 100)),
                                    variant(6, "Not there", file="nothing.dcext2"), variant(7, "Slow", file="slow.dcext2"), variant(8, "Not secure", scheme="http://127"),
                                    variant(9, "No version", version="<Version><")),
        "/asks.xml": made("Plugins that ask", first.replace("\t\t\t<Capability>chat.write</Capability>\n", ""), variant(5, "Liar")),
        "/page.html": b"<!DOCTYPE html><html><body>Not a list</body></html>"})
    return server, ca, tool.public_half(key)


def has_sanitizers(exe):
    """Whether a program was built with AddressSanitizer or ThreadSanitizer."""
    if program.WINDOWS:
        return os.path.exists(os.path.join(os.path.dirname(exe), "libclang_rt.asan_dynamic-x86_64.dll"))
    with open(exe, "rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as content:
        return content.find(b"__asan_init") >= 0 or content.find(b"__tsan_init") >= 0


class Trial:
    """What a part of the test works with: its checks, and a folder and hubs of its own."""

    def __init__(self, options, name):
        self.exe, self.platform, self.plugin, self.keep, self.fonts = options.exe, options.platform, options.plugin, options.keep, options.fonts
        self.checks = Checks()
        self.check = self.checks.check
        self.root = tempfile.mkdtemp(prefix="noxdcpp-smoke-")
        self.home = os.path.join(self.root, "home")
        os.makedirs(self.home)
        self.report_path = os.path.join(self.root, "report.json")
        self.hubs = []
        self.logs, self.name, self.runs, self.slower = options.logs, name, 0, options.slower
        # A build with the sanitizers: they tell of a crash themselves. (On Windows it also comes without the file that a crash log needs.)
        self.checking = has_sanitizers(options.exe)

    def hub(self, **how):
        """A hub, and its address."""
        hub = FakeNmdcHub(**how)
        self.hubs.append(hub)
        return hub, "dchub://127.0.0.1:%d" % hub.port

    def command(self, profile, *args):
        return [self.exe, "--config", profile, "--nick", NICK, "--passive", *args]

    def environment(self, **more):
        # NOX_SMOKE_TRACE makes a self-test say each check as it is made: when the program hangs, the end of its output
        # names the one it was at.
        # (The texts that are looked for are the English ones, whatever the language of the computer.)
        # (Without a console, on Windows, Qt says what it has to say only to a debugger.)
        # (A program with the sanitizers ends at the first thing that is undefined, so that no part of the test passes with one.)
        return program.environment(self.home, QT_QPA_PLATFORM=self.platform, QT_FORCE_STDERR_LOGGING="1", QT_MESSAGE_PATTERN=QT_SAYS, NOX_SMOKE_TRACE="1",
                                   NOX_SMOKE_SLOWER=str(self.slower), UBSAN_OPTIONS="halt_on_error=1", **self.fonts, **more)

    def start(self, profile, *args):
        return program.start(self.command(profile, *args), self.environment(), stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def run(self, profile, *args, timeout=60, env_extra=None):
        # (A run that ends without a report must not be taken for the one before it.)
        if os.path.exists(self.report_path):
            os.remove(self.report_path)
        log = os.path.join(profile, "CrashLog.txt")
        before = os.stat(log).st_mtime_ns if os.path.exists(log) else None
        done = program.run(self.command(profile, *args), self.environment(**(env_extra or {})), timeout * self.slower)
        self.runs += 1
        if self.logs:
            with open(os.path.join(self.logs, "%s-%d.txt" % (self.name, self.runs)), "w", encoding="utf-8") as said:
                said.write("exit %s\n%s" % (done.returncode, done.stderr))
        if os.path.exists(log) and os.stat(log).st_mtime_ns != before:
            # A crash that the test did not ask for: what the log says of it is the first thing to know.
            self.check(False, "the program does not crash", open(log, encoding="utf-8", errors="replace").read())
        complaints = sorted(set(QT_COMPLAINS.findall(done.stderr)))
        self.check(not complaints, "%s, run %d: the program uses Qt as it is meant" % (self.name, self.runs), "; ".join(complaints[:5]))
        return done

    def report(self):
        return json.load(open(self.report_path, encoding="utf-8")) if os.path.exists(self.report_path) else {}

    def close(self):
        program.stop_what_still_runs()
        for hub in self.hubs:
            hub.close()
        shutil.rmtree(self.root, ignore_errors=True)


def a_hub_and_the_next_starts(trial):
    """A hub in a window; the next start; a second copy; the end; a crash."""
    hub, url = trial.hub(welcome_pm=WELCOME_PM)
    hub_b, _ = trial.hub()
    hub_c, _ = trial.hub()
    profile = os.path.join(trial.root, "profile") + os.sep
    shot_path = os.path.join(trial.root, "window.png")

    # 1. Open the hub, say a line, take the picture.
    done = trial.run(profile, "--smoke-hub", url, "--smoke-say", SAY, "--smoke-pm", PM_SAY, "--smoke-menu", "FakeBot", "--smoke-users", "1",
                  "--smoke-report", trial.report_path, "--smoke-shot", shot_path, "--smoke-timeout", str(30 * trial.slower))
    trial.check(done.returncode == 0, "the self-test ends well", "exit %s: %s" % (done.returncode, done.stderr[-400:]))
    report = trial.report()
    trial.check(report.get("ok") is True, "the report says ok", report.get("why", "no report"))
    trial.check(report.get("platform") == trial.platform, "ran on the %s platform" % trial.platform, str(report.get("platform")))
    trial.check(report.get("hubName") == "FakeHub", "the hub's name is the tab's title", str(report.get("hubName")))
    nicks = [u["nick"] for u in report.get("users", [])]
    trial.check("FakeBot" in nicks, "the hub's users are listed", str(nicks))
    chat = "\n".join(report.get("chat", []))
    trial.check("<FakeBot> hello from the hub" in chat, "the hub's chat line is shown", chat[-300:])
    trial.check(SAY in chat, "the line we said comes back from the hub and is shown", chat[-300:])
    trial.check(any(c.endswith(SAY) and "] <" in c and "<FakeBot>" not in c for c in report.get("chat", [])),
                 "our line is shown with our nick", chat[-300:])
    trial.check(any(("<" + NICK + ">") in c for c in report.get("chat", [])), "and the nick is the one we chose", chat[-300:])
    trial.check(len(hub.chat) == 1 and hub.chat[0].endswith("> " + SAY), "the hub got the line once", str(hub.chat))
    trial.check(hub.nicks == [NICK], "one connection was made, with the nick asked for", str(hub.nicks))
    trial.check("Connected" in report.get("summary", "") and "user" in report.get("summary", ""), "the summary names the state and users",
                 report.get("summary", ""))
    errors = [line for line in report.get("log", []) if " ERROR " in line]
    trial.check(not errors, "no errors in the log", "; ".join(errors[:3]))
    png = open(shot_path, "rb").read() if os.path.exists(shot_path) else b""
    pms = report.get("privateChats", [])
    pm = pms[0] if pms else {}
    pm_text = "\n".join(pm.get("chat", []))
    trial.check(len(pms) == 1 and pm.get("nick") == "FakeBot", "the private message of the hub opens one private chat with its sender", str(pms)[:300])
    trial.check(WELCOME_PM in pm_text and "<FakeBot>" in pm_text, "the private chat shows what the user wrote", pm_text[-300:])
    trial.check(PM_SAY in pm_text and "<" + NICK + ">" in pm_text, "and what we answered, with our nick", pm_text[-300:])
    menu = report.get("menu", {})
    trial.check(menu.get("unreadBefore") == 1, "the message that opened the chat was unread until the user looked", str(menu.get("unreadBefore")))
    trial.check(pm.get("unread") == 0, "and \"Send private message\" in the menu shows the chat that is open (nothing is unread)", str(pm.get("unread")))
    trial.check(report.get("hubsText") == "1/0/0", "the status bar counts hubs, not the private chats that are open", str(report.get("hubsText")))
    trial.check(pm.get("hub") == url, "the chat is with the user in the hub it came through", str(pm.get("hub")))
    trial.check(len(hub.pms) == 1 and hub.pms[0] == "$To: FakeBot From: " + NICK + " $<" + NICK + "> " + PM_SAY,
                 "the hub got our private message once, addressed to the user", str(hub.pms))
    trial.check(WELCOME_PM not in chat and PM_SAY not in chat, "the private messages are not in the chat of the hub", chat[-300:])
    actions = menu.get("actions", [])
    for wanted in ("Send private message", "Copy", "Add To Favorites", "Ignore chat", "Grant extra slot"):
        trial.check(wanted in actions, "the menu of a user has: " + wanted, str(actions))
    trial.check(menu.get("copy", [])[:1] == ["Nick"] and menu.get("clipboard") == "FakeBot", "Copy > Nick puts the nick on the clipboard", str(menu.get("clipboard")))
    trial.check(menu.get("favorite") == ["Add To Favorites", "Remove From Favorites"], "a favorite user can be added and removed again", str(menu.get("favorite")))
    trial.check(menu.get("ignore") == ["Ignore chat", "Un-ignore chat"], "a user can be ignored and un-ignored again", str(menu.get("ignore")))
    trial.check(png[:8] == b"\x89PNG\r\n\x1a\n" and len(png) > 8000, "the picture of the window is a real PNG", "%d bytes" % len(png))
    trial.check(os.path.exists(profile + "qt-ui.ini"), "the window's place is saved with the profile")
    settings = open(profile + "NoxDCPlusPlus.xml", encoding="utf-8").read() if os.path.exists(profile + "NoxDCPlusPlus.xml") else ""
    trial.check(">" + NICK + "<" in settings, "the nick is saved in the profile", settings[:200])
    trial.check("IncomingConnections" not in settings and "AutoDetectIncomingConnection" not in settings,
                 "--passive leaves the profile's connection settings as they were", settings[:400])

    # 2. The hub is remembered: the next start has it open without being asked, and does not open a second one.
    hub.nicks.clear()
    done = trial.run(profile, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    report = trial.report()
    trial.check(done.returncode == 0 and report.get("ok") is True, "the second start works", "exit %s" % done.returncode)
    trial.check(report.get("hubs") == [url], "the hub of last time is open once", str(report.get("hubs")))
    trial.check(len(hub.nicks) == 1, "and connected once", str(hub.nicks))

    # 3. A second copy on the profile hands over its links and ends, and the first goes on; a copy with another
    # profile folder is not the one a link is for; SIGTERM closes the first as the close button does.
    hub.nicks.clear()
    first = trial.start(profile)
    try:
        wait_for(lambda: len(hub.nicks) >= 1, 30, "the remembered hub to connect")
        trial.check(True, "a plain start opens the remembered hub")
        second = trial.run(profile)
        trial.check(second.returncode == 0 and "already using" not in second.stderr and first.poll() is None,
                     "a second copy on the profile ends at once, without an error, and the first goes on", "exit %s: %s" % (second.returncode, second.stderr[-200:]))
        second = trial.run(profile, "dchub://127.0.0.1:%d" % hub_b.port, "file:///etc/hostname")
        wait_for(lambda: len(hub_b.nicks) >= 1, 30, "the link of the second copy to be opened by the first")
        trial.check(second.returncode == 0 and hub_b.nicks == [NICK] and first.poll() is None,
                     "the link that a second copy was given is opened by the first", "exit %s: %s %s" % (second.returncode, hub_b.nicks, second.stderr[-200:]))
        trial.check("not a link" in second.stderr and hub.nicks == [NICK], "what is not a link is ignored, and the hub that was open is not opened again", second.stderr[-200:] + str(hub.nicks))
        second = trial.run(profile, "--connect", "dchub://127.0.0.1:%d" % hub_b.port)
        trial.check(second.returncode == 0 and hub_b.nicks == [NICK], "the hub of --connect goes to the first too (an open hub is shown, not opened again)", "exit %s: %s" % (second.returncode, hub_b.nicks))
        profile_two = os.path.join(trial.root, "profile-two") + os.sep
        third = trial.start(profile_two, "dchub://127.0.0.1:%d" % hub_c.port)
        try:
            wait_for(lambda: len(hub_c.nicks) >= 1, 30, "the link of a first start to be opened")
            trial.check(hub_c.nicks == [NICK] and len(hub_b.nicks) == 1 and third.poll() is None,
                         "a copy with another profile folder opens its own link, and does not hand it to the first", str(hub_c.nicks))
        finally:
            if third.poll() is None:
                program.end(third)
                program.wait_or_kill(third, 20)
        program.end(first)
        code = program.wait_or_kill(first, 20)
        trial.check(code == 0, "SIGTERM closes the window and ends the program", "exit %s" % code)
    finally:
        if first.poll() is None:
            first.kill()
            first.wait()

    # 4. And the profile is free again.
    done = trial.run(profile, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    trial.check(done.returncode == 0, "the profile can be used again", "exit %s: %s" % (done.returncode, done.stderr[-200:]))

    # 4a. A crash leaves CrashLog.txt in the profile, with the version and the stack, and the program ends by the signal as
    # it would without it. (The signal is sent here; an error of the program's own does the same.)
    if trial.checking:
        trial.check(True, "the crash log is skipped: a program built with a sanitizer tells of a crash itself")
        return
    hub.nicks.clear()
    crashing = trial.start(profile)
    try:
        wait_for(lambda: len(hub.nicks) >= 1, 30, "the hub to connect")
        program.crash(crashing)
        _, said = crashing.communicate(timeout=20)
    finally:
        if crashing.poll() is None:
            crashing.kill()
            crashing.wait()
    if "Sanitizer" in said:
        trial.check(True, "the crash log is skipped: a program built with a sanitizer tells of a crash itself")
    else:
        crash_path = profile + "CrashLog.txt"
        crash = open(crash_path, encoding="utf-8").read() if os.path.exists(crash_path) else ""
        trial.check(crashing.returncode == program.CRASHED, "a crash ends the program by its signal", "exit %s" % crashing.returncode)
        signal_line = "Exception code: c0000005 (Access violation), reading address 0x" if program.WINDOWS else "Signal: 11 (Segmentation fault)\n"
        trial.check(re.match(r"NoxDC\+\+ has crashed on %s at \d\d:\d\d:\d\d\.\n" % time.strftime("%Y-%m-%d"), crash) is not None and "NoxDC++ version: " in crash
                     and signal_line in crash and "\nSystem: " in crash and crash.endswith("Information about the crash has been written.\n"),
                     "and CrashLog.txt says when, which version and which signal", crash[:600])
        if program.WINDOWS:
            trial.check(re.search(r"^NoxDCPlusPlus\.exe\+0x[0-9a-f]+ \[0x[0-9a-f]+\]$", crash, re.M) is not None
                        and re.search(r"^NoxDCPlusPlus\.exe: .*MainWindow\.cpp \(\d+(:\d+)?\), function: .*MainWindow", crash, re.M) is not None and re.search(r"^ntdll\.dll", crash, re.M | re.I) is not None,
                        "with the stack, where the functions of the program have their names", crash[-1500:])
        else:
            trial.check(re.search(r"^noxdcpp\(main\+0x[0-9a-f]+\) \[0x[0-9a-f]+\]$", crash, re.M) is not None and "libQt6Core" in crash,
                        "with the stack, where the functions of the program have their names", crash[-1500:])
            trial.check(os.path.exists(crash_path) and os.stat(crash_path).st_mode & 0o777 == 0o600 and crash_path in said, "it is for the user alone, and the terminal says where it is", said[-300:])
        done = trial.run(profile, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
        trial.check(done.returncode == 0 and open(crash_path, encoding="utf-8").read() == crash, "the next start is a normal one, and the log stays", "exit %s: %s" % (done.returncode, done.stderr[-200:]))


def crashes(trial):
    """The ways a program can crash: how it ends then, and what its log has."""
    said = "a crash on purpose"
    if program.WINDOWS:
        aborted = (0x40000015, "Exception code: 40000015 (Aborted)\n")
        thrown = (0x40000015, "Message: Exception std::runtime_error: " + said + "\n")
        full = (0xC00000FD, "Exception code: c00000fd (Stack overflow)\n")
        damaged = (0xC0000374, "Exception code: c0000374 (Damaged heap)\n")
        kinds = {"fatal": (0x40000015, "Message: " + said + "\n", "crashSmoke"),
                 "nowhere": (0xC0000005, "Exception code: c0000005 (Access violation), running address 0x0\n", "crashSmoke"),
                 "divide": (0xC0000094, "Exception code: c0000094 (Division by zero)\n", "divide"),
                 # (Windows has a code of its own for a crash in a function that it called.)
                 "callback": (0xC000041D, "Exception code: c0000005 (Access violation), writing address 0x0\n", "crashingProcedure"),
                 "stack-thread": (*full, "fillStack"), "heap-thread": (*damaged, "damageHeap")}
    else:
        # (What an exception says is in the output of the program, and only the first thread has a stack to spare for this.)
        aborted = thrown = damaged = (-int(signal.SIGABRT), "Signal: 6 (Aborted)\n")
        full = (-int(signal.SIGSEGV), "Signal: 11 (Segmentation fault), address 0x")
        kinds = {"fatal": (*aborted, "crashSmoke"), "nowhere": (*full, "crashSmoke"), "divide": (-int(signal.SIGFPE), "Signal: 8 (Arithmetic error)", "divide")}
    kinds.update({"stack": (*full, "fillStack"), "heap": (*damaged, "damageHeap"), "abort": (*aborted, "crashSmoke"), "throw": (*thrown, "throwError"),
                  "throw-thread": (*thrown, "throwError"), "terminate": (*thrown, "throwWhereNoneMayLeave")})

    def crash(kind):
        profile = os.path.join(trial.root, kind) + os.sep
        done = program.run(trial.command(profile, "--smoke-crash", kind), trial.environment(), 90)
        path = profile + "CrashLog.txt"
        return kind, done, open(path, encoding="utf-8", errors="replace").read() if os.path.exists(path) else "(no crash log)"

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for kind, done, log in pool.map(crash, kinds):
            code, words, function = kinds[kind]
            if "Sanitizer" in done.stderr or (trial.checking and (done.returncode in (0xC0000409, 0xC0000602) if program.WINDOWS else done.returncode != 0)):
                # (Two more codes: the C library of that build ends a program that gives up without asking it.)
                trial.check(True, "crash \"%s\": left to the sanitizer" % kind)
                continue
            detail = "exit %s: %s ... %s" % (hex(done.returncode) if program.WINDOWS else done.returncode, log, done.stderr[-300:])
            trial.check(done.returncode == code, "crash \"%s\": the program ends as Windows or Linux ends it" % kind, detail)
            trial.check(words in log and log.endswith("Information about the crash has been written.\n"), "crash \"%s\": the log is complete and says what it was" % kind, detail)
            # (A function that the compiler made a part of another one has the place in the source that it was taken from.)
            place = r"^NoxDCPlusPlus\.exe: test/ui/CrashSmoke\.cpp \(\d+:\d+\), function: " if function != "crashSmoke" else r"^NoxDCPlusPlus\.exe: \S+ \(\d+:\d+\), .*crashSmoke\("
            trial.check(function in log and (not program.WINDOWS or re.search(place, log, re.M) is not None), "crash \"%s\": and where" % kind, detail)


def libraries(trial):
    """What lies beside the program, where a download can have put it, is not taken for a part of the program."""
    if not program.WINDOWS:
        trial.check(True, "libraries: only Windows looks for them beside a program")
        return
    # What the program loads, and what those load in turn. (A file that is no library ends the program at its start, if it is taken for one.)
    names = {name.lower() for name in program.libraries_of(trial.exe) if not name.lower().startswith("api-ms-")}
    if "qt6core.dll" in names:
        trial.check(True, "libraries: the build for the checks has its own beside it")
        return
    folder = os.path.join(trial.root, "beside")
    os.makedirs(folder)
    exe = shutil.copy(trial.exe, folder)
    trial.check({"kernel32.dll", "version.dll", "winmm.dll"} <= names, "libraries: the table of the program is read", str(sorted(names)))
    # (Windows loads several at a time. Which one of its own asks for another one first, and so has it looked for beside the program, is a matter of luck.)
    needed, named = program.libraries_at_the_start(trial.exe), program.libraries_from_windows(trial.exe)
    trial.check({"dxgi.dll", "version.dll"} <= needed and needed <= named, "libraries: the manifest names each one that is needed at the start", "missing: %s" % sorted(needed - named))
    names |= {"umpdc.dll", "srvcli.dll", "netutils.dll", "sspicli.dll", "cryptbase.dll", "wkscli.dll", "samcli.dll", "powrprof.dll", "profapi.dll", "dbghelp.dll",
              "cryptsp.dll", "logoncli.dll", "browcli.dll", "schedcli.dll", "dsrole.dll", "winsta.dll", "winmmbase.dll", "msasn1.dll", "dpapi.dll", "wldp.dll", "devobj.dll",
              "windows.storage.dll", "wintypes.dll", "coremessaging.dll", "textshaping.dll", "propsys.dll", "explorerframe.dll", "iphlpapi.dll", "dnsapi.dll", "mswsock.dll",
              "rasadhlp.dll", "fwpuclnt.dll", "dxcore.dll", "directxdatabasehelper.dll", "d3d10warp.dll", "dcomp.dll", "uiautomationcore.dll", "bcrypt.dll", "cfgmgr32.dll"}
    for name in names:
        with open(os.path.join(folder, name), "w") as out:
            out.write("not a library")
    done = program.run([exe, "--config", os.path.join(trial.root, "profile-beside") + os.sep, "--nick", NICK, "--passive", "--smoke-crash", "none"], trial.environment(), 60, cwd=folder)
    trial.check(done.returncode == 3 and "there is no crash" in done.stderr, "libraries: with files of their names beside it the program starts with those of Windows",
                "exit %s: %s" % (hex(done.returncode), done.stderr[-500:]))


def import_of_the_settings(trial):
    """The settings of DC++."""
    _, url = trial.hub(welcome_pm=WELCOME_PM)

    # 4b. --import brings the settings of DC++ over before the profile is read, and says what it copied; a folder
    # without settings of DC++ is said so, and the program goes on. (On a display it asks: here it answers for itself.)
    old_dc = os.path.join(trial.root, "dc-old") + os.sep
    os.makedirs(old_dc)
    open(old_dc + "DCPlusPlus.xml", "w", encoding="utf-8", newline="").write(
        '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<DCPlusPlus><Settings><Description type="string">imported from dc++</Description></Settings></DCPlusPlus>\n')
    imported = os.path.join(trial.root, "imported") + os.sep
    done = trial.run(imported, "--import", old_dc, "--smoke-import-auto", "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    saved = open(imported + "NoxDCPlusPlus.xml", encoding="utf-8").read() if os.path.exists(imported + "NoxDCPlusPlus.xml") else ""
    trial.check(done.returncode == 0 and "imported from dc++" in saved, "--import copies the settings of DC++ into the new profile, and the program starts",
                 "exit %s: %s" % (done.returncode, done.stderr[-300:]))
    trial.check("Copied from" in done.stderr and os.listdir(old_dc) == ["DCPlusPlus.xml"], "and says what it copied, leaving the folder of DC++ as it was", done.stderr[-300:])
    missing = os.path.join(trial.root, "no-dc") + os.sep
    os.makedirs(missing)
    done = trial.run(os.path.join(trial.root, "imported-none") + os.sep, "--import", missing, "--smoke-import-auto", "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    trial.check(done.returncode == 0 and "no DC++ settings" in done.stderr, "--import with a folder that has no settings says so, and the program goes on", "exit %s: %s" % (done.returncode, done.stderr[-300:]))
    if not program.WINDOWS:
        return
    # The words with which the older program starts itself again for this. What a link brings stands behind "--", and gives no orders.
    again = os.path.join(trial.root, "imported-none") + os.sep
    asked = ["--smoke-import-auto", "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path]
    done = trial.run(again, *asked, "--", "/import", old_dc, "/replace")
    trial.check(done.returncode == 0 and "imported from dc++" not in open(again + "NoxDCPlusPlus.xml", encoding="utf-8").read(), "/import behind \"--\", where a link stands, does nothing",
                "exit %s: %s" % (done.returncode, done.stderr[-300:]))
    done = trial.run(again, "/Import", old_dc, "/replace", *asked)
    trial.check(done.returncode == 0 and "imported from dc++" in open(again + "NoxDCPlusPlus.xml", encoding="utf-8").read(), "/import and /replace, as the older program says it, replace the settings",
                "exit %s: %s" % (done.returncode, done.stderr[-300:]))


def with_settings(trial, url, name, values):
    """A profile that has these settings meets a hub that sends a private message."""
    folder = os.path.join(trial.root, name) + os.sep
    trial.run(folder, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    path = folder + "NoxDCPlusPlus.xml"
    xml = open(path, encoding="utf-8").read()
    # The window of the first run's private message would be restored (as in the older Windows program): not wanted here.
    xml = re.sub(r'<Window Id="PM"\s*/>|<Window Id="PM">.*?</Window>', "", xml, flags=re.S)
    lines = "".join("\n\t\t<%s type=\"int\">1</%s>" % (key, key) if value else "\n\t\t<%s type=\"int\">0</%s>" % (key, key) for key, value in values.items())
    open(path, "w", encoding="utf-8", newline="").write(xml.replace("<Settings>", "<Settings>" + lines, 1))
    done = trial.run(folder, "--smoke-hub", url, "--smoke-say", SAY, "--smoke-users", "1", "--smoke-report", trial.report_path)
    report = trial.report()
    return done, report, "\n".join(report.get("chat", []))


def windows_of_private_messages(trial):
    """Whether a private message gets a window."""
    _, url = trial.hub(welcome_pm=WELCOME_PM)

    # 5. The settings decide whether a private message gets a window: with the "open a window" settings off it is
    # shown in the chat of the hub it came through; with "ignore" on, it is not shown at all (a note says so).
    done, report, chat = with_settings(trial, url, "popups-off", { "PopupPMs": 0, "PopupHubPms": 0, "PopupBotPms": 0 })
    trial.check(done.returncode == 0 and report.get("privateChats") == [], "with the settings off a private message opens no window",
                 "exit %s: %s" % (done.returncode, str(report.get("privateChats"))[:200]))
    trial.check("Private message from FakeBot: " + WELCOME_PM in chat, "and is shown in the chat of the hub", chat[-300:])
    done, report, chat = with_settings(trial, url, "ignore-bots", { "IgnoreHubPms": 1, "IgnoreBotPms": 1 })
    trial.check(done.returncode == 0 and report.get("privateChats") == [], "with ignoring on a private message of a hub or bot opens no window",
                 "exit %s: %s" % (done.returncode, str(report.get("privateChats"))[:200]))
    trial.check("Ignored message from FakeBot: " + WELCOME_PM in "\n".join(report.get("status", [])) and "Ignored message" not in chat,
                 "and the status row (not the chat) says it was ignored", str(report.get("status"))[-300:])


def notifications(trial):
    """What is told by a balloon."""
    _, url = trial.hub(welcome_pm=WELCOME_PM)

    # 5a. The balloons of the notifications (the status bar tells them here: there is no tray): with the settings on,
    # a private message that opens a window, the message, and the chat say so; with the default settings the first two do not.
    done, report, chat = with_settings(trial, url, "balloons-on", { "BalloonPM": 1, "BalloonPMWindow": 1, "BalloonMainChat": 1 })
    balloons = "\n".join(report.get("balloons", []))
    trial.check(done.returncode == 0 and "Private message window opened" in balloons and WELCOME_PM in balloons, "a private message that opens a window is told (balloon setting on)", balloons[-300:])
    trial.check("Private message received" in balloons and "Main chat message received" in balloons, "and so are the message and the chat of the hub", balloons[-300:])
    done, report, chat = with_settings(trial, url, "balloons-default", {})
    balloons = "\n".join(report.get("balloons", []))
    trial.check(done.returncode == 0 and "Private message" not in balloons, "with the default settings a private message is not told", balloons[-300:])


def a_hub_with_a_password(trial):
    """The password of a favorite hub."""
    # 5b. A hub that asks for a password: the one saved with the favorite hub is sent without a question (a box
    # that waits for the user would hold this run until the timeout), and the chat says so.
    locked, locked_url = trial.hub(password="swordfish pw")
    folder = os.path.join(trial.root, "locked") + os.sep
    os.makedirs(folder)
    open(folder + "Favorites.xml", "w", encoding="utf-8", newline="").write(
        '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<Favorites>\n\t<Hubs>\n'
        '\t\t<Hub Name="Locked" TabText="" Description="" Password="swordfish pw" Server="%s" Encoding="" Group="" Nick=""/>\n'
        '\t</Hubs>\n\t<Users/>\n\t<UserCommands/>\n\t<FavoriteDirs/>\n</Favorites>\n' % locked_url)
    done = trial.run(folder, "--smoke-hub", locked_url, "--smoke-users", "1", "--smoke-report", trial.report_path, "--smoke-timeout", str(30 * trial.slower))
    report = trial.report()
    chat = "\n".join(report.get("chat", []))
    trial.check(done.returncode == 0 and report.get("ok") is True, "a hub with a password is joined without asking for it",
                 "exit %s: %s" % (done.returncode, report.get("why", done.stderr[-200:])))
    trial.check(locked.passwords == ["swordfish pw"], "the favorite's password is what the hub got, once", str(locked.passwords))
    trial.check("Stored password sent..." in chat, "and the chat says the stored password was sent", chat[-300:])
    trial.check("<FakeBot> hello from the hub" in chat, "and the hub's chat comes in after it", chat[-300:])


def windows_that_come_back(trial):
    """The windows that were open at the last end."""
    hub, url = trial.hub(welcome_pm=WELCOME_PM)

    # 5c. The windows that were open when the program ended come back, in their order, with the one that was in front
    # in front (hubs, private chats, file lists, text windows and the windows of the View menu).
    folder = os.path.join(trial.root, "restore") + os.sep
    notes = os.path.join(trial.root, "restore-notes.txt")
    open(notes, "w", encoding="utf-8", newline="").write("notes\n")
    done = trial.run(folder, "--smoke-hub", url, "--smoke-peer", "FakeBot", "--smoke-users", "1", "--smoke-report", trial.report_path,
                  "--smoke-windows", "Queue,FavHubs,FinishedDL,OwnList,Users,ADLSearch,Notepad,SystemLog,Stats,Text:" + notes)
    first_windows = trial.report().get("windows", [])
    trial.check(done.returncode == 0 and len(first_windows) >= 12, "windows to restore: the first run has hub, chat, queue, favorites, finished, own list, users, ADL search, notepad, system log, statistics and text open",
                 "exit %s: %s" % (done.returncode, first_windows))
    done = trial.run(folder, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    second_windows = trial.report().get("windows", [])
    trial.check(done.returncode == 0 and [w.lstrip("*") for w in second_windows] == [w.lstrip("*") for w in first_windows],
                 "windows to restore: they all come back, in the same order", "%s != %s" % (first_windows, second_windows))
    trial.check([w for w in second_windows if w.startswith("*")] == [w for w in first_windows if w.startswith("*")],
                 "windows to restore: and the one that was in front is in front", "%s != %s" % (first_windows, second_windows))
    done = trial.run(folder, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    third_windows = trial.report().get("windows", [])
    trial.check(done.returncode == 0 and third_windows == second_windows, "windows to restore: and again the next time", "%s != %s" % (second_windows, third_windows))
    os.remove(notes)
    done = trial.run(folder, "--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path)
    gone_windows = trial.report().get("windows", [])
    trial.check(done.returncode == 0 and not any(w.lstrip("*").startswith("text ") for w in gone_windows) and len(gone_windows) == len(third_windows) - 1,
                 "windows to restore: a text file that is gone is left out", str(gone_windows))
    hub.close()
    _, other = trial.hub()
    done = trial.run(folder, "--smoke-hub", other, "--smoke-users", "1", "--smoke-report", trial.report_path)
    trial.check(done.returncode == 0 and "pm FakeBot" in [w.lstrip("*") for w in trial.report().get("windows", [])],
                 "windows to restore: a chat with a user whose hub is not there has the name of last time", str(trial.report().get("windows")))


# The settings that OK may change although nobody touched them.
SETTINGS_THAT_CHANGE = {"Mapper", "Mapper6"}


def saved_layout(path):
    """The layout of the window in a qt-ui.ini, or nothing when it is not whole."""
    found = re.search("(?m)^layout=([0-9a-f]+):((?:[0-9a-f]{2})+)$", open(path, encoding="utf-8").read())
    layout = bytes.fromhex(found.group(2)) if found else b""
    return layout if found and hashlib.sha256(layout).hexdigest().startswith(found.group(1)) else b""


def saved_files(trial):
    """Files of the profile that are damaged, or that cannot be opened: what they have must not be lost."""
    _, url = trial.hub()
    folder = os.path.join(trial.root, "saved") + os.sep
    usual = ["--smoke-hub", url, "--smoke-users", "1", "--smoke-report", trial.report_path]
    trial.run(folder, *usual)

    # Half of a file, as after a power failure: the program says so, goes on without it, and keeps what there is.
    half = b'<?xml version="1.0" encoding="utf-8" standalone="yes"?>\r\n<Favorites>\r\n\t<Hubs>\r\n\t\t<Hub Name="A hub" Server="dchub://a.exam'
    for name in ("Favorites.xml", "ADLSearch.xml", "Queue.xml"):
        with open(folder + name, "wb") as out:
            out.write(half)
    done = trial.run(folder, *usual)
    for name in ("Favorites.xml", "ADLSearch.xml", "Queue.xml"):
        kept = [entry for entry in os.listdir(folder) if entry.startswith(name + ".bad-")]
        trial.check(len(kept) == 1 and open(folder + kept[0], "rb").read() == half, "saved: a copy of the damaged %s is kept" % name, str(kept))
        trial.check(name + " is damaged or cannot be read" in done.stderr, "saved: and the program says so", done.stderr[-600:])
    trial.check(done.returncode == 0, "saved: the program goes on without them", "exit %s: %s" % (done.returncode, done.stderr[-300:]))
    count = len(os.listdir(folder))
    done = trial.run(folder, *usual)
    trial.check(done.returncode == 0 and "is damaged" not in done.stderr and len(os.listdir(folder)) == count, "saved: the next start finds nothing damaged any more",
                "exit %s: %s" % (done.returncode, done.stderr[-900:]))

    # The layout of the window. Qt does not check all of it: with this byte missing some of its versions end the program, at each start from then on.
    path = folder + "qt-ui.ini"
    state = saved_layout(path)
    trial.check(len(state) > 25 and state[8:17] == b"\xfd\0\0\0\1\0\0\0\3", "saved: the layout of the window, with its checksum", str(state[:40]))
    ini = open(path, encoding="utf-8").read()
    for damage, text in (("a byte is missing", ini.replace(":" + state.hex(), ":" + (state[:13] + state[14:]).hex())),
                         ("the end is missing", re.sub("(?m)^(layout=.{60}).*$", r"\1", ini)), ("there is nothing", re.sub("(?m)^layout=.*$", "layout=", ini))):
        trial.check(text != ini, "saved: a layout where %s" % damage)
        open(path, "w", encoding="utf-8", newline="").write(text)
        done = trial.run(folder, *usual)
        trial.check(done.returncode == 0 and len(saved_layout(path)) == len(state), "saved: the program starts without it", "exit %s: %s" % (done.returncode, done.stderr[-600:]))
    # An earlier version saved it without the checksum: it is taken over (here with another height of the transfers).
    earlier = state[:21] + (300).to_bytes(4, "big") + state[25:]
    open(path, "w", encoding="utf-8", newline="").write(re.sub("(?m)^layout=.*$", lambda _: "windowState=@ByteArray(%s)" % "".join("\\x%x" % byte for byte in earlier), ini))
    done = trial.run(folder, *usual)
    now = saved_layout(path)
    trial.check(done.returncode == 0 and now[21:25] == (300).to_bytes(4, "big") and "windowState" not in open(path, encoding="utf-8").read(), "saved: the layout of an earlier version is taken over",
                "exit %s: %s" % (done.returncode, now))

    # Settings that another program has open, or that the user may not read: better no start than one without them, which would write over them.
    path = folder + "NoxDCPlusPlus.xml"
    before = open(path, "rb").read()
    with program.unreadable(path) as possible:
        if possible:
            process = trial.start(folder, *usual)
            code, said = program.finish(process, 30)
            trial.check(code == 2 and "NoxDCPlusPlus.xml cannot be opened" in said, "saved: with settings that cannot be opened the program says so and ends", "exit %s: %s" % (code, said[-300:]))
    trial.check(open(path, "rb").read() == before, "saved: and leaves them alone")


def settings_smoke(trial, name, values=None):
    """The self-test of the settings dialog, on a profile that has these settings."""
    folder = os.path.join(trial.root, name) + os.sep
    shots = os.path.join(trial.root, name + "-shots")
    if values:
        trial.run(folder, "--smoke-settings", os.path.join(trial.root, name + "-first"))
        path = folder + "NoxDCPlusPlus.xml"
        xml = open(path, encoding="utf-8").read()
        lines = "".join("\n\t\t<%s type=\"%s\">%s</%s>" % (key, kind, value, key) for key, (kind, value) in values.items())
        open(path, "w", encoding="utf-8", newline="").write(xml.replace("<Settings>", "<Settings>" + lines, 1))
    done = trial.run(folder, "--smoke-settings", shots)
    if trial.keep and os.path.isdir(shots):
        shutil.copytree(shots, os.path.join(trial.keep, name), dirs_exist_ok=True)
    path = os.path.join(shots, "settings.json")
    return done, (json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {})


def the_settings(trial):
    """The settings dialog."""
    # 6. The settings dialog: every page is made and shown with the title and the place of the older Windows dialog, the
    # dialogs the pages open are made, the help pages are there, and OK writes every page back without changing a
    # setting (the preferred port mapper is stored as the first one the program offers, as in the older Windows dialog).
    top = ["Personal information", "Connectivity", "Downloads", "Sharing", "Appearance", "Notifications", "History", "Advanced", "Experimental", "Plugins"]
    expected_tree = ["Personal information", "Connectivity", "  Manual configuration", "  Bandwidth limiting", "  Proxy", "Downloads",
                     "  Favorites", "  Queue", "Sharing", "  Filtering", "Appearance", "  Styles / User matching", "  Tabs", "  Windows",
                     "Notifications", "History", "  Logs", "Advanced", "  Experts only", "  User commands", "  Security & certificates",
                     "  Search types", "Experimental", "Plugins"]
    assert [t for t in expected_tree if not t.startswith(" ")] == top
    done, report = settings_smoke(trial, "settings-default")
    trial.check(len(report.get("pages", [])) == 24 and report.get("tree") == expected_tree, "the settings dialog has the 24 pages of the older Windows dialog, in its order",
                 str(report.get("tree"))[:300])
    trial.check(all(page.get("ok") for page in report.get("pages", [])), "each page is made and its title is Settings > ... as in the older Windows dialog",
                 str([page["title"] for page in report.get("pages", []) if not page.get("ok")]))
    trial.check(all(page.get("pageHelp", "").startswith("IDH_") for page in report.get("pages", [])), "each page has the id of its help page")
    trial.check(report.get("pages") and not any(page.get("scrollsSideways", True) for page in report["pages"]), "the settings dialog is as wide as its pages need",
                 str([(page["name"], page.get("pageMinimumWidth"), page.get("dialogWidth")) for page in report.get("pages", []) if page.get("scrollsSideways")]))
    trial.check(report.get("pages") and all(page.get("narrowBoxes") == 0 for page in report["pages"]), "the boxes for numbers are wide enough for a port",
                 str([(page["name"], page.get("narrowBoxes")) for page in report.get("pages", []) if page.get("narrowBoxes")]))
    trial.check(report.get("namedControls", 0) > 200 and report.get("nameless") == [], "a screen reader has a name for each control of the pages and their dialogs",
                 "%s: %s" % (report.get("namedControls"), "; ".join(report.get("nameless", [])))[:2000])
    trial.check(report.get("tooLarge") == [], "each dialog of the settings can be made small enough for a small screen", "; ".join(report.get("tooLarge", ["?"])))
    trial.check(all(d.get("ok") for d in report.get("dialogs", [])) and len(report.get("dialogs", [])) >= 8, "the dialogs of the pages and the help pages are made",
                 str([d for d in report.get("dialogs", []) if not d.get("ok")]))
    trial.check(len(report.get("interaction", [])) >= 7 and all(d.get("ok") for d in report.get("interaction", [])),
                 "what the user changes on the Notifications, Logs and connectivity pages is saved by OK, and the addresses to bind to are those of the computer", str(report.get("interaction"))[:300])
    changes = [c for c in report.get("roundTripChanges", []) if c["setting"] not in SETTINGS_THAT_CHANGE]
    trial.check(done.returncode == 0 and not changes, "OK with nothing changed leaves every setting as it was", "exit %s: %s" % (done.returncode, str(changes)[:300]))
    languages = report.get("languages", [])
    trial.check(len(languages) > 40 and languages[0] == "Default" and "de: German (Deutsch)" in languages and "en: English (United States)" in languages and report.get("language") == "Default",
                 "the languages of the older Windows program can be chosen", "%d: %s" % (len(languages), languages[:12]))


def the_settings_with_values(trial):
    """The settings dialog when the settings are not the defaults."""
    # the same with values that are not the defaults
    done, report = settings_smoke(trial, "settings-values", {
        "LogDirectory": ("string", os.path.join(trial.root, "logs") + os.sep),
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
    changes = [c for c in report.get("roundTripChanges", []) if c["setting"] not in SETTINGS_THAT_CHANGE]
    trial.check(done.returncode == 0 and len(report.get("pages", [])) == 24 and not changes, "and with values that are not the defaults",
                 "exit %s: %s %s" % (done.returncode, str(changes)[:300], str([d for d in report.get("interaction", []) + report.get("dialogs", []) + report.get("pages", []) if not d.get("ok")])[:400]))


def languages(trial):
    """The languages."""
    _, url = trial.hub(welcome_pm=WELCOME_PM)

    # The language: the one of the settings is used for the windows, for what Qt says itself and for the core.
    def in_language(name, code, menu_nick="FakeBot"):
        folder = os.path.join(trial.root, name) + os.sep
        os.makedirs(folder)
        with open(folder + "NoxDCPlusPlus.xml", "w", encoding="utf-8", newline="") as file:
            file.write('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus>\n\t<Settings>\n\t\t<Language type="string">%s</Language>\n'
                       '\t</Settings>\n</NoxDCPlusPlus>\n' % code)
        shots = ["--smoke-shot", os.path.join(trial.keep, "language-%s.png" % code), "--smoke-shot-extra", os.path.join(trial.keep, "language-%s" % code)] if trial.keep else []
        done = trial.run(folder, "--smoke-hub", url, "--smoke-menu", menu_nick, "--smoke-users", "1", "--smoke-report", trial.report_path, *shots)
        return done, trial.report()

    done, report = in_language("german", "de")
    actions = report.get("menu", {}).get("actions", [])
    trial.check(done.returncode == 0 and report.get("language") == "de" and report.get("menuBar", [])[:1] == ["&Datei"] and "Private Nachricht senden" in actions,
                 "with German in the settings the windows are in German", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("menuBar"), actions[:8]))
    trial.check(report.get("texts") == ["Einstellungen...", "Freigegeben: %1"], "and so are texts that the older Windows program has with other marks around the words", str(report.get("texts")))
    done, report = in_language("hebrew", "he")
    trial.check(done.returncode == 0 and report.get("language") == "he" and report.get("rightToLeft") is True and "&File" not in report.get("menuBar", ["&File"]),
                 "with Hebrew they are laid out from right to left", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("rightToLeft"), report.get("menuBar")))
    done, report = in_language("english", "C")
    trial.check(done.returncode == 0 and report.get("language") == "" and report.get("menuBar", [])[:1] == ["&File"] and report.get("rightToLeft") is False,
                 "and in English with English there", "exit %s: %s %s %s" % (done.returncode, report.get("language"), report.get("menuBar"), report.get("rightToLeft")))


def the_windows(trial, part=""):
    """The windows that are tabs, and everything else that the program tries by itself: all of it, or one of its parts."""
    hub, url = trial.hub(welcome_pm=WELCOME_PM)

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
        folder = os.path.join(trial.root, "frames") + os.sep
        shots = os.path.join(trial.root, "frames-shots")
        hub.pms.clear()
        # The country database comes from a local HTTPS server (never from the internet). On Windows the program trusts the
        # certificates that Windows trusts, and nothing else: the download cannot be tried there.
        geo_server, geo_ca = geoip_server(trial.root) if not program.WINDOWS and part in ("", "commands") else (None, None)
        geo_args = ["--smoke-geo-url", "https://127.0.0.1:%d" % geo_server.server_address[1]] if geo_server else []
        trial.check(geo_server is not None or program.WINDOWS or part not in ("", "commands"), "the local server of the country database is up (openssl and the test database are there)")
        plugin_args = ["--smoke-plugin", trial.plugin] if trial.plugin else []
        list_server, list_ca, list_key = plugin_server(os.path.join(trial.root, "plugin-lists"), trial.plugin) if part in ("", "parts") else (None, None, None)
        trial.check(list_server is not None or part not in ("", "parts"), "the local server of the plugin browser is up (openssl is there)")
        if list_server:
            plugin_args += ["--smoke-plugin-lists", "https://127.0.0.1:%d/" % list_server.server_address[1], "--smoke-plugin-key", list_key]
        # (One file for the certificates of both.)
        trusted = os.path.join(trial.root, "trusted.pem") if geo_ca or list_ca else None
        if trusted:
            with open(trusted, "w", encoding="ascii") as out:
                for each in filter(None, (geo_ca, list_ca)):
                    with open(each, encoding="ascii") as source:
                        out.write(source.read())
        trial.check(bool(trial.plugin), "the package of the example plugin is there (the build packs it as test/hello.dcext2)")
        done = trial.run(folder, "--smoke-frames", shots, "--smoke-hublist", "http://127.0.0.1:%d/hublist.xml" % server.server_address[1],
                      "--smoke-frames-hub", url, *(["--smoke-frames-part", part] if part else []), *geo_args, *plugin_args,
                      timeout=180, env_extra={"SSL_CERT_FILE": trusted} if trusted else None)
        for each in filter(None, (geo_server, list_server)):
            each.shutdown()
        path = os.path.join(shots, "frames.json")
        report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        if not report:
            # A sanitizer report starts at its first line; the end of it is only the legend of the shadow bytes.
            found = [i for i in (done.stderr.find("runtime error"), done.stderr.find("ERROR: AddressSanitizer")) if i >= 0]
            failures = "".join(line + "\n" for line in done.stderr.splitlines() if line.startswith("check FAIL"))
            detail = done.stderr[min(found):min(found) + 2500] if found else failures + "...\n" + done.stderr[-800:]
            trial.check(False, "the windows that are tabs ran their self-test", "exit %s: %s" % (done.returncode, detail))
        for entry in report.get("checks", []):
            trial.check(entry["ok"], entry["name"], entry.get("detail", ""))
        trial.check(len(report.get("checks", [])) > 100, "the windows that are tabs made their checks", "%d" % len(report.get("checks", [])))
        trial.check(any(p.endswith("> a word in private") and p.startswith("$To: FakeBot From: " + NICK) for p in hub.pms),
                     "hub commands: the hub got the text of /pm, addressed to the user", str(hub.pms))
        if part in ("", "tools"):
            away = [p for p in hub.pms if p.startswith("$To: Alice From: " + NICK) and "> smokeaway" in p]
            trial.check(len(away) == 1, "away: the hub got the away message once, addressed to the user who wrote", str(hub.pms))
            # The message outbox: what was queued while the user was away goes out once he is back, in order; what was
            # canceled, or refused, never does.
            sent = [p for p in hub.pms if p.startswith("$To: Bob From: " + NICK)]
            words = [next((w for w in ("outboxfirst", "outboxlater", "outboxsecond", "outboxcancel", "outboxthird", "outboxfourth")
                           if p.endswith("> " + w)), None) for p in sent]
            trial.check(words == ["outboxfirst", "outboxsecond", "outboxthird", "outboxfourth"],
                         "outbox: the hub got the messages in the order they were written, and none of those that were refused or canceled", str(sent))
        if trial.keep and os.path.isdir(shots):
            shutil.copytree(shots, trial.keep, dirs_exist_ok=True)
    finally:
        server.shutdown()


# (The ones that take the longest come first.)
PARTS = {"windows-parts": lambda trial: the_windows(trial, "parts"), "windows-tools": lambda trial: the_windows(trial, "tools"), "windows-lists": lambda trial: the_windows(trial, "lists"),
         "windows-commands": lambda trial: the_windows(trial, "commands"),
         "hub": a_hub_and_the_next_starts, "crashes": crashes, "libraries": libraries, "import": import_of_the_settings, "messages": windows_of_private_messages, "notifications": notifications,
         "password": a_hub_with_a_password, "restore": windows_that_come_back, "saved": saved_files, "settings": the_settings, "settings-values": the_settings_with_values,
         "languages": languages}
# The four of the windows in one copy of the program, one after the other: only when it is asked for.
ON_REQUEST = {"windows": the_windows}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", required=True, help="the noxdcpp program")
    parser.add_argument("--keep", help="a folder to copy the pictures of the windows into")
    parser.add_argument("--logs", help="a folder to put what the program says in each run into")
    parser.add_argument("--plugin", help="the package of a plugin to install, use and remove (the SDK's example, packed by the build; "
                                         "default: test/hello.dcext2 of the build folder, next to bin/)")
    parser.add_argument("--platform", default="offscreen", help="run on this platform of Qt instead of %(default)s: xcb or wayland, on a display that nobody "
                                                                "works on (Xvfb, weston --backend=headless); windows, on a desktop that the test makes for itself")
    parser.add_argument("--part", action="append", choices=[*PARTS, *ON_REQUEST], help="run this part of the test only (can be given more than once); \"windows\" is the four "
                                                                                      "with that name in one copy of the program")
    parser.add_argument("--jobs", type=int, default=max(2, min(len(PARTS), (os.cpu_count() or 4) // 2)), help="how many parts run at the same time (default: %(default)s)")
    parser.add_argument("--slower", type=int, default=1, help="how many times longer than usual to wait: 10 for a program built with ThreadSanitizer")
    options = parser.parse_args()
    if options.platform == "windows" and "NOX_TEST_DESKTOP" not in os.environ:
        os.environ["NOX_TEST_DESKTOP"] = "1"
        return program.on_a_desktop_of_its_own([sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]])
    options.exe = os.path.abspath(options.ui)
    if options.logs:
        os.makedirs(options.logs, exist_ok=True)
    plugin = options.plugin or os.path.join(os.path.dirname(options.exe), "..", "test", "hello.dcext2")
    options.plugin = os.path.abspath(plugin) if os.path.exists(plugin) else ""
    fonts = tempfile.mkdtemp(prefix="noxdcpp-fonts-")
    options.fonts = program.fonts(fonts) if options.platform == "offscreen" else {}
    if options.platform != "offscreen":
        os.environ["NOX_SMOKE_TURNS"] = fonts   # the parts share a clipboard then, and take turns with it (Clipboard.h)

    failed = []

    def part(name):
        trial = Trial(options, name)
        try:
            print("---- " + name)
            {**PARTS, **ON_REQUEST}[name](trial)
        finally:
            trial.close()
            failed.append(trial.checks.failed)

    try:
        broken = program.at_the_same_time([(name, lambda name=name: part(name)) for name in options.part or PARTS], options.jobs)
    finally:
        shutil.rmtree(fonts, ignore_errors=True)
    for name, problem in broken:
        print("FAIL  the part \"%s\" ends: %s: %s" % (name, type(problem).__name__, problem))
    count = sum(failed) + len(broken)
    print("%s: %d check(s) failed" % ("FAILED" if count else "OK", count))
    return 1 if count else 0


if __name__ == "__main__":
    sys.exit(main())
