#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""The "RTF..." button of noxdcpp against a fake ADC hub on loopback that takes RTF0.

The button is in the chat of a hub that has agreed to RTF0 and in the private chat with a user who takes it, and it
is not there when the hub does not. Clicking it opens the editor of rich text with what was typed in the box (without
the /rtf), and the editor's button sends the message: the hub sees a message with the RT flag, in the hub chat and in a
private message, and the box is empty afterwards.

Nothing leaves the machine: the hub and the program are on 127.0.0.1, and the program runs passive (no port mapping).
Run: python3 rtf_trial.py --ui ~/nox-build/bin/noxdcpp   (NOX_SHOTS names a folder for pictures of the windows)"""
import argparse
import json
import os
import shutil
import socket
import sys
import tempfile
import threading

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402
from daemon_smoke import Checks  # noqa: E402

ANNA_CID = ("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567" * 2)[:39]
RICH = "**rtfbold** and more"


class FakeAdcHub:
    """Just enough of an ADC hub for a client to log in: it names its features (ADRTF0 when `rtf`), assigns a SID, shows
    one other user (Anna, who takes RTF0 too) and sends chat and private messages back."""

    def __init__(self, rtf=True):
        self.rtf = rtf
        self.received = []
        self.lock = threading.Lock()
        self.listener = socket.socket()
        self.listener.bind(("127.0.0.1", 0))
        self.listener.listen(5)
        self.port = self.listener.getsockname()[1]
        threading.Thread(target=self.accept, daemon=True).start()

    def accept(self):
        while True:
            try:
                conn, _ = self.listener.accept()
            except OSError:
                return
            threading.Thread(target=self.serve, args=(conn,), daemon=True).start()

    def serve(self, conn):
        def send(line):
            conn.sendall(line.encode("utf-8") + b"\n")
        try:
            data = b""
            while True:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                data += chunk
                while b"\n" in data:
                    raw, data = data.split(b"\n", 1)
                    line = raw.decode("utf-8", "replace")
                    with self.lock:
                        self.received.append(line)
                    parts = line.split(" ")
                    if parts[0] == "HSUP":
                        send("ISUP ADBASE ADTIGR" + (" ADRTF0" if self.rtf else ""))
                        send("ISID AAAB")
                        send("IINF CT32 VEFakeAdcHub NIFakeAdcHub DEtrial")
                    elif parts[0] == "BINF":
                        # The other user first, then the client's own information as the hub relays it (the PID is removed).
                        send("BINF AAAC ID%s NIAnna SUADC0,TCP4,UDP4%s" % (ANNA_CID, ",RTF0" if self.rtf else ""))
                        send(" ".join(p for p in parts if not p.startswith("PD")))
                    elif parts[0] in ("BMSG", "EMSG", "DMSG"):
                        send(line)
        except OSError:
            return

    def lines(self, kind):
        with self.lock:
            return [l for l in self.received if l.startswith(kind + " ")]


class Trial:
    """One run of the program on a hub of its own."""

    def __init__(self, exe, root, fonts, label, part, rtf):
        self.exe, self.root, self.fonts, self.label, self.part = exe, root, fonts, label, part
        self.hub = FakeAdcHub(rtf)
        self.checks = Checks()

    def check(self, ok, what, detail=""):
        self.checks.check(ok, self.label + ": " + what, detail)

    def run(self, *args):
        """What the program says of its windows."""
        profile, home = os.path.join(self.root, "profile"), os.path.join(self.root, "home")
        program.profile(profile, "Bob")
        os.makedirs(home)
        path = os.path.join(self.root, "report.json")
        # NOX_SHOTS names a folder to keep a picture of each window in, for a look.
        shots = ["--smoke-shot", os.path.join(os.environ["NOX_SHOTS"], self.label.replace(" ", "-") + ".png")] if os.environ.get("NOX_SHOTS") else []
        done = program.run([self.exe, "--config", profile + os.sep, "--passive", "--smoke-hub", "adc://127.0.0.1:%d" % self.hub.port, "--smoke-users", "2",
                            "--smoke-report", path, "--smoke-timeout", "50", *shots, *args],
                           program.environment(home, QT_QPA_PLATFORM="offscreen", **self.fonts), 60)
        report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        self.check(done.returncode == 0 and report.get("ok") is True, "the run finished ok", "exit %s why=%s err=%s" % (done.returncode, report.get("why"), done.stderr[-300:]))
        return report


def in_a_hub(trial):
    """The chat of a hub that takes RTF0."""
    rtf = trial.run("--smoke-rtf", RICH).get("rtf", {})
    trial.check(rtf.get("button") is True and rtf.get("buttonText") == "RTF...", "the RTF... button is there", str(rtf))
    trial.check(rtf.get("editor") is True and rtf.get("initialText") == "draft kept", "the editor opens with the draft, without the /rtf", str(rtf))
    trial.check(rtf.get("sendCaption") == "Send" and rtf.get("ready") is True and rtf.get("accepted") is True, "the editor's button sends", str(rtf))
    trial.check(rtf.get("inputAfter") == "", "the box is emptied after sending", str(rtf.get("inputAfter")))
    sent = [line for line in trial.hub.lines("BMSG") if "rtfbold" in line]
    trial.check(len(sent) == 1 and " RT1" in sent[0], "the hub got one message with the RT flag", str(sent))


def in_a_private_chat(trial):
    """A private chat with a user who takes RTF0."""
    rtf = trial.run("--smoke-peer", "Anna", "--smoke-rtf", RICH).get("rtf", {})
    trial.check(rtf.get("button") is True and rtf.get("accepted") is True and rtf.get("inputAfter") == "", "the button is there, the editor sends, the box is emptied", str(rtf))
    sent = [line for line in trial.hub.lines("EMSG") if "rtfbold" in line]
    trial.check(len(sent) == 1 and " RT1" in sent[0] and "PMAAAB" in sent[0], "the hub got one private message with the RT flag", str(sent))


def without_rtf(trial):
    """A hub that does not take RTF0: no button, in the chat of the hub or in a private chat."""
    report = trial.run("--smoke-peer", "Anna", "--smoke-linger", "4")
    hub, chat = report.get("rtfButtonVisible"), (report.get("privateChats") or [{}])[0].get("rtfButtonVisible")
    trial.check(hub is False and chat is False, "no RTF... button in the hub or in the private chat", "hub %s chat %s" % (hub, chat))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", default=os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/noxdcpp"), help="the noxdcpp program")
    exe = os.path.abspath(parser.parse_args().ui)
    root = tempfile.mkdtemp(prefix="nox-rtf-trial-")
    os.makedirs(os.path.join(root, "fonts"))
    fonts = program.fonts(os.path.join(root, "fonts"))
    trials = [Trial(exe, os.path.join(root, label.replace(" ", "-")), fonts, label, part, rtf)
              for label, part, rtf in (("hub chat", in_a_hub, True), ("private chat", in_a_private_chat, True), ("plain hub", without_rtf, False))]
    broken = program.at_the_same_time([(trial.label, lambda trial=trial: trial.part(trial)) for trial in trials], len(trials))
    for name, problem in broken:
        print("FAIL  the part \"%s\" ends: %s: %s" % (name, type(problem).__name__, problem))
    failed = sum(trial.checks.failed for trial in trials) + len(broken)
    if failed:
        print("work folder kept for a look:", root)
    else:
        shutil.rmtree(root, ignore_errors=True)
    print("FAILED" if failed else "OK", failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
