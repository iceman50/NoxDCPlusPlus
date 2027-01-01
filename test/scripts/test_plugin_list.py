#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""The tool that makes lists of plugins (sdk/dcapi2/tools/make-plugin-list.py): what its lists say, what it refuses, and that it and the program have the
same key and the same address. The program reads such lists in test/dcpp/testplugincatalog.cpp and in the self-test (test/programs/ui_smoke.py)."""
import hashlib
import importlib.util
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zipfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / "sdk" / "dcapi2" / "tools" / "make-plugin-list.py"
MANIFEST = """<?xml version="1.0" encoding="utf-8"?>
<dcext2>
	<ApiVersion>2.0</ApiVersion>
	<UUID>{%s}</UUID>
	<Name>%s</Name>
	<Version>1.2.3</Version>
	<Author>A &amp; B</Author>
	<Description>Does this, and &lt;that&gt;.</Description>
	<Capabilities>
		<Capability>chat.read</Capability>
	</Capabilities>
	<Plugin Platform="pe-x64">bin/pe-x64/x.dll</Plugin>
	<Plugin Platform="elf-x64">bin/elf-x64/x.so</Plugin>
</dcext2>
"""
ONE, TWO = "3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0c01", "3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0c02"


def tool():
    spec = importlib.util.spec_from_file_location("make_plugin_list", TOOL)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class PluginList(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.folder = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def package(self, name, uuid, title, manifest=MANIFEST):
        path = self.folder / name
        with zipfile.ZipFile(path, "w") as out:
            out.writestr("info.xml", manifest % (uuid, title))
        return path

    def run_tool(self, *words, **environment):
        return subprocess.run([sys.executable, "-B", str(TOOL), *map(str, words)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                              env={**os.environ, **environment})

    def test_the_program_has_the_same_key_and_address(self):
        source = (ROOT / "dcpp" / "plugins" / "PluginCatalog.cpp").read_text(encoding="utf-8")
        made = tool()
        self.assertEqual(re.search(r'PUBLIC_KEY = "([^"]+)"', source).group(1), made.PUBLIC_KEY)
        self.assertEqual(re.search(r'ADDRESS = "([^"]+)"', source).group(1), made.REPOSITORY + "/releases/latest/download/plugins.xml")
        # (Who has the key of the updates can't sign plugins, and the other way around.)
        self.assertNotIn(made.PUBLIC_KEY, (ROOT / "dcpp" / "core" / "update" / "UpdateInfo.cpp").read_text(encoding="utf-8"))

    def test_a_list(self):
        packages = [self.package("b.dcext2", ONE, "Zebra"), self.package("a.dcext2", TWO, "ant & co".replace("&", "&amp;"))]
        done = self.run_tool("--name", "Mine & yours", "--download", "https://example.org/files", self.folder)
        self.assertEqual(done.returncode, 0, done.stdout)
        text = (self.folder / "plugins.xml").read_text(encoding="utf-8")
        self.assertNotIn("signature", text)
        root = ET.fromstring(text)
        self.assertEqual((root.tag, root.get("Format"), root.findtext("Name")), ("PluginList", "1", "Mine & yours"))
        self.assertEqual([each.findtext("Name") for each in root.findall("Plugin")], ["ant & co", "Zebra"])
        zebra = root.findall("Plugin")[1]
        self.assertEqual([zebra.findtext(tag) for tag in ("UUID", "Version", "ApiVersion", "Author", "Description")], ["{%s}" % ONE, "1.2.3", "2.0", "A & B", "Does this, and <that>."])
        self.assertEqual([node.text for node in zebra.findall("Capabilities/Capability")], ["chat.read"])
        self.assertEqual([node.text for node in zebra.findall("Platforms/Platform")], ["elf-x64", "pe-x64"])
        data = packages[0].read_bytes()
        found = zebra.find("Package")
        self.assertEqual((found.text, found.get("Size"), found.get("SHA256")), ("https://example.org/files/b.dcext2", str(len(data)), hashlib.sha256(data).hexdigest()))

    def test_what_is_refused(self):
        good = self.package("good.dcext2", ONE, "One")
        where = ("--name", "X", "--download", "https://example.org/")
        for words, said in (((*where, self.folder / "nothing.dcext2"), "is not there"), (("--name", "X", "--download", "http://example.org/", good), "--download"),
                            (("--download", "https://example.org/", good), "--name"), ((*where, good, self.package("twin.dcext2", ONE, "Two")), "the same plugin"),
                            ((*where, self.package("bad name.dcext2", TWO, "Two")), "the name of a package"),
                            ((*where, self.package("bad.dcext2", TWO, "Two", MANIFEST.replace("chat.read", "chat.everything"))), "chat.everything")):
            done = self.run_tool(*words)
            self.assertNotEqual(done.returncode, 0, words)
            self.assertIn(said, done.stdout)
        (self.folder / "text.dcext2").write_text("no package", encoding="utf-8")
        self.assertIn("is no plugin package", self.run_tool(*where, self.folder / "text.dcext2").stdout)
        self.assertFalse((self.folder / "plugins.xml").exists())

    def test_the_official_one_needs_the_key(self):
        good = self.package("good.dcext2", ONE, "One")
        done = self.run_tool("--official", "v9", good, DCAPI2_PLUGINS_KEY=str(self.folder / "none.pem"))
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("is not there", done.stdout)
        self.assertIn("--key is needed", self.run_tool("--official", "v9", good, DCAPI2_PLUGINS_KEY="").stdout)
        try:
            tool().openssl()
        except SystemExit:
            self.skipTest("the program openssl is needed")
        key = self.folder / "key.pem"
        self.assertEqual(self.run_tool("--new-key", "--key", key).returncode, 0)
        self.assertNotEqual(self.run_tool("--new-key", "--key", key).returncode, 0, "a key must not be replaced")
        self.assertIn("is not the key that the programs know", self.run_tool("--official", "v9", "--key", key, good).stdout)
        done = self.run_tool("--official", "v9", "--key", key, "--any-key", good)
        self.assertEqual(done.returncode, 0, done.stdout)
        text = (self.folder / "plugins.xml").read_text(encoding="utf-8")
        self.assertRegex(text, r"</PluginList>\n<!-- signature: [A-Za-z0-9+/]{86}== -->\n$")
        self.assertIn("https://github.com/iceman50/Plugin-DCAPI2/releases/download/v9/good.dcext2<", text)


if __name__ == "__main__":
    unittest.main()
