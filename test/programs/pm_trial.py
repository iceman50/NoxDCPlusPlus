#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""A real ADCH++ hub on loopback and two noxdcpp: a private chat through the hub, then over a direct channel (with the
typing indicator and the "seen" message that go over it).

Needs a build of ADCH++ (the ADCHPPD program and the folder ADCHPP_ETC with its adchpp.xml; see program.py for the places
they have by default). Nothing leaves the machine: the hubs and the programs are on 127.0.0.1.
Run: python3 pm_trial.py   (NOX_QT names the noxdcpp to try)"""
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


class Pair:
    """Alice (passive) and Bob (active) on a hub of their own."""

    def __init__(self, root, label, fonts):
        self.root, self.label, self.fonts = os.path.join(root, label), label, fonts
        self.checks = Checks()
        os.makedirs(os.path.join(self.root, "home"))

    def check(self, ok, what, detail=""):
        self.checks.check(ok, self.label + ": " + what, detail)

    def start(self, name, url, *args):
        env = program.environment(os.path.join(self.root, "home"), QT_QPA_PLATFORM="offscreen", **self.fonts)
        return program.start([EXE, "--config", os.path.join(self.root, name) + os.sep, "--smoke-report", os.path.join(self.root, name + ".json"),
                              "--smoke-hub", url, "--smoke-users", "2", "--smoke-timeout", "60", *args], env,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    def run(self, a_args, b_args, a_settings=""):
        """What came of both: the first private chat of each, with its text."""
        program.profile(os.path.join(self.root, "A"), "Alice", a_settings)
        program.profile(os.path.join(self.root, "B"), "Bob", program.active())
        hub = program.AdchHub(os.path.join(self.root, "hub"))
        try:
            b = self.start("B", hub.url, *b_args)
            time.sleep(3)
            a = self.start("A", hub.url, "--passive", *a_args)
            result = {}
            for name, process in (("A", a), ("B", b)):
                code = program.wait_or_kill(process, 90)
                said = process.stderr.read()
                path = os.path.join(self.root, name + ".json")
                report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
                chats = report.get("privateChats", [])
                chat = dict(chats[0], text="\n".join(chats[0]["chat"])) if chats else {"text": ""}
                self.check(code == 0 and report.get("ok") is True, name + " finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), said[-300:]))
                self.check(len(chats) == 1, name + " has one private chat", str(len(chats)))
                errors = [line for line in report.get("log", []) if " ERROR " in line]
                self.check(not errors, name + " has no errors in the log", "; ".join(errors[:4]))
                result[name] = chat
            return result["A"], result["B"]
        finally:
            hub.close()


def through_the_hub(pair):
    a, b = pair.run(["--smoke-peer", "Bob", "--smoke-pm", "hubping", "--smoke-expect", "hubpong", "--smoke-linger", "2"],
                    ["--smoke-expect", "hubping", "--smoke-reply", "hubpong", "--smoke-linger", "3"])
    for name, chat in (("A", a), ("B", b)):
        pair.check("hubping" in chat["text"] and "hubpong" in chat["text"], name + " has both messages", chat["text"][-300:])
        pair.check(chat.get("directMessages") == 0, name + ": all of it went through the hub", str(chat.get("directMessages")))
    pair.check((a.get("nick"), b.get("nick")) == ("Bob", "Alice"), "each chat is with the other", "%s %s" % (a.get("nick"), b.get("nick")))


def over_a_direct_channel(pair):
    """A (passive) opens it to B (active)."""
    a, b = pair.run(["--smoke-peer", "Bob", "--smoke-direct", "--smoke-pm", "ping", "--smoke-expect", "pong", "--smoke-type", "typing now", "--smoke-linger", "3"],
                    ["--smoke-expect", "ping", "--smoke-reply", "pong", "--smoke-linger", "8"])
    for name, chat in (("A", a), ("B", b)):
        pair.check("ping" in chat["text"] and "pong" in chat["text"], name + " has both messages", chat["text"][-400:])
        pair.check(chat.get("directMessages", 0) >= 2, name + ": the messages went over the direct channel", str(chat.get("directMessages")))
    pair.check("A direct encrypted channel has been established" in a["text"], "A was told the channel is open", a["text"][:400])
    pair.check(a.get("seenEvents", 0) >= 1 and "Message seen" in a["text"], "A was told that B saw the message", str(a.get("seenEvents")))
    pair.check(b.get("typingEvents", 0) >= 1, "B was told that A was typing", str(b.get("typingEvents")))


def a_channel_that_opens_by_itself(pair):
    """"Always attempt to establish direct encrypted private message channels": nobody asks for the channel."""
    a, b = pair.run(["--smoke-peer", "Bob", "--smoke-pm", "ping", "--smoke-expect", "pong", "--smoke-linger", "6"],
                    ["--smoke-expect", "ping", "--smoke-reply", "pong", "--smoke-linger", "10"], a_settings='<AlwaysCCPM type="int">1</AlwaysCCPM>')
    for name, chat in (("A", a), ("B", b)):
        pair.check("ping" in chat["text"] and "pong" in chat["text"], name + " has both messages", chat["text"][-400:])
        pair.check(chat["text"].count("A direct encrypted channel has been established") == 1, name + " was told, once, that a channel is open", chat["text"][:400])
    pair.check("Establishing a direct encrypted channel..." not in a["text"], "nothing is said while the program tries by itself", a["text"][:400])


def main():
    root = tempfile.mkdtemp(prefix="nox-pm-trial-")
    os.makedirs(os.path.join(root, "fonts"))
    fonts = program.fonts(os.path.join(root, "fonts"))
    pairs = [(Pair(root, label, fonts), part) for label, part in (("hub", through_the_hub), ("direct", over_a_direct_channel), ("always", a_channel_that_opens_by_itself))]
    broken = program.at_the_same_time([(pair.label, lambda pair=pair, part=part: part(pair)) for pair, part in pairs], len(pairs))
    for name, problem in broken:
        print("FAIL  the part \"%s\" ends: %s: %s" % (name, type(problem).__name__, problem))
    failed = sum(pair.checks.failed for pair, _ in pairs) + len(broken)
    if failed:
        print("work folder kept for a look:", root)
    else:
        shutil.rmtree(root, ignore_errors=True)
    print("FAILED" if failed else "OK", failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
