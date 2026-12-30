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

#include "stdinc.h"
#include <dcpp/util/text/Text.h>

#include <cmath>

#ifdef _WIN32
#include <dcpp/core/header/w.h>
#else
#include <errno.h>
#include <iconv.h>
#include <langinfo.h>
#include <strings.h>

#ifndef ICONV_CONST
 #define ICONV_CONST
#endif

#endif

#include <dcpp/util/Util.h>

namespace dcpp {

namespace Text {

using std::abs;

const string utf8 = "utf-8"; // optimization
const string replacementChar = "\xef\xbf\xbd";
string systemCharset;

#ifndef _WIN32
namespace {

/** The names C libraries give the charset of the C locale. */
bool isAsciiCharset(const char* charset) {
	return !charset || !*charset || strcasecmp(charset, "ANSI_X3.4-1968") == 0 || strcasecmp(charset, "ASCII") == 0
		|| strcasecmp(charset, "US-ASCII") == 0 || strcasecmp(charset, "646") == 0;
}

} // namespace
#endif

void initialize() {
	setlocale(LC_ALL, "");

#ifdef _WIN32
	char *ctype = setlocale(LC_CTYPE, NULL);
	if(ctype) {
		systemCharset = string(ctype);
	} else {
		dcdebug("Unable to determine the program's locale");
	}
#else
	// A program started with no locale (the C or POSIX locale, which is what a systemd service gets, for one)
	// has ASCII for its charset. File names are then not ASCII-only text but bytes, and nearly every Linux
	// file system holds them as UTF-8: a charset of ASCII would make every name with an accent unreadable.
	// Take a UTF-8 locale for the character handling (C.UTF-8 comes with glibc 2.35 and later) and call
	// the system charset UTF-8 whether or not that locale exists.
	if(isAsciiCharset(nl_langinfo(CODESET))) {
		setlocale(LC_CTYPE, "C.UTF-8");
	}
	systemCharset = string(nl_langinfo(CODESET));
	if(isAsciiCharset(systemCharset.c_str())) {
		systemCharset = "UTF-8";
	}
#endif
}

int getCodePage(const string& charset) {
#ifdef _WIN32
	const int systemCodePage = CP_ACP;
#else
	const int systemCodePage = 0;
#endif
	if(charset.empty())
		return systemCodePage;

	// Example: English_England.1252
	string::size_type pos = charset.find('.');
	if(pos != string::npos)
		return atoi(charset.c_str() + pos + 1);

	// Example: 1252 (ASCII Latin I)
	pos = charset.find(' ');
	if(pos != string::npos)
		return atoi(charset.substr(0, pos).c_str());

	// Check if there is any integer
	if(atoi(charset.c_str()) > 0)
		return atoi(charset.c_str());

	return systemCodePage;
}

#ifndef _WIN32
namespace {

/** Whether getCodePage reads the name the way Windows writes a code page: a number alone or followed by a space
and a description, or a locale name ending in a dot and a number. */
bool isWindowsCodePageName(const string& charset) {
	const auto allDigits = [](const string& text) {
		return !text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
	};
	if(charset.empty()) {
		return false;
	}
	if(charset[0] >= '0' && charset[0] <= '9') {
		return allDigits(charset.substr(0, charset.find(' ')));
	}
	const auto dot = charset.find('.');
	return dot != string::npos && allDigits(charset.substr(dot + 1));
}

/** The name iconv knows a charset by. The settings (and profiles made on Windows) name code pages the Windows
way, such as "1251 (ANSI - Cyrillic)"; names that iconv understands itself, such as "UTF-8" or "KOI8-R", pass
unchanged. */
string iconvCharset(const string& charset) {
	// Only the Windows names are turned into iconv's: "1251", "1251 (ANSI - Cyrillic)" or "English_England.1252".
	// A name that has a digit after a dot but is iconv's own, such as the "ANSI_X3.4-1968" of the C locale,
	// would otherwise become code page 4.
	if(!isWindowsCodePageName(charset)) {
		return charset;
	}
	const auto page = getCodePage(charset);
	if(page <= 0) {
		return charset;
	}
	if(page >= 28591 && page <= 28599) {
		return "ISO-8859-" + std::to_string(page - 28590);
	}
	switch(page) {
	case 65001: return "UTF-8";
	case 20127: return "ASCII";
	case 20866: return "KOI8-R";
	case 21866: return "KOI8-U";
	case 28603: return "ISO-8859-13";
	case 28605: return "ISO-8859-15";
	case 51932: return "EUC-JP";
	case 51936: return "GB2312";
	case 51949: return "EUC-KR";
	case 54936: return "GB18030";
	case 10000: return "MACINTOSH";
	default: return "CP" + std::to_string(page); // 437, 850, 866, 1250-1258, 932, 936, 949, 950 and so on
	}
}

} // namespace
#endif

int utf8ToCodePoint(const char* str, char32_t& c) noexcept {
	const auto first = static_cast<uint8_t>(str[0]);
	if(first < 0x80) {                         // 0xxx xxxx
		c = first;
		return 1;
	}

	c = 0xfffd;
	if(first < 0xc0 || first >= 0xf8) {        // 10xx xxxx (the middle of a character) or 1111 1xxx
		return -1;
	}

	const int bytes = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
	char32_t value = first & (0x7f >> bytes);
	for(int i = 1; i < bytes; ++i) {
		// The null at the end of the text is no 10xx xxxx either, so nothing behind it is read.
		const auto next = static_cast<uint8_t>(str[i]);
		if((next & 0xc0) != 0x80) {
			return -i;
		}
		value = (value << 6) | (next & 0x3f);
	}

	// A character has one valid form, the shortest: a "/" or "." in more bytes than it needs would get past
	// everything that looks for one.
	const char32_t least = bytes == 2 ? 0x80 : bytes == 3 ? 0x800 : 0x10000;
	if(value < least || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) {
		return -bytes;
	}

	c = value;
	return bytes;
}

void wcToUtf8(wchar_t c, string& str) {
	// https://tools.ietf.org/html/rfc3629#section-3
	if(c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
		// Invalid UTF-8 code point
		// REPLACEMENT CHARACTER: https://www.fileformat.info/info/unicode/char/0fffd/index.htm
		wcToUtf8(0xfffd, str);
	} else if(c >= 0x10000) {
		str += (char)(0x80 | 0x40 | 0x20 | 0x10 | (c >> 18));
		str += (char)(0x80 | ((c >> 12) & 0x3f));
		str += (char)(0x80 | ((c >> 6) & 0x3f));
		str += (char)(0x80 | (c & 0x3f));
	} else if(c >= 0x0800) {
		str += (char)(0x80 | 0x40 | 0x20 | (c >> 12));
		str += (char)(0x80 | ((c >> 6) & 0x3f));
		str += (char)(0x80 | (c & 0x3f));
	} else if(c >= 0x0080) {
		str += (char)(0x80 | 0x40 | (c >> 6));
		str += (char)(0x80 | (c & 0x3f));
	} else {
		str += (char)c;
	}
}

const string& acpToUtf8(const string& str, string& tmp, const string& fromCharset) noexcept {
	wstring wtmp;
	return wideToUtf8(acpToWide(str, wtmp, fromCharset), tmp);
}

const wstring& acpToWide(const string& str, wstring& tmp, const string& fromCharset) noexcept {
	if(str.empty())
		return Util::emptyStringW;
#ifdef _WIN32
	int n = MultiByteToWideChar(getCodePage(fromCharset), MB_PRECOMPOSED, str.c_str(), (int)str.length(), NULL, 0);
	if(n == 0) {
		return Util::emptyStringW;
	}

	tmp.resize(n);
	n = MultiByteToWideChar(getCodePage(fromCharset), MB_PRECOMPOSED, str.c_str(), (int)str.length(), &tmp[0], n);
	if(n == 0) {
		return Util::emptyStringW;
	}
	return tmp;
#else
	size_t rv;
	wchar_t wc;
	const char *src = str.c_str();
	size_t n = str.length() + 1;

	tmp.clear();
	tmp.reserve(n);

	while(n > 0) {
		rv = mbrtowc(&wc, src, n, NULL);
		if(rv == 0 || rv == (size_t)-2) {
			break;
		} else if(rv == (size_t)-1) {
			tmp.push_back(L'_');
			++src;
			--n;
		} else {
			tmp.push_back(wc);
			src += rv;
			n -= rv;
		}
	}
	return tmp;
#endif
}

const string& wideToUtf8(const wstring& str, string& tgt) noexcept {
	if(str.empty()) {
		return Util::emptyString;
	}
#ifdef _WIN32
	int size = 0;
	tgt.resize( str.length() * 2 );

	while( ( size = WideCharToMultiByte(CP_UTF8, 0, str.c_str(), str.length(), &tgt[0], tgt.length(), NULL, NULL) ) == 0 ){
		if( GetLastError() == ERROR_INSUFFICIENT_BUFFER )
			tgt.resize( tgt.size() * 2 );
		else
			break;
	}
	
	tgt.resize( size );
	return tgt;
#else
	string::size_type n = str.length();
	tgt.clear();
	for(string::size_type i = 0; i < n; ++i) {
		wcToUtf8(str[i], tgt);
	}
	return tgt;
#endif
}

const string& wideToAcp(const wstring& str, string& tmp, const string& toCharset) noexcept {
	if(str.empty())
		return Util::emptyString;
#ifdef _WIN32
	int n = WideCharToMultiByte(getCodePage(toCharset), 0, str.c_str(), (int)str.length(), NULL, 0, NULL, NULL);
	if(n == 0) {
		return Util::emptyString;
	}

	tmp.resize(n);
	n = WideCharToMultiByte(getCodePage(toCharset), 0, str.c_str(), (int)str.length(), &tmp[0], n, NULL, NULL);
	if(n == 0) {
		return Util::emptyString;
	}
	return tmp;
#else
	const wchar_t* src = str.c_str();
	int n = wcsrtombs(NULL, &src, 0, NULL);
	if(n < 1) {
		return Util::emptyString;
	}
	src = str.c_str();
	tmp.resize(n);
	n = wcsrtombs(&tmp[0], &src, n, NULL);
	if(n < 1) {
		return Util::emptyString;
	}
	return tmp;
#endif
}

bool validateUtf8(const string& str) noexcept {
	string::size_type i = 0;
	while(i < str.length()) {
		char32_t dummy;
		int j = utf8ToCodePoint(&str[i], dummy);
		if(j < 0)
			return false;
		i += j;
	}
	return true;
}

string sanitizeUtf8(const string& str) noexcept {
	return wideToUtf8(utf8ToWide(str));
}

bool isUtf8Charset(const string& charset) noexcept {
	string tmp;
	if(charset == utf8 || toLower(charset, tmp) == utf8) {
		return true;
	}
#ifdef _WIN32
	// CP_ACP covers the system locale (and unrecognized names); it is UTF-8 when Windows is set to
	// use UTF-8 for non-Unicode programs.
	const auto codePage = static_cast<UINT>(getCodePage(charset));
	return codePage == CP_UTF8 || (codePage == CP_ACP && GetACP() == CP_UTF8);
#else
	return iconvCharset(charset) == "UTF-8";
#endif
}

string nmdcToUtf8(const string& str, const string& charset) {
	if(isUtf8Charset(charset)) {
		// Decoding UTF-8 through acpToUtf8 would pass MB_PRECOMPOSED, which Windows does not
		// accept for code page 65001.
		return validateUtf8(str) ? str : sanitizeUtf8(str);
	}
	return toUtf8(str, charset);
}

size_t directionalFormattingLength(const string& str, size_t pos) noexcept {
	if(pos + 2 >= str.size() || static_cast<uint8_t>(str[pos]) != 0xe2)
		return 0;
	const auto b1 = static_cast<uint8_t>(str[pos + 1]), b2 = static_cast<uint8_t>(str[pos + 2]);
	if(b1 == 0x80 && b2 >= 0xaa && b2 <= 0xae) return 3; // U+202A-U+202E: embeddings, overrides, pop
	if(b1 == 0x81 && b2 >= 0xa6 && b2 <= 0xa9) return 3; // U+2066-U+2069: isolates, pop
	return 0;
}

size_t lineBreakLength(const string& str, size_t pos) noexcept {
	if(pos >= str.size())
		return 0;
	const auto b0 = static_cast<uint8_t>(str[pos]);
	if(b0 == '\r')
		return pos + 1 < str.size() && str[pos + 1] == '\n' ? 2 : 1;
	if(b0 == '\n' || b0 == '\v' || b0 == '\f')
		return 1;
	if(b0 == 0xc2 && pos + 1 < str.size() && static_cast<uint8_t>(str[pos + 1]) == 0x85)
		return 2; // NEL
	if(b0 == 0xe2 && pos + 2 < str.size() && static_cast<uint8_t>(str[pos + 1]) == 0x80 &&
		(static_cast<uint8_t>(str[pos + 2]) == 0xa8 || static_cast<uint8_t>(str[pos + 2]) == 0xa9))
		return 3; // U+2028 LINE SEPARATOR, U+2029 PARAGRAPH SEPARATOR
	return 0;
}

string toDisplayName(const string& str) {
	string ret;
	ret.reserve(str.size());
	for(size_t i = 0; i < str.size();) {
		const auto b0 = static_cast<uint8_t>(str[i]);
		size_t length = 0;
		if(b0 < 0x20 || b0 == 0x7f) {
			length = lineBreakLength(str, i);
			if(!length) length = 1;
		} else if(b0 == 0xc2 && i + 1 < str.size() && static_cast<uint8_t>(str[i + 1]) >= 0x80 &&
			static_cast<uint8_t>(str[i + 1]) <= 0x9f) {
			length = 2; // C1 controls U+0080-U+009F, NEL among them
		} else {
			length = directionalFormattingLength(str, i);
			if(!length) length = lineBreakLength(str, i);
		}
		if(length) {
			ret += replacementChar;
			i += length;
		} else {
			ret += str[i++];
		}
	}
	return ret;
}

string normalizeLineBreaks(const string& str) {
	string ret;
	ret.reserve(str.size());
	for(size_t i = 0; i < str.size();) {
		if(const auto length = lineBreakLength(str, i)) {
			ret += '\n';
			i += length;
		} else {
			ret += str[i++];
		}
	}
	return ret;
}

const string& utf8ToAcp(const string& str, string& tmp, const string& toCharset) noexcept {
	wstring wtmp;
	return wideToAcp(utf8ToWide(str, wtmp), tmp, toCharset);
}

const wstring& utf8ToWide(const string& str, wstring& tgt) noexcept {
#ifdef _WIN32
	int size = 0;
	tgt.resize( str.length()+1 );
	while( ( size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), str.length(), &tgt[0], (int)tgt.length()) ) == 0 ){
		if( GetLastError() == ERROR_INSUFFICIENT_BUFFER ) {
			tgt.resize( tgt.size()*2 );
		} else {
			break;
		}

	}
	tgt.resize( size );
	return tgt;
#else 
	tgt.clear();
	tgt.reserve(str.length());
	string::size_type n = str.length();
	for(string::size_type i = 0; i < n; ) {
		// As on Windows, whose conversion puts U+FFFD, "REPLACEMENT CHARACTER", where the bytes are no UTF-8.
		char32_t c;
		i += abs(utf8ToCodePoint(str.c_str() + i, c));
		tgt += static_cast<wchar_t>(c);
	}
	return tgt;
#endif
}

