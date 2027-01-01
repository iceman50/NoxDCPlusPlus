/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The log of a crash on Windows: CrashLog.txt in the profile. A thread that is there from the start writes it, as the one that crashed
// may have no stack left. First comes what needs nothing of the program (the places on the stack), then the names of the functions
// and the lines of the source, for which the debug information is read (NoxDCPlusPlus.pdb): that takes memory, which can be damaged by then.
// Windows makes its own record of the crash afterwards.

#include "../Core.h"

#include "../CrashLog.h"

#include "../Convert.h"
#include "DebugNames.h"

#include <atomic>
#include <charconv>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string_view>

#include <cxxabi.h>

#include <QGuiApplication>
#include <QSysInfo>

#include <dcpp/core/version.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace crashlog {

namespace {

// Everything the crash has to know is made ready by install(), and never freed.
QString* file = nullptr;
const wchar_t* fileName = L"";
const wchar_t* namesFile = L"";
const char* programInfo = "";
const char* platformInfo = "";

/** The thread that writes, and how it is told to and says that it is done. */
DWORD writer = 0;
HANDLE wanted = nullptr, done = nullptr;

/** The thread that crashed first. */
std::atomic<DWORD> crashed { 0 };
const EXCEPTION_POINTERS* crash = nullptr;
/** What the program itself had to say of it. */
char message[2048] = "";

/** Writes to a file with nothing but system calls. */
class Output {
public:
	explicit Output(HANDLE handle) : handle(handle) { }

	Output& operator<<(std::string_view text) {
		DWORD written = 0;
		::WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
		return *this;
	}
	/** A number, with zeros before it when it has fewer digits than this. */
	Output& number(uint64_t value, int digits = 1, int base = 10) {
		char buffer[72];
		const auto end = std::to_chars(buffer, buffer + 64, value, base).ptr;
		for(auto length = end - buffer; length < digits; ++length) {
			*this << "0";
		}
		return *this << std::string_view(buffer, static_cast<size_t>(end - buffer));
	}

private:
	HANDLE handle;
};

std::string_view nameOf(DWORD code) {
	switch(code) {
	case EXCEPTION_ACCESS_VIOLATION: return "Access violation";
	case EXCEPTION_IN_PAGE_ERROR: return "A page could not be read";
	case EXCEPTION_STACK_OVERFLOW: return "Stack overflow";
	case EXCEPTION_ILLEGAL_INSTRUCTION: return "Illegal instruction";
	case EXCEPTION_PRIV_INSTRUCTION: return "Privileged instruction";
	case EXCEPTION_INT_DIVIDE_BY_ZERO: return "Division by zero";
	case EXCEPTION_INT_OVERFLOW: return "Integer overflow";
	case EXCEPTION_DATATYPE_MISALIGNMENT: return "Misaligned data";
	case EXCEPTION_BREAKPOINT: return "Breakpoint";
	case STATUS_HEAP_CORRUPTION: return "Damaged heap";
	case STATUS_FATAL_APP_EXIT: return "Aborted";
	case 0x20474343: return "C++ exception";
	case 0xE06D7363: return "C++ exception of Visual C++";
	}
	return "Unknown";
}

/** A place in the memory of the program: the module it is in, and how far into it. */
struct Frame {
	uint64_t address = 0;
	uint64_t module = 0;
};

Frame frames[128];
int frameCount = 0;

void writeModule(Output& out, uint64_t module) {
	wchar_t path[1024];
	const auto length = module ? ::GetModuleFileNameW(reinterpret_cast<HMODULE>(module), path, static_cast<DWORD>(std::size(path))) : 0;
	if(!length || length >= std::size(path)) {
		out << "[unknown module]";
		return;
	}
	const wchar_t* name = path;
	for(const wchar_t* at = path; *at; ++at) {
		if(*at == L'\\') {
			name = at + 1;
		}
	}
	char text[1024];
	const int size = ::WideCharToMultiByte(CP_UTF8, 0, name, -1, text, static_cast<int>(sizeof(text)), nullptr, nullptr);
	out << std::string_view(text, size > 0 ? static_cast<size_t>(size - 1) : 0);
}

/** The stack of a thread that waits, from the state its processor was in. */
void walk(Output& out, CONTEXT context) {
	for(frameCount = 0; frameCount < static_cast<int>(std::size(frames)); ++frameCount) {
		if(!context.Rip && frameCount) {
			break;
		}
		DWORD64 module = 0;
		auto* const entry = ::RtlLookupFunctionEntry(context.Rip, &module, nullptr);
		if(!module) {
			HMODULE handle = nullptr;
			if(::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<const wchar_t*>(context.Rip), &handle))
			{
				module = reinterpret_cast<DWORD64>(handle);
			}
		}
		frames[frameCount] = { context.Rip, module };
		writeModule(out, module);
		out << "+0x";
		out.number(module ? context.Rip - module : context.Rip, 1, 16) << " [0x";
		out.number(context.Rip, 1, 16) << "]\n";

		if(entry) {
			void* data = nullptr;
			DWORD64 establisher = 0;
			::RtlVirtualUnwind(UNW_FLAG_NHANDLER, module, context.Rip, entry, &context, &data, &establisher, nullptr);
		} else {
			// A function that needs no place on the stack, or a call that went nowhere: where it came from is on top.
			DWORD64 back = 0;
			SIZE_T size = 0;
			if(!::ReadProcessMemory(::GetCurrentProcess(), reinterpret_cast<const void*>(context.Rsp), &back, sizeof(back), &size) || size != sizeof(back)) {
				break;
			}
			context.Rip = back;
			context.Rsp += sizeof(back);
		}
	}
}

