#!/usr/bin/env python3
# Copyright (C) 2026 iceman50
"""What the tests of the programs do in another way on Windows than on Linux: starting a program, asking it to end, making it
crash; and what several of them need: the parts of a test that run at the same time, and a hub of ADCH++."""
import concurrent.futures
import contextlib
import hashlib
import http.server
import io
import os
import re
import shutil
import signal
import socket
import ssl
import struct
import subprocess
import sys
import threading
import time

WINDOWS = os.name == "nt"

if WINDOWS:
    import ctypes
    import winreg
    from ctypes import wintypes

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    WindowVisitor = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = [WindowVisitor, wintypes.LPARAM]
    user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    kernel32.CreateRemoteThread.argtypes = [wintypes.HANDLE, wintypes.LPVOID, ctypes.c_size_t, wintypes.LPVOID, wintypes.LPVOID, wintypes.DWORD, wintypes.LPVOID]
    kernel32.CreateRemoteThread.restype = wintypes.HANDLE
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel32.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
    kernel32.CreateFileW.restype = wintypes.HANDLE
    kernel32.K32EnumProcessModules.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.HMODULE), wintypes.DWORD, ctypes.POINTER(wintypes.DWORD)]
    kernel32.K32GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD]
    user32.CreateDesktopW.argtypes = [wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.LPVOID, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID]
    user32.CreateDesktopW.restype = wintypes.HANDLE
    user32.CloseDesktop.argtypes = [wintypes.HANDLE]
    user32.CreateWindowStationW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID]
    user32.CreateWindowStationW.restype = wintypes.HANDLE
    user32.CloseWindowStation.argtypes = [wintypes.HANDLE]
    user32.GetProcessWindowStation.restype = wintypes.HANDLE
    user32.SetProcessWindowStation.argtypes = [wintypes.HANDLE]
    user32.GetUserObjectInformationW.argtypes = [wintypes.HANDLE, ctypes.c_int, wintypes.LPVOID, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD)]
    kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    kernel32.GetStdHandle.restype = wintypes.HANDLE
    kernel32.SetHandleInformation.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.DWORD]

    class _StartupInfo(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("lpReserved", wintypes.LPWSTR), ("lpDesktop", wintypes.LPWSTR), ("lpTitle", wintypes.LPWSTR)] + \
            [(name, wintypes.DWORD) for name in ("dwX", "dwY", "dwXSize", "dwYSize", "dwXCountChars", "dwYCountChars", "dwFillAttribute", "dwFlags")] + \
            [("wShowWindow", wintypes.WORD), ("cbReserved2", wintypes.WORD), ("lpReserved2", wintypes.LPVOID)] + \
            [(name, wintypes.HANDLE) for name in ("hStdInput", "hStdOutput", "hStdError")]

    class _ProcessInformation(ctypes.Structure):
        _fields_ = [("hProcess", wintypes.HANDLE), ("hThread", wintypes.HANDLE), ("dwProcessId", wintypes.DWORD), ("dwThreadId", wintypes.DWORD)]

    kernel32.CreateProcessW.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, wintypes.LPVOID, wintypes.LPVOID, wintypes.BOOL, wintypes.DWORD, wintypes.LPVOID,
                                        wintypes.LPCWSTR, ctypes.POINTER(_StartupInfo), ctypes.POINTER(_ProcessInformation)]
    # A program that crashes on purpose does not bother the user of the computer (the programs started here inherit this).
    kernel32.SetErrorMode(0x0001 | 0x0002 | 0x8000)
    # The output of the tests can be read by another program, which gets it in UTF-8 like everywhere else.
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")

# How a crash ends a program: by the signal, or with the code of the exception.
CRASHED = 0xC0000005 if WINDOWS else -int(signal.SIGSEGV)


def environment(home, **more):
    """The environment of a program under test: a home folder of its own, and English."""
    return dict(os.environ, HOME=home, LANGUAGE="en", **more)


def fonts(folder):
    """What the environment of a program needs besides for text without a display: on Windows, Qt has no fonts then. Copies a few that every
    Windows has into the folder."""
    if not WINDOWS:
        return {}
    installed = os.path.join(os.environ["SystemRoot"], "Fonts")
    for name in ("arial", "arialbd", "ariali", "arialbi", "consola", "consolab", "seguisym", "seguiemj"):
        path = os.path.join(installed, name + ".ttf")
        if os.path.exists(path):
            shutil.copy(path, folder)
    return {"QT_QPA_FONTDIR": folder}


