#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Hubs and users that send broken and hostile commands to nox-qt: does it go on, does its window answer, and does it end when it is asked to?

Each round starts one program with a profile of its own and several fake hubs on 127.0.0.1, NMDC and ADC in turn. They send what hubs and users can
send, as fast as the program takes it: commands with bytes changed, taken out or put in, numbers without end, text that is no UTF-8, formatted text that
is broken, names of other hubs, lines before the login. They also make the program connect to a user, who goes on in the same way. Every address in what is
sent is one of this computer, or none.
With --active the program also has open ports, on 127.0.0.1, and somebody who found them sends packets there and connects without being asked to.
Run: python3 hostile_trial.py [--ui PROGRAM] [--seconds 25] [--rounds 4] [--seed 1] [--jobs 4] [--active] [--platform windows]
A seed makes the same commands again. Best run with a build that has AddressSanitizer (scripts/build-qt.py --checks)."""
import argparse
import functools
import os
import random
import shutil
import socket
import ssl
import sys
import tempfile
import threading
import time
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402

B32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
SPECIAL = [b"$", b" ", b"  ", b"<", b">", b"$$", b"$ $", b"&#36;", b"&#124;", b"&amp;", b"&#0;", b"&#", b"&#x41;", b"%s%s%n", b"%[mynick]", b"%", b"\0", b"\r\n", b"\n", b"\t", b"\x01", b"\x7f", b"\xff\xfe",
    b"\xc3", b"\xe2\x82", b"\xf0\x9f\x98", b"\xed\xa0\x80", b"\xf4\x90\x80\x80", b"\xc0\x80", "\u202e".encode(), "\u200b".encode(), "\ufeff".encode(), "\u0301".encode() * 40, "\U0001F468\u200d\U0001F469\u200d\U0001F467".encode(),
    "\u0600\u06dd".encode(), "\u1100\u1161\u11a8".encode(), "\ufdfd".encode(), b"-1", b"0", b"2147483648", b"4294967296", b"9223372036854775808", b"-9223372036854775809", b"99999999999999999999999999", b"1e999", b"NaN",
    b"{\\rtf1 {\\b x", b"{\\rtf1{\\fonttbl{\\f0 a;}}\\f9 \\cf99 \\u-10179?\\'zz}", b"[b][i][u]", b"[/b]", b"[url=http://a]b[/url]", b"[color=#zzz]", b":)", b":D", b"(y)", b"http://", b"https://a/" + b"b" * 3000, b"magnet:?xt=urn:tree:tiger:",
    b"magnet:?xt=urn:tree:tiger:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA&xl=-5&dn=%00%ff", b"dchub://", b"adc://[::1", b"www.", b"\\", b"\\\\", b"/", b"//", b"../", b"C:\\", b"\\\\127.0.0.1\\x", b"file:///", b"<img src=x>", b"<b>", b"</FONT>", b"&lt;", b"'\"",
    b"/me ", b"*** ", b"is kicking a because: b", b"was kicked by", b"Hub-Security", b"banned", b"a" * 5000, b" " * 2000, b"\xe4\xb8\xad" * 700]
PORTS = [b"0", b"1", b"65535", b"65536", b"99999", b"-1", b"", b"1S", b"1PS", b"1NS User00001", b"1N User00001", b"1NPS User00001", b"1R", b"1RS", b"1RPS User00001", b"1PS User00001", b"1PS Nobody", b"1P User1", b"SSSS", b"1S 1S", b" ", b"1 "]
# The addresses of the users: the program connects to one of them, as a hub tells it to, only some ten times in a minute.
LOOPBACK = ["127.0.0.%d" % i for i in range(1, 31)]
ADDRESSES = [b"127.0.0.1", b"127.0.0.1", b"127.0.0.1", b"0.0.0.0", b"127.1", b"", b"::1", b"[::1]", b":"]


class Maker:
    """What a hub or a user sends, broken in many ways."""

    def __init__(self, rng, peer_port):
        self.rng, self.peer_port = rng, peer_port

    def nick(self):
        r = self.rng
        k = r.random()
        if k < 0.75:
            return b"User%05d" % r.randrange(40)
        if k < 0.85:
            return self.me
        return self.junk(20).replace(b" ", b"_") or b"x"

    def junk(self, most=60):
        r = self.rng
        out = b""
        for _ in range(r.randrange(1, 5)):
            k = r.random()
            if k < 0.45:
                out += r.choice(SPECIAL)
            elif k < 0.7:
                out += b"some words here"[:r.randrange(16)]
            else:
                out += bytes(r.randrange(256) for _ in range(r.randrange(most)))
        return out

    def number(self):
        r = self.rng
        return r.choice([b"0", b"1", b"-1", b"%d" % r.randrange(1000), b"%d" % r.randrange(1 << 40), b"4294967295", b"4294967296", b"2147483647", b"-2147483648", b"9223372036854775807", b"-9223372036854775808", b"9223372036854775808", b"99999999999999999999999", b"", b"x", b"1x", b"0x10", b"1.5"])

    def endpoint(self):
        r = self.rng
        if r.random() < 0.4:
            return r.choice(LOOPBACK).encode() + b":%d" % self.peer_port + r.choice([b"", b"", b"", b"S"])
        return r.choice(ADDRESSES) + r.choice([b":", b":", b":", b"", b"::"]) + r.choice(PORTS)

    def broken(self, line):
        """Bytes changed, taken out, doubled or put in. Only for lines without an address."""
        r = self.rng
        if r.random() < 0.55:
            return line
        for _ in range(r.randrange(1, 4)):
            i = r.randrange(len(line) + 1)
            k = r.randrange(5)
            if k == 0:
                line = line[:i] + r.choice(SPECIAL) + line[i:]
            elif k == 1:
                line = line[:i]
            elif k == 2:
                j = min(len(line), i + r.randrange(1, 12))
                line = line[:i] + line[j:]
            elif k == 3:
                line = line[:i] + bytes([r.randrange(256)]) + line[i + 1:]
            else:
                j = min(len(line), i + r.randrange(1, 40))
                line = line[:j] + line[i:j] * r.randrange(1, 4) + line[j:]
        return line


class Nmdc(Maker):
    me = b"Fuzzed"

    def info(self, nick=None):
        r = self.rng
        tag = r.choice([b"<NoxDC++ V:0.1.%d,M:%s,H:%s/%s/%s,S:%s>" % (r.randrange(200), r.choice([b"A", b"P", b"5", b"", b"AAAA"]), self.number(), self.number(), self.number(), self.number()), b"<>", b"<", b"<<>>", b"<++ V:,M:,H:,S:,,,,:>", b"<a,b,c>", b""])
        return b"$MyINFO $ALL " + (nick or self.nick()) + b" " + self.junk() * (r.random() < 0.5) + tag + b"$" + r.choice([b" ", b"P", b"", b"  "]) + b"$" + r.choice([b"LAN(T3)", b"", self.junk(8)]) + bytes([r.randrange(256)]) + b"$" + self.junk(10) * (r.random() < 0.3) + b"$" + self.number() + b"$"

    def result(self):
        """The result of a search."""
        r = self.rng
        return self.broken(b"$SR " + self.nick() + b" " + r.choice([b"dir\\file.txt", b"", self.junk(20), b"\\" * 500]) + b"\x05" + self.number() + b" " + self.number() + b"/" + self.number() + b"\x05" + r.choice([b"TTH:" + b"A" * 39, b"TTH:" + b"0" * 39, b"TTH:", self.junk(20)]) + r.choice([b" (127.0.0.1:1)", b" ()", b"", b")("]) + b"\x05" * r.randrange(2) + self.me)

    def line(self):
        r = self.rng
        k = r.randrange(100)
        nick = self.nick()
        if k < 22:
            return self.broken(b"<" + nick + b"> " + self.junk())
        if k < 27:
            return self.broken(self.junk())
        if k < 42:
            return self.broken(self.info())
        if k < 47:
            return self.broken(b"$Quit " + nick)
        if k < 50:
            return self.broken(b"$Hello " + nick)
        if k < 60:
            # (Few names, or there would be thousands of windows.)
            who = b"User%05d" % r.randrange(6)
            text = self.junk()
            line = b"$To: " + r.choice([self.me, nick]) + b" From: " + who + r.choice([b" ", b"", b"  "]) + b"$<" + r.choice([who, who, self.nick()]) + b"> " + text
            return line if r.random() < 0.7 else b"$To: " + self.me + r.choice([b"", b" From:", b" From: ", b" From: $", b" From: a$<", b" From: a $<b", b" From: a $<b>", b" From: a $<b> ", b" From: a $<>  c", b" From:  $<a> b"])
        if k < 64:
            return self.broken(b"$Search " + r.choice([b"Hub:" + nick, b"Hub:", b"127.0.0.1:1", b"", b":"]) + b" " + r.choice([b"F", b"T", b"X"]) + b"?" + r.choice([b"T", b"F"]) + b"?" + self.number() + b"?" + self.number() + b"?" + r.choice([self.junk(20).replace(b" ", b"$"), b"TTH:" + b"A" * r.randrange(45), b"TTH:"]))
        if k < 68:
            return self.result()
        if k < 73:
            return b"$ConnectToMe " + self.me + b" " + self.endpoint()
        if k < 75:
            return self.broken(b"$RevConnectToMe " + nick + b" " + self.me + r.choice([b"", b" P", b" "]))
        if k < 77:
            return self.broken(r.choice([b"$HubName ", b"$HubTopic "]) + self.junk())
        if k < 80:
            return self.broken(b"$UserCommand " + r.choice([b"0", b"1", b"2", b"3", b"255", self.number()]) + b" " + self.number() + b" " + r.choice([b"a\\b\\c", b"\\\\\\", b"", b"\\a", b"a\\", self.junk(20)]) + r.choice([b" $", b"$", b""]) + self.junk() + r.choice([b"&#124;", b""]))
        if k < 84:
            return self.broken(b"$OpList " + b"$$".join(self.nick() for _ in range(r.randrange(8))) + r.choice([b"$$", b""]))
        if k < 87:
            return self.broken(b"$NickList " + b"$$".join(self.nick() for _ in range(r.randrange(30))) + r.choice([b"$$", b""]))
        if k < 90:
            return b"$UserIP " + b"$$".join(self.nick() + r.choice([b" ", b"", b"  "]) + r.choice([b"127.0.0.1", b"8.8.8.8", b"1.1.1.1", b"999.1.1.1", b"::1", b"", b"a"]) for _ in range(r.randrange(6))) + r.choice([b"$$", b""])
        if k < 91:
            return r.choice([b"$GetPass", b"$BadPass", b"$LogedIn " + self.me, b"$HubIsFull", b"$ValidateNick", b"$GetPass x", b"$Hello", b"$Quit", b"$OpList", b"$NickList", b"$Search", b"$SR", b"$MyINFO", b"$MyINFO $ALL", b"$MyINFO $ALL ",
                b"$ConnectToMe", b"$ConnectToMe ", b"$RevConnectToMe", b"$UserCommand", b"$UserCommand 1", b"$UserCommand 1 ", b"$UserCommand 255 7", b"$HubName", b"$HubName ", b"$Supports", b"$UserIP", b"$To:", b"$To: ", b"$FailOver", b"$FailOver ", b"$CCPM", b"$CCPM a", b"$", b"$ ", b"<", b"<>", b"<> ", b"<a", b"<a>", b"<a> ", b" ", b"\0", b"$Lock", b"$Lock ", b"$Key"])
        if k < 93:
            return self.broken(b"$Supports " + b" ".join(r.choice([b"UserCommand", b"NoGetINFO", b"UserIP2", b"CCPM", b"ZLine", b"TTHSearch", b"FailOver", b"NoHello", self.junk(10)]) for _ in range(r.randrange(8))))
        if k < 95:
            return b"$FailOver " + b",".join(self.endpoint() for _ in range(r.randrange(5)))
        if k < 97:
            return self.broken(b"$CCPM " + nick + b" " + r.choice([b"unreachable", b"denied", b"", b"off", self.junk(10)]))
        return self.broken(b"$" + self.junk(12) + b" " + self.junk())

    def stream(self, count):
        out = []
        for _ in range(count):
            line = self.line().replace(b"|", b"I")
            # (Not longer than what ends the connection.)
            out.append(line[:300000] + b"|")
        data = b"".join(out)
        if self.rng.random() < 0.05:
            return b"$ZOn|" + zlib.compress(data)
        return data


class Adc(Maker):
    me = b"AAAB"

    def __init__(self, rng, peer_port):
        super().__init__(rng, peer_port)
        self.cids = [b"".join(bytes([ord(rng.choice(B32))]) for _ in range(38)) + b"A" for _ in range(40)]

    def sid(self):
        r = self.rng
        k = r.random()
        if k < 0.8:
            return b"AB" + bytes([ord(B32[r.randrange(4)]), ord(B32[r.randrange(10)])])
        return r.choice([b"AAAB", b"AAAA", b"ZZZZ", b"AAA", b"", b"aaaa", b"A1B8"])

    def escaped(self, text):
        if self.rng.random() < 0.05:
            return text.replace(b"\n", b"")
        return text.replace(b"\\", b"\\\\").replace(b" ", b"\\s").replace(b"\n", b"\\n")

    def text(self, most=60):
        return self.escaped(self.junk(most))

    def params(self, names):
        r = self.rng
        return b"".join(b" " + name + r.choice([self.text(20), self.number(), b"", b"1"]) for name in r.sample(names, r.randrange(len(names) + 1)))

    def rich(self):
        """A text in the format of ADC RTF0 (CommonMark with tables, lines through and addresses as links): as it should be, broken, and one thing inside another."""
        r = self.rng

        def target():
            return r.choice([b"https://127.0.0.1/a?b=c&d=e", b"magnet:?xt=urn:tree:tiger:" + bytes(r.choice(B32.encode()) for _ in range(39)) + b"&xl=" + self.number() + b"&dn=a+picture.png", b"magnet:?", b"javascript:alert(1)", b"file:///etc/passwd",
                b"data:image/png;base64,AAAA", b"//127.0.0.1/share/x.png", b"\\\\127.0.0.1\\share\\x.png", b"nox-icon:OK", b"nox-icon:", b"", b" ", b"<>", b"<a b>", b"x" * r.choice([10, 255, 256, 257, 5000]), self.junk(15)])

        def words():
            return r.choice([b"some words", b"a", b"", b" ", b"  \n", b"\\\n", b"\\*", b"\\", b":)", b"&amp;", b"&#x2022;", b"&#0;", b"&#1114112;", b"&#x110000;", b"&nosuch;", b"&", b"|", b"\t", b"\xe2\x80\xae", b"\xcc\x81" * 30, b"<b>x</b>", b"<img src=\"file:///etc/passwd\">",
                b"<!--", b"<" + target() + b">", target(), self.junk(10)])

        def span(depth):
            mark = r.choice([b"*", b"**", b"***", b"_", b"__", b"~~", b"~", b"`", b"``", b"[", b"[", b"![", b"![", b""])
            inner = b"".join(span(depth - 1) if depth and r.random() < 0.5 else words() for _ in range(r.randrange(1, 4)))
            if mark in (b"[", b"!["):
                return mark + inner + r.choice([b"](", b"](", b"](", b"]", b"][", b"("]) + target() + r.choice([b")", b")", b")", b"", b" \"a title\")", b")))"])
            return mark + inner + r.choice([mark, mark, mark, b"", b"*"])

        def table():
            columns, rows = r.choice([(1, 1), (2, 3), (3, 0), (8, 40), (127, 2), (128, 3), (129, 2), (200, 1), (2, 1000), (1, 3000), (40, 60)])
            cells = [b"", b"a", b"1", span(1).replace(b"\n", b" ")]

            def row(count, choices):
                return r.choice([b"|", b"|", b"|", b""]) + b"|".join(r.choice(choices) for _ in range(count)) + r.choice([b"|", b"|", b"|", b""])

            return b"\n".join([row(columns, cells), row(r.choice([columns] * 6 + [columns + 1, max(columns - 1, 0)]), [b"-", b":-", b"-:", b":-:", b"---"])] + [row(r.choice([columns] * 6 + [0, 1, columns + 3]), cells) for _ in range(rows)])

        def block(depth):
            k = r.randrange(12)
            if k < 3:
                return b" ".join(span(2) for _ in range(r.randrange(1, 4)))
            if k == 3:
                return b"#" * r.randrange(1, 8) + r.choice([b" ", b""]) + span(1)
            if k == 4:
                return span(1) + b"\n" + r.choice([b"===", b"---", b"-"])
            if k == 5:
                return r.choice([b"---", b"***", b"- - -", b"_" * 500])
            if k == 6:
                fence = r.choice([b"```", b"~~~", b"````"])
                return fence + r.choice([b"", b"cpp", self.junk(8)]) + b"\n" + words() + b"\n\t" + words() + b"\n" + r.choice([fence, fence, b""])
            if k == 7:
                return b"    " + words() + b"\n    " + words()
            if k < 10 or not depth:
                return table()
            inner = b"\n\n".join(block(depth - 1) for _ in range(r.randrange(1, 3)))
            head = r.choice([b"> ", b">", b"> > > ", b"- ", b"* ", b"+ ", b"1. ", b"999999999. ", b"0) ", b"- [x] ", b"- " * r.choice([2, 23, 24, 25, 60]), b"> " * r.choice([5, 23, 24, 25, 60])])
            rest = head if head.startswith(b">") else b" " * r.choice([len(head)] * 3 + [0, 1])
            return b"\n".join((head if i == 0 or r.random() < 0.2 else rest) + line for i, line in enumerate(inner.split(b"\n")))

        return self.escaped(b"\n\n".join(block(3) for _ in range(r.choice([1, 1, 2, 3, 8])))[:r.choice([200, 60000, 60000])])

    def result(self):
        """The result of a search, without what stands before it."""
        r = self.rng
        return self.params([b"FN", b"SI", b"SL", b"TO", b"TR", b"TD", b"FI", b"FO", b"DM"]) + b" FN" + r.choice([b"/a/b", b"", b"/", b"////"]) + b" TO" + b"%d" % r.randrange(5)

    def line(self):
        r = self.rng
        k = r.randrange(100)
        i = r.randrange(40)
        sid = b"AB" + bytes([ord(B32[i // 10]), ord(B32[i % 10])])
        if k < 20:
            # A user, with the address of this computer.
            line = b"BINF " + sid + b" ID" + self.cids[i] + b" NI" + r.choice([b"User%05d" % i, self.text(20)]) + b" I4" + r.choice([r.choice(LOOPBACK).encode()] * 3 + [b"0.0.0.0", b"", b"::1"]) + r.choice([b" U4%d" % self.peer_port, b" U40", b" U4x", b""]) + r.choice([b" SUTCP4,UDP4,ADC0,ADCS,CCPM", b" SUTCP4,ADC0", b" SU" + self.text(10).replace(b"\\", b""), b" SU,,,", b" SUNAT0,CCPM", b""])
            return line + self.params([b"DE", b"SS", b"SF", b"VE", b"AP", b"US", b"DS", b"SL", b"FS", b"HN", b"HR", b"HO", b"CT", b"AW", b"EM", b"KP", b"LO", b"RF", b"XX", b"AS", b"AM", b"PD"])
        if k < 45:
            kind = r.choice([b"B", b"I", b"E", b"D", b"F"])
            head = {b"B": b"BMSG " + self.sid(), b"I": b"IMSG", b"E": b"EMSG " + self.sid() + b" AAAB", b"D": b"DMSG " + self.sid() + b" AAAB", b"F": b"FMSG " + self.sid() + b" +RTF0"}[kind]
            rich = r.random() < 0.4
            return self.broken(head + b" " + (self.rich() if rich else self.text()) + (b" RT1" if rich else b"") + r.choice([b"", b"", b" PM" + b"AB" + bytes([ord(B32[0]), ord(B32[r.randrange(6)])]), b" PM"]) + r.choice([b"", b" ME1", b" TS" + self.number()]))
        if k < 50:
            return self.broken(b"IQUI AB" + bytes([ord(B32[r.randrange(4)]), ord(B32[r.randrange(10)])]) + self.params([b"MS", b"DI", b"ID", b"XX"]))
        if k < 55:
            return self.broken(b"ISTA " + r.choice([b"000", b"1%02d" % r.randrange(60), b"2%02d" % r.randrange(60), b"999", b"1", b"", self.text(4)]) + b" " + self.text() + r.choice([b"", b" FCBBL", b" FCBMSG", b" PRADC/1.0", b" PRADCS/0.10"]))
        if k < 58:
            return self.broken(b"DSTA " + self.sid() + b" AAAB " + r.choice([b"1%02d" % r.randrange(60), b"000"]) + b" " + self.text() + r.choice([b"", b" TOabc", b" PRADC/1.0"]))
        if k < 64:
            return self.broken(b"ICMD " + r.choice([b"a/b/c", b"///", b"/a", b"a/", self.text(20)]) + self.params([b"CT", b"TT", b"RM", b"CO", b"SP"]))
        if k < 70:
            return self.broken(r.choice([b"BSCH " + self.sid(), b"FSCH " + self.sid() + b" +TCP4", b"DSCH " + self.sid() + b" AAAB", b"ISCH"]) + self.params([b"AN", b"NO", b"EX", b"LE", b"GE", b"EQ", b"TO", b"TY", b"TR", b"TD", b"GR", b"RX", b"KY", b"MT", b"PP"]))
        if k < 75:
            return self.broken(b"DRES " + self.sid() + b" AAAB" + self.result())
        if k < 80:
            return b"DCTM " + sid + b" AAAB " + r.choice([b"ADC/1.0", b"ADCS/0.10", b"ADC/0.10", b"X", b""]) + b" " + r.choice([b"%d" % self.peer_port, b"%d" % self.peer_port, b"0", b"-1", b"99999", b""]) + b" " + r.choice([b"token%d" % r.randrange(9), b""])
        if k < 83:
            return b"DRCM " + sid + b" AAAB " + r.choice([b"ADC/1.0", b"ADCS/0.10", b"X"]) + b" token%d" % r.randrange(9)
        if k < 85:
            return r.choice([b"DNAT ", b"DRNT "]) + sid + b" AAAB " + r.choice([b"ADC/1.0", b"ADCS/0.10"]) + b" " + r.choice([b"%d" % self.peer_port, b"0", b"99999"]) + b" token%d" % r.randrange(9)
        if k < 90:
            board = r.choice([b"news", b"news", b"b2", self.text(10)])
            return self.broken(b"IBBD BD" + board + b" PE" + r.choice([b"31", b"7", b"32", self.number()]) + b" MS" + r.choice([b"65536", self.number()]) + b" TS" + r.choice([b"1700000000", self.number()]) + b" OT" + r.choice([b"1", self.number()]) + self.params([b"NI", b"DE", b"NP", b"RM"]))
        if k < 95:
            tth = lambda: self.cids[r.randrange(12)]
            return self.broken(b"IBBL TR" + tth() + b" BD" + r.choice([b"news", b"b2"]) + b" TS" + r.choice([b"170000%04d" % r.randrange(10000), self.number()]) + b" SI" + r.choice([b"100", self.number()]) + b" ID" + tth() + b" TH" + tth() + r.choice([b"", b" PA" + tth()]) + self.params([b"NI", b"SJ", b"RM"]))
        if k < 96:
            return r.choice([b"ISUP ADBASE ADTIGR", b"ISUP RMRTF0", b"ISUP ADRTF0", b"ISUP RMBBS0", b"ISUP ADBBS0", b"ISUP AD", b"ISUP ADHBRI", b"ISID AAAC", b"IGPA AAAA", b"IGPA", b"IINF", b"IINF NI", b"IGET blom / 0 8 BK8 BH24", b"IGET blom / 0 -1 BK8 BH24", b"IGET blom / 0 4294967295 BK8 BH24", b"IGET blom / 0 0 BK1 BH1",
                b"IGET blom", b"IGET", b"", b"I", b"ISTA", b"IMSG", b"BMSG", b"ITCP I4127.0.0.1 P41 TOa", b"ITCP I6::1 P61 TOa", b"ITCP I6::1 P6x TOa", b"ITCP a b c", b"IZOF"])
        if k < 98:
            return self.broken(b"IINF CT32 NI" + self.text(20) + b" DE" + self.text(20) + self.params([b"VE", b"AP", b"UC", b"MS", b"XU", b"MU", b"SS", b"SF"]))
        return self.broken(self.junk())

    def stream(self, count):
        out = []
        for _ in range(count):
            out.append(self.line().replace(b"\n", b" ")[:300000] + b"\n")
        data = b"".join(out)
        if self.rng.random() < 0.05:
            return b"IZON\n" + zlib.compress(data + b"IZOF\n")
        return data


class Server:
    """Something on this computer that the program connects to: it has the same port on each of the addresses."""

    def __init__(self, seed, record, addresses=("127.0.0.1",)):
        self.rng, self.record, self.stopped, self.sent, self.connections = random.Random(seed), record, False, 0, 0
        self.listeners = []
        while len(self.listeners) < len(addresses):
            listener = socket.socket()
            try:
                listener.bind((addresses[len(self.listeners)], self.port if self.listeners else 0))
            except OSError:
                # Somebody else has the port there: with another one, from the start.
                for one in self.listeners + [listener]:
                    one.close()
                self.listeners = []
                continue
            listener.listen(50)
            self.port = listener.getsockname()[1]
            self.listeners.append(listener)
        for listener in self.listeners:
            threading.Thread(target=self.accept, args=(listener,), daemon=True).start()

    def accept(self, listener):
        while not self.stopped:
            try:
                conn, _ = listener.accept()
            except OSError:
                return
            self.connections += 1
            threading.Thread(target=self.guarded, args=(conn, self.connections), daemon=True).start()

    def guarded(self, conn, number):
        log = open(os.path.join(self.record, "%s-%d-%d.txt" % (type(self).__name__, self.port, number)), "wb") if number < 40 else None
        try:
            conn.settimeout(20)
            self.talk(conn, lambda data: self.send(conn, data, log))
        except OSError:
            pass
        finally:
            conn.close()
            if log:
                log.close()

    def send(self, conn, data, log):
        if log:
            log.write(data)
            log.flush()
        conn.sendall(data)
        self.sent += data.count(b"|") + data.count(b"\n")

    def stop(self):
        self.stopped = True
        for listener in self.listeners:
            listener.close()


def reader(conn, on_line, end):
    """The lines that come, one after the other, on a thread of its own."""
    def run():
        data = b""
        try:
            while True:
                chunk = conn.recv(65536)
                if not chunk:
                    return
                data += chunk
                while end in data:
                    line, data = data.split(end, 1)
                    on_line(line)
                data = data[-1000000:]
        except (OSError, ValueError):
            # (The second when the other end has gone, and with it the file that keeps what was sent.)
            pass
    threading.Thread(target=run, daemon=True).start()


class NmdcHub(Server):
    scheme = "dchub"

    def __init__(self, seed, record, peer_port, first):
        self.maker, self.first = Nmdc(random.Random(seed + 1), peer_port), first
        super().__init__(seed, record)

    def talk(self, conn, send):
        ready = threading.Event()

        def line(text):
            if text.startswith(b"$ValidateNick "):
                self.maker.me = text.split(b" ", 1)[1]
                send(b"$HubName A hub|$Supports UserCommand NoGetINFO UserIP2 CCPM|$Hello " + self.maker.me + b"|")
            elif text.startswith(b"$MyINFO"):
                ready.set()
        reader(conn, line, b"|")
        if self.first is not None:
            # What comes before anything else.
            send(self.first)
            time.sleep(0.5)
            send(b"$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=x|")
        else:
            send(b"$Lock EXTENDEDPROTOCOLABCABCABCABCABCABC Pk=x|")
        ready.wait(10)
        send(b"$NickList " + b"$$".join(b"User%05d" % i for i in range(30)) + b"$$|" + b"".join(b"$MyINFO $ALL User%05d d<x V:1,M:A,H:1/0/0,S:1>$ $LAN(T3)\x01$$%d$|" % (i, i) for i in range(30)))
        while not self.stopped:
            send(self.maker.stream(200))
            time.sleep(0.05)


class AdcHub(Server):
    scheme = "adc"

    def __init__(self, seed, record, peer_port, first):
        self.maker, self.first = Adc(random.Random(seed + 1), peer_port), first
        super().__init__(seed, record)

    def talk(self, conn, send):
        ready = threading.Event()

        def line(text):
            if text.startswith(b"HSUP"):
                if self.first is not None:
                    send(self.first)
                send(b"ISUP ADBASE ADTIGR ADRTF0 ADBBS0\nISID AAAB\nIINF CT32 NIhub VEfuzz\n")
            elif text.startswith(b"BINF AAAB") and not ready.is_set():
                send(b"".join(b"BINF AB%c%c ID%s NIUser%05d I4%s SUTCP4,ADC0,CCPM\n" % (ord(B32[i // 10]), ord(B32[i % 10]), self.maker.cids[i], i, LOOPBACK[i % len(LOOPBACK)].encode()) for i in range(40)))
                send(text + b"\n")
                ready.set()
        reader(conn, line, b"\n")
        ready.wait(10)
        while not self.stopped:
            send(self.maker.stream(200))
            time.sleep(0.05)


class Peer(Server):
    """A user that the program connects to, as a hub told it to."""

    def __init__(self, seed, record):
        self.maker = Nmdc(random.Random(seed + 1), 1)
        self.adc = Adc(random.Random(seed + 2), 1)
        super().__init__(seed, record, LOOPBACK)

    def talk(self, conn, send):
        # (The program speaks first, and that tells whether it is ADC.)
        self.speak(send, conn.recv(4096).startswith(b"C"))

    def speak(self, send, is_adc):
        r = random.Random(self.rng.random())
        m = self.maker
        names = [b"files.xml.bz2", b"files.xml", b"MyList.DcLst", b"TTH/" + b"A" * 39, b"TTH/", b"/", b"/a/b/", b"\\", b"", b"../../x", b"C:\\x", m.junk(20)]
        if is_adc:
            send(r.choice([b"CSUP ADBASE ADTIGR ADBZIP ADZLIG ADMCN1 ADCPMI ADRTF0\n"] * 5 + [b"CSUP\n", b"CSUP ADBASE\n", b"CINF ID\n"]))
            send(b"CINF ID" + r.choice(self.adc.cids) + b" TOtoken%d" % r.randrange(9) + r.choice([b"", b" PM1", b" CO" + m.number()]) + b"\n")
            lines = []
            for _ in range(150):
                kind = r.choice([b"file", b"list", b"tthl", b"x", b""])
                lines.append(self.adc.broken(r.choice([
                    b"CGET " + kind + b" " + self.adc.escaped(r.choice(names)) + b" " + m.number() + b" " + m.number() + r.choice([b"", b" ZL1", b" RE1", b" DB1"]),
                    b"CGFI " + kind + b" " + self.adc.escaped(r.choice(names)), b"CSND " + kind + b" " + self.adc.escaped(r.choice(names)) + b" " + m.number() + b" " + m.number(),
                    b"CMSG " + self.adc.text() + r.choice([b"", b" ME1", b" RT1"]), b"CMSG " + self.adc.rich() + b" RT1", b"CPMI " + r.choice([b"SN1", b"TP1", b"AC0", b"QU1", self.adc.text(10)]), b"CSTA " + r.choice([b"000", b"151", b"152", b"153", b"24", b""]) + b" " + self.adc.text(), b"CPFT " + self.adc.text(), b"CNTD", b"CINF ID" + self.adc.cids[0], b"CSUP RMBASE"])).replace(b"\n", b" "))
            send(b"\n".join(lines) + b"\n")
        else:
            nick = b"User%05d" % r.randrange(40)
            start = [b"$MyNick " + nick, b"$Lock EXTENDEDPROTOCOL/foo Pk=NoxDC", b"$Supports MiniSlots XmlBZList ADCGet TTHL TTHF ZLIG", b"$Direction " + r.choice([b"Download 5", b"Upload 5", b"Download", b"x", b"", b"Download 99999999999"]), b"$Key " + m.junk(10).replace(b"|", b"")]
            if r.random() < 0.3:
                r.shuffle(start)
            if r.random() < 0.3:
                start = [m.broken(line) for line in start]
            send(b"|".join(line.replace(b"|", b"") for line in start) + b"|")
            lines = []
            for _ in range(150):
                name = r.choice(names)
                lines.append(m.broken(r.choice([
                    b"$ADCGET " + r.choice([b"file", b"list", b"tthl", b"x"]) + b" " + name.replace(b" ", b"\\ ") + b" " + m.number() + b" " + m.number() + r.choice([b"", b" ZL1"]), b"$Get " + name + b"$" + m.number(), b"$GetListLen", b"$UGetBlock " + m.number() + b" " + m.number() + b" " + name, b"$UGetZBlock " + m.number() + b" " + m.number() + b" " + name, b"$Send",
                    b"$Error " + m.junk(), b"$Failed " + m.junk(), b"$MaxedOut", b"$MaxedOut " + m.number(), b"$FileLength " + m.number(), b"$ADCSND file x 0 " + m.number(), b"$Cancel", b"$Canceled", b"$MSG " + m.junk(), b"$MyNick x", b"$Lock", b"$Key", b"$Direction", b"$" + m.junk(9)])).replace(b"|", b""))
            send(b"|".join(lines) + b"|")
        time.sleep(r.random() * 0.4)


class Stranger:
    """Somebody who has found the ports of the program, and sends packets and connects without being asked to."""

    def __init__(self, seed, record, tcp, udp, tls):
        self.rng, self.record, self.tcp, self.udp, self.tls = random.Random(seed), record, tcp, udp, tls
        self.stopped, self.sent, self.connections = False, 0, 0
        self.peer = Peer(seed + 1, record)
        self.nmdc, self.adc = Nmdc(random.Random(seed + 2), self.peer.port), Adc(random.Random(seed + 3), self.peer.port)
        for work in (self.packets, self.connect, self.connect, self.connect, self.connect):
            threading.Thread(target=work, args=(random.Random(self.rng.random()),), daemon=True).start()

    def packet(self, r):
        k = r.random()
        if k < 0.45:
            return self.nmdc.result() + r.choice([b"|", b"|", b"", b"||", b"\n"])
        if k < 0.8:
            return self.adc.broken(r.choice([b"URES ", b"URES ", b"URES ", b"UPSR ", b"USCH ", b"UCMD ", b"USTA ", b"U"]) + r.choice(self.adc.cids + [b"", b"x"]) + self.adc.result()) + r.choice([b"\n", b"\n", b"\n", b"", b"\n\n"])
        if k < 0.9:
            return self.nmdc.junk()
        # (As long as an encrypted packet can be.)
        return bytes(r.randrange(256) for _ in range(r.choice([0, 1, 16, 31, 32, 48, 64, 1024, 1025])))

    def packets(self, r):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as out:
            while not self.stopped:
                for _ in range(40):
                    data = self.packet(r)[:9000]
                    try:
                        out.sendto(data, ("127.0.0.1", self.udp))
                    except OSError:
                        pass
                    self.sent += 1
                time.sleep(0.02)

    def connect(self, r):
        anybody = ssl.create_default_context()
        anybody.check_hostname, anybody.verify_mode = False, ssl.CERT_NONE
        while not self.stopped:
            try:
                with socket.create_connection(("127.0.0.1", r.choice([self.tcp, self.tls])), 5) as plain:
                    conn = anybody.wrap_socket(plain) if plain.getpeername()[1] == self.tls and r.random() < 0.7 else plain
                    self.connections += 1
                    if r.random() < 0.15:
                        conn.sendall(bytes(r.randrange(256) for _ in range(r.randrange(3000))))
                    else:
                        self.peer.speak(lambda data: self.send(conn, data), r.random() < 0.5)
            except OSError:
                pass
            time.sleep(0.05 * r.random())

    def send(self, conn, data):
        conn.sendall(data)
        self.sent += data.count(b"|") + data.count(b"\n")

    def stop(self):
        self.stopped = True
        self.peer.stop()


# What a hub says before anything else.
FIRST_NMDC = [None, b"$Lock|", b"|||", b"$Hello a|$Quit a|$MyINFO $ALL a b$ $c\x01$d$1$|", b"\0|", b"<|", b"$|", b"<a> b|$To: x From: y $<z> w|", b"$GetPass|$BadPass|", b"$OpList a$$|$NickList b$$|$UserIP a 127.0.0.1$$|", b"$Lock |", b"$Lock Pk=|", b"$ZOn|" + zlib.compress(b"<a> b|$ZOn|"), b"$Lock x|$Lock y|", b"banned|", b"$Supports|", b"$SR a b|", b"$HubName|"]
FIRST_ADC = [None, b"\n\n", b"ISTA\nISTA 000\n", b"IMSG hello\n", b"ISID\nISID AAAB\n", b"IINF\n", b"IGPA A\n", b"ISUP\nISUP AD\n", b"IQUI AAAB\n", b"BINF AAAB ID" + b"A" * 39 + b"\n", b"\\\n", b"I\n", b"ISID AAAB\n", b"IZON\nxxxx"]

SETTINGS = ('<IncomingConnections type="int">2</IncomingConnections><IncomingConnections6 type="int">2</IncomingConnections6>'
            '<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection><AutoDetectIncomingConnection6 type="int">0</AutoDetectIncomingConnection6>'
            '<ConfirmExit type="int">0</ConfirmExit><ShowJoins type="int">1</ShowJoins><LogMainChat type="int">1</LogMainChat><LogPrivateChat type="int">1</LogPrivateChat>'
            '<LogStatusMessages type="int">1</LogStatusMessages><Slots type="int">50</Slots><RequireTLS type="int">0</RequireTLS>')
# The program connects to, and hears from, one address only a few times in a while. All users are on the same one here.
UNLIMITED = '<GlobalLimit type="int">1000000</GlobalLimit><PeerLimit type="int">1000000</PeerLimit>'


class Round:
    def __init__(self, options, seed, folder, fonts):
        self.options, self.seed, self.folder, self.fonts = options, seed, os.path.join(folder, str(seed)), fonts
        self.good = False

    def run(self):
        sent, profile = os.path.join(self.folder, "sent"), os.path.join(self.folder, "profile")
        os.makedirs(sent)
        os.makedirs(os.path.join(self.folder, "home"))
        peer = Peer(self.seed * 1000, sent)
        hubs = []
        for i in range(self.options.hubs):
            kind, firsts = (AdcHub, FIRST_ADC) if i % 2 else (NmdcHub, FIRST_NMDC)
            hubs.append(kind(self.seed * 1000 + 10 * (i + 1), sent, peer.port, firsts[(self.seed * self.options.hubs + i) // 2 % len(firsts)]))
        windows = "".join('<Window Id="Hub"><Param Id="Address">%s://127.0.0.1:%d</Param></Window>' % (hub.scheme, hub.port) for hub in hubs)
        # The one who is found has ports on this computer only.
        ports = [program.free_port() for _ in range(3)]
        found = ('<InPort type="int">%d</InPort><UDPPort type="int">%d</UDPPort><TLSPort type="int">%d</TLSPort><BindAddress type="string">127.0.0.1</BindAddress><BindAddress6 type="string">::1</BindAddress6>'
                 '<GetUserCountry type="int">0</GetUserCountry>' % tuple(ports))
        settings = SETTINGS.replace('<IncomingConnections type="int">2<', '<IncomingConnections type="int">0<') + found if self.options.active else SETTINGS
        settings += UNLIMITED * (self.options.active or self.seed % 2)
        program.profile(profile, "Hostage", settings, '<Windows><Window Id="Users"/><Window Id="Search"/><Window Id="SystemLog"/>%s</Windows>' % windows)
        env = program.environment(os.path.join(self.folder, "home"), QT_QPA_PLATFORM=self.options.platform, QT_FORCE_STDERR_LOGGING="1", **self.fonts)
        said = os.path.join(self.folder, "said.txt")
        with open(said, "wb") as output:
            process = program.start([os.path.abspath(self.options.ui), "--config", profile + os.sep] + ["--passive"] * (not self.options.active), env, cwd=self.folder, stdin=program.subprocess.DEVNULL, stdout=output, stderr=output)
            strangers = [Stranger(self.seed * 1000 + 500, sent, *ports)] if self.options.active else []
            began, answers = time.monotonic(), program.Answers(process, profile, env)
            while time.monotonic() - began < self.options.seconds and process.poll() is None:
                time.sleep(0.1)
            longest = answers.longest()
            early = process.poll() is not None
            if not early:
                program.end(process)
            code = program.wait_or_kill(process, 60)
        for server in [peer] + hubs + strangers:
            server.stop()
        problems = self.problems(process, code, early, longest, said, profile)
        lines = sum(server.sent for server in [peer] + hubs)
        print("%s  seed %d: %d commands, %d connections of the program to users, longest wait for an answer %.2f s" % ("FAIL" if problems else "PASS", self.seed, lines, peer.connections, longest) +
              "".join("; %d packets and commands in %d connections to it" % (one.sent, one.connections) for one in strangers))
        for problem in problems:
            print("      " + problem)
        self.good = not problems
        if problems:
            print("      what was sent: " + sent)
        elif lines < 1000:
            print("      (hardly anything was sent)")
            self.good = False

    def problems(self, process, code, early, longest, said, profile):
        """What was wrong with the program: with what it ended, and what it has written."""
        with open(said, encoding="utf-8", errors="replace") as log:
            text = log.read()
        crash = os.path.join(profile, "CrashLog.txt")
        problems = []
        if early:
            problems.append("it ended before it was asked to, with %s" % self.shown(code))
        elif code != 0:
            problems.append("it did not end within a minute" if code is None else "it ended with %s" % self.shown(code))
        if os.path.exists(crash):
            with open(crash, encoding="utf-8", errors="replace") as log:
                problems.append("it crashed:\n" + log.read()[:4000])
        if "Sanitizer" in text or "runtime error:" in text:
            problems.append("a fault was reported:\n" + text[-6000:])
        if longest != longest and not early:
            problems.append("its window never answered")
        elif longest > self.options.longest:
            problems.append("its window did not answer for %.1f seconds" % longest)
        return problems

    @staticmethod
    def shown(code):
        return "%X" % (code & 0xFFFFFFFF) if program.WINDOWS and code is not None else str(code)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", default=os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/nox-qt"), help="the program to try")
    parser.add_argument("--seconds", type=float, default=25, help="how long a round goes on")
    parser.add_argument("--rounds", type=int, default=4)
    parser.add_argument("--seed", type=int, default=1, help="the number of the first round")
    parser.add_argument("--jobs", type=int, default=4, help="how many rounds run at the same time")
    parser.add_argument("--hubs", type=int, default=8, help="how many hubs a program is on")
    parser.add_argument("--longest", type=float, default=3, help="the seconds that the window may take to answer")
    parser.add_argument("--active", action="store_true", help="the program has open ports (on 127.0.0.1), and somebody tries them")
    parser.add_argument("--platform", default="offscreen", help="windows: with real windows, on a desktop of its own")
    options = parser.parse_args()
    if options.platform == "windows" and "NOX_TEST_DESKTOP" not in os.environ:
        os.environ["NOX_TEST_DESKTOP"] = "1"
        return program.on_a_desktop_of_its_own([sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]])
    return run_rounds(Round, options, "nox-hostile-trial-")


def run_rounds(kind, options, prefix):
    """Runs the rounds, and deletes what they have written if nothing was wrong. Returns the exit code."""
    if options.rounds > 1:
        # Each has a process of its own: the threads of one process take turns, and would send far less.
        good = []

        def one(seed):
            done = program.subprocess.run([sys.executable, "-B", os.path.abspath(sys.argv[0]), *sys.argv[1:], "--rounds", "1", "--seed", str(seed)], stdin=program.subprocess.DEVNULL, stdout=program.subprocess.PIPE, stderr=program.subprocess.STDOUT, encoding="utf-8", errors="replace")
            print(done.stdout.rstrip("\n").removesuffix("OK" if done.returncode == 0 else "FAILED").rstrip("\n"))
            good.append(done.returncode == 0)
        program.at_the_same_time([("seed %d" % seed, functools.partial(one, seed)) for seed in range(options.seed, options.seed + options.rounds)], options.jobs)
        print("OK" if len(good) == options.rounds and all(good) else "FAILED")
        return 0 if len(good) == options.rounds and all(good) else 1
    root = tempfile.mkdtemp(prefix=prefix)
    fonts = os.path.join(root, "fonts")
    os.makedirs(fonts)
    one = kind(options, options.seed, root, program.fonts(fonts) if options.platform == "offscreen" else {})
    one.run()
    if one.good:
        shutil.rmtree(root, ignore_errors=True)
    print("OK" if one.good else "FAILED")
    return 0 if one.good else 1


if __name__ == "__main__":
    sys.exit(main())
