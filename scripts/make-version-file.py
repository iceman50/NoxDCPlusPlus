#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""Makes version.xml for a release: what the programs of earlier versions read to learn that there is a new one.

    python scripts/make-version-file.py VERSION [--notes FILE]    dist/VERSION/version.xml, of the packages in that folder
    python scripts/make-version-file.py --new-key                 the key that signs it: needed once, for all releases

It names each package with its size and its SHA-256, and ends with a signature (Ed25519). Programs take only a file that was signed with the
key whose public half they have in them (PUBLIC_KEY in dcpp/core/update/UpdateInfo.cpp). The secret half is in .noxdc-release/update-key.pem in
your home folder, or where the environment variable NOX_RELEASE_KEY says. Never put it into the sources or on a server, and keep a copy of it
in a safe place: without it, the programs that are out there can't be told of new versions anymore.

Put version.xml into the release on GitHub together with the packages, whose tag has to be NoxDCPlusPlus-VERSION: the programs look at the one of
the release that is marked as the latest."""
import argparse
import base64
import datetime
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from xml.sax.saxutils import escape, quoteattr

ROOT = Path(__file__).resolve().parent.parent
REPOSITORY = "https://github.com/iceman50/NoxDCPlusPlus"
SOURCE = ROOT / "dcpp" / "core" / "update" / "UpdateInfo.cpp"
# What a package is, by the end of its name.
KINDS = (("-x64-Portable.zip", "windows", "portable"), ("-x64-Setup.exe", "windows", "installer"),
         ("_amd64.deb", "linux", "deb"), (".x86_64.rpm", "linux", "rpm"), ("-x86_64.pkg.tar.zst", "linux", "arch"))


def openssl():
    """The program openssl: of the system, or the one that comes with Git for Windows."""
    found = shutil.which("openssl")
    git = shutil.which("git")
    for place in [Path(git).resolve().parents[1] / folder / "bin" / "openssl.exe" for folder in ("mingw64", "usr")] if git and not found else []:
        found = found or (str(place) if place.is_file() else None)
    if not found:
        sys.exit("The program openssl is needed (Git for Windows has it)")
    return found


def run(*words):
    done = subprocess.run([openssl(), *map(str, words)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if done.returncode:
        sys.exit("openssl %s: %s" % (words[0], done.stderr.decode(errors="replace").strip()))
    return done.stdout


def public_half(key):
    """The 32 bytes of the public key, in base 64."""
    return base64.b64encode(run("pkey", "-in", key, "-pubout", "-outform", "DER")[-32:]).decode()


def new_key(key):
    if key.exists():
        sys.exit("%s is there already. A new key would cut off all programs that were made with this one." % key)
    key.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    made = run("genpkey", "-algorithm", "ed25519")
    with open(os.open(key, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as file:
        file.write(made)
    print("The key is %s: keep a copy of it in a safe place.\nThe public half, for PUBLIC_KEY in %s:\n%s" % (key, SOURCE.relative_to(ROOT), public_half(key)))


def packages(folder):
    for path in sorted(folder.iterdir()):
        for end, system, kind in KINDS:
            if path.name.endswith(end):
                yield path, system, kind


def text_of(version, folder, notes, download, page, date):
    lines = ['<?xml version="1.0" encoding="utf-8" standalone="yes"?>', "<NoxDCPlusPlus>", "\t<Version>%s</Version>" % version, "\t<Date>%s</Date>" % date,
             "\t<Page>%s</Page>" % escape(page)]
    if notes:
        lines.append("\t<Notes>%s</Notes>" % escape(notes))
    found = list(packages(folder))
    if not found:
        sys.exit("There are no packages in %s" % folder)
    kinds = [kind for _, _, kind in found]
    if len(set(kinds)) != len(kinds):
        sys.exit("There are two packages of one kind in %s" % folder)
    for path, system, kind in found:
        if version not in path.name:
            sys.exit("%s is not a package of %s" % (path.name, version))
        with path.open("rb") as file:
            digest = hashlib.file_digest(file, "sha256").hexdigest() if hasattr(hashlib, "file_digest") else hashlib.sha256(file.read()).hexdigest()
        lines.append("\t<Package System=%s Kind=%s Size=%s SHA256=%s>%s</Package>" % (
            *map(quoteattr, (system, kind, str(path.stat().st_size), digest)), escape(download + path.name)))
        print("%-9s %s" % (kind, path.name))
    return "\n".join(lines + ["</NoxDCPlusPlus>", ""]).encode("utf-8")


def sign(text, key):
    with tempfile.TemporaryDirectory() as folder:
        body, signature = Path(folder) / "body", Path(folder) / "signature"
        body.write_bytes(text)
        run("pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", body, "-out", signature)
        return text + b"<!-- signature: " + base64.b64encode(signature.read_bytes()) + b" -->\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", nargs="?", help="the version, x.y.z")
    parser.add_argument("--new-key", action="store_true", help="make the key that signs the file")
    parser.add_argument("--key", type=Path, default=Path(os.environ.get("NOX_RELEASE_KEY") or Path.home() / ".noxdc-release" / "update-key.pem"), help="the file with the key")
    parser.add_argument("--notes", type=Path, help="a text file that says what is new, which the program shows")
    parser.add_argument("--folder", type=Path, help="where the packages are (dist/VERSION)")
    parser.add_argument("--testers", action="store_true", help="also when it is a build for testers")
    # (For test/programs/update_trial.py, which has a server and a key of its own.)
    parser.add_argument("--download", help=argparse.SUPPRESS)
    parser.add_argument("--any-key", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.new_key:
        return new_key(args.key)
    if not args.version or not re.fullmatch(r"\d+\.\d+\.\d+", args.version):
        parser.error("the version is missing, as in 0.1.1200")
    folder = args.folder or ROOT / "dist" / args.version
    if not folder.is_dir():
        sys.exit("%s is not there: make the packages first" % folder)
    if not args.key.is_file():
        sys.exit("%s, the key that signs the file, is not there. It is needed for all releases; --new-key makes the first one." % args.key)
    public = re.search(r'PUBLIC_KEY = "([^"]+)"', SOURCE.read_text(encoding="utf-8"))[1]
    if public_half(args.key) != public and not args.any_key:
        sys.exit("%s is not the key that the programs know (PUBLIC_KEY in %s)" % (args.key, SOURCE.relative_to(ROOT)))
    for info in folder.glob("BUILD-INFO*.txt"):
        if "tester" in info.read_text(encoding="utf-8").splitlines()[0] and not args.testers:
            sys.exit("%s says that these are packages for testers" % info.name)

    tag = "NoxDCPlusPlus-" + args.version
    notes = args.notes.read_text(encoding="utf-8").strip() if args.notes else ""
    text = text_of(args.version, folder, notes, args.download or "%s/releases/download/%s/" % (REPOSITORY, tag), "%s/releases/tag/%s" % (REPOSITORY, tag),
                   datetime.date.today().isoformat())
    (folder / "version.xml").write_bytes(sign(text, args.key))
    print("Made %s. Put it into the release %s together with the packages." % (folder / "version.xml", tag))


if __name__ == "__main__":
    main()
