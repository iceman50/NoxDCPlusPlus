# NoxDC++ changelog

NoxDC++ is a modified version of DC++ 0.884 by Jacek Sieka and the DC++ Project. It continues DC++ Experimental, which was
changed from June to December 2026. This file lists the major features; the history of the source has every single change.

[Win32] and [Linux] mark what only one of the systems has. Everything else is for both.

## Next release

- An emoji button beside the message box of hubs and private chats, with a search by name, groups and the ones used last.
- A plugin browser: plugins are found, installed and updated from a signed list, or from lists of others that you add. Nothing is installed before you have seen what it asks for.

## 0.1 (01-01-2027)

### Interface

- One interface for Windows and Linux, made with Qt 6. It goes on with the settings, favorites, queue, shares and hashes of the version before.
- Light and dark appearance, or the one the system has, with 31 themes, a theme editor and a theme selector in the toolbar.
- Packages of icons (`.dcico`) and emoticons (`.dcemo`); 5 and 3 of them are included.
- The Experimental window, which has all options that NoxDC++ adds.
- A new Network Statistics window, a System Log with levels and areas, and the Users window with what each user's client supports.
- Tabs with names and widths of your choice, and icons from 16 to 48 pixels in the lists of users.
- A password lock for the program.
- 46 languages, laid out from right to left where the language is.
- Help in the program, with F1 and What's This? for every control.
- The settings of DC++ can be imported at the first start, or at any time.
- New versions are found once a day. On Windows NoxDC++ can install them itself, and on Linux it downloads the package. Nothing is installed without your consent.
- [Win32] Taskbar previews, the menu of Explorer, and a check of Windows Firewall that can allow NoxDC++ in it.
- [Linux] Notifications, tray, links and autostart of the desktop, on X11 and Wayland.

### Chat

- Rich text (RTF0): Markdown with tables, links and pictures, an editor and a live preview.
- Emoji in color and in the size you choose, and animated GIF pictures that move while they are in view.
- Files dropped into a chat are shared with that hub or user only, for as long as you choose.
- Pictures that others link to can be downloaded and shown in the chat with one click.
- Direct encrypted private messages (CCPM) on ADC and NMDC hubs, with typing and seen notices, automatic reconnects and an outbox for users who are offline.
- Private messages that reach only their recipient (DMSG).
- Bulletin boards (BBS0): posts and replies that stay on the hub, with a window to read, write and subscribe.
- Chat reports such as `/stats`, `/meminfo` and `/shareinfo`, with layouts of your own.
- Colors and fonts of their own for times, nicks, your messages and mentions, and zoom with Ctrl and the mouse wheel.

### Transfers and search

- Private Send: files offered directly to one user over TLS, with consent, pause and resume. It is off by default.
- Several connections to one user (MCN1), with slots shared fairly between users.
- Zstandard compression of transfers and file lists. It is off by default.
- NMDC: encrypted transfers, NAT traversal for two passive users, and the position in the upload queue.
- Downloads can skip sources that look like the same user.
- Searches from a hub stay in that hub.

### Sharing and hashing

- Shares of their own for favorite hubs and groups of them.
- An SQLite database for hashes, and a cache of the share, so that large shares start in seconds.
- Several files are hashed at the same time, and uploads, searches and hashing go on while the share is refreshed.
- Paths longer than 260 characters on Windows, and folders on the network.
- File lists with dates, as AirDC++ has them. Very large lists can be opened from an index on disk.
- Ignored users get nothing from the share.

### Hubs and connections

- Failover: other addresses of a hub are tried when it cannot be reached (ADC and NMDC).
- IPv4 and IPv6 are checked through the hub (HBRI, based on AirDC++).
- Countries and flags for IPv4 and IPv6 addresses, from GeoLite2, which is kept up to date.
- TLS 1.3 connections prefer a post-quantum key exchange, which can be required for private chats and Private Send.
- A secure hub whose certificate has expired is accepted when its keyprint is in its address.
- An encoding for each NMDC hub, and a default one.

### Web server

- Use NoxDC++ from a browser or a phone over HTTPS: hubs, private messages, search, the queue, files and settings. It is off by default.
- Accounts with permissions, and a web API for other programs. The API is modeled on the AirDC++ Web API, with credit to the [AirDC++ Project](https://airdcpp.net).
- [Linux] `noxdcppd`, a daemon without windows that is used from the browser.

### Plugins

- DCAPI2, a new plugin interface that replaces the one of DC++. Plugins add commands, menu items, log tabs and settings.
- Packages (`.dcext2`) say what a plugin asks for before anything of it runs, and its hash is checked at each start.
- An SDK in C and C++ with an example.

### Security

- What hubs and users send is checked strictly and has limits, so that they cannot fill the memory, stop the program or make it connect to others without end.
- A hub can no longer add downloads to the queue with a redirect, or lead the program to addresses of the local network.
- Settings, favorites, users and the queue are saved in one step, and damaged files are kept instead of being written over.
- Libraries, settings of OpenSSL and translations are never taken from folders that others could write to.
- A crash log with the functions that were running, on both systems.

### Building and packages

- `build.py` checks what a build needs, gets it, builds, tests and makes the packages on both systems.
- [Win32] An installer and a portable package for Windows 10 and 11, with Qt and OpenSSL 4 inside the program.
- [Linux] Packages for Debian, Fedora and Arch Linux.
