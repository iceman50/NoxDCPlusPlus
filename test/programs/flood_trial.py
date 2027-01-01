#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Hubs and users that send one thing without end: does noxdcpp go on, does its memory stay small, and does it end?

Each round has a program with a profile of its own and one small hub on 127.0.0.1 that this script plays. When the program is in, the hub sends lines of
one kind (chat, users who come and go, searches, commands for the menus and so on), as fast as the program takes them. Or it tells the program to connect
to a user, who does it ("nmdc user files" and the like); one who is "deaf" never reads what the program answers.
Run: python3 flood_trial.py [--ui PROGRAM] [--kind "nmdc chat" ...] [--seconds 8] [--jobs 4] [--longest 1.5] [--memory 400] [--platform windows]
Best run with the usual build: one with AddressSanitizer is slower and takes far more memory (--seconds 20 --longest 20 --memory 6000)."""
import argparse
import os
import random
import sys
import threading
import time
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hostile_trial  # noqa: E402
import program  # noqa: E402
from hostile_trial import B32  # noqa: E402

USERS = 100
CIDS = ["".join(random.Random(i).choices(B32, k=38)) + "A" for i in range(USERS)]
WORDS = "a few words of text, a link https://example.org/%d and :) more"


def sid(i):
    return "".join(B32[(1000 + i) >> shift & 31] for shift in (15, 10, 5, 0))


def user(i):
    return "User%05d" % (i % USERS)


def myinfo(nick, i):
    return "$MyINFO $ALL %s a description of %d<x V:1,M:A,H:1/0/0,S:3>$ $LAN(T3)\x01$user%d@example.org$%d$|" % (nick, i, i, i * 1000003)


def inf(i, name="User"):
    """A user of an ADC hub (there is only room for so many: they come again)."""
    i %= 900000
    cid = CIDS[i] if i < USERS else CIDS[i % USERS][:30] + "".join(B32[i >> shift & 31] for shift in (15, 10, 5, 0)) + "AAAAA"
    return "BINF %s ID%s NI%s%07d DEa\\sdescription\\sof\\s%d SS%d SF%d SL3 HN1 HR0 HO0 I4127.0.0.1 SUTCP4,ADC0 VEx\n" % (sid(i), cid, name, i, i, i * 1000, i % 1000)


def long(piece, size, i=0):
    """`size` characters of a piece of text that goes on and on (with a number in it that goes up)."""
    return "".join(piece.replace("%d", str(i * 1000 + j)) for j in range(size // len(piece) + 1))[:size]


def one_long_line(piece, size, line="<%(user)s> %(text)s|"):
    """Every hundredth line is a long one."""
    return lambda i, me: "" if i % 100 else line % {"user": user(i // 100), "sid": sid(i // 100 % USERS), "me": me, "i": i, "text": long(piece, size, i)}


def formatted(piece, start="", every=100, size=60000):
    """One line in `every` is a text of `size` characters in the format of ADC RTF0 (CommonMark). (A chat shows one as plain text when its markup has more
    than 256 KiB: the sizes are the largest ones that still have their looks.)"""
    def line(i, me):
        if i % every:
            return ""
        text = start + long(piece, size, i)
        return "BMSG %s %s RT1\n" % (sid(i // every % USERS), text.replace("\\", "\\\\").replace(" ", "\\s").replace("\n", "\\n"))
    return line


def once(text):
    """Said once: the hub has nothing more to say."""
    return lambda i, me: text(me) if i == 0 else ""


def packed(on, line):
    """Many lines, packed: some bytes for each of them."""
    return lambda i, me: b"" if i % 500 else on + zlib.compress("".join(line % j for j in range(i, i + 5000)).encode())


# What a hub sends: the text for a number that goes up (`me` is the nick of the program).
KINDS = {
    "nmdc chat": lambda i, me: "<%s> %s|" % (user(i), WORDS % i),
    "nmdc status": lambda i, me: "*** a line of the hub itself, number %d|" % i,
    "nmdc links": one_long_line("http://a%d.example.org/x ", 160000),
    "nmdc short links": one_long_line("http://%d ", 160000),
    "nmdc smileys": one_long_line(":) :( ;) %d ", 160000),
    "nmdc one word": one_long_line("a%d", 160000),
    "nmdc too long": one_long_line("words and more words, %d ", 600000),
    # (Texts that take the longest when each step goes through all that follows.)
    "nmdc colons": one_long_line("a:", 160000),
    "nmdc brackets": one_long_line("<", 400000),
    "nmdc escapes": one_long_line("&#36;", 400000),
    "nmdc line breaks": one_long_line("\n[", 160000),
    "nmdc magnets": one_long_line("magnet:?kt=a&dn=b ", 160000),
    "nmdc long private": one_long_line("\n", 400000, "$To: %(me)s From: %(user)s $<%(user)s> %(text)s|"),
    "nmdc long commands": one_long_line("/", 400000, "$UserCommand 1 15 Name %(i)d %(text)s$x|"),
    "nmdc long searches": one_long_line("a$", 400000, "$Search Hub:%(user)s F?T?0?1?%(text)s|"),
    "nmdc long tags": one_long_line("S:1,H:1/2/3,", 400000, "$MyINFO $ALL %(user)s text<x V:1,%(text)s>$ $A$$0$|"),
    "nmdc long supports": one_long_line("Word%d ", 400000, "$Supports %(text)s|"),
    "nmdc long topics": one_long_line("a topic ", 400000, "$HubTopic %(i)d %(text)s|"),
    "nmdc long address": once(lambda me: "$ForceMove %s|" % long("a.b", 400000)),
    "nmdc private": lambda i, me: "$To: %s From: %s $<%s> %s|" % (me, user(i), user(i), WORDS % i),
    "nmdc private from strangers": lambda i, me: "$To: %s From: New%07d $<New%07d> hello|" % (me, i, i),
    "nmdc users": lambda i, me: "$Hello New%07d|%s" % (i, myinfo("New%07d" % i, i)) + ("$Quit New%07d|" % (i - 50) if i >= 50 else ""),
    "nmdc more and more users": lambda i, me: myinfo("New%07d" % i, i),
    "nmdc list of nicks": lambda i, me: "" if i % 5000 else "$NickList " + "".join("%x$$" % j for j in range(i, i + 5000)) + "|",
    "nmdc list of operators": lambda i, me: "" if i % 500 else "$OpList " + "".join(user(j) + "$$" for j in range(i, i + 5000)) + "|",
    "nmdc addresses": lambda i, me: "" if i % 500 else "$UserIP " + "".join("%s 127.%d.%d.1$$" % (user(j), i // 500 % 250, j % 250) for j in range(i, i + 5000)) + "|",
    "nmdc updates": lambda i, me: myinfo(user(i), i),
    "nmdc names": lambda i, me: "$HubName a name of the hub, number %d|" % i,
    "nmdc passwords": lambda i, me: "$GetPass|",
    "nmdc connections": lambda i, me: "$ConnectToMe %s 127.0.0.1:%d|" % (me, 40000 + i % 20000),
    "nmdc blocked connections": lambda i, me: "$ConnectToMe %s 127.0.0.1:0%d|" % (me, i),
    "nmdc connections elsewhere": lambda i, me: "$ConnectToMe %s 127.%d.%d.%d:%d|" % (me, i // 62500 % 250 + 1, i // 250 % 250, i % 250 + 1, 40000 + i % 20000),
    "nmdc requests": lambda i, me: "$RevConnectToMe %s %s|" % (user(i), me),
    "nmdc commands": lambda i, me: "$UserCommand 1 15 Folder %d\\Command number %d$<%%[mynick]> !do %d&#124;|" % (i % 50, i, i),
    "nmdc searches": lambda i, me: "$Search Hub:%s F?T?0?1?word%d|" % (user(i), i),
    "nmdc searches of strangers": lambda i, me: "$Search 127.0.%d.%d:%d F?T?0?1?word%d|" % (i % 250, i // 250 % 250 + 1, 1024 + i % 60000, i),
    "nmdc results": lambda i, me: "$SR %s a\\file %d.bin\x05%d 1/2\x05TTH:%s (127.0.0.1:411)|" % (user(i), i, i, CIDS[i % USERS]),
    "nmdc packed": packed(b"$ZOn|", "<User00001> number %d|"),
    "adc chat": lambda i, me: "BMSG %s %s\n" % (sid(i % USERS), (WORDS % i).replace(" ", "\\s")),
    "adc colons": one_long_line("a:", 160000, "BMSG %(sid)s %(text)s\n"),
    "adc line breaks": one_long_line("\\n[", 160000, "BMSG %(sid)s %(text)s\n"),
    "adc long private": one_long_line("\\n", 400000, "EMSG %(sid)s AAAB %(text)s PM%(sid)s\n"),
    "adc formatted": formatted("**A few** _words_ ~~of~~ `text`, [a link](https://example.org/%d) and :) more", "", 1, 80),
    "adc tables": formatted("|a|%d|\n", "|a|b|\n|-|-|\n", size=16000),
    "adc narrow tables": formatted("|a|\n", "|a|\n|-|\n", size=11000),
    "adc too long tables": formatted("|a|\n", "|a|\n|-|\n"),
    "adc wide tables": formatted("|" + "a|" * 40 + "\n", "|" + "a|" * 40 + "\n|" + "-|" * 40 + "\n", size=6500),
    "adc many tables": formatted("|a|\n|-|\n|b|\n\n", size=14000),
    "adc lists": formatted("- a\n"),
    "adc nested lists": formatted("".join("  " * i + "- a\n" for i in range(8))),
    "adc quotes": formatted("> a\n\nb\n\n", size=15000),
    "adc headings": formatted("# a\n", size=22000),
    "adc rules": formatted("---\n", size=10000),
    "adc emphasis": formatted("*a* **b** "),
    "adc code": formatted("```\na\n```\n"),
    "adc entities": formatted("&amp;&#x2022;"),
    "adc formatted links": formatted("[a](http://a%d.example.org) "),
    "adc pictures": formatted("![a](magnet:?xt=urn:tree:tiger:%s&xl=5&dn=a%%d.png) " % CIDS[0], size=40000),
    "adc packed": packed(b"IZON\n", "ISTA 000 number\\s%d\n"),
    "adc status": lambda i, me: "ISTA 000 a\\sline\\sof\\sthe\\shub,\\snumber\\s%d\n" % i,
    "adc private": lambda i, me: "EMSG %s AAAB a\\sprivate\\sline,\\snumber\\s%d PM%s\n" % (sid(i % USERS), i, sid(i % USERS)),
    "adc private from strangers": lambda i, me: inf(i + USERS, "New") + "EMSG %s AAAB hello PM%s\n" % (sid((i + USERS) % 900000), sid((i + USERS) % 900000)),
    "adc users": lambda i, me: inf(i + USERS, "New") + ("IQUI %s\n" % sid((i + USERS - 50) % 900000) if i >= 50 else ""),
    "adc more and more users": lambda i, me: inf(i + USERS, "New"),
    "adc updates": lambda i, me: "BINF %s DEanother\\sdescription\\s%d SS%d\n" % (sid(i % USERS), i, i * 1000),
    # (26 x 26 names of fields, for each of the users.)
    "adc unknown fields": lambda i, me: "BINF %s %c%c%s\n" % (sid(i // 676 % USERS), 65 + i % 26, 65 + i // 26 % 26, "x" * 2000),
    "adc long fields": one_long_line("AB%d ", 400000, "BINF %(sid)s %(text)s\n"),
    "adc long supports": one_long_line("ADW%d ", 400000, "ISUP %(text)s\n"),
    "adc long address": once(lambda me: "IQUI AAAB RDadc://%s\n" % long("a.b", 400000)),
    "adc names": lambda i, me: "IINF NIa\\sname\\sof\\sthe\\shub,\\snumber\\s%d\n" % i,
    "adc passwords": lambda i, me: "IGPA AEBAGBAFAYDQQCIKBMGA2DQPCAIREEYUCULBOGAZDINRYHI6D4\n",
    "adc connections": lambda i, me: "DCTM %s AAAB ADC/1.0 %d token%d\n" % (sid(i % USERS), 40000 + i % 20000, i),
    "adc secure connections": lambda i, me: "DCTM %s AAAB ADCS/0.10 %d token%d\n" % (sid(i % USERS), 40000 + i % 20000, i),
    "adc connections elsewhere": lambda i, me: "BINF %s I4127.%d.%d.%d\nDCTM %s AAAB ADC/1.0 %d token%d\n" % (
        sid(i % USERS), i // 62500 % 250 + 1, i // 250 % 250, i % 250 + 1, sid(i % USERS), 40000 + i % 20000, i),
    "adc blocked connections": lambda i, me: "DCTM %s AAAB ADC/1.0 0 token%d\n" % (sid(i % USERS), i),
    "adc second address": lambda i, me: "ITCP I62001:db8::%x P6%d TOtoken%d\n" % (i % 60000 + 1, 1024 + i % 60000, i),
    "adc long tokens": one_long_line("\\s", 400000, "DRCM %(sid)s AAAB ADC/1.0 %(i)d%(text)s\n"),
    "adc requests": lambda i, me: "DRCM %s AAAB ADC/1.0 token%d\n" % (sid(i % USERS), i),
    "adc commands": lambda i, me: "ICMD Folder\\s%d/Command\\snumber\\s%d TTBMSG\\sAAAB\\s!do\\n CT1\n" % (i % 50, i),
    "adc searches": lambda i, me: "BSCH %s ANword%d TOtoken%d\n" % (sid(i % USERS), i, i),
    "adc long searches": one_long_line("ANa ", 400000, "BSCH %(sid)s %(text)s\n"),
    "adc results": lambda i, me: "DRES %s AAAB FN/a/file\\s%d.bin SI%d SL3 TR%s TOnobody\n" % (sid(i % USERS), i, i, CIDS[i % USERS]),
    "adc hash filters": lambda i, me: "IGET blom / 0 128 BK8 BH24\n",
    "adc boards": lambda i, me: "IBBD BDboard%d PE31 MS65536 TS1700000000 OT1 NIBoard\\s%d DEtext\n" % (i, i),
    "adc posts": lambda i, me: "IBBL TR%s%04d%s BDnews TS%d SI100 ID%s TH%s NIsomebody SJa\\ssubject\\s%d\n" % (
        CIDS[i % USERS][:20], int(oct(i % 4096)[2:].replace("0", "7").replace("1", "6")), "A" * 15, 1700000000 + i, CIDS[0], CIDS[1], i),
}


# What a user sends whom the program is connected with.
TALK = {
    "nmdc user files": lambda i: "$ADCGET file TTH/%s 0 -1|" % CIDS[i % USERS],
    "nmdc user files, deaf": lambda i: "$ADCGET file TTH/%s 0 -1|" % CIDS[i % USERS],
    "nmdc user lists": lambda i: "$ADCGET list / 0 -1 RE1|",
    "nmdc user lists, deaf": lambda i: "$ADCGET list / 0 -1 RE1|",
    "nmdc user long names": lambda i: "" if i % 100 else "$ADCGET file %s 0 -1|" % long("a/", 400000),
    "nmdc user old requests": lambda i: "$Get a\\file %d.bin$1|" % i,
    "nmdc user errors": lambda i: "$Error a text %d|" % i,
    "nmdc user nonsense": lambda i: "$Nonsense %d|" % i,
    "nmdc user supports": lambda i: "$Supports %s|" % long("Word%d ", 1000, i),
    "adc user files": lambda i: "CGET file TTH/%s 0 -1\n" % CIDS[i % USERS],
    "adc user files, deaf": lambda i: "CGET file TTH/%s 0 -1\n" % CIDS[i % USERS],
    "adc user lists": lambda i: "CGET list / 0 -1 RE1\n",
    "adc user long names": lambda i: "" if i % 100 else "CGET file %s 0 -1\n" % long("a/", 400000),
    "adc user infos": lambda i: "CGFI file TTH/%s\n" % CIDS[i % USERS],
    "adc user status": lambda i: "CSTA 100 a\\stext\\s%d\n" % i,
    "adc user messages": lambda i: "CMSG a\\stext\\s%d\n" % i,
    "adc user nonsense": lambda i: "CXYZ a%d\n" % i,
}

# The program would connect to addresses that are not on this computer (those for examples, which nobody has): only when it is asked for,
# and best where there is no network, as in "unshare -rn".
ELSEWHERE = ["adc second address"]


class User(hostile_trial.Server):
    """The first of the users, whom the program connects to."""

    def __init__(self, kind, record):
        self.kind, self.flooding = kind, threading.Event()
        super().__init__(1, record)

    def guarded(self, conn, number):
        try:
            conn.settimeout(20)
            self.talk(conn, conn.sendall)
        except OSError:
            pass
        finally:
            conn.close()

    def talk(self, conn, send):
        # (The program speaks first.)
        conn.recv(4096)
        if self.kind.startswith("adc"):
            send(("CSUP ADBASE ADTIGR ADBZIP ADZLIG\nCINF ID%s\n" % CIDS[0]).encode())
        else:
            send(("$MyNick %s|$Lock EXTENDEDPROTOCOL/x Pk=x|$Supports MiniSlots XmlBZList ADCGet TTHL TTHF|$Direction Download 9|$Key x|" % user(0)).encode())
        if not self.kind.endswith("deaf"):
            hostile_trial.reader(conn, lambda line: None, b"\n")
        number = 0
        while not self.stopped:
            send("".join(TALK[self.kind](i) for i in range(number, number + 500)).encode())
            number += 500
            self.sent += 500
            self.flooding.set()


class Hub(hostile_trial.Server):
    def __init__(self, kind, record):
        self.scheme, self.text = "adc" if kind.startswith("adc") else "dchub", KINDS.get(kind)
        self.user = User(kind, record) if kind in TALK else None
        self.flooding = self.user.flooding if self.user else threading.Event()
        super().__init__(1, record)

    def stop(self):
        super().stop()
        if self.user:
            self.user.stop()
            self.sent = self.user.sent

    def guarded(self, conn, number):
        # (Nothing is kept of what is sent: it is far too much, and the same each time.)
        try:
            conn.settimeout(20)
            self.talk(conn, conn.sendall)
        except OSError:
            pass
        finally:
            conn.close()

    def talk(self, conn, send):
        ready, me = threading.Event(), []

        def nmdc(line):
            if line.startswith(b"$ValidateNick "):
                me.append(line.split(b" ", 1)[1].decode())
                send(("$HubName A hub|$Supports UserCommand NoGetINFO|$Hello %s|" % me[0]).encode())
            elif line.startswith(b"$MyINFO"):
                ready.set()

        def adc(line):
            if line.startswith(b"HSUP"):
                send(b"ISUP ADBASE ADTIGR ADUCM0 ADBBS0 ADRTF0\nISID AAAB\nIINF CT32 NIhub VEflood\n")
            elif line.startswith(b"BINF AAAB") and not ready.is_set():
                send(line + b"\n")
                ready.set()
        if self.scheme == "adc":
            hostile_trial.reader(conn, adc, b"\n")
        else:
            send(b"$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=x|")
            hostile_trial.reader(conn, nmdc, b"|")
        if not ready.wait(20):
            return
        send("".join(inf(i) if self.scheme == "adc" else myinfo(user(i), i) for i in range(USERS)).encode())
        while self.user and not self.stopped:
            # (Again when the program has left the user.)
            token = "token%d" % time.monotonic_ns()
            send((("DCTM %s AAAB ADC/1.0 %d %s\n" % (sid(0), self.user.port, token)) if self.scheme == "adc" else
                  "$ConnectToMe %s 127.0.0.1:%d|" % (me[0], self.user.port)).encode())
            time.sleep(1)
        self.flooding.set()
        number = 0
        while not self.stopped:
            lines = [self.text(i, me[0] if me else "") for i in range(number, number + 500)]
            send(b"".join(lines) if isinstance(lines[0], bytes) else "".join(lines).encode())
            number += 500
            self.sent += 500
            if not any(lines):
                time.sleep(0.1)


class Round(hostile_trial.Round):
    def run(self):
        kind = self.options.kinds[self.seed - 1]
        profile = os.path.join(self.folder, "profile")
        os.makedirs(os.path.join(self.folder, "home"))
        hub = Hub(kind, self.folder)
        program.profile(profile, "Hostage", SETTINGS, '<Windows><Window Id="Hub"><Param Id="Address">%s://127.0.0.1:%d</Param></Window></Windows>' % (hub.scheme, hub.port))
        env = program.environment(os.path.join(self.folder, "home"), QT_QPA_PLATFORM=self.options.platform, QT_FORCE_STDERR_LOGGING="1", **self.fonts)
        said = os.path.join(self.folder, "said.txt")
        with open(said, "wb") as output:
            process = program.start([os.path.abspath(self.options.ui), "--config", profile + os.sep, "--passive"], env, cwd=self.folder, stdin=program.subprocess.DEVNULL, stdout=output, stderr=output)
            hub.flooding.wait(60)
            began, answers, most = time.monotonic(), program.Answers(process, profile, env), 0
            while time.monotonic() - began < self.options.seconds and process.poll() is None:
                most = max(most, program.memory_of(process))
                time.sleep(0.02)
            longest = answers.longest()
            early = process.poll() is not None
            if not early:
                # (While the hub goes on. The time counts from here: to find the window of the program takes this script seconds while it makes long lines.)
                program.end(process)
            began = time.monotonic()
            code = program.wait_or_kill(process, 60)
            took = time.monotonic() - began
        hub.stop()
        problems = self.problems(process, code, early, longest, said, profile)
        if hub.user and not hub.user.connections:
            problems.append("the program did not connect to the user")
        if most > self.options.memory << 20:
            problems.append("it had %d MB of memory" % (most >> 20))
        if not early and took > self.options.end:
            problems.append("it took %.1f seconds to end" % took)
        if hub.sent < 500:
            problems.append("hardly anything was sent")
        print("%s  %-30s %8d sent, longest wait for an answer %.2f s, %4d MB at most, ended in %.2f s" % ("FAIL" if problems else "PASS", kind, hub.sent, longest, most >> 20, took))
        for problem in problems:
            print("      " + problem)
        self.good = not problems


SETTINGS = ('<IncomingConnections type="int">2</IncomingConnections><IncomingConnections6 type="int">2</IncomingConnections6>'
            '<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection><AutoDetectIncomingConnection6 type="int">0</AutoDetectIncomingConnection6>'
            '<ConfirmExit type="int">0</ConfirmExit><Slots type="int">3</Slots><RequireTLS type="int">0</RequireTLS>')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", default=os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/noxdcpp"), help="the program to try")
    parser.add_argument("--kind", action="append", choices=[*KINDS, *TALK], metavar="KIND", help="what the hub or the user sends: one of " + ", ".join('"%s"' % kind for kind in [*KINDS, *TALK]) + ' (all of them unless it is given, but not "%s")' % '", "'.join(ELSEWHERE))
    parser.add_argument("--seconds", type=float, default=8, help="how long the hub sends it")
    parser.add_argument("--jobs", type=int, default=4, help="how many programs run at the same time")
    parser.add_argument("--longest", type=float, default=1.5, help="the seconds that the window may take to answer")
    parser.add_argument("--memory", type=int, default=400, help="how many MB of memory the program may have")
    parser.add_argument("--end", type=float, default=5, help="the seconds that the program may take to end")
    parser.add_argument("--platform", default="offscreen", help="windows: with real windows, on a desktop of its own")
    # (For the processes that run one kind each.)
    parser.add_argument("--rounds", type=int, default=0, help=argparse.SUPPRESS)
    parser.add_argument("--seed", type=int, default=1, help=argparse.SUPPRESS)
    options = parser.parse_args()
    options.kinds = options.kind or [kind for kind in [*KINDS, *TALK] if kind not in ELSEWHERE]
    options.rounds = options.rounds or len(options.kinds)
    if options.platform == "windows" and "NOX_TEST_DESKTOP" not in os.environ:
        os.environ["NOX_TEST_DESKTOP"] = "1"
        return program.on_a_desktop_of_its_own([sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]])
    return hostile_trial.run_rounds(Round, options, "nox-flood-trial-")


if __name__ == "__main__":
    sys.exit(main())
