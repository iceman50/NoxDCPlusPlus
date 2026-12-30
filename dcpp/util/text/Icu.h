/* Copyright (C) 2026 iceman50
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DCPLUSPLUS_DCPP_UTIL_TEXT_ICU_H
#define DCPLUSPLUS_DCPP_UTIL_TEXT_ICU_H

#include <optional>
#include <string>

#ifndef _WIN32

namespace dcpp {

/** What the program needs of ICU, the Unicode library, where Windows has functions of its own. The library is looked for when it is
needed, and the program is not linked with it: the names of its file and of its functions have its version in them, so a program
that is linked with it runs only where that very version is installed, and distributions change it once or twice a year. Qt brings
ICU along on every one of them. */
namespace icu {

/** The version of the ICU that was found, as in "76.1"; empty when there is none. */
std::string version();

/** Whether valid UTF-8 is in Unicode normalization form C; nothing when there is no ICU to ask. */
std::optional<bool> isNfc(const std::string& utf8);

} // namespace icu

} // namespace dcpp

#endif

#endif // !defined(DCPLUSPLUS_DCPP_UTIL_TEXT_ICU_H)
