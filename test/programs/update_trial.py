#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""The update of the program on Windows: a copy that was unpacked into a folder finds a newer release on a server on this computer, downloads it, puts
its files in the place of those there were, and starts again. And the releases that it has to refuse: nothing of them may get into its folder.

The server, its certificate and the key that signs the version file are made for the trial; scripts/make-version-file.py makes the file as it does for a
real release.

Run: python update_trial.py --ui build/windows/bin/NoxDCPlusPlus.exe"""
import argparse
import base64
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program  # noqa: E402
from daemon_smoke import Checks  # noqa: E402

TOOL = Path(__file__).resolve().parents[2] / "scripts" / "make-version-file.py"
BOOT = "<Boot>\n\t<!-- of the user -->\n</Boot>\n"


class Copy:
    """A copy of the program in a folder of its own, and a server with one release."""

    def __init__(self, root, label, exe, fonts, version="9.9.9"):
        self.label, self.checks, self.version = label, Checks(), version
        self.root = Path(root) / label
        self.folder, self.release = self.root / "program", self.root / "release"
        self.home, self.profile = self.root / "home", self.root / "profile"
        for folder in (self.folder / "Themes", self.release, self.home):
            folder.mkdir(parents=True)
        self.exe = self.folder / exe.name
        try:
            os.link(exe, self.exe)
        except OSError:
            shutil.copyfile(exe, self.exe)
        (self.folder / "CHANGELOG.md").write_text("old", encoding="utf-8")
        (self.folder / "noxboot.xml").write_text(BOOT, encoding="utf-8")
        (self.folder / "Themes" / "mine.xml").write_text("mine", encoding="utf-8")
        program.profile(str(self.profile), "Updated")
        self.package = self.release / ("NoxDCPlusPlus-%s-x64-Portable.zip" % version)
        with zipfile.ZipFile(self.package, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as archive:
            archive.write(exe, exe.name)
            archive.writestr("CHANGELOG.md", "new")
            archive.writestr("noxboot.xml", "<Boot/>")
            archive.writestr("Themes/new.xml", "new theme")
            archive.writestr("web-resources/a/b.txt", "deep")
        self.files = {"/" + self.package.name: str(self.package)}
        self.server, self.ca = program.https_server(str(self.root), self.files)
        self.url = "https://127.0.0.1:%d/" % self.server.server_address[1]
        self.fonts = fonts

    def check(self, good, name, detail=""):
        self.checks.check(good, "%s: %s" % (self.label, name), detail)

    def sign(self):
        """Makes the version file. Returns the public key."""
        key = self.root / "key" / "key.pem"
        tool = [sys.executable, "-B", str(TOOL), "--key", str(key)]
        if not key.exists():
            subprocess.run([*tool, "--new-key"], check=True, stdout=subprocess.PIPE)
        subprocess.run([*tool, "--any-key", "--folder", str(self.release), "--download", self.url, self.version], check=True, stdout=subprocess.PIPE)
        self.files["/version.xml"] = (self.release / "version.xml").read_bytes()
        der = subprocess.run([program.openssl(), "pkey", "-in", str(key), "-pubout", "-outform", "DER"], check=True, stdout=subprocess.PIPE).stdout
        return base64.b64encode(der[-32:]).decode()

    def tree(self):
        return {path.relative_to(self.folder).as_posix(): path.read_bytes() for path in self.folder.rglob("*") if path.is_file() and path != self.exe}

    def update(self, key, last):
        """Starts the program, which takes the update. Returns what it and the one that it started said, when that said the last line."""
        report = self.root / "report.txt"
        environment = program.environment(str(self.home), SSL_CERT_FILE=self.ca, QT_QPA_PLATFORM="offscreen", **self.fonts)
        process = program.start([str(self.exe), "--config", str(self.profile), "--smoke-update", self.url + "version.xml", "--smoke-update-key", key,
                                 "--smoke-update-report", str(report)], environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        code = program.wait_or_kill(process, 120)
        self.check(code == 0, "the program ends by itself", "exit %s: %s" % (code, process.stderr.read()[-500:]))
        self.errors = process.stderr.read() if code is None else ""
        until = time.time() + 60
        lines = []
        while time.time() < until:
            lines = report.read_text(encoding="utf-8").splitlines() if report.exists() else []
            if lines and lines[-1].startswith(last):
                break
            time.sleep(0.2)
        # (The program that was started again is not a child of this one: it ends when it has said its last line.)
        for _ in range(100):
            try:
                with open(self.exe, "r+b"):
                    break
            except PermissionError:
                time.sleep(0.2)
        return lines

    def close(self):
        self.server.shutdown()
        self.server.server_close()

    # --- what is tried ---

    def taken(self):
        key = self.sign()
        before = self.exe.stat().st_ino
        lines = self.update(key, "previous removed")
        self.check(lines[:3] == ["found 9.9.9", "dialog there", "downloaded"], "it finds the release and downloads it", str(lines))
        self.check(len(lines) == 6 and lines[3].startswith("started 0.") and lines[4:] == ["previous there", "previous removed"],
                   "it starts again, and removes what there was before", str(lines))
        tree = self.tree()
        self.check(tree == {"CHANGELOG.md": b"new", "noxboot.xml": BOOT.encode().replace(b"\n", os.linesep.encode()), "Themes/mine.xml": b"mine", "Themes/new.xml": b"new theme",
                            "web-resources/a/b.txt": b"deep"}, "the new files are there, and what the user has is as it was", str({name: data[:30] for name, data in tree.items()}))
        self.check(self.exe.exists() and self.exe.stat().st_ino != before, "the program itself is the new one")
        self.check(sorted(path.name for path in self.folder.iterdir()) == sorted(["CHANGELOG.md", self.exe.name, "noxboot.xml", "Themes", "web-resources"]),
                   "nothing else is left in its folder", str([path.name for path in self.folder.iterdir()]))

    def refused(self, last, said, change=None, sign=True):
        before, program_file = self.tree(), self.exe.stat().st_ino
        key = self.sign() if sign else "scBzgzsGgcwOP2LBqQtUrs8k1LzbElqMSeX+fB/WJ0A="
        if change:
            change()
        lines = self.update(key, last)
        self.check(bool(lines) and said in lines[-1], "it says so", str(lines))
        self.check(not any(line.startswith("started") for line in lines), "it does not start again", str(lines))
        self.check(self.tree() == before and self.exe.stat().st_ino == program_file, "nothing in its folder is another one", str(sorted(self.tree())))

    def another_byte(self):
        """Somebody changes the version file on the server."""
        self.files["/version.xml"] = self.files["/version.xml"].replace(b"9.9.9</Version>", b"9.9.8</Version>")

    def another_package(self):
        """Somebody puts another package there, of the same size."""
        data = bytearray(self.package.read_bytes())
        data[len(data) // 2] ^= 1
        self.package.write_bytes(data)

    def shorter_package(self):
        self.package.write_bytes(self.package.read_bytes()[:-1000])

    def held(self):
        """A file that can't be replaced, because another program has it: everything goes back to where it was."""
        key = self.sign()
        before, program_file = self.tree(), self.exe.stat().st_ino
        with open(self.folder / "CHANGELOG.md", "rb"):
            lines = self.update(key, "previous removed")
        self.check("downloaded" in lines and any(line.startswith("started 0.") for line in lines), "the version there was starts again", str(lines))
        self.check("previous gone" in lines, "nothing is left of the try", str(lines))
        self.check(self.tree() == before and self.exe.stat().st_ino == program_file, "nothing in its folder is another one", str(sorted(self.tree())))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ui", required=True, type=Path)
    options = parser.parse_args()
    if not program.WINDOWS:
        print("SKIPPED: packages are what updates the program here")
        return 0
    if not program.openssl():
        print("SKIPPED: the program openssl is needed")
        return 0
    root = tempfile.mkdtemp(prefix="nox-update-trial-")
    os.makedirs(os.path.join(root, "fonts"))
    fonts = program.fonts(os.path.join(root, "fonts"))
    what = {
        "taken": lambda copy: copy.taken(),
        "held": lambda copy: copy.held(),
        "changed": lambda copy: copy.refused("error", "signature", copy.another_byte),
        "another key": lambda copy: (copy.sign(), copy.refused("error", "signature", sign=False)),
        "other bytes": lambda copy: copy.refused("refused", "not the package", copy.another_package),
        "short": lambda copy: copy.refused("refused", "", copy.shorter_package),
        "missing": lambda copy: copy.refused("error", "No release", lambda: copy.files.pop("/version.xml")),
        "older": lambda copy: copy.refused("nothing", "nothing new"),
    }
    copies = [Copy(root, label, options.ui.resolve(), fonts, "0.0.1" if label == "older" else "9.9.9") for label in what]
    broken = program.at_the_same_time([(copy.label, lambda copy=copy: what[copy.label](copy)) for copy in copies], 4)
    for copy in copies:
        copy.close()
    for name, problem in broken:
        print("FAIL  the part \"%s\" ends: %s: %s" % (name, type(problem).__name__, problem))
    failed = sum(copy.checks.failed for copy in copies) + len(broken)
    if failed:
        print("work folder kept for a look:", root)
    else:
        shutil.rmtree(root, ignore_errors=True)
    print("FAILED" if failed else "OK", failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
