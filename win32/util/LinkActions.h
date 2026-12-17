/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef DCPLUSPLUS_WIN32_LINKACTIONS_H
#define DCPLUSPLUS_WIN32_LINKACTIONS_H

#include <dcpp/hash/value/MerkleTree.h>
#include <dwt/widgets/TextBox.h>
#include <dcpp/hash/value/Encoder.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/util/Util.h>
#include <dwt/forward.h>
#include <dwt/tstring.h>
namespace LinkActions {
void handleDblClicks(dwt::TextBoxBase* box);
void addHashItems(dwt::Menu* menu, const dcpp::TTHValue& tth, const dwt::tstring& filename, int64_t size);
void copyMagnet(const dcpp::TTHValue& hash, const dwt::tstring& file, int64_t size);
std::string makeMagnet(const dcpp::TTHValue& hash, const std::string& file, int64_t size);
/** Searches in the hub at hubUrl, or in every hub when that is empty. */
void searchAny(const dwt::tstring& search, const std::string& hubUrl = dcpp::Util::emptyString);
void searchHash(const dcpp::TTHValue& hash, const std::string& hubUrl = dcpp::Util::emptyString);
void searchHub(const dwt::tstring& url);
bool parseLink(const dwt::tstring& str, bool followExternal = true);
/** Opens a magnet link that was found in the hub at hubUrl, so that it is searched for there.
@return whether the link was a magnet link; other links are left to the caller. */
bool openMagnet(const dwt::tstring& str, std::string hubUrl);
void addSearchMenu(dwt::Menu* menu, dwt::tstring& searchText, const std::string& hash = dcpp::Util::emptyString,
	const std::string& hubUrl = dcpp::Util::emptyString);
inline bool checkTTH(const dwt::tstring& text) { return text.size() == 39 && dcpp::Encoder::isBase32(dcpp::Text::fromT(text)); }
}

#endif
