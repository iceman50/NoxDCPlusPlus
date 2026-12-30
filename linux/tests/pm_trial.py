#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""A real ADCH++ hub on loopback and two nox-qt: a private chat through the hub, then over a direct channel (with the
typing indicator and the "seen" message that go over it).

Needs a build of ADCH++ (the ADCHPPD program and the folder ADCHPP_ETC with its adchpp.xml); both default to the
places of the build in ~/adchpp-trial. Nothing leaves the machine: the hub and both programs are on 127.0.0.1.
Run: python3 pm_trial.py   (NOX_QT names the nox-qt to try)"""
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


root = tempfile.mkdtemp(prefix="nox-pm-trial-")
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

def write_profile(path, nick, active, settings=""):
    os.makedirs(path, exist_ok=True)
    extra = settings
    if active:
        extra += ('<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection><IncomingConnections type="int">0</IncomingConnections>'
                 '<InPort type="int">%d</InPort><UDPPort type="int">%d</UDPPort><TLSPort type="int">%d</TLSPort>' % (free_port(), free_port(), free_port()))
    open(path + "/NoxDCPlusPlus.xml", "w", encoding="utf-8").write(
        '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus><Settings><Nick type="string">%s</Nick>'
        '<ConfigVersion type="string">0.1.1</ConfigVersion>%s</Settings></NoxDCPlusPlus>\n' % (nick, extra))

def run_pair(label, a_args, b_args, a_settings=""):
    a_prof, b_prof = root + "/A-" + label + "/", root + "/B-" + label + "/"
    write_profile(a_prof, "Alice", False, a_settings)
    write_profile(b_prof, "Bob", True)
    env = dict(os.environ, HOME=root + "/home", LANGUAGE="en", QT_QPA_PLATFORM="offscreen")
    os.makedirs(env["HOME"], exist_ok=True)
    common = ["--smoke-hub", url, "--smoke-users", "2", "--smoke-timeout", "60"]
    b = subprocess.Popen([EXE, "--config", b_prof, "--smoke-report", root + "/B-" + label + ".json", *common, *b_args], env=env,
                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    time.sleep(3)
    a = subprocess.Popen([EXE, "--config", a_prof, "--passive", "--smoke-report", root + "/A-" + label + ".json", *common, *a_args], env=env,
                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    out = {}
    for name, proc in (("A", a), ("B", b)):
        try:
            code = proc.wait(timeout=90)
        except subprocess.TimeoutExpired:
            proc.kill(); code = None
        err = proc.stderr.read()
        path = root + "/%s-%s.json" % (name, label)
        report = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        out[name] = (code, report, err)
    return out

try:
    # 1. Through the hub.
    r = run_pair("hub", ["--smoke-peer", "Bob", "--smoke-pm", "hubping", "--smoke-expect", "hubpong", "--smoke-linger", "2"],
                 ["--smoke-expect", "hubping", "--smoke-reply", "hubpong", "--smoke-linger", "3"])
    for name in "AB":
        code, report, err = r[name]
        chats = report.get("privateChats", [])
        text = "\n".join(chats[0]["chat"]) if chats else ""
        check(code == 0 and report.get("ok") is True, name + " finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), err[-300:]))
        check(len(chats) == 1 and "hubping" in text and "hubpong" in text, name + " has both messages in one private chat", text[-300:])
        check(chats and chats[0].get("directMessages") == 0, name + ": all of it went through the hub", str(chats[0].get("directMessages") if chats else None))
    nicks = [c.get("nick") for c in r["A"][1].get("privateChats", [])] + [c.get("nick") for c in r["B"][1].get("privateChats", [])]
    check(nicks == ["Bob", "Alice"], "each chat is with the other", str(nicks))

    # 2. Over a direct channel: A (passive) opens it to B (active).
    r = run_pair("direct", ["--smoke-peer", "Bob", "--smoke-direct", "--smoke-pm", "ping", "--smoke-expect", "pong", "--smoke-type", "typing now", "--smoke-linger", "3"],
                 ["--smoke-expect", "ping", "--smoke-reply", "pong", "--smoke-linger", "8"])
    for name in "AB":
        code, report, err = r[name]
        chats = report.get("privateChats", [])
        text = "\n".join(chats[0]["chat"]) if chats else ""
        check(code == 0 and report.get("ok") is True, name + " finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), err[-300:]))
        check(len(chats) == 1 and "ping" in text and "pong" in text, name + " has both messages in one private chat", text[-400:])
        check(chats and chats[0].get("directMessages", 0) >= 2, name + ": the messages went over the direct channel", str(chats[0].get("directMessages") if chats else None))
    a_text = "\n".join(r["A"][1].get("privateChats", [{}])[0].get("chat", []))
    check("A direct encrypted channel has been established" in a_text, "A was told the channel is open", a_text[:400])
    a_chat = r["A"][1].get("privateChats", [{}])[0]
    b_chat = r["B"][1].get("privateChats", [{}])[0]
    check(a_chat.get("seenEvents", 0) >= 1 and "Message seen" in a_text, "A was told that B saw the message", str(a_chat.get("seenEvents")))
    check(b_chat.get("typingEvents", 0) >= 1, "B was told that A was typing", str(b_chat.get("typingEvents")))
    errs = [l for rr in r.values() for l in rr[1].get("log", []) if " ERROR " in l]
    check(not errs, "no errors in the logs", "; ".join(errs[:4]))

    # 3. "Always attempt to establish direct encrypted private message channels": nobody asks for the channel, it opens by itself.
    r = run_pair("always", ["--smoke-peer", "Bob", "--smoke-pm", "ping", "--smoke-expect", "pong", "--smoke-linger", "6"],
                 ["--smoke-expect", "ping", "--smoke-reply", "pong", "--smoke-linger", "10"], a_settings='<AlwaysCCPM type="int">1</AlwaysCCPM>')
    texts = {}
    for name in "AB":
        code, report, err = r[name]
        chats = report.get("privateChats", [])
        texts[name] = "\n".join(chats[0]["chat"]) if chats else ""
        check(code == 0 and report.get("ok") is True, name + " finished ok", "exit %s why=%s err=%s" % (code, report.get("why"), err[-300:]))
        check(len(chats) == 1 and "ping" in texts[name] and "pong" in texts[name], name + " has both messages in one private chat", texts[name][-400:])
        check(texts[name].count("A direct encrypted channel has been established") == 1, name + " was told, once, that a channel is open", texts[name][:400])
    check("Establishing a direct encrypted channel..." not in texts["A"], "and nothing is said while the program tries by itself", texts["A"][:400])
finally:
    hub.send_signal(signal.SIGTERM)
    try:
        hub.wait(timeout=10)
    except subprocess.TimeoutExpired:
        hub.kill()
    print("work folder kept for a look:", root) if failed else shutil.rmtree(root, ignore_errors=True)
print("FAILED" if failed else "OK", failed)
