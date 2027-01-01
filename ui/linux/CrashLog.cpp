/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "CrashLog.h"

#include "Convert.h"

#include <algorithm>
#include <atomic>
#include <charconv>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string_view>

#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

#if __has_include(<execinfo.h>)
#include <execinfo.h>
#define NOX_BACKTRACE
#endif

#include <QFile>
#include <QGuiApplication>
#include <QSysInfo>

#include <dcpp/core/version.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace crashlog {

namespace {

// Everything the crash has to know is made ready by install(), and never freed: after a crash no memory can be asked for, nothing
// that takes a lock can be called (which leaves out most of the libraries), and the program may be on its way out already.
const char* file = nullptr;
const char* programInfo = "";
const char* platformInfo = "";
/** Seconds between the clock of the user and UTC. */
long clockOffset = 0;
/** Where the program is in memory. */
uintptr_t programStart = 0;
uintptr_t programEnd = 0;

/** Writes to a file with nothing but system calls. */
class Output {
public:
	explicit Output(int fd) : fd(fd) { }

	Output& operator<<(std::string_view text) {
		while(!text.empty()) {
			const auto written = ::write(fd, text.data(), text.size());
			if(written <= 0) {
				break;
			}
			text.remove_prefix(static_cast<size_t>(written));
		}
		return *this;
	}
	/** A number, with zeros before it when it has fewer digits than this. */
	Output& number(uint64_t value, int digits = 1, int base = 10) {
		char buffer[24];
		const auto end = std::to_chars(buffer, buffer + sizeof(buffer), value, base).ptr;
		for(auto length = end - buffer; length < digits; ++length) {
			*this << "0";
		}
		return *this << std::string_view(buffer, static_cast<size_t>(end - buffer));
	}

private:
	int fd;
};

/** "2026-12-28 at 19:47:02": the date by hand, as the functions of the library take a lock for it. */
void writeTime(Output& out) {
	const auto now = static_cast<int64_t>(::time(nullptr)) + clockOffset;
	const auto seconds = static_cast<uint64_t>(now % 86400);
	// The day in the 400 years that the calendar repeats after, which begin with a March.
	const int64_t days = now / 86400 + 719468;
	const auto dayOfEra = days % 146097;
	const auto yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
	const auto dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
	const auto month = (5 * dayOfYear + 2) / 153;
	const auto day = dayOfYear - (153 * month + 2) / 5 + 1;
	const auto year = yearOfEra + days / 146097 * 400 + (month >= 10 ? 1 : 0);
	out.number(static_cast<uint64_t>(year), 4) << "-";
	out.number(static_cast<uint64_t>(month < 10 ? month + 3 : month - 9), 2) << "-";
	out.number(static_cast<uint64_t>(day), 2) << " at ";
	out.number(seconds / 3600, 2) << ":";
	out.number(seconds / 60 % 60, 2) << ":";
	out.number(seconds % 60, 2);
}

std::string_view nameOf(int number) {
	switch(number) {
	case SIGSEGV: return "Segmentation fault";
	case SIGABRT: return "Aborted";
	case SIGBUS: return "Bus error";
	case SIGFPE: return "Arithmetic error";
	case SIGILL: return "Illegal instruction";
	}
	return "Signal";
}

#ifdef NOX_BACKTRACE

/** The names of the functions of the program, read from its own file: the library only knows those of the libraries. */
class Symbols {
public:
	Symbols() {
		const int fd = ::open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
		if(fd < 0) {
			return;
		}
		struct stat info;
		if(::fstat(fd, &info) == 0 && static_cast<size_t>(info.st_size) > sizeof(ElfW(Ehdr))) {
			size = static_cast<size_t>(info.st_size);
			void* mapped = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
			data = mapped == MAP_FAILED ? nullptr : static_cast<const char*>(mapped);
		}
		::close(fd);
		if(!data) {
			return;
		}
		const auto* header = reinterpret_cast<const ElfW(Ehdr)*>(data);
		if(!contains(header->e_shoff, static_cast<size_t>(header->e_shnum) * sizeof(ElfW(Shdr)))) {
			return;
		}
		const auto* sections = reinterpret_cast<const ElfW(Shdr)*>(data + header->e_shoff);
		for(int i = 0; i < header->e_shnum; ++i) {
			const auto& section = sections[i];
			if(section.sh_type != SHT_SYMTAB || section.sh_link >= header->e_shnum) {
				continue;
			}
			const auto& names = sections[section.sh_link];
			if(contains(section.sh_offset, section.sh_size) && contains(names.sh_offset, names.sh_size)) {
				symbols = reinterpret_cast<const ElfW(Sym)*>(data + section.sh_offset);
				count = section.sh_size / sizeof(ElfW(Sym));
				strings = data + names.sh_offset;
				stringsSize = names.sh_size;
			}
		}
	}

