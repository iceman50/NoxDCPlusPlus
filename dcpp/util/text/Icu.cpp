/* Copyright (C) 2026 iceman50
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "stdinc.h"

#include <dcpp/util/text/Icu.h>

#ifndef _WIN32

#include <dlfcn.h>

#include <cstdint>
#include <vector>

namespace dcpp {
namespace icu {

namespace {

// The versions that are looked for: 59 is the first one whose characters are char16_t; the last one is far away.
const int OldestMajor = 59;
const int NewestMajor = 150;

/** The functions of the library. Their types are those of its headers (UErrorCode is an enumeration, where 0 is success and what is
above it a failure; UChar is char16_t; UBool is int8_t), which are part of its stable C interface. */
class Library {
public:
	Library() {
		// The one that is in the program already (that of Qt), before another one is brought in.
		for(const int mode: { RTLD_LAZY | RTLD_LOCAL | RTLD_NOLOAD, RTLD_LAZY | RTLD_LOCAL }) {
			for(int major = NewestMajor; major >= OldestMajor; --major) {
				if(auto* library = dlopen(("libicuuc.so." + std::to_string(major)).c_str(), mode)) {
					if(load(library, "_" + std::to_string(major)) || load(library, "")) {
						return; // (for as long as the program runs)
					}
					dlclose(library);
				}
			}
		}
	}

	bool found() const { return getVersion && getNfc && fromUtf8 && isNormalized; }

	void (*getVersion)(uint8_t version[4]) = nullptr;
	const void* (*getNfc)(int* status) = nullptr;
	char16_t* (*fromUtf8)(char16_t* to, int32_t room, int32_t* length, const char* from, int32_t size, int* status) = nullptr;
	int8_t (*isNormalized)(const void* form, const char16_t* text, int32_t length, int* status) = nullptr;

private:
	bool load(void* library, const std::string& suffix) {
		const auto find = [&](auto& function, const char* name) {
			function = reinterpret_cast<std::decay_t<decltype(function)>>(dlsym(library, (name + suffix).c_str()));
		};
		find(getVersion, "u_getVersion");
		find(getNfc, "unorm2_getNFCInstance");
		find(fromUtf8, "u_strFromUTF8");
		find(isNormalized, "unorm2_isNormalized");
		return found();
	}
};

const Library& library() {
	static const Library loaded;
	return loaded;
}

} // namespace

std::string version() {
	if(!library().found()) {
		return std::string();
	}
	uint8_t parts[4] = { };
	library().getVersion(parts);
	return std::to_string(parts[0]) + "." + std::to_string(parts[1]);
}

std::optional<bool> isNfc(const std::string& utf8) {
	if(!library().found()) {
		return std::nullopt;
	}
	int status = 0;
	const auto* nfc = library().getNfc(&status);
	// UTF-16 never takes more code units than UTF-8 takes bytes.
	std::vector<char16_t> wide(utf8.size() + 1);
	int32_t length = 0;
	if(status <= 0) {
		library().fromUtf8(wide.data(), static_cast<int32_t>(wide.size()), &length, utf8.data(), static_cast<int32_t>(utf8.size()), &status);
	}
	if(status > 0) {
		return false;
	}
	const auto normalized = library().isNormalized(nfc, wide.data(), length, &status);
	return status <= 0 && normalized;
}

} // namespace icu
} // namespace dcpp

#endif
