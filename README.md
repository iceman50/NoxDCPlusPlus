# NoxDC++

NoxDC++ is a client for the Direct Connect (NMDC) and Advanced Direct Connect (ADC) networks, for Windows 10 and 11 and for
Linux. It is based on [DC++](https://dcplusplus.sourceforge.io/) 0.884 by the DC++ Project, and continues the DC++
Experimental fork: it adds new ADC protocol features, a web server, a dark theme and appearance customization, an SQLite
hash database and extensive protocol hardening.

Both systems have the same interface, made with Qt 6 (`ui`): `NoxDCPlusPlus.exe` on Windows and `noxdcpp` on Linux,
which also has `noxdcppd`, a daemon without windows that is used from a browser. The older interface for Windows, made
with DWT, is gone; the program takes over its settings, and Windows 10 is the oldest version it runs on.

It is young software. Expect rough edges, and back up your settings before you try it.

Downloads: [GitHub releases](https://github.com/iceman50/NoxDCPlusPlus/releases)

## Coming from DC++

NoxDC++ keeps its own settings and can run next to DC++:

- An installed copy uses the `NoxDC++` folders in AppData.
- A portable copy keeps its settings beside the executable.

It can copy the settings of DC++: on its first start it offers the ones in the folder it is in, or else the ones DC++
keeps in AppData. `NoxDCPlusPlus.exe /import "<folder>"` takes them from any DC++ folder, such as a portable one, as
does **File > Import DC++ settings** at any time. Settings, favorites, the download queue, your certificate and your
file hashes come along; nothing in the DC++ folder is changed. NoxDC++ keeps the identity DC++ had, so don't use both
on the same hub at the same time.

Several new protocol features are off by default or opt-in. Most of the new limits and switches are under
**Settings > Experimental**, and each option is documented in the help.

## Differences from DC++

### Protocol features

| Feature | What it adds |
|---|---|
| **CCPM** direct private messages | Encrypted client-to-client private chat, with typing and message-seen notices (CPMI), coordinated window closing, configurable automatic reconnects, and an offline outbox for messages to users who are away. |
| **DMSG** | ADC direct messages (PMs routed only to the recipient, without echo). |
| **Hub failover** | ADC hubs can announce failover addresses, and favorite hubs can list their own. The client reconnects through them when the primary hub is unreachable. |
| **MCN1** | Multiple connections per user for downloads and uploads, with fair per-user upload slots and a dedicated connection for small transfers. |
| **HBRI** | Validates IPv4 and IPv6 connectivity through hubs on the other address family (based on AirDC++). |
| **RTF0 rich text** | CommonMark/GitHub-style Markdown chat in hubs and private chats, rendered safely, with a Markdown editor and live preview. Supports magnet attachments and inline images. |
| **BBS0 bulletin boards** | Persistent hub boards with posts, replies and withdrawals, verified by TTH, plus a BBS workspace for browsing, posting and subscribing. |
| **Private Send** (PFT1, off by default) | Direct, consent-based file offers to one recipient over TLS 1.2+, with pause/resume, integrity checks and protected saving outside your shares. |
| **Zstandard** (opt-in) | ZST1/ZS1 compressed transfers with fallback to the legacy compression, and an indexed Zstandard file-list cache (`.xml.zst`). |

### Sharing, hashing and files

- **Per-hub shares:** each favorite hub can use its own share profile.
- **Temporary chat shares:** files dropped into chat are shared only on that hub or private chat, with optional expiry.
- **SQLite hash database** with batching, integrity checks and optimize/compact actions, plus an SQLite share-tree cache that speeds up startup with large shares.
- **Multi-threaded Tiger Tree hashing** with a configurable worker limit.
- **Long Windows paths** (beyond `MAX_PATH`) work for hashing, sharing, downloads and dialogs.
- **AirDC++-compatible file lists:** file and folder timestamps with a sortable Date column, and recursive partial lists.
- **GeoLite2 country lookups** for IPv4 and IPv6 through libmaxminddb, replacing the legacy GeoIP library, with country flags and in-client database updates.

### Interface

- **Web server** (off by default): control the client from a browser or a phone over HTTPS
  with the built-in web interface, or from programs through its web API. The API is modeled on the
  [AirDC++](https://airdcpp.net) Web API, with credit to the AirDC++ Project, but it is not an exact replica.
- **Dark mode and themes:** a light and a dark appearance, or the one the system has. Ships with 31 themes, a theme editor for colors, fonts and text effects, and a theme selector on the main toolbar.
- **Emoticon and icon packs:** `.dcemo` and `.dcico` packages, with 3 emoticon packs and 5 icon packs bundled, including a dark icon set chosen automatically.
- **Chat:** separate colors and fonts for timestamps, nicknames, your own messages and mentions, and smoother updates in busy chats.
- **Windows and tabs:** a redesigned Network Statistics window, a System Log with severity levels, an in-tab hub login prompt, per-favorite tab names, and adjustable user-list icon sizes.
- **Languages:** 46 translations, with right-to-left layouts.

### Security and robustness

- Strict ADC command, state and parameter validation for hub, client-to-client and UDP traffic.
- Bounded protocol queues, plus flood and rate limits for incoming connections and UDP packets.
- Hardened encrypted search (SUDP) and SOCKS5 handling, and validation of hub-supplied endpoints.
- Safer settings files: values too long to load back are trimmed when saving.
- NMDC nicks and text are decoded with each hub's configured encoding only, so a user cannot pose as another
  user by sending the UTF-8 form of their nick. A default encoding for NMDC hubs is under **Settings > Experimental**.
- Several fixes from DC++ 0.884 have been ported.

### Building and dependencies

- Boost has been removed in favor of the C++ standard library.
- The code is C++20. CMake builds everything, and `build.py` runs it: with MinGW-w64 GCC 15.2 for Windows (x64), and with the compiler (GCC 12 or later) and the Qt of the distribution for Linux. [Compile.txt](Compile.txt) lists the versions it is tested with.
- The program for Windows is one file: Qt 6.12.1 and OpenSSL 4.1.1 are linked into it. On Linux it uses those of the distribution (Qt 6.2 or later, OpenSSL 3 or 4).
- Bundled libraries: zlib 1.3.2, SQLite 3.53.4, Zstandard 1.5.7, md4c 0.6.0, libmaxminddb 1.14.1, JSON for Modern C++ 3.12.0 and the gettext 1.0 runtime.
- Tests live under `test/<component>` and use GoogleTest 1.18.0.

## Building

Start `build.cmd` on Windows or `./build.sh` on Linux. Both need Python 3.9 or later and open a menu that shows what a build
needs and whether it is there, gets what is missing, builds the program, starts and tests it, and makes the packages. The
same can be done with commands:

```
python build.py setup
python build.py build
python build.py test
```

- **Windows** 10 or 11 (x64) needs CMake 3.25 or later, Git for Windows and a Perl for Windows such as Strawberry Perl. The
  compiler, Qt and OpenSSL are fetched into a folder of their own and checked by SHA-256. The program is
  `build/windows/bin/NoxDCPlusPlus.exe`.
- **Linux:** on Debian, Fedora and Arch Linux, `setup` installs what is needed. The programs are `noxdcpp` and `noxdcppd` in
  `~/nox-build/bin`.

[Compile.txt](Compile.txt) has the details.

| Folder | What it has |
|---|---|
| `dcpp` | The core: hubs, transfers, sharing, settings, the web server |
| `ui` | The interface in Qt; `ui/win` and `ui/linux` have what is different on each system |
| `daemon` | `noxdcppd`, the program without windows for Linux |
| `help`, `res`, `Themes`, `Emoticons`, `IconPacks`, `web-resources` | What the programs show |
| `installer` | The installer for Windows, and in `installer/linux` the packages for Linux |
| `sdk` | The SDK for plugins |
| `test` | The tests of the core, the interface and the bundled libraries |

## Changelog

[CHANGELOG.md](CHANGELOG.md) has the major features of NoxDC++.

## License

NoxDC++ is licensed under the GNU General Public License v3 or later, with an exception permitting linking
with OpenSSL. [License.txt](License.txt) has its text, and the licenses of the bundled third-party components.

DC++ is copyright © 2001-2025 Jacek Sieka. The modifications made in DC++ Experimental and NoxDC++ are copyright © 2026
iceman50.

## AI assistance

Parts of this project's code were written, reviewed and tested with the help of Claude, an AI model by Anthropic.

The project also uses ChatGPT Codex 5.5 by OpenAI for debugging, code checking, modifying scripts and porting code.
