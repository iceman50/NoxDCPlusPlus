# Copyright (C) 2026 iceman50
"""Packs what build.py has built as the portable ZIP of NoxDC++ for Windows x64: dist/VERSION/NoxDCPlusPlus-VERSION-x64-Portable.zip.

    python scripts/package-release.py [--allow-dirty] [--database GeoLite2-Country.mmdb]

With --database the country database is in it (local-tools/validate-mmdb.exe looks whether it is whole; it must not be older than 30 days).
The program downloads it by itself otherwise."""
from datetime import datetime, timezone
import argparse
from pathlib import Path
import hashlib
import re
import struct
import subprocess
import zipfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('--build', type=Path, default=root / 'build/windows', help='the folder it was built in')
parser.add_argument('--database', type=Path, help='the country database to put into the package')
parser.add_argument('--allow-dirty', action='store_true', help='Build a local review artifact, not a publishable release')
args = parser.parse_args()
binary = args.build.resolve() / 'bin'
metadata = (args.build / 'generated/nox_version_app/version-build.inc').read_text()
version = re.search(r'#define DCPP_VERSION "([^"]+)"', metadata).group(1)
build = version.rsplit('.', 1)[1]
# A review build is a tester build.
tester = args.allow_dirty
# The build counter advances with every build, so it alone doesn't make the tree dirty.
dirty = bool(subprocess.check_output(['git', 'status', '--porcelain', '--', '.', ':!build-number.txt'], cwd=root).strip())
assert not dirty or args.allow_dirty, 'Commit source changes before release packaging, or use --allow-dirty for local review'
output = root / 'dist' / version
output.mkdir(parents=True, exist_ok=True)
revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip()

def layout(path):
    """What a program file and the one with its debug information have in common: where the program starts, and the places and sizes of its
    code and data in memory. (objcopy, which makes both of them, writes the times and the size of the whole anew.)"""
    with path.open('rb') as file:
        start = file.read(0x2000)
    pe = struct.unpack_from('<I', start, 0x3c)[0]
    assert start[pe:pe + 4] == b'PE\0\0', path
    count, first = struct.unpack_from('<H', start, pe + 6)[0], pe + 24 + struct.unpack_from('<H', start, pe + 20)[0]
    sections = [struct.unpack_from('<8sII', start, first + 40 * index) for index in range(count)]
    return start[pe + 40:pe + 44], [section for section in sections if not section[0].startswith((b'/', b'.debug'))]


assert layout(binary / 'NoxDCPlusPlus.exe') == layout(binary / 'NoxDCPlusPlus.pdb'), 'The debug information is not that of the program: build again'
files = {name: binary / name for name in ('NoxDCPlusPlus.exe', 'NoxDCPlusPlus.pdb')}
for path in sorted((binary / 'locale').rglob('*')):
    if path.is_file(): files[path.relative_to(binary).as_posix()] = path
assert any(name.startswith('locale/') for name in files), 'The translations are missing: build again'
for name in ('CHANGELOG.md', 'License.txt'):
    files[name] = root / name
for directory in ('Themes', 'Emoticons', 'IconPacks', 'web-resources'):
    for path in sorted((root / directory).rglob('*')):
        if path.is_file(): files[path.relative_to(root).as_posix()] = path
