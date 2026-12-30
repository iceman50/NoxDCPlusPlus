/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The language of a profile, for the Linux programs that host the core. The messages of the core come from gettext, which takes
// the language from the environment (LANGUAGE), and only a program that has one thread yet can change that safely: the setting
// is read from its file before the core starts.

#pragma once

#include <cstdlib>
#include <string>

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/io/xml/SimpleXML.h>

namespace nox {

/** What the settings of a profile ask for: a name as "de" or "pt_BR", "C" for English, nothing for the language of the system. */
inline std::string languageOfProfile(const std::string& folder) {
	try {
		dcpp::SimpleXML xml;
		xml.fromXML(dcpp::File(folder + "NoxDCPlusPlus.xml", dcpp::File::READ, dcpp::File::OPEN).read(), dcpp::SimpleXMLReader::FLAG_REPLACE_INVALID_UTF8);
		xml.resetCurrentChild();
		xml.stepIn();
		if(xml.findChild("Settings")) {
			xml.stepIn();
			if(xml.findChild("Language")) {
				return xml.getChildData();
			}
		}
	} catch(const dcpp::Exception&) {
		// No settings yet, or none that can be read: the core says so when it loads them.
	}
	return std::string();
}

/** Sets the language of the messages; with an empty name it is again the one the program was started with (which is also what a
program that is started by this one should get). */
inline void setMessageLanguage(const std::string& language) {
	static const char* const variable = std::getenv("LANGUAGE");
	static const std::string before = variable ? variable : "";
#ifdef _WIN32
	// (An empty one takes the variable away.)
	::_putenv_s("LANGUAGE", language.empty() ? before.c_str() : language.c_str());
#else
	if(!language.empty()) {
		::setenv("LANGUAGE", language.c_str(), 1);
	} else if(!before.empty()) {
		::setenv("LANGUAGE", before.c_str(), 1);
	} else {
		::unsetenv("LANGUAGE");
	}
#endif
}

} // namespace nox