	/** The function at an address of the program (counted from its start), and how far into it that is; empty when it is not known. */
	std::string_view find(uintptr_t address, uintptr_t& offset) const {
		for(size_t i = 0; i < count; ++i) {
			const auto& symbol = symbols[i];
			if((symbol.st_info & 0xf) == STT_FUNC && address >= symbol.st_value && address - symbol.st_value < symbol.st_size && symbol.st_name < stringsSize) {
				offset = address - symbol.st_value;
				return std::string_view(strings + symbol.st_name);
			}
		}
		return std::string_view();
	}

private:
	bool contains(uint64_t offset, uint64_t length) const { return offset <= size && length <= size - offset; }

	const char* data = nullptr;
	size_t size = 0;
	const ElfW(Sym)* symbols = nullptr;
	size_t count = 0;
	const char* strings = nullptr;
	size_t stringsSize = 0;
};

/** Where the call came from when the program went to a place that has no code (a pointer to a function that is null, say): a
stack trace ends there. Null after any other crash. */
void* callerOf(const siginfo_t* info, const void* context) {
	const auto& machine = static_cast<const ucontext_t*>(context)->uc_mcontext;
	const auto address = reinterpret_cast<uintptr_t>(info->si_addr);
#if defined(__x86_64__)
	if(info->si_signo == SIGSEGV && static_cast<uintptr_t>(machine.gregs[REG_RIP]) == address) {
		return *reinterpret_cast<void* const*>(machine.gregs[REG_RSP]);
	}
#elif defined(__aarch64__)
	if(info->si_signo == SIGSEGV && machine.pc == address) {
		return reinterpret_cast<void*>(machine.regs[30]);
	}
#else
	static_cast<void>(machine);
	static_cast<void>(address);
#endif
	return nullptr;
}

void writeStack(Output& out, int fd, void* caller) {
	void* frames[128];
	int count = ::backtrace(frames, 127);
	if(caller) {
		frames[count++] = caller;
	}
	const Symbols symbols;
	for(int i = 0; i < count; ++i) {
		const auto address = reinterpret_cast<uintptr_t>(frames[i]);
		if(address < programStart || address >= programEnd) {
			::backtrace_symbols_fd(&frames[i], 1, fd);
			continue;
		}
		// (An address of the stack is the one after the call, which can be the first of the next function.)
		uintptr_t offset = 0;
		const auto function = symbols.find(address - programStart - 1, offset);
		out << "noxdcpp(" << function << "+0x";
		out.number(function.empty() ? address - programStart : offset + 1, 1, 16) << ") [0x";
		out.number(address, 1, 16) << "]\n";
	}
}

#endif

void writeCrash(int number, const siginfo_t* info, [[maybe_unused]] const void* context) {
	const int fd = ::open(file, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if(fd < 0) {
		return;
	}
	Output out(fd);
	out << APPNAME " has crashed on ";
	writeTime(out);
	out << ".\nPlease report this data to the " APPNAME " team for further investigation.\n\n" << programInfo;
	out << "Signal: ";
	out.number(static_cast<uint64_t>(number)) << " (" << nameOf(number) << ")";
	if(info->si_code > 0 && number != SIGABRT) {
		out << ", address 0x";
		out.number(reinterpret_cast<uintptr_t>(info->si_addr), 1, 16);
	}
	out << "\n" << platformInfo;
#ifdef NOX_BACKTRACE
	out << "\nWriting the stack trace...\n\n";
	writeStack(out, fd, callerOf(info, context));
#else
	out << "\nStack trace unavailable: this program hasn't been compiled with backtrace support\n";
#endif
	out << "\nInformation about the crash has been written.\n";
	::close(fd);
	Output(STDERR_FILENO) << "noxdcpp: " << nameOf(number) << "; what is known of the crash is in " << file << "\n";
}

void onCrash(int number, siginfo_t* info, void* context) {
	static std::atomic<pid_t> writer { 0 };
	const pid_t self = ::gettid();
	pid_t first = 0;
	if(writer.compare_exchange_strong(first, self)) {
		writeCrash(number, info, context);
	} else if(first != self) {
		// Another thread crashed just before this one: the program ends when that is written.
		for(;;) {
			::pause();
		}
	}
	// The rest is up to the system. An error of the program happens again when this returns; a signal that was sent does not.
	::signal(number, SIG_DFL);
	if(info->si_code <= 0) {
		::raise(number);
	}
}

/** A copy that stays. */
const char* keep(const QString& text) {
	const char* copy = ::strdup(text.toUtf8().constData());
	return copy ? copy : "";
}

} // namespace

void install(const QString& path) {
	file = keep(path);
	programInfo = keep(QStringLiteral(APPNAME " version: %1\nCompiled with GCC %2 (%3)\n").arg(qs(dcpp::versionString + ' ' + dcpp::revisionString), QString::fromLatin1(__VERSION__), QSysInfo::buildCpuArchitecture()));
	const auto desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
	const auto memory = static_cast<int64_t>(::sysconf(_SC_PHYS_PAGES)) * ::sysconf(_SC_PAGESIZE);
	platformInfo = keep(QStringLiteral("System: %1, %2 %3, Qt %4 (%5%6)\nProcessors: %7 * %8\nSystem memory installed: %9\n").arg(
		QSysInfo::prettyProductName(), QSysInfo::kernelType(), QSysInfo::kernelVersion(), QString::fromLatin1(qVersion()), QGuiApplication::platformName(),
		desktop.isEmpty() ? QString() : QStringLiteral(", ") + desktop, QString::number(::sysconf(_SC_NPROCESSORS_ONLN)), QSysInfo::currentCpuArchitecture(), qs(dcpp::Util::formatBytes(memory))));
	const time_t now = ::time(nullptr);
	struct tm local;
	if(::localtime_r(&now, &local)) {
		clockOffset = local.tm_gmtoff;
	}
	::dl_iterate_phdr([](dl_phdr_info* info, size_t, void*) {
		// The first one is the program.
		programStart = info->dlpi_addr;
		for(int i = 0; i < info->dlpi_phnum; ++i) {
			if(info->dlpi_phdr[i].p_type == PT_LOAD) {
				programEnd = std::max<uintptr_t>(programEnd, info->dlpi_addr + info->dlpi_phdr[i].p_vaddr + info->dlpi_phdr[i].p_memsz);
			}
		}
		return 1;
	}, nullptr);

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
	// The sanitizers tell more of a crash themselves.
	return;
#endif
#ifdef NOX_BACKTRACE
	// The first call loads a library, which is too late in a crash.
	void* frame;
	::backtrace(&frame, 1);
#endif
	// A stack of its own: the usual one is full when a function called itself without an end.
	static char spare[64 * 1024];
	stack_t stack = { };
	stack.ss_sp = spare;
	stack.ss_size = sizeof(spare);
	::sigaltstack(&stack, nullptr);
	struct sigaction action = { };
	action.sa_sigaction = onCrash;
	action.sa_flags = SA_SIGINFO | SA_ONSTACK;
	::sigemptyset(&action.sa_mask);
	for(const int number: { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL }) {
		::sigaction(number, &action, nullptr);
	}
}

QString path() {
	return QString::fromUtf8(file);
}

} // namespace crashlog

} // namespace nox