/** The same places again, with what the debug information of the program knows of them. */
void writeNames(Output& out) {
	const auto program = reinterpret_cast<uint64_t>(::GetModuleHandleW(nullptr));
	const DebugNames names(namesFile);
	for(int i = 0; i < frameCount; ++i) {
		const auto& frame = frames[i];
		writeModule(out, frame.module);
		out << ": ";
		// (An address of the stack is the one after the call, which can be the next line, or the next function.)
		const auto offset = frame.address - frame.module - (i ? 1 : 0);
		const auto place = frame.module == program ? names.find(offset) : DebugNames::Place();
		if(place.file.empty()) {
			out << "0x";
			out.number(frame.address, 1, 16);
		} else {
			out << place.file;
		}
		if(place.line >= 0) {
			out << " (";
			out.number(static_cast<uint64_t>(place.line));
			if(place.column >= 0) {
				out << ":";
				out.number(static_cast<uint64_t>(place.column));
			}
			out << ")";
		}
		const auto& function = place.function.empty() ? place.symbol : place.function;
		if(!function.empty()) {
			out << ", function: " << function;
		}
		if(!place.symbol.empty() && place.symbol != function) {
			// (A lambda has no more of a name than "operator()", and a small function can be a part of another one.)
			out << ", in: " << place.symbol;
		}
		out << "\n";
	}
}

