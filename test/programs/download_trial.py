#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Users who send something harmful when noxdcpp asks them for file lists, hash trees and files: does the program go on, and does it end?

Each round has a program with a profile of its own and a queue of files, and two small hubs on 127.0.0.1 that this script plays, one of ADC and one of
NMDC, with users who have the files. The program connects to the users, and gets sizes that make no sense, data that is damaged, too short, too long
or packed so that it grows a thousandfold, answers to what it has not asked for, and sometimes what it wants. The hubs also say that users have files
of the queue, so that the program gets their lists too.
Run: python3 download_trial.py [--ui PROGRAM] [--seconds 25] [--rounds 4] [--seed 1] [--jobs 4] [--platform windows]
A seed makes the same answers again, though not at the same moments. Best run with a build that has AddressSanitizer (build.py build --checks)."""
import argparse
import base64
import bz2
import collections
import functools
import os
import random
import shutil
import sys
import tempfile
import threading
import time
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import damaged_trial  # noqa: E402
import hostile_trial  # noqa: E402
import program  # noqa: E402
from hostile_trial import B32  # noqa: E402

USERS = 60
# Two small files whose hashes are known: 1024 and 1025 times the letter A.
KNOWN = {b"L66Q4YVNAFWVS23X2HJIRA5ZJ7WXR3F26RSASFA": 1024, b"PZMRYHGY6LTBEH63ZWAHDORHSYTLO4LEFUIKHWY": 1025}
SIZES = [1, 100, 65536, 65537, 200000, 1000000, 1 << 50, 1 << 60]


def cid(number):
    """An ID that belongs to nobody (its last letter has bits that are not used, which are zero)."""
    r = random.Random(number)
    return bytes(r.choice(B32.encode()) for _ in range(38)) + b"A"


class Queue:
    """The files that the program wants: their hashes, sizes and the numbers of the users who have them."""

    def __init__(self, r, users):
        self.files = {root: (size, list(range(users))) for root, size in KNOWN.items()}
        for i in range(120):
            self.files[cid(r.random())] = (r.choice(SIZES), r.sample(range(users), 3))

    def xml(self, folder, hub, cids):
        items = []
        # (The two that can be finished are there ten times.)
        for number, (root, (size, sources)) in enumerate(list(self.files.items())[:len(KNOWN)] * 9 + list(self.files.items())):
            items.append('<Download Target="%s" Size="%d" Priority="%d" Added="1700000000" TTH="%s">%s</Download>' % (
                os.path.join(folder, "file %d.bin" % number), size, 1 + number % 5, root.decode(), "".join('<Source CID="%s" Nick="User%05d" Hub="%s"/>' % (cids[i].decode(), i, hub) for i in sources)))
        return '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<Downloads Version="0.1.1">%s</Downloads>\n' % "\n".join(items)


class Hub(hostile_trial.Server):
    """A hub that behaves: it passes on that the program wants to have a connection, and tells the program the port of the sender."""

    def __init__(self, seed, record, sender, cids, queue):
        self.sender, self.cids, self.queue = sender, cids, queue
        super().__init__(seed, record)

    def life(self, say):
        """Somebody has a file of the queue, so the program gets that user's list. And users leave and come back: the program waits a minute until
        it tries one again, but not when it has seen that the user was away."""
        r, files, here, away = self.rng, list(self.queue.files.items()), set(range(len(self.cids))), collections.deque()
        while not self.stopped:
            for i in r.sample(sorted(here), 3):
                root, (size, _) = r.choice(files)
                say(self.has(i, root, size))
            while away and away[0][0] < time.monotonic():
                i = away.popleft()[1]
                here.add(i)
                say(self.info(i))
            for i in r.sample(sorted(here), 2):
                here.remove(i)
                away.append((time.monotonic() + 1.3, i))
                say(self.left(i))
            time.sleep(0.15)


class AdcHub(Hub):
    scheme = "adc"

    @staticmethod
    def sid(i):
        return b"AB%c%c" % (ord(B32[i // 10]), ord(B32[i % 10]))

    def info(self, i):
        return b"BINF %s ID%s NIUser%05d I4127.0.0.1 SUTCP4 SL5 SS1 SF1 VEfuzz\n" % (self.sid(i), self.cids[i], i)

    def left(self, i):
        return b"IQUI %s\n" % self.sid(i)

    def has(self, i, root, size):
        return b"DRES %s AAAB TR%s SI%d FN/some/file.bin SL5 TO%d/x\n" % (self.sid(i), root, size, self.rng.choice([1, 2]))

    def talk(self, conn, send):
        ready, lock = threading.Event(), threading.Lock()

        def say(data):
            with lock:
                send(data)

        def line(text):
            words = text.split(b" ")
            if text.startswith(b"HSUP"):
                say(b"ISUP ADBASE ADTIGR\nISID AAAB\nIINF CT32 NIhub VEfuzz\n")
            elif text.startswith(b"BINF AAAB") and not ready.is_set():
                say(b"".join(self.info(i) for i in range(len(self.cids))) + text + b"\n")
                ready.set()
            elif words[0] == b"DRCM" and len(words) >= 5:
                user = B32.index(chr(words[2][2])) * 10 + B32.index(chr(words[2][3]))
                self.sender.expected[words[4]] = user
                self.sender.wanted += 1
                say(b"DCTM %s AAAB %s %d %s\n" % (words[2], words[3], self.sender.port, words[4]))
        hostile_trial.reader(conn, line, b"\n")
        if ready.wait(10):
            self.life(say)


class NmdcHub(Hub):
    scheme = "dchub"

    def info(self, i):
        return b"$MyINFO $ALL Friend%d d<x V:1,M:A,H:1/0/0,S:5>$ $LAN(T3)\x01$$1$|" % i

    def left(self, i):
        return b"$Quit Friend%d|" % i

    def has(self, i, root, size):
        return b"$SR Friend%d some\\file.bin\x05%d 5/5\x05TTH:%s (127.0.0.1:%d)|" % (i, size, root, self.port)

    def talk(self, conn, send):
        ready, lock, me = threading.Event(), threading.Lock(), []

        def say(data):
            with lock:
                send(data)

        def line(text):
            words = text.split(b" ")
            if words[0] == b"$ValidateNick":
                me.append(words[1])
                say(b"$HubName A hub|$Supports NoGetINFO UserIP2|$Hello " + words[1] + b"|")
            elif words[0] == b"$MyINFO" and not ready.is_set():
                say(b"".join(self.info(i) for i in range(len(self.cids))))
                ready.set()
            elif words[0] == b"$RevConnectToMe" and me:
                # (Each of them has an address of its own, by which the sender knows who is meant.)
                say(b"$ConnectToMe %s %s:%d|" % (me[0], hostile_trial.LOOPBACK[int(words[2][6:])].encode(), self.sender.port))
        hostile_trial.reader(conn, line, b"|")
        send(b"$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=x|")
        if ready.wait(10):
            self.life(say)


@functools.cache
def zeros():
    """Three hundred million zeros, packed: 300 KB."""
    return zlib.compress(bytes(300000000), 9)


@functools.cache
def zeros_bz2():
    return bz2.compress(b'<?xml version="1.0" encoding="utf-8"?>\n<FileListing Version="1" Base="/">' + b" " * 700000000, 9)


class Sender(hostile_trial.Server):
    """The users: each connection of the program to one of them ends here."""

    def __init__(self, seed, record, cids, queue):
        self.cids, self.queue, self.expected, self.asked, self.given = cids, queue, {}, collections.Counter(), collections.Counter()
        # How many connections the program asked the ADC hub for, and how many of them it made.
        self.wanted = self.came = 0
        super().__init__(seed, record, hostile_trial.LOOPBACK)

    def send(self, conn, data, log):
        # (The files are not worth keeping.)
        if log:
            log.write(data[:2000])
            log.flush()
        conn.sendall(data)

    def talk(self, conn, send):
        r = random.Random(self.rng.random())
        adc = hostile_trial.Adc(random.Random(r.random()), 1)
        nmdc = hostile_trial.Nmdc(random.Random(r.random()), 1)
        data, asked = conn.recv(65536), 0
        end, get, answer = (b"|", b"$ADCGET", b"$ADCSND ") if data.startswith(b"$") else (b"\n", b"CGET", b"CSND ")
        while not self.stopped and asked < 40:
            while end not in data:
                chunk = conn.recv(65536)
                if not chunk:
                    return
                data += chunk
            line, data = data.split(end, 1)
            words = line.split(b" ")
            if words[0] == b"$MyNick":
                send(b"$MyNick Friend%d|$Lock EXTENDEDPROTOCOL/x Pk=x|" % hostile_trial.LOOPBACK.index(conn.getsockname()[0]))
            elif words[0] == b"$Lock":
                send(b"$Supports MiniSlots XmlBZList ADCGet TTHL TTHF" + r.choice([b" ZLIG", b""]) + b" |$Direction " + r.choice([b"Upload 5", b"Upload 5", b"Upload 5", b"Download 40000"]) + b"|$Key x|")
            elif words[0] == b"CSUP":
                send(b"CSUP ADBASE ADTIGR ADBZIP ADZLIG" + b"".join(name for name in (b" ADZSTD", b" ADMCN1", b" ADCPMI") if r.random() < 0.5) + b"\n")
            elif words[0] == b"CINF":
                token = next((word[2:] for word in words if word.startswith(b"TO")), b"")
                user = self.expected.get(token, 0)
                self.came += token in self.expected
                send(b"CINF ID" + self.cids[user] + b" TO" + token + (b" CO" + r.choice([b"1", b"5", b"999999999"]) if r.random() < 0.3 else b"") + b"\n")
            elif words[0] == get and len(words) >= 5:
                asked += 1
                self.asked["of NMDC"] += end == b"|"
                self.asked[self.kind_of(words)] += 1
                if end == b"|" and r.random() < 0.15:
                    send(r.choice([b"$MaxedOut|", b"$MaxedOut " + nmdc.number() + b"|", b"$Error no more exists|", b"$Error File Not Available|", b"$Failed x|", b"$FileLength " + nmdc.number() + b"|", b"$Canceled|", b"$Get x$1|",
                                   b"$ADCGET file files.xml.bz2 0 -1|", b"$Supports|", b"$Direction Upload 1|", b"$MyNick Friend2|", b"$Lock x|", b"$Key|", b"$ADCSND|", b"$MSG x|", b"$" + nmdc.junk(9).replace(b"|", b"") + b"|"]))
                elif r.random() < 0.08:
                    send(adc.broken(r.choice([b"CSTA 151 text", b"CGET file files.xml.bz2 0 -1", b"CSND file x 0 1", b"CSUP RMBASE", b"CINF ID" + self.cids[0], b"CNTD", b"CMSG hello"])).replace(b"\n", b"") + b"\n")
                if not self.answer(r, adc, send, words, end, answer):
                    return

    @staticmethod
    def kind_of(words):
        """What is asked for: "list" is a part of a file list, "lists" are whole ones."""
        return "lists" if words[2].startswith(b"files.xml") else words[1].decode()

    def answer(self, r, adc, send, words, end, answer):
        """Answers a request; False when the user leaves after that."""
        kind, name, start, count = words[1], words[2], int(words[3]), int(words[4])
        head = answer + kind + b" " + name + b" "
        k = r.random()
        if k < 0.10:
            # No, for a reason or without one.
            send(r.choice([b"CSTA 151 none", b"CSTA 153 full", b"CSTA 153 full QP" + adc.number(), b"CSTA 152 x", b"CSTA 100 x", b"CSTA 253 x", b"CSTA 051 x", b"CSTA 000 x", b"CSTA", b"CSTA 1", b"CSTA x51 y", b"CSTA 251"]) + end)
            return r.random() < 0.5
        if k < 0.20:
            # Numbers that make no sense, or another file.
            send(r.choice([
                head + adc.number() + b" " + adc.number(), head + b"%d " % start + adc.number(), head + adc.number() + b" 24", answer + kind + b" / 0 24", answer + b"x " + name + b" 0 24", answer + kind, answer]) + r.choice([b"", b"", b" ZL1", b" ZS1"]) + end + r.randbytes(r.choice([0, 24, 5000])))
            return r.random() < 0.3
        good = self.content(r, kind, name, start, count)
        packed = b""
        if k < 0.30:
            # Something packed that is much larger than it says, or than what was asked for.
            large = zeros()
            size = r.choice([len(good), 24, 24 * 1024 * 1024, 300000000, 1 << 40, 300000001])
            send(head + b"%d %d ZL1" % (start, size) + end + large)
            self.given["bombs"] += 1
            return False
        if b"ZL1" in words and r.random() < 0.5:
            packed = b" ZL1"
        if r.random() < 0.05:
            packed = r.choice([b" ZL1", b" ZS1", b" ZL1 ZS1"])
        size = len(good)
        data = zlib.compress(good, 1) if packed == b" ZL1" else good
        if k < 0.42:
            data = data[:r.randrange(len(data) + 1)]
            send(head + b"%d %d%s" % (start, size, packed) + end + data)
            return False
        if k < 0.52:
            data = data + r.randbytes(r.choice([1, 100, 70000]))
        elif k < 0.62 and data:
            data = bytearray(data)
            for _ in range(r.randrange(1, 5)):
                data[r.randrange(len(data))] = r.randrange(256)
            data = bytes(data)
        else:
            self.given[self.kind_of(words)] += 1
        send(head + b"%d %d%s" % (start, size, packed) + end)
        step = r.choice([1, 24, 1000]) if len(data) < 200 else r.choice([5000, 100000, len(data)])
        for at in range(0, len(data), step):
            send(data[at:at + step])
        return True

    def content(self, r, kind, name, start, count):
        """What the program wants to have, more or less."""
        if kind == b"tthl":
            root = base64.b32decode(name[4:43] + b"=")[:24] if len(name) >= 43 else bytes(24)
            # (A tree with one leaf is the hash of the file itself, so it is right for any file.)
            return root if r.random() < 0.7 else r.randbytes(24 * r.choice([1, 2, 3, 100, 512, 5000, 100000]))
        if kind == b"list" or name.startswith(b"files.xml"):
            k = r.random()
            if k < 0.05 and name.endswith(b".bz2"):
                self.given["packed lists"] += 1
                return zeros_bz2()
            maker = damaged_trial.Round.__new__(damaged_trial.Round)
            maker.rng = r
            known = "".join('<File Name="%d.bin" Size="%d" TTH="%s"/>' % (i, size, root.decode()) for i, (root, (size, _)) in enumerate(self.queue.files.items()))
            body = known if k < 0.3 else maker.tree(0, [r.choice([5, 200, 2000])])
            base = name.decode("utf-8", "replace") if kind == b"list" else r.choice(["/", "/", "", "/a/b/", "x", "/" + "a/" * 30000])
            xml = ('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<FileListing Version="1" CID="%s" Base=%s Generator="x">%s</FileListing>' % ("A" * 39, damaged_trial.quoteattr(base), body)).encode("utf-8", "surrogatepass")
            if r.random() < 0.3:
                xml = maker.damaged(xml)
            return bz2.compress(xml, 1) if name.endswith(b".bz2") else xml
        root, size = name[4:43], self.queue.files.get(name[4:43], (0, []))[0]
        left = max(min(size - start, count if count >= 0 else size), 0)
        if root in KNOWN:
            return (b"A" * size)[start:start + left]
        return r.randbytes(min(left, 3000000))


class Round(hostile_trial.Round):
    def run(self):
        sent, profile = os.path.join(self.folder, "sent"), os.path.join(self.folder, "profile")
        got = os.path.join(self.folder, "got")
        for folder in (sent, got, os.path.join(self.folder, "home")):
            os.makedirs(folder)
        r = random.Random(self.seed)
        cids = [cid(self.seed * 1000 + i) for i in range(USERS)]
        queue = Queue(r, USERS)
        sender = Sender(self.seed * 1000, sent, cids, queue)
        hubs = [AdcHub(self.seed * 1000 + 1, sent, sender, cids, queue), NmdcHub(self.seed * 1000 + 2, sent, sender, cids[:len(hostile_trial.LOOPBACK)], queue)]
        addresses = ["%s://127.0.0.1:%d" % (hub.scheme, hub.port) for hub in hubs]
        # (No limit for downloads at the same time; the lists of users who have a file of the queue are compared with it.)
        settings = hostile_trial.SETTINGS + hostile_trial.UNLIMITED + ('<DownloadSlots type="int">0</DownloadSlots><AutoSearch type="int">0</AutoSearch><AutoSearchAutoMatch type="int">1</AutoSearchAutoMatch>'
                                             '<PreferZstd type="int">%d</PreferZstd><SegmentedDL type="int">%d</SegmentedDL><MaxFilelistSize type="int">20</MaxFilelistSize><DownloadDirectory type="string">%s</DownloadDirectory>'
                                             '<SkipCloneSources type="int">0</SkipCloneSources>' % (self.seed % 2, self.seed % 3 != 0, got + os.sep))
        windows = "".join('<Window Id="%s"/>' % name for name in ("Queue", "FinishedDownloads", "SystemLog"))
        windows += "".join('<Window Id="Hub"><Param Id="Address">%s</Param></Window>' % address for address in addresses)
        program.profile(profile, "Hostage", settings, "<Windows>%s</Windows>" % windows)
        with open(os.path.join(profile, "Queue.xml"), "w", encoding="utf-8", newline="") as file:
            file.write(queue.xml(got, addresses[0], cids))
        env = program.environment(os.path.join(self.folder, "home"), QT_QPA_PLATFORM=self.options.platform, QT_FORCE_STDERR_LOGGING="1", **self.fonts)
        said = os.path.join(self.folder, "said.txt")
        with open(said, "wb") as output:
            process = program.start([os.path.abspath(self.options.ui), "--config", profile + os.sep, "--passive"], env, cwd=self.folder, stdin=program.subprocess.DEVNULL, stdout=output, stderr=output)
            began, answers, most = time.monotonic(), program.Answers(process, profile, env), 0
            while time.monotonic() - began < self.options.seconds and process.poll() is None:
                most = max(most, program.memory_of(process))
                time.sleep(0.05)
            longest = answers.longest()
            early = process.poll() is not None
            if not early:
                program.end(process)
            code = program.wait_or_kill(process, 60)
        for server in [sender] + hubs:
            server.stop()
        problems = self.problems(process, code, early, longest, said, profile)
        if most > self.options.memory << 20:
            problems.append("it had %d MB of memory" % (most >> 20))
        if sender.came * 2 < sender.wanted:
            problems.append("it asked users of ADC for %d connections and made only %d of them" % (sender.wanted, sender.came))
        finished = sum(1 for name in os.listdir(got) if not name.endswith(".dctmp"))
        print("%s  seed %d: %d connections (%d of %d that it wanted of ADC), asked for %s; good answers: %s; %d files are finished; longest wait for an answer %.2f s, %d MB at most" % (
            "FAIL" if problems else "PASS", self.seed, sender.connections, sender.came, sender.wanted, self.shown_counts(sender.asked), self.shown_counts(sender.given), finished, longest, most >> 20))
        for problem in problems:
            print("      " + problem)
        self.good = not problems
        if problems:
            print("      what was sent: " + sent)
        elif not (sender.asked["tthl"] and sender.asked["file"] and sender.asked["lists"] and sender.asked["of NMDC"] and finished):
            print("      (the program has hardly asked for anything)")
            self.good = False

    @staticmethod
    def shown_counts(counts):
        return ", ".join("%s %d" % one for one in sorted(counts.items())) or "nothing"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", default=os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/noxdcpp"), help="the program to try")
    parser.add_argument("--seconds", type=float, default=25, help="how long a round goes on")
    parser.add_argument("--rounds", type=int, default=4)
    parser.add_argument("--seed", type=int, default=1, help="the number of the first round")
    parser.add_argument("--jobs", type=int, default=4, help="how many rounds run at the same time")
    parser.add_argument("--longest", type=float, default=3, help="the seconds that the window may take to answer")
    parser.add_argument("--memory", type=int, default=1500, help="how many MB of memory the program may have")
    parser.add_argument("--platform", default="offscreen", help="windows: with real windows, on a desktop of its own")
    options = parser.parse_args()
    if options.platform == "windows" and "NOX_TEST_DESKTOP" not in os.environ:
        os.environ["NOX_TEST_DESKTOP"] = "1"
        return program.on_a_desktop_of_its_own([sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]])
    return hostile_trial.run_rounds(Round, options, "nox-download-trial-")


if __name__ == "__main__":
    sys.exit(main())
