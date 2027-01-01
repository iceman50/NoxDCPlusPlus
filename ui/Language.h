/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The language of the windows. Most of their texts are the ones of the older Windows program, so its translations (ui/po) are used
// for them; a text that has none is shown in English, as there. The messages of the core come from gettext (dcpp/po).

#pragma once

#include <string>

#include <QString>

namespace nox {

/** Shows the windows, and the messages of the core, in the language the settings of this profile ask for, else in the one of the
desktop, as far as there is a translation. For the start of the program, before the core runs and before a window is made. */
void useLanguage(const QString& profileFolder);

/** The language the windows are in, as "de" or "pt_BR"; empty for English. */
QString currentLanguage();

/** The folder with the translations, with a slash at the end; empty when there is none. */
std::string languageFolder();

}
