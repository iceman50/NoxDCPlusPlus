#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Damaged files of a profile, and file lists that somebody made to do harm: does nox-qt start with them, show its windows, and end?

There are six kinds of rounds, each with a profile of its own:
  bytes   files that the program wrote have bytes changed, taken out or put in, are cut off or empty, or numbers in them are senseless
  values  every setting of the interface has a value that nobody would give it, and the texts of the settings are nonsense
  lists   the window of a file list opens one whose names, sizes and folders are nonsense, or that is damaged
  hubs    the window of the public hubs gets such a list of hubs from a server on 127.0.0.1
  texts   the text viewer opens something that is no text
  packs   the icons and the emoticons come from packages, and there are themes, that are damaged or made to do harm; a hub on 127.0.0.1 says every emoticon
Nothing in the profiles lets the program connect to anything else, open a port or tell Windows something about itself.
Run: python3 damaged_trial.py [--ui PROGRAM] [--rounds 120] [--seed 1] [--jobs 8] [--kind bytes] [--platform windows]
A seed makes the same files again. Best run with a build that has AddressSanitizer (scripts/build-qt.py --checks)."""
import argparse
import bz2
import functools
import http.server
import os
import random
import re
import shutil
import socketserver
import struct
import sys
import tempfile
import threading
import time
import zipfile
import zlib
from xml.sax.saxutils import quoteattr

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402

# Settings that are left alone: with whom and how the program connects, what it tells the system, folders and files that it writes, and sounds.
LEFT_ALONE = re.compile(r"Incoming|Outgoing|Connection|AutoDetect|Port|Mapper|Bind|External|Socks|Proxy|Broad|WebServer|GeoIP|MaxMind|Hublist|Register|UrlHandler|Director|Folder|LogF|Path|"
                        r"Certificate|PrivateKey|Pins|Sound|Skiplist|ConfigVersion|CID|NoIp|SENTRY|Hash")
NUMBERS = [-2147483648, -65536, -1, 0, 1, 2, 3, 7, 24, 255, 256, 1000, 32767, 65535, 65536, 1000000, 16777215, 2147483647]
WORDS = ["", " ", ",", ",,,,", ";", "0", "-1", "-1,-1,-1", "2147483647,2147483647,2147483647,1", "-2147483648,5,x", "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1", "99,98,97", "0,0,0,0,0,0,0,0,0", "Tahoma,-12,400,0", "x,99999999,1,1",
         "Tahoma,-2147483648,2147483647,9", "Tahoma,-12,400,0,1,3,9,999,5,99999999,-99999999,1", ",,,", "%", "%s%n%n%d", "%Y-%m-%d %H:%M:%S %", "%H" * 3000, "..\\..\\..\\x", "../../../x", "\u202eabc", "\U0001F600" * 50, "a" * 100000, "<b>x</b>", "&", "\"'", "{\\rtf1", "en_XX", "zz", "\\", "(", "[a-", "(((((((a+)+)+)+)+)+)+)$", "\u0301" * 500]
SHORT = [word for word in WORDS if len(word) < 2000]   # (A theme file has 64 KiB at most.)
RULES = [":e%d:" % i for i in range(40)]
WINDOWS = ["Users", "SystemLog", "Search", "Queue", "FinishedDownloads", "FinishedUploads", "ADLSearch", "FavHubs", "Notepad", "Stats", "AboutConfig", "Experimental"]

FAVORITES = """<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Favorites><Hubs><Group Name="One"/><Group Name="Two" Private="1"/>%s</Hubs>
<Users>%s</Users>
<UserCommands><UserCommand Type="1" Context="15" Name="Menu\\Say" Command="hello %%[userNI]" To="" Hub=""/><UserCommand Type="0" Context="15" Name="" Command="" To="" Hub=""/>
<UserCommand Type="2" Context="2" Name="Again" Command="$To: %%[nick]|" To="Somebody" Hub="op"/></UserCommands>
<FavoriteDirs><Directory Name="Music">C:\\Music\\</Directory></FavoriteDirs></Favorites>
""" % ("".join('<Hub Name="Hub %d" TabText="t%d" Description="d" Password="" Server="adc://127.0.0.1:%d" Encoding="" Group="%s" Connect="0" ShowJoins="1" HubFrameOrder="1,0,2" HubFrameWidths="90,20"/>' % (i, i, i, ("One", "Two", "")[i % 3])
               for i in range(1, 13)),
       "".join('<User LastSeen="%d" GrantSlot="%d" UserDescription="d" Nick="Friend%d" URL="adc://127.0.0.1:1" CID="%s"/>' % (1700000000 + i, i % 2, i, ("ABCDEFGHIJKLMNOPQRSTUVWXYZ"[i] * 38) + "A") for i in range(12)))
QUEUE = """<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Downloads Version="0.1.1">%s</Downloads>
""" % "".join('<Download Target="%sfile %d.bin" Size="%d" Priority="%d" Added="1700000000" TTH="%s">%s<Source CID="%s" Nick="Friend%d" Hub="adc://127.0.0.1:1"/></Download>' % (
    "C:\\No such folder of nox\\" if program.WINDOWS else "/No such folder of nox/", i, 1000000 * i, i % 6, "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[i] * 38 + "A", '<Segment Start="0" Size="65536"/>' if i % 3 == 0 else "", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[i % 12] * 38 + "A", i % 12) for i in range(1, 25))
ADLS = """<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<ADLSearch><SearchGroup>%s</SearchGroup></ADLSearch>
""" % "".join("<Search><SearchString>%s</SearchString><SourceType>%s</SourceType><DestDirectory>Found %d</DestDirectory><IsActive>1</IsActive><MaxSize>-1</MaxSize><MinSize>-1</MinSize><SizeType>B</SizeType><IsAutoQueue>0</IsAutoQueue></Search>"
              % (text, kind, i) for i, (text, kind) in enumerate([("a", "Filename"), ("e", "Directory"), ("i", "Full Path"), ("$Re:(a|b)+c", "Filename")]))


SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")


def png(side):
    """A small file with a picture of `side` x `side` pixels; the lower part is missing when they need more than 100 MB."""
    row = 1 + 4 * side
    part = lambda name, inside: struct.pack(">I", len(inside)) + name + inside + struct.pack(">I", zlib.crc32(name + inside))
    return (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0)) +
            part(b"IDAT", zlib.compress(bytes(row * min(side, 100000000 // row)), 1)) + part(b"IEND", b""))


def ico(count, picture):
    """An icon that says it has `count` pictures, which are all the same one."""
    return struct.pack("<HHH", 0, 1, count) + struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(picture), 6 + 16 * count) * count + picture


@functools.cache
def pictures():
    """By the kind of file: pictures of the program, and ones that take much more memory than their files, some of them of another kind than the file."""
    icons = {}
    for name in sorted(os.listdir(os.path.join(SOURCE, "res"))):
        if name.endswith(".ico"):
            with open(os.path.join(SOURCE, "res", name), "rb") as file:
                icons[name] = file.read()
    with zipfile.ZipFile(os.path.join(SOURCE, "Emoticons", "candy-pop.dcemo")) as package:
        emoticons = [package.read(name) for name in package.namelist() if name.endswith(".png")]
    large = [png(side) for side in (257, 3000, 5000, 65535)]
    others = [b"P6 65500 65500 255\n" + bytes(1000), b"P1 30000 30000\n" + b"1 " * 1000, b"#define x_width 32767\n#define x_height 32767\nstatic char x_bits[] = {\n0x00, 0x01 };",
              b'/* XPM */\nstatic char *x[] = {\n"30000 30000 1 1",\n"  c None",\n"' + b" " * 30000 + b'"};\n', b"GIF89a" + struct.pack("<HHBBB", 65535, 65535, 0xF0, 0, 0) + bytes(6) + b"," + struct.pack("<HHHHB", 0, 0, 65535, 65535, 0) + b"\2\2\x4c\1\0;",
              b"\xff\xd8\xff\xc2" + struct.pack(">HBHHB", 17, 8, 65500, 65500, 3) + bytes([1, 0x22, 0, 2, 0x11, 1, 3, 0x11, 1]) + b"\xff\xda" + struct.pack(">HB", 12, 3) + bytes([1, 0, 2, 0x11, 3, 0x11, 0, 63, 0]) + bytes(1000) + b"\xff\xd9",
              b"BM" + struct.pack("<IHHIIiiHHIIiiII", 1000, 0, 0, 54, 40, 65500, -65500, 1, 32, 0, 0, 0, 0, 0, 0) + bytes(1000)]
    return icons, emoticons, large, others


def settings_names():
    """The names of the settings by their kind, from the source of the core."""
    with open(os.path.join(SOURCE, "dcpp", "settings", "SettingsManager.cpp"), encoding="utf-8") as file:
        text = file.read()
    names, kinds, kind = {}, ["string", "int", "int", "int64", "int"], 0
    for name in re.findall(r'"([A-Za-z0-9]+)"', text[text.index("settingTags[]"):].split("};", 1)[0]):
        if name == "SENTRY":
            kind += 1
        elif not LEFT_ALONE.search(name):
            names.setdefault(kinds[kind], []).append(name)
    return names


class Lists(http.server.BaseHTTPRequestHandler):
    """Hands out the lists of hubs: `files` has them by the path that is asked for."""
    files = {}

    def do_GET(self):
        data = self.files.get(self.path, b"")
        self.send_response(200)
        self.send_header("Content-Type", "application/x-bzip2" if self.path.endswith(".bz2") else "text/xml")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *args):
        pass


class Hub(socketserver.BaseRequestHandler):
    """A hub that says all the emoticons, and nothing else."""

    def handle(self):
        said = "".join("<Hub> %s|" % " ".join(RULES[i:i + 4]) for i in range(0, len(RULES), 4))
        try:
            self.request.sendall(("$Lock EXTENDEDPROTOCOL_trial Pk=trial|" + said).encode())
            while self.request.recv(4096):
                pass
        except OSError:
            pass


def windows_tag(names, more=""):
    return "<Windows>%s%s</Windows>" % ("".join('<Window Id="%s"/>' % name for name in names), more)


class Round:
    def __init__(self, options, seed, kind, folder, base, names, env):
        self.options, self.seed, self.kind, self.base, self.names, self.env = options, seed, kind, base, names, env
        self.rng = random.Random(seed)
        self.folder = os.path.join(folder, "%s-%d" % (kind, seed))
        self.good, self.what = False, ""

    # What is wrong in the profile.

    def damaged(self, data, most=6):
        r = self.rng
        kind = r.random()
        if kind < 0.05:
            return b""
        if kind < 0.2:
            return data[:r.randrange(len(data) + 1)]
        if kind < 0.4 and data[:1] == b"<":
            return re.sub(rb'"-?\d+"', lambda found: ('"%s"' % self.number()).encode() if r.random() < 0.3 else found.group(), data)
        data = bytearray(data)
        for _ in range(r.randrange(1, most)):
            at = r.randrange(len(data) + 1)
            what = r.random()
            if what < 0.35 and at < len(data):
                data[at] = r.randrange(256)
            elif what < 0.55:
                del data[at:at + r.choice([1, 1, 2, 10, 100, 1000])]
            elif what < 0.8:
                data[at:at] = r.choice([b"\0", b"<", b">", b"\"", b"&", b"&#0;", b"</Settings>", b"<x>", b"<!--", b"-1", b"99999999999999999999", b"\xff\xfe", b"\xed\xa0\x80", bytes(r.randrange(256) for _ in range(20))])
            else:
                start = r.randrange(len(data) + 1)
                data[at:at] = data[start:start + r.choice([10, 100, 1000])]
        return bytes(data)

    def old_hashes(self, profile):
        """The hash database of DC++ in place of the present one: the program takes it over when it starts."""
        r = self.rng
        for name in os.listdir(profile):
            if name.startswith("HashStore.sqlite3"):
                os.remove(os.path.join(profile, name))
        roots = ["".join(r.choice("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567") for _ in range(38)) + "A" for _ in range(60)]
        trees = "".join('<Hash Type="TTH" Index="%s" BlockSize="%s" Size="%s" Root="%s"/>\r\n' % (
            r.choice(["-1", str(8 + 24 * r.randrange(400)), self.number()]), r.choice(["1024", "65536", self.number()]), r.choice([str(r.randrange(1 << 20)), self.number()]), root) for root in roots)
        files = "".join('<File Name="%s" TimeStamp="%s" Root="%s"/>\r\n' % (os.path.join(profile, "none", "%d.bin" % i), r.choice(["1700000000", self.number()]), r.choice(roots)) for i in range(60))
        with open(os.path.join(profile, "HashIndex.xml"), "wb") as file:
            file.write(('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\r\n<HashStore Version="%d">\r\n<Trees>\r\n%s</Trees>\r\n<Files>\r\n%s</Files>\r\n</HashStore>' % (r.choice([3, 3, 3, 2, 1]), trees, files)).encode())
        with open(os.path.join(profile, "HashData.dat"), "wb") as file:
            file.write((8 + 24 * 400).to_bytes(8, "little") + r.randbytes(24 * 400))
        self.what = "old hash database "

    def bytes(self, profile):
        """The files that the program has written itself, damaged."""
        r = self.rng
        if r.random() < 0.25:
            self.old_hashes(profile)
        there = sorted(name for name in os.listdir(profile) if os.path.isfile(os.path.join(profile, name)) and not name.endswith((".lock", ".mmdb")))
        for name in r.sample(there, r.randrange(1, 4)):
            path = os.path.join(profile, name)
            with open(path, "rb") as file:
                data = file.read()
            self.what += name + " "
            with open(path, "wb") as file:
                file.write(self.damaged(data))

    def values(self, profile):
        r = self.rng
        share = r.choice([0.02, 0.1, 0.4, 1])
        tags = []
        for kind, names in self.names.items():
            for name in names:
                if r.random() < share:
                    value = r.choice(WORDS) if kind == "string" else str(r.choice(NUMBERS))
                    tags.append("<%s type=%s>%s</%s>" % (name, quoteattr(kind), value.replace("&", "&amp;").replace("<", "&lt;"), name))
        self.what = "%d settings" % len(tags)
        wanted = r.sample(WINDOWS, r.randrange(3, len(WINDOWS)))
        hub = '<Window Id="Hub"><Param Id="Address">adc://127.0.0.1:1</Param></Window>'
        program.profile(profile, "Hostage", "".join(tags) + '<HublistServers type="string">http://127.0.0.1:1/x.xml</HublistServers>', windows_tag(wanted, hub))

    def name(self):
        r = self.rng
        k = r.random()
        if k < 0.4:
            return "file %d.%s" % (r.randrange(1000), r.choice(["txt", "mkv", "exe", "", "x" * 300, "jpg ", "\u202egpj.exe"]))
        return r.choice(WORDS + ["..", ".", "/", "\\", "a/b", "a\\b", "C:\\x", "\\\\127.0.0.1\\x", "con", "NUL.txt", "a:b", "a\tb", "a&#10;b", "\u200b", "\ufeff", " ", "\u0600", "\ufdfd" * 100])

    def number(self):
        r = self.rng
        return r.choice(["0", "1", "-1", str(r.randrange(1 << 40)), "9223372036854775807", "9223372036854775808", "-9223372036854775808", "18446744073709551615", "99999999999999999999999", "", "x", "1e30"])

    def tree(self, depth, left):
        """Folders and files, with fewer than `left` of them."""
        r = self.rng
        out = []
        for _ in range(r.randrange(1, 12)):
            if left[0] <= 0:
                break
            left[0] -= 1
            if r.random() < 0.35 and depth < 40:
                more = "".join(" %s=%s" % (key, quoteattr(self.number())) for key in ("Date", "Size", "Directories", "Files", "Children") if r.random() < 0.3)
                out.append("<Directory Name=%s%s%s>%s</Directory>" % (quoteattr(self.name()), ' Incomplete="1"' if r.random() < 0.2 else "", more, self.tree(depth + 1, left)))
            else:
                out.append("<File Name=%s Size=%s TTH=%s%s/>" % (quoteattr(self.name()), quoteattr(self.number()), quoteattr(r.choice(["A" * 39, "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567ABCDEFA", "", "x", "1" * 39, "a" * 5000])),
                                                              " Date=" + quoteattr(self.number()) if r.random() < 0.3 else ""))
        return "".join(out)

    def lists(self, profile):
        r = self.rng
        cid = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[r.randrange(26)] * 38 + "A"
        k = r.random()
        if k < 0.1:
            body = "".join('<File Name="%d" Size="%d" TTH="%s"/>' % (i, i, "A" * 39) for i in range(60000))
        elif k < 0.2:
            body = "".join('<Directory Name="%d"><File Name="x" Size="9223372036854775807" TTH="%s"/></Directory>' % (i, "A" * 39) for i in range(20000))
        elif k < 0.3:
            depth = r.choice([20, 28, 33, 100, 100000])
            body = '<Directory Name="d">' * depth + '<File Name="x" Size="1" TTH="%s"/>' % ("A" * 39) + "</Directory>" * depth
        else:
            body = "".join(self.tree(0, [r.choice([5, 200, 3000])]) for _ in range(r.randrange(1, 6)))
        base = r.choice(["/", "/", "/", "", "/a/b/", "/" + "a/" * 900, "/" + "a/" * 30000, "//", "x", "\\"])
        xml = '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<FileListing Version="1" CID=%s Base=%s Generator="x">%s</FileListing>' % (quoteattr(r.choice([cid, "x", ""])), quoteattr(base), body)
        data = xml.encode("utf-8", "surrogatepass")
        if r.random() < 0.35:
            data = self.damaged(data)
        packed = r.random()
        name = "Somebody.%s.xml" % cid
        if packed < 0.6:
            name, data = name + ".bz2", bz2.compress(data, 1)
            if r.random() < 0.3:
                data = self.damaged(data)
        self.what = "%s of %d bytes" % (name[-8:], len(data))
        path = os.path.join(profile, "FileLists", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as file:
            file.write(data)
        params = "".join("<Param Id=%s>%s</Param>" % (quoteattr(key), value) for key, value in (("FileList", path), ("Speed", self.number()), ("CID", cid), ("Hub", "adc://127.0.0.1:1"), ("Directory", r.choice(["", "a\\b\\", "\\", "d\\d\\d\\", "x"])), ("Active", "1")))
        program.profile(profile, "Hostage", '<HublistServers type="string">http://127.0.0.1:1/x.xml</HublistServers>', windows_tag(["Queue"], '<Window Id="DirectoryListing">%s</Window>' % params))

    @staticmethod
    @functools.cache
    def packed_hubs():
        """A small file that is 72 MB when it is unpacked: twelve million hubs without a name."""
        return bz2.compress(b"<Hublist><Hubs>" + b"<Hub/>" * 12000000, 1)

    def hubs(self, profile):
        r = self.rng
        k = r.random()
        if k < 0.1:
            body = ""
        elif k < 0.2:
            body = '<Hub Name="x" Address="dchub://127.0.0.1:1" Users="2147483647" Shared="9223372036854775807"/>' * 50000
        else:
            keys = ["Name", "Address", "Description", "Users", "Country", "Shared", "Minshare", "Minslots", "Maxhubs", "Maxusers", "Reliability", "Rating"]
            hub = lambda: "<Hub %s/>" % " ".join("%s=%s" % (key, quoteattr(self.number() if place > 2 and r.random() < 0.8 else self.name())) for place, key in enumerate(keys) if r.random() < 0.9)
            body = "".join(hub() for _ in range(r.choice([1, 30, 2000])))
        data = ('<?xml version="1.0" encoding="%s"?>\n<Hublist Name="x" Address="y"><Hubs><Columns><Column Name="Name" Type="string"/></Columns>%s</Hubs></Hublist>' % (r.choice(["utf-8", "utf-8", "cp1252", "x"]), body)).encode("utf-8", "surrogatepass")
        if r.random() < 0.4:
            data = self.damaged(data)
        name = "/%d.xml" % self.seed
        if r.random() < 0.5:
            name, data = name + ".bz2", bz2.compress(data, 1)
            if r.random() < 0.3:
                data = self.damaged(data)
        if k < 0.1:
            name, data = "/%d.xml.bz2" % self.seed, self.packed_hubs()
        self.what = "%s of %d bytes" % (name, len(data))
        Lists.files[name] = data
        program.profile(profile, "Hostage", '<HublistServers type="string">http://127.0.0.1:%d%s</HublistServers>' % (self.options.port, name), windows_tag([], '<Window Id="PublicHubs"><Param Id="Active">1</Param></Window>'))

    def texts(self, profile):
        r = self.rng
        data = r.choice([
            lambda: bytes(r.randrange(256) for _ in range(r.choice([0, 1, 1000, 70000]))), lambda: b"\0" * 70000, lambda: b"a" * 3000000, lambda: b"\n" * 200000, lambda: "\u0301".encode() * 40000, lambda: "\u202e\u05d0 a ".encode() * 9000,
            lambda: b"\xff\xfe" + "text ".encode("utf-16-le") * 9000, lambda: b"\t" * 66000, lambda: "\U0001F468\u200d\U0001F469\u200d\U0001F467".encode() * 3000, lambda: b"<html><img src='file://127.0.0.1/x'>" * 1000,
            lambda: b"".join(name.encode("utf-8", "surrogatepass") + b"\r\n" for name in WORDS * 3), lambda: b"\r" * 65535 + b"\xe2\x82"])()
        path = os.path.join(profile, "some text.nfo")
        with open(path, "wb") as file:
            file.write(data)
        self.what = "%d bytes: %r" % (len(data), data[:12])
        program.profile(profile, "Hostage", "", windows_tag([], '<Window Id="Text"><Param Id="Path">%s</Param><Param Id="Active">1</Param></Window>' % path))

    def broken_icon(self, data):
        """An icon with nonsense in the list of its pictures, or at the start of one of them."""
        r = self.rng
        data = bytearray(data)
        for _ in range(r.randrange(1, 5)):
            entry = 6 + 16 * r.randrange(struct.unpack_from("<H", data, 4)[0] or 1)
            place = entry + r.choice([0, 1, 2, 4, 6, 8, 12])
            if r.random() < 0.6 and entry + 16 <= len(data):
                place = struct.unpack_from("<I", data, entry + 12)[0] + r.choice([0, 4, 8, 12, 14, 16, 20, 32])
            if place + 4 <= len(data):
                struct.pack_into("<I", data, place, r.choice([0, 1, 2, 4, 8, 24, 32, 40, 255, 256, 257, 512, 1000, 65535, 0x7FFFFFFF, 0x80000000, 0xFFFFFF00, 0xFFFFFFFF]))
        return bytes(data)

    def picture(self, good, icon):
        """What a package has in place of a good picture."""
        r = self.rng
        _, _, large, others = pictures()
        k = r.random()
        if k < 0.4:
            return good
        if k < 0.6:
            return self.damaged(good)
        if k < 0.75:
            return self.broken_icon(good) if icon else r.choice(others)
        if k < 0.8:
            return r.choice(others)
        return ico(r.choice([1, 3, 64, 1000, 65535]), r.choice([good if not icon else large[0], *large])) if icon or k < 0.85 else r.choice(large)

    def package(self, path, kind, tag, files, inside):
        """Writes a package; `inside` is what its list has for the pictures."""
        r = self.rng
        text = '<?xml version="1.0" encoding="utf-8"?>\n<%s><Name>%s</Name><Version>%s</Version><Scheme>dark</Scheme><%s>%s</%s></%s>' % (
            kind, "x" if r.random() < 0.9 else r.choice(SHORT).replace("&", "").replace("<", ""), "1.0" if r.random() < 0.95 else self.number(), tag, inside, tag, kind)
        data = text.encode("utf-8", "surrogatepass")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as package:
            package.writestr("info.xml", self.damaged(data) if r.random() < 0.05 else data)
            for name, picture in files.items():
                package.writestr(name, picture)
        if r.random() < 0.1:
            with open(path, "rb") as file:
                data = file.read()
            with open(path, "wb") as file:
                file.write(self.damaged(data))
        self.what += "%s with %d pictures " % (os.path.basename(path), len(files))

    def packs(self, profile):
        r = self.rng
        icons, emoticons = pictures()[:2]
        share = r.choice([0, 0, 0.02, 0.2])
        good = lambda text: quoteattr(r.choice(SHORT) if r.random() < share else text)
        files, inside = {}, ""
        for name in r.sample(sorted(icons), r.choice([5, 30, len(icons)])):
            files["icons/" + name] = self.picture(icons[name], True)
            inside += "<Icon Name=%s File=%s/>" % (good(name), good("icons/" + name))
        icon_pack = os.path.join(profile, "IconPacks", "some.dcico")
        self.package(icon_pack, "dcico", "Icons", files, inside)
        files, inside = {}, ""
        for i, rule in enumerate(RULES[:r.choice([5, len(RULES)])]):
            kind = r.choice([".png", ".png", ".ico", ".bmp"])
            name = "icons/%d%s" % (i, kind)
            files[name] = self.picture(r.choice(list(icons.values())) if kind == ".ico" else r.choice(emoticons), kind == ".ico")
            inside += "<Emoticon Name=%s Icon=%s><Rule>%s</Rule></Emoticon>" % (good("e%d" % i), good(name), rule)
        emoticon_pack = os.path.join(profile, "Emoticons", "some.dcemo")
        self.package(emoticon_pack, "dcemo", "Emoticons", files, inside)
        with open(os.path.join(SOURCE, "Themes", "sage.xml"), encoding="utf-8") as file:
            theme = file.read()
        os.makedirs(os.path.join(profile, "Themes"), exist_ok=True)
        for i in range(r.randrange(1, 5)):
            share = r.choice([0.05, 0.3, 1])
            text = re.sub(r'"[^"]*"', lambda found: quoteattr(r.choice(SHORT + ["#FFFFFF", "#12345678", "#GGGGGG", "#", "16777215"])) if r.random() < share else found.group(), theme)
            data = text.encode("utf-8", "surrogatepass")
            with open(os.path.join(profile, "Themes", "some %d.xml" % i), "wb") as file:
                file.write(self.damaged(data) if r.random() < 0.3 else data)
        program.profile(profile, "Hostage", '<EnableEmoticons type="int">1</EnableEmoticons><IconPack type="string">%s</IconPack><EmoticonPack type="string">%s</EmoticonPack>'
                        '<HublistServers type="string">http://127.0.0.1:1/x.xml</HublistServers>' % (icon_pack, emoticon_pack),
                        windows_tag(r.sample(WINDOWS, 3) + ["Experimental"], '<Window Id="Hub"><Param Id="Address">dchub://127.0.0.1:%d</Param><Param Id="Active">1</Param></Window>' % self.options.hub))

    # The program with it.

    def run(self):
        profile = os.path.join(self.folder, "profile")
        unpacked = shutil.ignore_patterns("Extracted")   # thousands of files of the icon packs, which nothing changes: links will do
        shutil.copytree(self.base, profile, ignore=unpacked)
        if os.path.isdir(os.path.join(self.base, "Extracted")):
            shutil.copytree(os.path.join(self.base, "Extracted"), os.path.join(profile, "Extracted"), copy_function=os.link)
        os.makedirs(os.path.join(self.folder, "home"))
        getattr(self, self.kind)(profile)
        kept = os.path.join(self.folder, "damaged")
        shutil.copytree(profile, kept, ignore=unpacked)
        said = os.path.join(self.folder, "said.txt")
        with open(said, "wb") as output:
            process = program.start([os.path.abspath(self.options.ui), "--config", profile + os.sep, "--passive"], dict(self.env, HOME=os.path.join(self.folder, "home")), cwd=self.folder,
                                    stdin=program.subprocess.DEVNULL, stdout=output, stderr=output)
            began, places = time.monotonic(), program.places_of(process, profile, self.env)
            while process.poll() is None and time.monotonic() - began < self.options.patience and not program.answers(places):
                if self.options.platform == "windows" and time.monotonic() - began > 2:
                    program.close_questions(process)
                time.sleep(0.05)
            until, most = time.monotonic() + self.options.seconds, 0
            while process.poll() is None and time.monotonic() < until:
                most = max(most, program.memory_of(process))
                time.sleep(0.05)
            early = process.poll() is not None
            if not early:
                program.end(process)
            code = program.wait_or_kill(process, 30)
        with open(said, encoding="utf-8", errors="replace") as log:
            text = log.read()
        problems = []
        if early:
            problems.append("it ended before it was asked to, with %s: %s" % (self.shown(code), text[-500:]))
        elif code is None:
            problems.append("it did not end within half a minute: %s" % text[-500:])
        elif code != 0:
            problems.append("it ended with %s: %s" % (self.shown(code), text[-500:]))
        if most > self.options.memory << 20:
            problems.append("it had %d MB of memory" % (most >> 20))
        crash = os.path.join(profile, "CrashLog.txt")
        if os.path.exists(crash):
            with open(crash, encoding="utf-8", errors="replace") as log:
                problems.append("it crashed:\n" + log.read()[:4000])
        if "Sanitizer" in text or "runtime error:" in text:
            problems.append("a fault was reported:\n" + text[-6000:])
        self.good = not problems
        if problems:
            print("FAIL  %s, seed %d (%s), %.1f s" % (self.kind, self.seed, self.what.strip(), time.monotonic() - began))
            for problem in problems:
                print("      " + problem)
            print("      the files: " + kept)
        else:
            if self.options.verbose:
                print("PASS  %s, seed %d (%s), %.1f s, %d MB%s" % (self.kind, self.seed, self.what.strip(), time.monotonic() - began, most >> 20, ", pictures were turned down" if "Rejecting image" in text else ""))
            shutil.rmtree(self.folder, ignore_errors=True)

    @staticmethod
    def shown(code):
        return "%X" % (code & 0xFFFFFFFF) if program.WINDOWS and code is not None else str(code)


def written(options, root, env):
    """A profile as the program writes it, with some of everything."""
    base = os.path.join(root, "base")
    program.profile(base, "Hostage", '<HublistServers type="string">http://127.0.0.1:1/x.xml</HublistServers>', windows_tag(WINDOWS))
    for name, text in (("Favorites.xml", FAVORITES), ("Queue.xml", QUEUE), ("ADLSearch.xml", ADLS)):
        with open(os.path.join(base, name), "w", encoding="utf-8", newline="") as file:
            file.write(text)
    process = program.start([os.path.abspath(options.ui), "--config", base + os.sep, "--passive"], env, stdin=program.subprocess.DEVNULL, stdout=program.subprocess.DEVNULL, stderr=program.subprocess.DEVNULL)
    time.sleep(6 if "checks" in options.ui else 3)
    program.end(process)
    code = program.wait_or_kill(process, 30)
    if code != 0:
        raise RuntimeError("the program does not even end well with a good profile: %s" % code)
    return base


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", default=os.environ.get("NOX_QT", os.path.expanduser("~") + "/nox-build/bin/nox-qt"), help="the program to try")
    parser.add_argument("--rounds", type=int, default=120, help="how many profiles")
    parser.add_argument("--seed", type=int, default=1, help="the number of the first round")
    parser.add_argument("--jobs", type=int, default=8, help="how many programs run at the same time")
    parser.add_argument("--kind", choices=["bytes", "values", "lists", "hubs", "texts", "packs"], action="append", help="only rounds of this kind (all by default, in turn)")
    parser.add_argument("--seconds", type=float, default=0.7, help="how long a program goes on once its window answers")
    parser.add_argument("--patience", type=float, default=30, help="how long a program may take to start")
    parser.add_argument("--memory", type=int, default=1000, help="how many MB of memory a program may have")
    parser.add_argument("--platform", default="offscreen", help="windows: with real windows, on a desktop of its own")
    parser.add_argument("--verbose", action="store_true", help="say something about the good rounds too")
    options = parser.parse_args()
    if options.platform == "windows" and "NOX_TEST_DESKTOP" not in os.environ:
        os.environ["NOX_TEST_DESKTOP"] = "1"
        return program.on_a_desktop_of_its_own([sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]])
    root = tempfile.mkdtemp(prefix="nox-damaged-trial-")
    fonts, home = os.path.join(root, "fonts"), os.path.join(root, "home")
    os.makedirs(fonts)
    os.makedirs(home)
    place = program.fonts(fonts) if options.platform == "offscreen" else {}
    env = program.environment(home, QT_QPA_PLATFORM=options.platform, QT_FORCE_STDERR_LOGGING="1", **place)
    base, names = written(options, root, env), settings_names()
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Lists)
    options.port = server.server_address[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    hub = socketserver.ThreadingTCPServer(("127.0.0.1", 0), Hub)
    hub.daemon_threads = True
    options.hub = hub.server_address[1]
    threading.Thread(target=hub.serve_forever, daemon=True).start()
    kinds = options.kind or ["bytes", "values", "lists", "bytes", "values", "packs", "lists", "hubs", "texts", "packs"]
    rounds = [Round(options, options.seed + i, kinds[i % len(kinds)], root, base, names, env) for i in range(options.rounds)]
    failures = program.at_the_same_time([("%s, seed %d" % (one.kind, one.seed), one.run) for one in rounds], options.jobs)
    for name, problem in failures:
        print("FAIL  %s: %s: %s" % (name, type(problem).__name__, problem))
    good = not failures and all(one.good for one in rounds)
    if good:
        shutil.rmtree(root, ignore_errors=True)
    print("%s: %d rounds, %d bad" % ("OK" if good else "FAILED", len(rounds), sum(not one.good for one in rounds)))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
