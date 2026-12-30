#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""A real ADCH++ hub on loopback and two nox-qt: one shares a folder, the other gets its file list (all of it, then
as partial lists) in a file list window and downloads a file from the window.

Needs a build of ADCH++ (the ADCHPPD program and the folder ADCHPP_ETC with its adchpp.xml); both default to the
places of the build in ~/adchpp-trial. Nothing leaves the machine: the hub and both programs are on 127.0.0.1.
Run: python3 list_trial.py   (NOX_QT names the nox-qt to try)"""
import json, os, re, shutil, signal, socket, subprocess, sys, tempfile, time

HOME = os.path.expanduser("~")
HUB = os.environ.get("ADCHPPD", HOME + "/adchpp-trial/build/experimental/release-default-x64/bin/adchppd")
ETC = os.environ.get("ADCHPP_ETC", HOME + "/adchpp-trial/etc")
EXE = os.environ.get("NOX_QT", HOME + "/nox-build/bin/nox-qt")


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


root = tempfile.mkdtemp(prefix="nox-list-trial-")
cfg = root + "/hub"
shutil.copytree(ETC, cfg)
port = free_port()
xml = open(cfg + "/adchpp.xml", encoding="utf-8").read()
xml = re.sub(r"<Servers>.*?</Servers>", '<Servers><Server Port="%d" BindAddress4="127.0.0.1"/></Servers>' % port, xml, count=1, flags=re.S)
xml = re.sub(r"<Plugins>.*?</Plugins>", "<Plugins/>", xml, count=1, flags=re.S)
open(cfg + "/adchpp.xml", "w", encoding="utf-8").write(xml)
os.makedirs(cfg + "/logs", exist_ok=True)
hub = subprocess.Popen([HUB, "-c", cfg], cwd=cfg, stdout=open(root + "/hub.out", "w"), stderr=subprocess.STDOUT)
for _ in range(50):
    try:
        socket.create_connection(("127.0.0.1", port), 1).close()
        break
    except OSError:
        time.sleep(0.2)
else:
    print("the hub did not start"); print(open(root + "/hub.out").read()); hub.kill(); sys.exit(1)
url = "adc://127.0.0.1:%d" % port
print("hub on", url)

failed = 0
def check(ok, what, detail=""):
    global failed
    print(("PASS  " if ok else "FAIL  ") + what + ("" if ok else "  [%s]" % detail))
    if not ok:
        failed += 1

# What Alice shares: two folders and a file at the top.
share = root + "/share/"
os.makedirs(share + "Docs"); os.makedirs(share + "Music")
files = {"Docs/readme.txt": b"read me, please\n" * 40, "Docs/notes.txt": b"notes\n" * 100, "Music/song.bin": os.urandom(300 * 1024), "top.bin": os.urandom(1000)}
for name, data in files.items():
    open(share + name, "wb").write(data)

def write_profile(path, nick, active, shared=None):
    os.makedirs(path, exist_ok=True)
    extra = ""
    if active:
        extra = ('<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection><IncomingConnections type="int">0</IncomingConnections>'
                 '<InPort type="int">%d</InPort><UDPPort type="int">%d</UDPPort><TLSPort type="int">%d</TLSPort>' % (free_port(), free_port(), free_port()))
    sharing = '<Share><Directory Virtual="Stuff">%s</Directory></Share>' % shared if shared else ""
    open(path + "/NoxDCPlusPlus.xml", "w", encoding="utf-8").write(
        '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus><Settings><Nick type="string">%s</Nick>'
        '<ConfigVersion type="string">0.1.1</ConfigVersion>%s</Settings>%s</NoxDCPlusPlus>\n' % (nick, extra, sharing))

def run_pair(label, b_args):
    a_prof, b_prof = root + "/A-" + label + "/", root + "/B-" + label + "/"
    write_profile(a_prof, "Alice", False, share)
    write_profile(b_prof, "Bob", True)
    env = dict(os.environ, HOME=root + "/home", LANGUAGE="en", QT_QPA_PLATFORM="offscreen")
    os.makedirs(env["HOME"], exist_ok=True)
    common = ["--smoke-hub", url, "--smoke-users", "2"]
    # Alice comes first and has the time to read what she shares.
    a = subprocess.Popen([EXE, "--config", a_prof, "--passive", "--smoke-report", root + "/A-" + label + ".json", *common, "--smoke-timeout", "120", "--smoke-linger", "40"], env=env,
                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    time.sleep(8)
    b = subprocess.Popen([EXE, "--config", b_prof, "--smoke-report", root + "/B-" + label + ".json", *common, "--smoke-timeout", "60", "--smoke-linger", "1", *b_args], env=env,
                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    out = {}
    try:
        code = b.wait(timeout=90)
    except subprocess.TimeoutExpired:
        b.kill(); code = None
    err = b.stderr.read()
    path = root + "/B-%s.json" % label
    out["B"] = (code, json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}, err)
    # Alice has no more to do.
    a.send_signal(signal.SIGTERM)
    try:
        a.wait(timeout=20)
    except subprocess.TimeoutExpired:
        a.kill()
    return out

try:
    for label, args in (
        # 1. The whole list: it opens when it is there, and a file of a folder is downloaded from the window.
        ("full", ["--smoke-list", "Alice", "--smoke-list-pick", "Stuff\\|Stuff\\Docs\\", "--smoke-list-get", "readme.txt", "--smoke-list-to", root + "/got-full", "--smoke-list-size", str(len(files["Docs/readme.txt"]))]),
        # 2. A start of the list, then the folders one at a time, as partial lists.
        ("partial", ["--smoke-list", "Alice", "--smoke-list-browse", "--smoke-list-pick", "Stuff\\|Stuff\\Docs\\", "--smoke-list-get", "notes.txt", "--smoke-list-to", root + "/got-partial", "--smoke-list-size", str(len(files["Docs/notes.txt"]))]),
    ):
        os.makedirs(root + "/got-" + label, exist_ok=True)
        r = run_pair(label, args)
        code, report, err = r["B"]
        fl = report.get("fileList", {})
        check(code == 0 and report.get("ok") is True, label + ": Bob finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), err[-400:]))
        check(fl.get("title", "").startswith("Alice - "), label + ": the window is titled with the user and the hub", str(fl.get("title")))
        check(fl.get("partial") == (label == "partial"), label + ": the kind of list is the one asked for", str(fl.get("partial")))
        check(fl.get("names") == ["Stuff"], label + ": the top of the list is the shared folder", str(fl.get("names")))
        check(not fl.get("pickMissing"), label + ": the folders are there to choose", str(fl.get("pickMissing")))
        check(fl.get("pickNames") == ["notes.txt", "readme.txt"], label + ": the folder Docs shows its files", str(fl.get("pickNames")))
        if label == "full":
            check(fl.get("totalFiles") == "Files (total): 4", label + ": the list says how many files there are", str(fl.get("totalFiles")))
        else:
            check(fl.get("pickMessage") == "Partial file list loaded", label + ": the folder came in a partial list", str(fl.get("pickMessage")))
        check(fl.get("getFound") is True, label + ": the file to download is in the window", str(fl.get("getFound")))
        want = len(files["Docs/readme.txt" if label == "full" else "Docs/notes.txt"])
        check(fl.get("gotSize") == want, label + ": the file came whole", "%s != %s" % (fl.get("gotSize"), want))
        got = root + "/got-" + label + "/" + ("readme.txt" if label == "full" else "notes.txt")
        check(os.path.exists(got) and open(got, "rb").read() == files["Docs/readme.txt" if label == "full" else "Docs/notes.txt"], label + ": and is the same as the shared file")
        errs = [l for l in report.get("log", []) if " ERROR " in l]
        check(not errs, label + ": no errors in the log of Bob", "; ".join(errs[:4]))
finally:
    hub.send_signal(signal.SIGTERM)
    try:
        hub.wait(timeout=10)
    except subprocess.TimeoutExpired:
        hub.kill()
    print("work folder kept for a look:", root) if failed else shutil.rmtree(root, ignore_errors=True)
print("FAILED" if failed else "OK", failed)