wchar_t toLower(wchar_t c) noexcept {
#ifdef _WIN32
	return LOWORD(CharLowerW(reinterpret_cast<LPWSTR>(MAKELONG(c, 0))));
#else
	return (wchar_t)towlower(c);
#endif
}

const wstring& toLower(const wstring& str, wstring& tmp) noexcept {
	if(str.empty())
		return Util::emptyStringW;
	tmp.clear();
	tmp.reserve(str.length());
	for(auto& i: str) {
		tmp += toLower(i);
	}
	return tmp;
}

const string& toLower(const string& str, string& tmp) noexcept {
	if(str.empty())
		return Util::emptyString;
	tmp.reserve(str.length());
	const char* end = &str[0] + str.length();
	for(const char* p = &str[0]; p < end;) {
		char32_t c;
		int n = utf8ToCodePoint(p, c);
		if(n < 0) {
			tmp += '_';
			p += abs(n);
		} else {
			p += n;
			// Where wchar_t has 16 bits this cuts off the rest of a character beyond U+FFFF. That stays: the
			// identities of the users of NMDC hubs, which favorites and the queue keep, are made of the result.
			// Only a null, which would end the text, must not come of it.
			const auto wide = static_cast<wchar_t>(c);
			wcToUtf8(!wide && c ? static_cast<wchar_t>(0xfffd) : toLower(wide), tmp);
		}
	}
	return tmp;
}

