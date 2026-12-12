# Copyright (C) 2026 iceman50
"""Keep the old product name out of the text of NoxDC++.

"DC++" may only appear where it means DC++ itself: the credit, its history, other clients and the import of its
settings. Each such place is counted below, so a new one fails this test until it is renamed to NoxDC++ or, when it
really means DC++, the number is raised. Comments in source files are history and are not looked at."""
from pathlib import Path
import re
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[2]
NAME = re.compile(r"(?<![A-Za-z0-9_])DC\+\+")

# Code of others, translations (their English strings come from the files checked here), history and tests.
SKIP_FOLDERS = ("boost/", "bzip2/", "dcpp/web/third_party/", "docs/", "dwarf/", "geoip/", "intl/", "maxminddb/",
                "md4c/", "mingw/", "miniupnpc/", "msvc/", "natpmp/", "openssl/", "patches/", "po4a/", "schemas/",
                "sqlite/", "test/", "zlib/", "zstd/")
SKIP_FILES = re.compile(r"(^|/)(changelog[^/]*|ThirdPartyLicenses\.txt)$|\.(po|pot)$")
BINARY = (".a", ".bmp", ".dcemo", ".dcico", ".dll", ".exe", ".gif", ".gz", ".ico", ".jpg", ".mmdb", ".o", ".png",
          ".zip")
C_SOURCE = (".c", ".cpp", ".cs", ".h", ".hpp", ".rc")
C_TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|R"([^()\\ ]{0,16})\(.*?\)\1"|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)+\'', re.S)
COMMENT_LINE = re.compile(r"\s*(#|;|//|\*|<!--)")

ALLOWED = {
    # The credit and the licenses.
    "COPYING.TXT": 1,
    "License.txt": 1,
    "README.md": 15,
    "dwt/License.txt": 1,
    "dwt/readme.txt": 1,
    "win32/dialog/AboutDlg.cpp": 1,
    # Importing the settings of DC++.
    "dcpp/user/UserMatchManager.cpp": 1,
    "dcpp/util/Util.cpp": 1,
    "help/faq_install.html": 11,
    "help/faq_settings_files.html": 1,
    "help/window_main.html": 4,
    "scripts/package-release.py": 2,
    "win32/MainWindow.cpp": 7,
    "win32/main.cpp": 9,
    # Other clients, the history of DC++ and its own pages.
    "help/faq_plusplus_tag.html": 5,
    "help/faq_slowdownload.html": 1,
    "help/faq_units.html": 1,
    "help/get_started.html": 2,
    "help/index.html": 1,
    "help/settings_downloads.html": 1,
    "help/settings_experimental.html": 3,
    "help/settings_expert.html": 1,
    "help/settings_plugins.html": 1,
    "help/window_hub.html": 1,
    "help/window_system_log.html": 1,
    "scripts/committed_released.py": 2,
    "win32/frames/users/UsersFrame.cpp": 1,
    "win32/settings/ExpertsPage.cpp": 1,
}


def mentions(path, name):
    data = path.read_bytes()
    text = data.decode("utf-16") if data[:2] == b"\xff\xfe" else data.decode("utf-8", "replace")
    if not NAME.search(text):
        return []
    if name.endswith(C_SOURCE):
        return [token.group(0) for token in C_TOKEN.finditer(text)
                if not token.group(0).startswith(("//", "/*", "'")) for _ in NAME.finditer(token.group(0))]
    return [line.strip() for line in text.split("\n") if not COMMENT_LINE.match(line) for _ in NAME.finditer(line)]


class ProductNameTest(unittest.TestCase):
    def test_old_name_only_where_it_means_dcpp(self):
        listed = subprocess.check_output(["git", "ls-files", "--cached", "--others", "--exclude-standard"],
                                         cwd=ROOT, text=True, encoding="utf-8").splitlines()
        found = {}
        for name in listed:
            if name.startswith(SKIP_FOLDERS) or SKIP_FILES.search(name) or name.endswith(BINARY):
                continue
            path = ROOT / name
            if path.is_file():
                lines = mentions(path, name)
                if lines:
                    found[name] = lines

        problems = []
        for name in sorted(set(found) | set(ALLOWED)):
            lines = found.get(name, [])
            if len(lines) != ALLOWED.get(name, 0):
                problems.append("%s: %d mentions of DC++, %d allowed\n    %s" % (
                    name, len(lines), ALLOWED.get(name, 0), "\n    ".join(line[:150] for line in lines)))
        self.assertFalse(problems, "\n" + "\n".join(problems))


if __name__ == "__main__":
    unittest.main()
