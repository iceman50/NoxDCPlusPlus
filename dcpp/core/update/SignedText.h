/*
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

#ifndef DCPLUSPLUS_DCPP_SIGNED_TEXT_H
#define DCPLUSPLUS_DCPP_SIGNED_TEXT_H

#include <optional>
#include <string>

namespace dcpp {

using std::string;

/** A text file whose last line is a signature (Ed25519) of everything before it: <!-- signature: BASE64 -->. The key that signs it is not on the
 * server that the file comes from, so whoever gets hold of that server can't change the file. */
struct SignedText {
	/** What the signature is for. */
	string body;
	/** In base 64. */
	string signature;

	/** Nothing when the last line is no signature. */
	static std::optional<SignedText> split(const string& text);
	/** @param publicKey the public half of the key, in base 64 */
	bool signedWith(const string& publicKey) const;
};

} // namespace dcpp

#endif