const string& toUtf8(const string& str, const string& fromCharset, string& tmp) noexcept {
	if(str.empty()) {
		return str;
	}

#ifdef _WIN32
	if (fromCharset == utf8 || toLower(fromCharset, tmp) == utf8) {
		return str;
	}

	return acpToUtf8(str, tmp, fromCharset);
#else
	return convert(str, tmp, fromCharset, utf8);
#endif
}

const string& fromUtf8(const string& str, const string& toCharset, string& tmp) noexcept {
	if(str.empty()) {
		return str;
	}

#ifdef _WIN32
	if (toCharset == utf8 || toLower(toCharset, tmp) == utf8) {
		return str;
	}

	return utf8ToAcp(str, tmp, toCharset);
#else
	return convert(str, tmp, utf8, toCharset);
#endif
}

const string& convert(const string& str, string& tmp, const string& fromCharset, const string& toCharset) noexcept {
	if(str.empty())
		return str;

#ifdef _WIN32
	if (Util::stricmp(fromCharset, toCharset) == 0)
		return str;
	if(toCharset == utf8 || toLower(toCharset, tmp) == utf8)
		return acpToUtf8(str, tmp);
	if(fromCharset == utf8 || toLower(fromCharset, tmp) == utf8)
		return utf8ToAcp(str, tmp);
#else
	// Initialize the converter
	iconv_t cd = iconv_open(iconvCharset(toCharset).c_str(), iconvCharset(fromCharset).c_str());
	if (cd != (iconv_t)-1) {
		size_t rv;
		size_t len = str.length() * 2; // optimization
		size_t inleft = str.length();
		size_t outleft = len;
		tmp.resize(len);
		const char *inbuf = str.data();
		char *outbuf = (char *)tmp.data();

		const bool ofUtf8 = isUtf8Charset(fromCharset);
		while (inleft > 0) {
			rv = iconv(cd, (ICONV_CONST char **)&inbuf, &inleft, &outbuf, &outleft);
			if (rv == (size_t)-1) {
				if (errno != E2BIG) {
					// Bytes that are no text in the one charset, or a character that the other one doesn't have: "_"
					// takes its place. It must not just go missing: a folder named "." + such a character + "."
					// would become "..", the folder above.
					const char* mark = "_";
					size_t markleft = 1;
					if (iconv(cd, (ICONV_CONST char **)&mark, &markleft, &outbuf, &outleft) != (size_t)-1 || errno != E2BIG) {
						do {
							++inbuf;
							--inleft;
						} while (ofUtf8 && inleft > 0 && (static_cast<uint8_t>(*inbuf) & 0xc0) == 0x80);
						continue;
					}
				}
				const size_t used = outbuf - tmp.data();
				len *= 2;
				tmp.resize(len);
				outbuf = (char *)tmp.data() + used;
				outleft = len - used;
			}
		}
		iconv_close(cd);
		if (outleft > 0) {
			tmp.resize(len - outleft);
		}
		return tmp;
	}
#endif
	// We don't know how to convert arbitrary charsets
	dcdebug("Unknown conversion from %s to %s\n", fromCharset.c_str(), toCharset.c_str());
	return Util::emptyString;
}
} // namespace Text

namespace {
	/** Mac (\r) and Unix (\n) line breaks as those of DOS. */
	template<typename string_t>
	string_t dosLineBreaks(const string_t& text) {
		string_t ret;
		ret.reserve(text.size() + 64);
		for(size_t i = 0; i < text.size(); ++i) {
			const auto c = text[i];
			if(c == '\n' && (i == 0 || text[i - 1] != '\r')) {
				ret += '\r';
			}
			ret += c;
			if(c == '\r' && (i + 1 == text.size() || text[i + 1] != '\n')) {
				ret += '\n';
			}
		}
		return ret;
	}
}

string Text::toDOS(const string& text) {
	return dosLineBreaks(text);
}

wstring Text::toDOS(const wstring& text) {
	return dosLineBreaks(text);
}

} // namespace dcpp
