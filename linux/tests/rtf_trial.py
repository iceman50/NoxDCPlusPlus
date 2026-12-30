#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""The "RTF..." button of nox-qt against a fake ADC hub on loopback that takes RTF0.

The button is in the chat of a hub that has agreed to RTF0 and in the private chat with a user who takes it, and it
is not there when the hub does not. Clicking it opens the editor of rich text with what was typed in the box (without
the /rtf), and the editor's button sends the message: the hub sees a message with the RT flag, in the hub chat and in a
private message, and the box is empty afterwards.

Nothing leaves the machine: the hub and the program are on 127.0.0.1, and the program runs passive (no port mapping).
Run: python3 rtf_trial.py --ui ~/nox-build/bin/nox-qt   (NOX_SHOTS names a folder for pictures of the windows)"""
import argparse, json, os, shutil, socket, subprocess, sys, tempfile, threading, time

HOME = os.path.expanduser("~")
_parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
_parser.add_argument("--ui", default=os.environ.get("NOX_QT", HOME + "/nox-build/bin/nox-qt"), help="the nox-qt program")
EXE = os.path.abspath(_parser.parse_args().ui)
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
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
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


def run(root, label, url, *args, timeout=60):
    profile = os.path.join(root, "profile-" + label) + os.sep
    os.makedirs(profile)
    open(profile + "NoxDCPlusPlus.xml", "w", encoding="utf-8").write(
        '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus><Settings><Nick type="string">Bob</Nick>'
        '<ConfigVersion type="string">0.1.1</ConfigVersion></Settings></NoxDCPlusPlus>\n')
    home = os.path.join(root, "home-" + label)
    os.makedirs(home)
    path = os.path.join(root, label + ".json")
    env = dict(os.environ, HOME=home, LANGUAGE="en", QT_QPA_PLATFORM="offscreen")
    # NOX_SHOTS names a folder to keep a picture of each window in, for a look.
    shots = ["--smoke-shot", os.path.join(os.environ["NOX_SHOTS"], label + ".png")] if os.environ.get("NOX_SHOTS") else []
    done = subprocess.run([EXE, "--config", profile, "--passive", "--smoke-hub", url, "--smoke-users", "2", "--smoke-report", path,
                           "--smoke-timeout", str(timeout - 10), *shots, *args], env=env, capture_output=True, text=True, timeout=timeout)
    return done, (json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {})


failed = 0
def check(ok, what, detail=""):
    global failed
    print(("PASS  " if ok else "FAIL  ") + what + ("" if ok else "  [%s]" % detail))
    if not ok:
        failed += 1


root = tempfile.mkdtemp(prefix="nox-rtf-trial-")
try:
    # 1. The chat of a hub that takes RTF0.
    hub = FakeAdcHub(rtf=True)
    done, report = run(root, "hub", "adc://127.0.0.1:%d" % hub.port, "--smoke-rtf", RICH)
    rtf = report.get("rtf", {})
    check(done.returncode == 0 and report.get("ok") is True, "hub chat: the run finished ok", "exit %s why=%s err=%s" % (done.returncode, report.get("why"), done.stderr[-300:]))
    check(rtf.get("button") is True and rtf.get("buttonText") == "RTF...", "hub chat: the RTF... button is there", str(rtf))
    check(rtf.get("editor") is True and rtf.get("initialText") == "draft kept", "hub chat: the editor opens with the draft, without the /rtf", str(rtf))
    check(rtf.get("sendCaption") == "Send" and rtf.get("ready") is True and rtf.get("accepted") is True, "hub chat: the editor's button sends", str(rtf))
    check(rtf.get("inputAfter") == "", "hub chat: the box is emptied after sending", str(rtf.get("inputAfter")))
    sent = [l for l in hub.lines("BMSG") if "rtfbold" in l]
    check(len(sent) == 1 and " RT1" in sent[0], "hub chat: the hub got one message with the RT flag", str(sent))

    # 2. A private chat with a user who takes RTF0.
    hub2 = FakeAdcHub(rtf=True)
    done, report = run(root, "pm", "adc://127.0.0.1:%d" % hub2.port, "--smoke-peer", "Anna", "--smoke-rtf", RICH)
    rtf = report.get("rtf", {})
    check(done.returncode == 0 and report.get("ok") is True, "private chat: the run finished ok", "exit %s why=%s err=%s" % (done.returncode, report.get("why"), done.stderr[-300:]))
    check(rtf.get("button") is True and rtf.get("accepted") is True and rtf.get("inputAfter") == "", "private chat: the button is there, the editor sends, the box is emptied", str(rtf))
    sent = [l for l in hub2.lines("EMSG") if "rtfbold" in l]
    check(len(sent) == 1 and " RT1" in sent[0] and "PMAAAB" in sent[0], "private chat: the hub got one private message with the RT flag", str(sent))

    # 3. A hub that does not take RTF0: no button, in the chat of the hub or in a private chat.
    hub3 = FakeAdcHub(rtf=False)
    done, report = run(root, "plain", "adc://127.0.0.1:%d" % hub3.port, "--smoke-peer", "Anna", "--smoke-linger", "4")
    check(done.returncode == 0 and report.get("ok") is True, "plain hub: the run finished ok", "exit %s why=%s err=%s" % (done.returncode, report.get("why"), done.stderr[-300:]))
    check(report.get("rtfButtonVisible") is False and report.get("privateChats", [{}])[0].get("rtfButtonVisible") is False,
          "plain hub: no RTF... button in the hub or in the private chat", "hub %s chat %s" % (report.get("rtfButtonVisible"), report.get("privateChats", [{}])[0].get("rtfButtonVisible")))
finally:
    print("work folder kept for a look:", root) if failed else shutil.rmtree(root, ignore_errors=True)
print("FAILED" if failed else "OK", failed)
sys.exit(1 if failed else 0)