_part = threading.local()   # the part of a test that runs in this thread: the programs that it has started


def start(args, env, **more):
    """subprocess.Popen for a program whose output is text in UTF-8."""
    process = subprocess.Popen(args, env=env, encoding="utf-8", errors="replace", **more)
    if hasattr(_part, "programs"):
        _part.programs.append(process)
    return process


def stop_what_still_runs():
    """Ends the programs of a part that did not come to its end, for example because of an exception. Nobody else would."""
    for process in getattr(_part, "programs", []):
        if process.poll() is None:
            process.kill()
            process.wait()


def run(args, env, timeout, **more):
    """Runs a program to its end. A hang is a failure to report (with what the program said last), not a reason to stop the test."""
    try:
        return subprocess.run(args, env=env, stdin=subprocess.DEVNULL, capture_output=True, encoding="utf-8", errors="replace", timeout=timeout, **more)
    except subprocess.TimeoutExpired as hung:
        said = hung.stderr.decode("utf-8", "replace") if isinstance(hung.stderr, bytes) else (hung.stderr or "")
        return subprocess.CompletedProcess(hung.cmd, -1, "", "TIMED OUT after %d seconds. The end of what it said:\n%s" % (timeout, said[-1500:]))


def windows_of(process, name):
    """The windows that a process has: those of a class, or all of them without its name."""
    found, kind = [], ctypes.create_unicode_buffer(256)

    def visit(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == process.pid and (name is None or (user32.GetClassNameW(window, kind, 256) and kind.value == name)):
            found.append(window)
        return True
    # (Not from one window to the next with FindWindowEx: that ends without a word when the window goes at which it is just then, such as
    # the one of another program that the same test has started.)
    user32.EnumWindows(WindowVisitor(visit), 0)
    return found


def close_questions(process):
    """Closes the dialogs of a program that is starting: without a nick in its profile it asks for one before it has a main window."""
    kind = ctypes.create_unicode_buffer(100)
    for window in windows_of(process, None):
        if user32.GetClassNameW(window, kind, 100) and kind.value.startswith("Qt") and kind.value.endswith("QWindowIcon"):
            user32.PostMessageW(window, 0x0010, 0, 0)   # WM_CLOSE


def places_of(process, profile, env):
    """Where a running program can be asked whether it still answers: on Windows its number, for its window; elsewhere the sockets where it
    may take links from other copies (see SingleInstance.cpp), which it answers in between the other work of its window."""
    if WINDOWS:
        return [str(process.pid)]
    name = "noxdcpp-" + hashlib.sha256(os.path.realpath(profile).encode("utf-8")).hexdigest()[:16]
    folders = [env.get("XDG_RUNTIME_DIR"), "/run/user/%d" % os.geteuid(), env.get("TMPDIR") or "/tmp"]
    return [os.path.join(os.path.realpath(folder), name) for folder in folders if folder]


def answers(places, patience=20):
    """Asks a program once. True when it answered in time, False when it did not, None when there is nothing to ask (yet)."""
    if WINDOWS:
        class Process:
            pid = int(places[0])
        for window in windows_of(Process, "NoxDCPlusPlusQt")[:1]:
            return user32.SendMessageTimeoutW(window, 0, 0, 0, 0, int(patience * 1000), None) != 0   # WM_NULL
        return None
    for place in places:
        with socket.socket(socket.AF_UNIX) as link:
            link.settimeout(patience)
            try:
                link.connect(place)
            except OSError:
                continue
            try:
                link.sendall(b"{}\n")
                return link.recv(16).startswith(b"ok")
            except TimeoutError:
                return False
            except OSError:
                return None   # it is ending
    return None


class Answers:
    """How long a program takes to answer. It is asked by a process of its own: a test that is busy itself notices the answers late."""

    def __init__(self, process, profile, env):
        self.asker = subprocess.Popen([sys.executable, "-B", os.path.abspath(__file__)] + places_of(process, profile, env), stdin=subprocess.PIPE, stdout=subprocess.PIPE, encoding="ascii")

    def longest(self):
        """The longest time so far, in seconds; it is not asked any more after that. An error when there was never an answer."""
        return float(self.asker.communicate()[0])


def ask(places):
    """Asks a program until the input ends, and says how long the longest answer took."""
    over = threading.Event()
    threading.Thread(target=lambda: (sys.stdin.read(), over.set()), daemon=True).start()
    longest = 0
    while not over.wait(0.02 if WINDOWS else 0.1):
        began = time.monotonic()
        if answers(places) is not None:
            longest = max(longest, time.monotonic() - began)
    print("%.4f" % longest if longest else "nan")


def memory_of(process):
    """How many bytes of memory a program has: what belongs to it alone on Windows, what is in the memory of the computer elsewhere. 0 when it
    has ended."""
    if not WINDOWS:
        try:
            with open("/proc/%d/statm" % process.pid, encoding="ascii") as file:
                return int(file.read().split()[1]) * os.sysconf("SC_PAGE_SIZE")
        except (OSError, IndexError):
            return 0
    # PROCESS_MEMORY_COUNTERS_EX: two DWORDs, and nine sizes of which the last is the private memory.
    counters = (ctypes.c_size_t * 10)()
    if not kernel32.K32GetProcessMemoryInfo(int(process._handle), counters, ctypes.sizeof(counters)):
        return 0
    return counters[9]


def end(process):
    """Asks a program to end: with SIGTERM, or with the message that "taskkill" sends to its windows."""
    if not WINDOWS:
        process.send_signal(signal.SIGTERM)
        return
    until = time.monotonic() + 20
    while not (windows := windows_of(process, "NoxDCPlusPlusQt")) and process.poll() is None:
        if time.monotonic() > until:
            raise RuntimeError("The program has no window that can be asked to end")
        time.sleep(0.05)
    for window in windows:
        user32.PostMessageW(window, 0x0010, 0, 0)   # WM_CLOSE


def on_a_desktop_of_its_own(args):
    """Runs a command, with all programs that it starts, on a desktop of Windows that nobody sees and where nobody types. Returns its
    exit code. (There is no Explorer on it: no taskbar, and no icons beside the clock. It is not one more desktop beside the one that the
    user works on, but in a place of its own, a "window station", because the desktops in the same one share the clipboard.)"""
    station = user32.CreateWindowStationW(None, 0, 0x37F, None)   # WINSTA_ALL_ACCESS; it gets its name from Windows
    if not station:
        raise ctypes.WinError(ctypes.get_last_error())
    place = ctypes.create_unicode_buffer(256)
    user32.GetUserObjectInformationW(station, 2, place, ctypes.sizeof(place), None)   # UOI_NAME
    name = "NoxTest%d" % os.getpid()
    usual = user32.GetProcessWindowStation()
    user32.SetProcessWindowStation(station)
    desktop = user32.CreateDesktopW(name, None, None, 0, 0x10000000, None)   # GENERIC_ALL
    problem = ctypes.get_last_error()
    user32.SetProcessWindowStation(usual)
    if not desktop:
        user32.CloseWindowStation(station)
        raise ctypes.WinError(problem)
    try:
        info, made = _StartupInfo(), _ProcessInformation()
        info.cb = ctypes.sizeof(info)
        info.lpDesktop = place.value + "\\" + name
        info.dwFlags = 0x100   # STARTF_USESTDHANDLES
        info.hStdInput, info.hStdOutput, info.hStdError = [kernel32.GetStdHandle(which & 0xFFFFFFFF) for which in (-10, -11, -12)]
        for handle in (info.hStdInput, info.hStdOutput, info.hStdError):
            kernel32.SetHandleInformation(handle, 1, 1)
        if not kernel32.CreateProcessW(None, ctypes.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, True, 0, None, None, ctypes.byref(info), ctypes.byref(made)):
            raise ctypes.WinError(ctypes.get_last_error())
        kernel32.WaitForSingleObject(made.hProcess, 0xFFFFFFFF)
        code = wintypes.DWORD()
        kernel32.GetExitCodeProcess(made.hProcess, ctypes.byref(code))
        kernel32.CloseHandle(made.hThread)
        kernel32.CloseHandle(made.hProcess)
        return code.value
    finally:
        user32.CloseDesktop(desktop)
        user32.CloseWindowStation(station)


def libraries_of(path):
    """The names of the libraries that Windows loads with a program or a library, from its table of imports."""
    with open(path, "rb") as file:
        data = file.read()
    header = struct.unpack_from("<I", data, 0x3C)[0]
    sections, optional = struct.unpack_from("<H", data, header + 6)[0], struct.unpack_from("<H", data, header + 20)[0]
    places = [struct.unpack_from("<IIII", data, header + 24 + optional + 40 * i + 8) for i in range(sections)]

    def at(address):
        for size, start, length, place in places:
            if start <= address < start + max(size, length):
                return address - start + place
        raise LookupError(address)

    table = struct.unpack_from("<I", data, header + 24 + 112 + 8)[0]
    if not table:
        return []
    names, entry = [], at(table)
    while name := struct.unpack_from("<I", data, entry + 12)[0]:
        start = at(name)
        names.append(data[start:data.index(b"\0", start)].decode("ascii"))
        entry += 20
    return names


def libraries_at_the_start(path):
    """The libraries that Windows has to look for when a program starts: those of the program, those that these need, and so on. Without the
    ones that it has ready for all programs, and without the names that stand for a part of Windows itself."""
    system = os.path.join(os.environ["SystemRoot"], "System32")

    def with_all_they_need(names, but=frozenset()):
        found, todo = set(), list(names)
        while todo:
            name = todo.pop().lower()
            if name in found or name in but or name.startswith(("api-ms-", "ext-ms-")):
                continue
            found.add(name)
            if os.path.exists(os.path.join(system, name)):
                todo += libraries_of(os.path.join(system, name))
        return found

    ready = []
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SYSTEM\CurrentControlSet\Control\Session Manager\KnownDLLs") as key:
        ready = [winreg.EnumValue(key, i)[1] for i in range(winreg.QueryInfoKey(key)[1])]
    return with_all_they_need(libraries_of(path), with_all_they_need(name for name in ready if name.lower().endswith(".dll")))


def libraries_from_windows(path):
    """The libraries that the manifest of a program has Windows take from its own folder, wherever else there is one of that name."""
    with open(path, "rb") as file:
        return {name.decode().lower() for name in re.findall(rb'<file name="([^"]+)" loadFrom="%SystemRoot%\\system32\\\1"/>', file.read())}


def place_of(path, symbol):
    """Where a function is in a program of MinGW-w64, from its table of symbols (in the program or in the file with the debug information)."""
    with open(path, "rb") as file:
        file.seek(0x3C)
        header = struct.unpack("<I", file.read(4))[0]
        file.seek(header + 4)
        _, sections, _, table, count, optional, _ = struct.unpack("<HHIIIHH", file.read(20))
        file.seek(optional, os.SEEK_CUR)
        starts = [struct.unpack("<8sIIIIIIHHI", file.read(40))[2] for _ in range(sections)]
        file.seek(table)
        symbols = file.read(count * 18)
        names = file.read()
    # A long name is 4 bytes of 0 and the place in the table of names, which starts with its own length.
    entry = struct.pack("<II", 0, names.index(b"\0" + symbol.encode() + b"\0") + 1)
    at = symbols.find(entry)
    while at % 18:
        at = symbols.find(entry, at + 1)
    if at < 0:
        raise LookupError(symbol)
    value, section = struct.unpack_from("<Ih", symbols, at + 8)
    return starts[section - 1] + value


def crash(process, symbol="_ZN3nox10MainWindow12saveSettingsEv"):
    """Makes a program crash: with SIGSEGV, or in a function of a class that is run for an object which is not there."""
    if not WINDOWS:
        process.send_signal(signal.SIGSEGV)
        return
    handle = int(process._handle)
    # (The first module of a process is its program.)
    module, size = wintypes.HMODULE(), wintypes.DWORD()
    if not kernel32.K32EnumProcessModules(handle, ctypes.byref(module), ctypes.sizeof(module), ctypes.byref(size)):
        raise ctypes.WinError(ctypes.get_last_error())
    place = module.value + place_of(os.path.splitext(process.args[0])[0] + ".pdb", symbol)
    thread = kernel32.CreateRemoteThread(handle, None, 0, place, None, 0, None)
    if not thread:
        raise ctypes.WinError(ctypes.get_last_error())
    kernel32.CloseHandle(thread)


def wait_or_kill(process, seconds):
    """The exit code, or None when the program had to be killed."""
    try:
        return process.wait(timeout=seconds)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
        return None


def finish(process, seconds):
    """Waits for a program that shows a message before it ends, and closes the message. Its exit code (None when it had to be killed), and what it said."""
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        try:
            _, said = process.communicate(timeout=0.25)
            return process.returncode, said
        except subprocess.TimeoutExpired:
            if WINDOWS:
                close_questions(process)
    process.kill()
    return None, process.communicate()[1]


@contextlib.contextmanager
def unreadable(path):
    """For as long as this lasts no program can open the file: another one has it, or (where that keeps nobody from it) nobody may read it.
    Says whether that works: root may read everything."""
    if WINDOWS:
        handle = kernel32.CreateFileW(path, 0x80000000, 0, None, 3, 0, None)   # GENERIC_READ, shared with nobody, OPEN_EXISTING
        if handle == wintypes.HANDLE(-1).value:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            yield True
        finally:
            kernel32.CloseHandle(handle)
    else:
        mode = os.stat(path).st_mode & 0o777
        os.chmod(path, 0)
        try:
            yield os.geteuid() != 0
        finally:
            os.chmod(path, mode)


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def openssl():
    """The program openssl, which comes with Git on Windows. None without it."""
    found = shutil.which("openssl")
    git = shutil.which("git") if WINDOWS and not found else None
    place = os.path.join(os.path.dirname(os.path.dirname(os.path.realpath(git))), "mingw64", "bin", "openssl.exe") if git else ""
    return found or (place if os.path.isfile(place) else None)


def https_server(folder, files):
    """A server on this computer that has these files: their bytes, or where they are, or what answers for them (a function, which gets the handler of the
    request), by their path ("/name"). Returns it with the file of the certificate that a program has to trust for it (SSL_CERT_FILE), which is made for it
    in the folder."""
    def command(*args):
        subprocess.run([openssl(), *args], check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    ca, ca_key = os.path.join(folder, "ca.pem"), os.path.join(folder, "ca.key")
    command("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=Nox test CA",
            "-addext", "basicConstraints=critical,CA:TRUE", "-keyout", ca_key, "-out", ca)
    key, request, cert, extension = [os.path.join(folder, "server" + suffix) for suffix in (".key", ".csr", ".pem", ".ext")]
    command("req", "-new", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=localhost", "-keyout", key, "-out", request)
    with open(extension, "w") as out:
        out.write("subjectAltName=DNS:localhost,IP:127.0.0.1\nbasicConstraints=CA:FALSE\nextendedKeyUsage=serverAuth\n")
    command("x509", "-req", "-in", request, "-CA", ca, "-CAkey", ca_key, "-CAcreateserial", "-days", "1", "-extfile", extension, "-out", cert)

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            body = files.get(self.path.split("?")[0])
            if callable(body):
                return body(self)
            size = 0 if body is None else len(body) if isinstance(body, bytes) else os.path.getsize(body)
            self.send_response(404 if body is None else 200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(size))
            self.end_headers()
            with contextlib.suppress(OSError):   # (The other side may have heard enough.)
                if isinstance(body, bytes):
                    self.wfile.write(body)
                elif body:
                    with open(body, "rb") as source:
                        shutil.copyfileobj(source, self.wfile, 1 << 20)

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, key)
    server.socket = context.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, ca


def profile(folder, nick, settings="", more=""):
    """Writes the settings file of a new profile. Without the countries of the users, unless the settings say so: their database would be downloaded.
    And it does not look for new versions of the program. Its ports are never open beyond this computer: Windows Firewall would ask whoever works at
    it about each copy of the program, and want an administrator for the answer."""
    os.makedirs(folder, exist_ok=True)
    for name, kind, value in (("AutoDetectIncomingConnection", "int", "0"), ("IncomingConnections", "int", "2"),
                              ("BindAddress", "string", "127.0.0.1"), ("BindAddress6", "string", "::1")):
        if "<%s " % name not in settings:
            settings += '<%s type="%s">%s</%s>' % (name, kind, value, name)
    with open(os.path.join(folder, "NoxDCPlusPlus.xml"), "w", encoding="utf-8") as out:
        out.write('<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<NoxDCPlusPlus><Settings><Nick type="string">%s</Nick>'
                  '<ConfigVersion type="string">0.1.1</ConfigVersion>%s<GetUserCountry type="int">0</GetUserCountry><CheckNewVersion type="int">0</CheckNewVersion></Settings>%s</NoxDCPlusPlus>\n' % (nick, settings, more))


def active():
    """The settings of a client that others connect to, from this computer only (see profile())."""
    return ('<AutoDetectIncomingConnection type="int">0</AutoDetectIncomingConnection><IncomingConnections type="int">0</IncomingConnections>'
            '<BindAddress type="string">127.0.0.1</BindAddress><BindAddress6 type="string">::1</BindAddress6>'
            '<InPort type="int">%d</InPort><UDPPort type="int">%d</UDPPort><TLSPort type="int">%d</TLSPort>' % (free_port(), free_port(), free_port()))


# Where the hub program is, and the folder with its adchpp.xml: the build in ~/adchpp-trial, or what the environment names (on Windows a
# release of ADCH++ that was unpacked: its adchppd.exe, and its folder config).
HUB = os.environ.get("ADCHPPD", os.path.expanduser("~") + "/adchpp-trial/build/experimental/release-default-x64/bin/adchppd")
HUB_ETC = os.environ.get("ADCHPP_ETC", os.path.join(os.path.dirname(HUB), "config") if WINDOWS else os.path.expanduser("~") + "/adchpp-trial/etc")


def hub_plugins():
    """The plugins that were built with the hub program."""
    names = os.listdir(os.path.dirname(HUB)) if os.path.isdir(os.path.dirname(HUB)) else []
    return [name[3:-3] if name.startswith("lib") else name[:-4] for name in names if name.endswith((".dll", ".so"))]


class AdchHub:
    """A hub of ADCH++ on 127.0.0.1, with the plugins that are named, and its files in a folder of the test; `url` is its address."""

    def __init__(self, folder, plugins=()):
        shutil.copytree(HUB_ETC, folder)
        port = free_port()
        path = os.path.join(folder, "adchpp.xml")
        with open(path, encoding="utf-8") as source:
            xml = source.read()
        xml = re.sub(r"<Servers>.*?</Servers>", '<Servers><Server Port="%d" BindAddress4="127.0.0.1"/></Servers>' % port, xml, count=1, flags=re.S)
        xml = re.sub(r"<Plugins>.*?</Plugins>", "<Plugins>%s</Plugins>" % "".join("<Plugin>%s</Plugin>" % name for name in plugins), xml, count=1, flags=re.S)
        with open(path, "w", encoding="utf-8") as out:
            out.write(xml)
        os.makedirs(os.path.join(folder, "logs"), exist_ok=True)
        said = folder + ".out"
        with open(said, "w") as output:
            self.process = subprocess.Popen([HUB, "-c", folder], cwd=folder, stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT)
        for _ in range(100):
            try:
                socket.create_connection(("127.0.0.1", port), 1).close()
                break
            except OSError:
                time.sleep(0.1)
        else:
            self.close()
            with open(said, errors="replace") as output:
                raise RuntimeError("the hub did not start: " + output.read())
        self.url = "adc://127.0.0.1:%d" % port

    def close(self):
        # (On Windows it has no window that could be asked.)
        self.process.terminate()
        wait_or_kill(self.process, 10)


class _Outputs(io.TextIOBase):
    """What each thread prints goes to a text of its own, while there is one for it."""

    def __init__(self, usual):
        self.usual = usual
        self.texts = threading.local()

    def write(self, text):
        return (getattr(self.texts, "text", None) or self.usual).write(text)

    def flush(self):
        (getattr(self.texts, "text", None) or self.usual).flush()


def at_the_same_time(parts, limit):
    """Runs functions at the same time, no more than `limit` at once, and prints what each has printed when it is done. A part that fails
    with an exception does not stop the others; the exceptions are returned with the names of the parts."""
    outputs = _Outputs(sys.stdout)
    failures = []

    def run_part(name, part):
        outputs.texts.text = io.StringIO()
        _part.programs = []
        try:
            part()
        except Exception as problem:   # noqa: BLE001 (reported by the caller)
            failures.append((name, problem))
        finally:
            stop_what_still_runs()
            text = outputs.texts.text.getvalue()
            outputs.texts.text = None
            outputs.usual.write(text)
            outputs.usual.flush()

    with contextlib.redirect_stdout(outputs), concurrent.futures.ThreadPoolExecutor(max_workers=limit) as pool:
        for done in [pool.submit(run_part, name, part) for name, part in parts]:
            done.result()
    return failures


if __name__ == "__main__":
    ask(sys.argv[1:])