database = args.database.resolve() if args.database else None
extra = {}
if database:
    validation = subprocess.check_output([str(root / 'local-tools/validate-mmdb.exe'), str(database)], text=True)
    epoch = int(re.search(r'build_epoch=(\d+)', validation).group(1))
    date = datetime.fromtimestamp(epoch, timezone.utc)
    assert 0 <= (datetime.now(timezone.utc) - date).days <= 30, 'Database snapshot is stale'
    files['GeoLite2-Country.mmdb'] = database
    with database.open('rb') as source:
        database_hash = hashlib.file_digest(source, 'sha256').hexdigest()
    extra['GeoLite2-NOTICE.txt'] = f'''GeoLite2 Country database
Build: {date.isoformat()}
SHA256: {database_hash}
The database is an unmodified MaxMind GeoLite2-Country snapshot.

This product includes GeoLite2 data created by MaxMind, available from
https://www.maxmind.com.

Use of the database is subject to the GeoLite End User License Agreement:
https://www.maxmind.com/en/geolite/eula
That agreement incorporates Creative Commons Attribution-ShareAlike 4.0:
https://creativecommons.org/licenses/by-sa/4.0/
The same applicable terms govern recipients of this database. Preserve this
notice and attribution when redistributing it.

Use current data. Replace and destroy superseded data within 30 days after a
new database is released, as required by the GeoLite agreement. Do not use it
to identify a household, individual, or street address. Data is supplied as-is.

Configure database updates in the application using your own MaxMind account.
This package contains no MaxMind account ID or license key.
'''
countries = (f'''The package includes a GeoLite2 Country snapshot dated {date.date()}; country lookups
are enabled by default. See GeoLite2-NOTICE.txt for attribution and update terms.
''' if database else '''The country database for the flags and names of countries is downloaded when the
program runs.
''')
readme = f'''NoxDC++ {version} - Windows x64 portable {'tester build' if tester else 'release'}
Source commit: {revision}{" (uncommitted local review build)" if dirty else ""}
Release: https://github.com/iceman50/NoxDCPlusPlus/releases/tag/NoxDCPlusPlus-{version}

It needs Windows 10 or later.

Extract the complete ZIP into a new writable folder and run NoxDCPlusPlus.exe.
Close other NoxDC++ instances first. Settings and runtime data stay in
the same folder as NoxDCPlusPlus.exe. No personal configuration, queues, or credentials are
bundled. Keep NoxDCPlusPlus.pdb beside the executable for crash diagnostics.

{countries}
{f'This is {version}, a tester build. ' if tester else ''}Private Send remains experimental
and disabled by default. CHANGELOG.md has the features of NoxDC++.
''' + r'''
The portable package stores data beside NoxDCPlusPlus.exe. The installer keeps
settings in %APPDATA%\NoxDC++ and runtime data in %LOCALAPPDATA%\NoxDC++.
To replace the program of an earlier version, take NoxDCPlusPlus.exe and
NoxDCPlusPlus.pdb, and keep your noxboot.xml and the other files. An explicit
ConfigPath in noxboot.xml is honored.
To bring settings over from DC++, accept the offer NoxDC++ makes at its first start,
or start it with /import "<folder of DC++>".
'''
extra['README.txt'] = readme
extra['noxboot.xml'] = (root / 'noxboot.xml').read_text(encoding='utf-8')
boot = ET.fromstring(extra['noxboot.xml'])
assert boot.findtext('LocalMode', '1') == '1', 'Portable builds must use upstream local mode'
assert boot.findtext('ConfigPath', '.').replace(chr(92), '/').rstrip('/') == '.', 'Portable builds must default to the executable directory'

destination = output / f'NoxDCPlusPlus-{version}-x64-Portable.zip'
temporary = destination.with_suffix('.partial.zip')
assert not destination.exists() and not temporary.exists(), f'{destination} is there already'
with zipfile.ZipFile(temporary, 'x', compression=zipfile.ZIP_DEFLATED) as archive:
    for name, path in files.items(): archive.write(path, name)
    for name, text in extra.items(): archive.writestr(name, text)
with zipfile.ZipFile(temporary) as archive:
    assert archive.testzip() is None
    assert set(archive.namelist()) == set(files) | set(extra)
    assert not any(name.lower().startswith('profile/') for name in archive.namelist())
    assert not any(name.lower() in {'dcplusplus.xml', 'noxdcplusplus.xml', 'favorites.xml', 'queue.xml', 'hashstore.sqlite3', 'plugins.xml', 'plugins2.xml'} for name in archive.namelist())
    for name, path in files.items():
        with archive.open(name) as packed, path.open('rb') as source:
            assert hashlib.file_digest(packed, 'sha256').digest() == hashlib.file_digest(source, 'sha256').digest(), name
temporary.rename(destination)
(output / 'BUILD-INFO.txt').write_text(readme + (f'\nDatabase validation:\n{validation}' if database else ''), encoding='utf-8')
print(destination)
print(f'Build {build}, source {revision}, {destination.stat().st_size / 1024 / 1024:.1f} MiB')

