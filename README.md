# NoxDC++

A file sharing and chat client for the Direct Connect networks (NMDC and ADC), for Windows and Linux. It is based on
[DC++](https://dcplusplus.sourceforge.io/) 0.884, looks and works the same on both systems, and adds encrypted private
chats, rich text, several connections to one user, a web interface and a plugin API.

**[Download](#download)** · [Features](#features) · [Coming from DC++](#coming-from-dc) · [Plugins](#plugins) · [Building](#building) · [Changelog](CHANGELOG.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset=".github/screenshots/main-window-dark.png">
  <img alt="The main window of NoxDC++, with a hub whose chat has a table and formatted text, and its users beside it" src=".github/screenshots/main-window-light.png">
</picture>

## Download

All packages are on the page of the **[latest release](https://github.com/iceman50/NoxDCPlusPlus/releases/latest)**. They are
for 64-bit (x64) systems.

| System | Package | How to install it |
|---|---|---|
| Windows 10 and 11 | `…-x64-Setup.exe` | Run it. |
| Windows 10 and 11 | `…-x64-Portable.zip` | Unpack all of it into a new folder and start `NoxDCPlusPlus.exe`. It keeps its settings in that folder. |
| Debian 13 and later, and relatives with Qt 6.8.2 or later | `…_amd64.deb` | `sudo apt install ./noxdcpp_*_amd64.deb` |
| Fedora 44 and later | `….x86_64.rpm` | `sudo dnf install ./noxdcpp-*.x86_64.rpm` |
| Arch Linux | `…-x86_64.pkg.tar.zst` | `sudo pacman -U ./noxdcpp-*-x86_64.pkg.tar.zst` |

On Linux, start it from the menu of the desktop or with `noxdcpp`. The packages also have `noxdcppd`, a daemon without windows
that you use from a browser.

The programs for Windows are not signed, so Windows may warn about them when you start them for the first time. `SHA256SUMS` on
the page of the release has the checksums of all packages.

NoxDC++ looks for a new version once a day, and always asks before it installs one. **Help > Check for updates** does it at any
time.

NoxDC++ is young software. Expect rough edges, and back up your settings before you try it. Found a fault?
[Tell us about it](https://github.com/iceman50/NoxDCPlusPlus/issues).

## Features

### Chat

- **Encrypted private chats** that go directly from one client to the other (CCPM), with typing and seen notices, automatic
  reconnects, and an outbox for users who are offline.
- **Rich text** (RTF0): Markdown with tables, links and pictures, an editor with a live preview, and emoji in color.
- **Files in the chat:** drop a file into a hub or a private chat to share it only there, for as long as you choose. Pictures that
  others link to can be shown with one click.
- **Bulletin boards** (BBS0): posts and replies that stay on the hub.

### Transfers and search

- **Several connections to one user** (MCN1), with upload slots that are shared fairly.
- **Private Send:** offer files directly to one person over TLS, with consent, pause and resume. It is off by default.
- **Zstandard compression** of transfers and file lists. It is off by default.
- **More on NMDC hubs, too:** encrypted transfers, connections between two passive users, and your position in an upload queue.

### Sharing

- **A share for each hub:** favorite hubs and groups of them can have shares of their own.
- **Fast with large shares:** hashes are in an SQLite database, several files are hashed at the same time, and a cache lets the
  program start in seconds.
- **Long paths** on Windows (more than 260 characters), and folders on the network.

### Hubs and connections

- **Failover:** when a hub can't be reached, its other addresses are tried.
- **IPv4 and IPv6** are both checked through the hub (HBRI), and users have the flag of their country (GeoLite2).
- **TLS 1.3 with a post-quantum key exchange** where both sides have it. You can require it for private chats and Private Send.

### Interface

- **Light and dark**, or as the system has it, with 31 themes, an editor for your own, and packs of icons and emoticons.
- **In your language:** 46 translations, with layouts from right to left.
- **Help for every control** with F1, and the options that NoxDC++ adds together in one place, the Experimental window.
- **From a browser or a phone:** a web interface over HTTPS and a web API for other programs. It is off by default. The API is
  modeled on the one of [AirDC++](https://airdcpp.net), with credit to the AirDC++ Project; it is not an exact copy.

### Security

- What hubs and other users send is checked strictly and has limits, so that they can't fill the memory or misuse your client.
- A hub can't add downloads to your queue, or lead the program to addresses in your local network.
- Settings, favorites and the queue are saved in one step, and damaged files are kept instead of being written over.

[CHANGELOG.md](CHANGELOG.md) has the full list.

## Coming from DC++

NoxDC++ has its own settings and can be installed next to DC++. On its first start it offers to copy yours: settings, favorites,
the download queue, your certificate and the hashes of your files. Nothing in the folder of DC++ is changed.

**File > Import DC++ settings** does the same at any time, and `NoxDCPlusPlus.exe /import "<folder>"` takes them from a folder you
name, such as the one of a portable copy.

The copy has the same identity that DC++ had, so don't use both on the same hub at the same time.

Plugins of DC++ (`.dcext`) do not work in NoxDC++, which has a plugin API of its own.

## Plugins

Plugins for NoxDC++ use its own API, **DCAPI2**. Eleven of them are ready to install on Windows and Linux:

**[Download the plugins](https://github.com/iceman50/Plugin-DCAPI2/releases/latest)** ·
[what each one does](https://github.com/iceman50/Plugin-DCAPI2/blob/main/examples/README.md)

They include Buddy Alert, Chat Filter, Chat Highlighter, Download Butler, Hub Sentinel, Now Playing, Release Watcher and Stats
Logger. Download a `.dcext2` file and add it with **File > Plugins > Add**. NoxDC++ shows what a plugin asks for before anything of
it runs. A plugin has the same rights as you on your computer, so install only those you trust.

To write your own, start with the [SDK](https://github.com/iceman50/Plugin-DCAPI2), which has the API for C and C++, the guide, and
the source of all eleven.

## Building

Start `build.cmd` on Windows or `./build.sh` on Linux. Both need Python 3.9 or later, and open a menu that shows what a build needs,
gets what is missing, builds and tests the program, and makes the packages. The same with commands:

```
python build.py setup
python build.py build
python build.py test
```

- **Windows** 10 or 11 (x64) needs CMake 3.25 or later, Git for Windows, and a Perl for Windows such as Strawberry Perl. The
  compiler (GCC 15.2), Qt and OpenSSL are fetched and checked by their SHA-256. The program is
  `build/windows/bin/NoxDCPlusPlus.exe`, one file with Qt and OpenSSL in it.
- **Linux** needs GCC 12 or Clang 16, and Qt 6.2, or later ones. `setup` installs what is needed on Debian, Fedora and Arch Linux.
  The programs are `noxdcpp` and `noxdcppd` in `~/nox-build/bin`.

The code is C++20. [Compile.txt](Compile.txt) has the details and the versions it is tested with.

| Folder | What is in it |
|---|---|
| `dcpp` | The core: hubs, transfers, sharing, settings, the web server |
| `ui` | The interface, made with Qt 6; `ui/win` and `ui/linux` have what is different on each system |
| `daemon` | `noxdcppd`, the program without windows for Linux |
| `help`, `res`, `Themes`, `Emoticons`, `IconPacks`, `web-resources` | What the programs show |
| `installer` | The setup program for Windows, and in `installer/linux` the packages for Linux |
| `sdk` | The source of the SDK for plugins |
| `test` | The tests of the core, the interface and the bundled libraries |

## License

NoxDC++ is free software under the GNU General Public License, version 3 or later, with an exception that permits linking with
OpenSSL. [License.txt](License.txt) has its text, and the licenses of the bundled libraries.

DC++ is copyright © 2001-2025 Jacek Sieka. The modifications made in DC++ Experimental and NoxDC++ are copyright © 2026 iceman50.

## AI assistance

Parts of this project's code were written, reviewed and tested with the help of Claude, an AI model by Anthropic.

The project also uses ChatGPT Codex 5.5 by OpenAI for debugging, code checking, modifying scripts and porting code.