void writeCrash(const EXCEPTION_POINTERS& info) {
	const HANDLE handle = ::CreateFileW(fileName, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if(handle == INVALID_HANDLE_VALUE) {
		return;
	}
	Output out(handle);
	SYSTEMTIME now;
	::GetLocalTime(&now);
	out << APPNAME " has crashed on ";
	out.number(now.wYear, 4) << "-";
	out.number(now.wMonth, 2) << "-";
	out.number(now.wDay, 2) << " at ";
	out.number(now.wHour, 2) << ":";
	out.number(now.wMinute, 2) << ":";
	out.number(now.wSecond, 2);
	out << ".\nPlease report this data to the " APPNAME " team for further investigation.\n\n" << programInfo;

	const auto& record = *info.ExceptionRecord;
	out << "Exception code: ";
	out.number(record.ExceptionCode, 1, 16) << " (" << nameOf(record.ExceptionCode) << ")";
	if(record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2) {
		const auto how = record.ExceptionInformation[0];
		out << (how == 0 ? ", reading address 0x" : how == 1 ? ", writing address 0x" : ", running address 0x");
		out.number(record.ExceptionInformation[1], 1, 16);
	}
	out << "\n";
	if(message[0]) {
		out << "Message: " << message << "\n";
	}
	out << platformInfo << "\nWriting the stack trace...\n\n";
	walk(out, *info.ContextRecord);
	::FlushFileBuffers(handle);
	out << "\nThe same with the functions and the lines, as far as they are known:\n\n";
	writeNames(out);
	out << "\nInformation about the crash has been written.\n";
	::CloseHandle(handle);
}

DWORD WINAPI waitForCrash(void*) {
	if(::WaitForSingleObject(wanted, INFINITE) == WAIT_OBJECT_0) {
		writeCrash(*crash);
	}
	::SetEvent(done);
	return 0;
}

/** Has the log written. The thread that crashed waits here; false when it is not the first one. */
bool report(const EXCEPTION_POINTERS* info) {
	const DWORD self = ::GetCurrentThreadId();
	if(self == writer) {
		// The writing crashed itself: what is written stays, and the program ends by the crash that was first.
		::SetEvent(done);
		::Sleep(INFINITE);
	}
	DWORD nobody = 0;
	if(!crashed.compare_exchange_strong(nobody, self)) {
		if(nobody != self) {
			// Another thread crashed just before this one: the program ends when that is written.
			::Sleep(INFINITE);
		}
		return false;
	}
	crash = info;
	::SetEvent(wanted);
	// (The thread that found the heap damaged may have locked it. Then the names cannot be read, and the log is without them.)
	::WaitForSingleObject(done, info->ExceptionRecord->ExceptionCode == static_cast<DWORD>(STATUS_HEAP_CORRUPTION) ? 15000 : 60000);
	return true;
}

LONG WINAPI onException(EXCEPTION_POINTERS* info) {
	const auto& record = *info->ExceptionRecord;
	if((record.ExceptionCode & 0x20FFFFFF) == 0x20474343 && !(record.ExceptionFlags & EXCEPTION_NONCONTINUABLE)) {
		// One of C++ that nobody catches. The program goes on where it was thrown, and ends there: onTerminate can tell what it says.
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	report(info);
	return EXCEPTION_CONTINUE_SEARCH;
}

/** Windows ends a program that has damaged its heap without asking the function above; this one hears of all exceptions, before anybody
 * who may handle them. */
LONG WINAPI onDamagedHeap(EXCEPTION_POINTERS* info) {
	if(info->ExceptionRecord->ExceptionCode == static_cast<DWORD>(STATUS_HEAP_CORRUPTION)) {
		report(info);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

/** Windows calls this in each thread when it starts, whoever starts it (the core, Qt, a library): when its stack is full there is this
 * much more for what is done then. */
void NTAPI onThread(void*, DWORD reason, void*) {
	if(reason == DLL_PROCESS_ATTACH || reason == DLL_THREAD_ATTACH) {
		ULONG spare = 32 * 1024;
		::SetThreadStackGuarantee(&spare);
	}
}

/** The end of a program that gives up by itself: written down as a crash, and then made one for Windows as well. */
[[noreturn]] void endAborted() {
	CONTEXT context;
	::RtlCaptureContext(&context);
	EXCEPTION_RECORD record = {};
	record.ExceptionCode = static_cast<DWORD>(STATUS_FATAL_APP_EXIT);
	record.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
	record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
	const EXCEPTION_POINTERS info { &record, &context };
	if(wanted) {
		report(&info);
	}
	::RaiseFailFastException(&record, &context, 0);
	::TerminateProcess(::GetCurrentProcess(), static_cast<UINT>(STATUS_FATAL_APP_EXIT));
	for(;;) { }
}

void note(std::string_view text) {
	const auto used = std::strlen(message);
	const auto size = std::min(text.size(), sizeof(message) - 1 - used);
	std::memcpy(message + used, text.data(), size);
	message[used + size] = '\0';
}

/** An exception that nobody caught, or an error in handling one: what it says is written with the rest. */
[[noreturn]] void onTerminate() {
	if(!crashed) {
		if(const auto* const type = abi::__cxa_current_exception_type()) {
			int status = 0;
			char* const name = abi::__cxa_demangle(type->name(), nullptr, nullptr, &status);
			note("Exception ");
			note(status == 0 && name ? name : type->name());
			try {
				throw;
			} catch(const std::exception& e) {
				note(": ");
				note(e.what());
			} catch(...) {
			}
		}
	}
	endAborted();
}

QtMessageHandler messagesBefore = nullptr;

/** Qt ends the program after an error it cannot go on from: with this message, and without a word to the program. */
void onMessage(QtMsgType type, const QMessageLogContext& context, const QString& text) {
	if(messagesBefore) {
		messagesBefore(type, context, text);
	}
	if(type == QtFatalMsg) {
		note(text.toUtf8().constData());
		endAborted();
	}
}

/** Copies that stay. */
const char* keep(const QString& text) {
	const char* const copy = ::_strdup(text.toUtf8().constData());
	return copy ? copy : "";
}

const wchar_t* keepWide(const QString& text) {
	const wchar_t* const copy = ::_wcsdup(reinterpret_cast<const wchar_t*>(text.utf16()));
	return copy ? copy : L"";
}

} // namespace

void install(const QString& path) {
	file = new QString(path);
	fileName = keepWide(path);
	auto names = QCoreApplication::applicationFilePath();
	names.replace(names.lastIndexOf(QLatin1Char('.')), names.size(), QStringLiteral(".pdb"));
	namesFile = keepWide(names);
	programInfo = keep(QStringLiteral(APPNAME " version: %1\nCompiled with MinGW-w64's GCC %2 (%3)\n").arg(
		qs(dcpp::versionString + ' ' + dcpp::revisionString), QString::fromLatin1(__VERSION__), QSysInfo::buildCpuArchitecture()));
	SYSTEM_INFO processors = {};
	::GetNativeSystemInfo(&processors);
	MEMORYSTATUSEX memory = {};
	memory.dwLength = sizeof(memory);
	::GlobalMemoryStatusEx(&memory);
	platformInfo = keep(QStringLiteral("System: %1 (%2), Qt %3 (%4)\nProcessors: %5 * %6\nSystem memory installed: %7\n").arg(
		QSysInfo::prettyProductName(), QSysInfo::kernelVersion(), QString::fromLatin1(qVersion()), QGuiApplication::platformName(),
		QString::number(processors.dwNumberOfProcessors), QSysInfo::currentCpuArchitecture(), qs(dcpp::Util::formatBytes(static_cast<int64_t>(memory.ullTotalPhys)))));

#ifdef NOX_CHECKS
	// The sanitizers tell more of a crash themselves.
	return;
#endif
	wanted = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
	done = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
	const HANDLE thread = wanted && done ? ::CreateThread(nullptr, 4 << 20, waitForCrash, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, &writer) : nullptr;
	if(!thread) {
		wanted = nullptr;
		return;
	}
	::CloseHandle(thread);
	::SetUnhandledExceptionFilter(onException);
	::AddVectoredExceptionHandler(TRUE, onDamagedHeap);
	std::set_terminate(onTerminate);
	// (For a library with a C library of its own; the one of this program has the function below.)
	std::signal(SIGABRT, [](int) { endAborted(); });
	messagesBefore = qInstallMessageHandler(onMessage);
}

QString path() {
	return file ? *file : QString();
}

} // namespace crashlog

} // namespace nox

/** The list of what Windows calls when a thread starts is made of what the program has in this section. */
extern "C" __attribute__((section(".CRT$XLN"), used)) const PIMAGE_TLS_CALLBACK noxOnThread = nox::crashlog::onThread;

#ifndef NOX_CHECKS
/** The one of the C library shows a box and ends the program without a trace. All libraries of the program get this one. */
extern "C" [[noreturn]] void __cdecl abort() {
	nox::crashlog::endAborted();
}
#endif
