#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Pictures that are put into a chat, on a real ADCH++ hub on loopback: one noxdcpp drops a file on the chat and sends it, and another one gets the
offer below the message, clicks on it, and shows the picture once it is there.

The hub has its Bloom plugin where there is a build of it: with that, a hub passes on a search for a file only to users who told it that they have the
file. So a third user looks for the picture by its TTH, as the program of anybody does who clicks on the link itself.

Needs a build of ADCH++ (the ADCHPPD program and the folder ADCHPP_ETC with its adchpp.xml; see program.py for the places they have by default).
Nothing leaves the machine: the hubs and the programs are on 127.0.0.1.
Run: python3 picture_trial.py   (NOX_QT names the noxdcpp to try, NOX_SHOTS a folder for pictures of the windows)"""
import json
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402
from daemon_smoke import Checks  # noqa: E402

EXE = os.path.abspath(os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/noxdcpp"))
# The third user: the hash of a PID is the CID that belongs to it.
CAROL_CID, CAROL_PID = "7HFD2LB4FWNSVPV2UGBRMWS452K2T7HOM6OFAPY", "U3OZNNLJBCRN2VBEFVYUS4UZ4EFV5KCHQQWLYRA"


def gif(width, height, colors):
    """A picture that moves: a frame for each color."""
    palette = b"".join(bytes(color) for color in colors) + b"\0" * 3 * (4 - len(colors))
    out = b"GIF89a" + struct.pack("<HHBBB", width, height, 0x91, 0, 0) + palette + b"\x21\xff\x0bNETSCAPE2.0\x03\x01\0\0\0"
    for index in range(len(colors)):
        # Codes of three bits; the table is cleared after every second pixel, so that they stay that short.
        codes = [code for _ in range(width * height // 2) for code in (4, index, index)] + [5]
        bits = sum(code << (3 * i) for i, code in enumerate(codes))
        data = bits.to_bytes((3 * len(codes) + 7) // 8, "little")
        blocks = b"".join(bytes([len(data[i:i + 255])]) + data[i:i + 255] for i in range(0, len(data), 255))
        out += b"\x21\xf9\x04\0" + struct.pack("<H", 10) + b"\0\0" + b"\x2c" + struct.pack("<HHHHB", 0, 0, width, height, 0) + b"\x02" + blocks + b"\0"
    return out + b";"


class Searcher:
    """A user of the hub who looks for files."""

    def __init__(self, port):
        self.lines = []
        self.socket = socket.create_connection(("127.0.0.1", port), 10)
        threading.Thread(target=self.read, daemon=True).start()
        self.say("HSUP ADBASE ADTIGR")
        self.sid = self.wait("ISID ")[5:9]
        self.say("BINF %s ID%s PD%s NICarol SL1 SS0 SF0 HN1 HR0 HO0 SUTCP4 I40.0.0.0" % (self.sid, CAROL_CID, CAROL_PID))

    def say(self, line):
        self.socket.sendall(line.encode() + b"\n")

    def read(self):
        data = b""
        try:
            while chunk := self.socket.recv(65536):
                data += chunk
                *lines, data = data.split(b"\n")
                self.lines += [line.decode("utf-8", "replace") for line in lines]
        except OSError:
            pass

    def wait(self, start, text="", seconds=15):
        end = time.time() + seconds
        while time.time() < end:
            for line in list(self.lines):
                if line.startswith(start) and text in line:
                    return line
            time.sleep(0.05)
        return ""

    def find(self, tth):
        """What the users of the hub answer to a search for the TTH."""
        self.say("BSCH %s TR%s TOtrial" % (self.sid, tth))
        return self.wait("DRES ", tth, 5)


class Pair:
    """Alice, who sends the picture, and Bob, who wants to see it, on a hub of their own."""

    def __init__(self, root, label, fonts, plugins):
        self.root, self.label, self.fonts, self.plugins = os.path.join(root, label), label, fonts, plugins
        self.checks = Checks()
        os.makedirs(os.path.join(self.root, "home"))

    def check(self, ok, what, detail=""):
        self.checks.check(ok, self.label + ": " + what, detail)

    def start(self, name, url, users, *args):
        env = program.environment(os.path.join(self.root, "home"), QT_QPA_PLATFORM="offscreen", **self.fonts)
        shots = ["--smoke-shot", os.path.join(os.environ["NOX_SHOTS"], self.label + "-" + name + ".png"),
                 "--smoke-shot-extra", os.path.join(os.environ["NOX_SHOTS"], self.label + "-" + name)] if os.environ.get("NOX_SHOTS") else []
        return program.start([EXE, "--config", os.path.join(self.root, name) + os.sep, "--smoke-report", os.path.join(self.root, name + ".json"),
                              "--smoke-hub", url, "--smoke-users", str(users), "--smoke-timeout", "50", *shots, *args], env,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    def run(self, private, rich):
        picture = os.path.join(self.root, "the cat.gif")
        with open(picture, "wb") as out:
            out.write(gif(40, 20, [(255, 0, 0), (0, 0, 255)]))
        downloads = os.path.join(self.root, "downloads")
        program.profile(os.path.join(self.root, "Alice"), "Alice")
        program.profile(os.path.join(self.root, "Bob"), "Bob", program.active() + '<DownloadDirectory type="string">%s</DownloadDirectory>' % (downloads + os.sep))
        hub = program.AdchHub(os.path.join(self.root, "hub"), self.plugins)
        try:
            carol = Searcher(int(hub.url.rsplit(":", 1)[1]))
            bob = self.start("Bob", hub.url, 3, "--smoke-picture", "private" if private else "hub", "--smoke-linger", "4")
            self.check(carol.wait("BINF ", " NIBob", 30) != "", "Bob is on the hub")
            alice = self.start("Alice", hub.url, 3, "--passive", "--smoke-drop", picture, "--smoke-linger", "15", *(["--smoke-peer", "Bob"] if private else []))
            tth = ""
            said = "" if private else carol.wait("BMSG ", "magnet:?", 40)
            if not private:
                self.check((" RT1" in said) == rich, "the picture is sent " + ("in a message of rich text" if rich else "as a link"), said[:300])
                tth = re.search(r"tiger:(\w{39})", said)[1] if said else ""
                # (As soon as the message is there: somebody clicks on it at once.)
                found = carol.find(tth) if tth else ""
                self.check("the cat.gif" in found.replace("\\s", " "), "a search for the TTH finds it, on a hub with %s" % (", ".join(self.plugins) or "no plugins"),
                           found or "nothing; Alice said: " + str([line for line in carol.lines if " NIAlice" in line or " SF" in line][-2:]))
            reports = {}
            for name, process in (("Bob", bob), ("Alice", alice)):
                code = program.wait_or_kill(process, 90)
                path = os.path.join(self.root, name + ".json")
                reports[name] = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
                self.check(code == 0 and reports[name].get("ok") is True, name + " finished ok",
                           "exit %s why=%s err=%s\n%s" % (code, reports[name].get("why"), process.stderr.read()[-300:], "\n".join(reports[name].get("log", [])[-8:])))
            seen = reports["Bob"].get("picture", {})
            self.check(seen.get("offer", "").startswith("Download and show the cat.gif ("), "Bob has the offer below the message", str(seen))
            self.check(seen.get("size") == "40x20", "and the picture after a click", str(seen))
            saved = os.path.join(downloads, "the cat.gif")
            with open(picture, "rb") as source:
                self.check(os.path.exists(saved) and open(saved, "rb").read() == source.read(), "which is the file of Alice, in the download folder", str(os.listdir(downloads) if os.path.isdir(downloads) else None))
            if private:
                sent = re.search(r"tiger:(\w{39})", reports["Alice"].get("picture", {}).get("sent", ""))
                self.check(sent is not None and not carol.find(sent[1]), "nobody else finds it")
        finally:
            hub.close()


def main():
    root = tempfile.mkdtemp(prefix="nox-picture-trial-")
    os.makedirs(os.path.join(root, "fonts"))
    fonts = program.fonts(os.path.join(root, "fonts"))
    there = program.hub_plugins()
    bloom = [name for name in ("Bloom",) if name in there]
    parts = [("link", bloom, False, False), ("private", bloom, True, False)]
    if "RTF0" in there:
        parts.append(("rich", bloom + ["RTF0"], False, True))
    for name in ("Bloom", "RTF0"):
        if name not in there:
            print("(the build of ADCH++ has no %s plugin: not tried with it)" % name)
    pairs = [(Pair(root, label, fonts, plugins), private, rich) for label, plugins, private, rich in parts]
    broken = program.at_the_same_time([(pair.label, lambda pair=pair, private=private, rich=rich: pair.run(private, rich)) for pair, private, rich in pairs], len(pairs))
    for name, problem in broken:
        print("FAIL  the part \"%s\" ends: %s: %s" % (name, type(problem).__name__, problem))
    failed = sum(pair.checks.failed for pair, _, _ in pairs) + len(broken)
    if failed:
        print("work folder kept for a look:", root)
    else:
        shutil.rmtree(root, ignore_errors=True)
    print("FAILED" if failed else "OK", failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
