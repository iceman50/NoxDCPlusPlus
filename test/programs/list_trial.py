#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""A real ADCH++ hub on loopback and two noxdcpp: one shares a folder, the other gets its file list (all of it, then
as partial lists) in a file list window and downloads a file from the window.

Needs a build of ADCH++ (the ADCHPPD program and the folder ADCHPP_ETC with its adchpp.xml; see program.py for the places
they have by default). Nothing leaves the machine: the hubs and the programs are on 127.0.0.1.
Run: python3 list_trial.py   (NOX_QT names the noxdcpp to try)"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402
from daemon_smoke import Checks  # noqa: E402

EXE = os.path.abspath(os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/noxdcpp"))

# What Alice shares: two folders and a file at the top.
FILES = {"Docs/readme.txt": b"read me, please\n" * 40, "Docs/notes.txt": b"notes\n" * 100, "Music/song.bin": os.urandom(300 * 1024), "top.bin": os.urandom(1000)}


class Trial:
    def __init__(self, root, label, wanted, args, fonts):
        self.root, self.label, self.wanted, self.args, self.fonts = os.path.join(root, label), label, wanted, args, fonts
        self.checks = Checks()

    def check(self, ok, what, detail=""):
        self.checks.check(ok, self.label + ": " + what, detail)

    def start(self, name, url, *args):
        env = program.environment(os.path.join(self.root, "home"), QT_QPA_PLATFORM="offscreen", **self.fonts)
        return program.start([EXE, "--config", os.path.join(self.root, name) + os.sep, "--smoke-report", os.path.join(self.root, name + ".json"),
                              "--smoke-hub", url, "--smoke-users", "2", *args], env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    def run(self):
        share, got = os.path.join(self.root, "share") + os.sep, os.path.join(self.root, "got")
        for folder in ("home", "share/Docs", "share/Music", "got"):
            os.makedirs(os.path.join(self.root, folder))
        for name, data in FILES.items():
            with open(share + name, "wb") as out:
                out.write(data)
        program.profile(os.path.join(self.root, "A"), "Alice", "", '<Share><Directory Virtual="Stuff">%s</Directory></Share>' % share)
        program.profile(os.path.join(self.root, "B"), "Bob", program.active())
        data = FILES["Docs/" + self.wanted]
        hub = program.AdchHub(os.path.join(self.root, "hub"))
        try:
            # Alice comes first and has the time to read what she shares.
            a = self.start("A", hub.url, "--passive", "--smoke-timeout", "120", "--smoke-linger", "40")
            time.sleep(8)
            b = self.start("B", hub.url, "--smoke-timeout", "60", "--smoke-linger", "1", "--smoke-list", "Alice", *self.args,
                           "--smoke-list-pick", "Stuff\\|Stuff\\Docs\\", "--smoke-list-get", self.wanted, "--smoke-list-to", got, "--smoke-list-size", str(len(data)))
            code = program.wait_or_kill(b, 90)
            said = b.stderr.read()
            # Alice has no more to do.
            program.end(a)
            left = program.wait_or_kill(a, 20)
        finally:
            hub.close()
        path = os.path.join(self.root, "B.json")
        report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        shown = report.get("fileList", {})
        partial = "--smoke-list-browse" in self.args
        self.check(code == 0 and report.get("ok") is True, "Bob finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), said[-400:]))
        self.check(left == 0, "Alice ends when she is asked to", str(left))
        self.check(shown.get("title", "").startswith("Alice - "), "the window is titled with the user and the hub", str(shown.get("title")))
        self.check(shown.get("partial") == partial, "the kind of list is the one asked for", str(shown.get("partial")))
        self.check(shown.get("names") == ["Stuff"], "the top of the list is the shared folder", str(shown.get("names")))
        self.check(not shown.get("pickMissing"), "the folders are there to choose", str(shown.get("pickMissing")))
        self.check(shown.get("pickNames") == ["notes.txt", "readme.txt"], "the folder Docs shows its files", str(shown.get("pickNames")))
        if partial:
            self.check(shown.get("pickMessage") == "Partial file list loaded", "the folder came in a partial list", str(shown.get("pickMessage")))
        else:
            self.check(shown.get("totalFiles") == "Files (total): 4", "the list says how many files there are", str(shown.get("totalFiles")))
        self.check(shown.get("getFound") is True, "the file to download is in the window", str(shown.get("getFound")))
        self.check(shown.get("gotSize") == len(data), "the file came whole", "%s != %s" % (shown.get("gotSize"), len(data)))
        path = os.path.join(got, self.wanted)
        self.check(os.path.exists(path) and open(path, "rb").read() == data, "and is the same as the shared file")
        errors = [line for line in report.get("log", []) if " ERROR " in line]
        self.check(not errors, "no errors in the log of Bob", "; ".join(errors[:4]))


def main():
    root = tempfile.mkdtemp(prefix="nox-list-trial-")
    os.makedirs(os.path.join(root, "fonts"))
    fonts = program.fonts(os.path.join(root, "fonts"))
    trials = [
        # The whole list: it opens when it is there, and a file of a folder is downloaded from the window.
        Trial(root, "full", "readme.txt", [], fonts),
        # A start of the list, then the folders one at a time, as partial lists.
        Trial(root, "partial", "notes.txt", ["--smoke-list-browse"], fonts),
    ]
    broken = program.at_the_same_time([(trial.label, trial.run) for trial in trials], len(trials))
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
