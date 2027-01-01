// Copyright (C) 2026 iceman50
#include "testbase.h"

#include <dcpp/hash/value/Encoder.h>
#include <dcpp/util/text/Text.h>
#include <dcpp/util/Util.h>

#include <algorithm>
#include <cstring>
#include <locale.h>

#ifndef _WIN32
#include <langinfo.h>
#include <stdlib.h>
#endif

using namespace dcpp;

TEST(testtext, test_tolower)
{
	Text::initialize();

	ASSERT_EQ("abcd1", Text::toLower("ABCd1"));

#ifdef _WIN32
	ASSERT_EQ(_T("abcd1"), Text::toLower(_T("ABCd1")));
#endif

	ASSERT_EQ('a', Text::toLower('A'));
}

TEST(testtext, test_trim_without_system_locale)
{
	string narrow = " \t\r\nvalue\f\v ";
	Util::trim(narrow);
	ASSERT_EQ("value", narrow);

	std::wstring wide = L" \t\r\nvalue\f\v ";
	Util::trim(wide);
	ASSERT_EQ(L"value", wide);
}

TEST(testtext, a_character_has_one_valid_form)
{
	const struct { const char* text; char32_t character; } valid[] = {
		{ "", 0 }, { "/", '/' }, { "\x7f", 0x7f }, { "\xc2\x80", 0x80 }, { "\xdf\xbf", 0x7ff }, { "\xe0\xa0\x80", 0x800 },
		{ "\xed\x9f\xbf", 0xd7ff }, { "\xee\x80\x80", 0xe000 }, { "\xef\xbf\xbd", 0xfffd }, { "\xef\xbf\xbf", 0xffff },
		{ "\xf0\x90\x80\x80", 0x10000 }, { "\xf4\x8f\xbf\xbf", 0x10ffff },
		// The lower 16 bits alone would be those of a surrogate or a null.
		{ "\xf0\x9d\xa0\x80", 0x1d800 }, { "\xf0\xad\xbf\xbf", 0x2dfff }, { "\xf0\xa0\x80\x80", 0x20000 }
	};
	for(auto& i: valid) {
		char32_t c = 1;
		EXPECT_EQ(std::max<int>(1, strlen(i.text)), Text::utf8ToCodePoint(i.text, c)) << static_cast<uint32_t>(i.character);
		EXPECT_EQ(static_cast<uint32_t>(i.character), static_cast<uint32_t>(c));
		EXPECT_TRUE(Text::validateUtf8(i.text)) << static_cast<uint32_t>(i.character);
	}

	const struct { const char* text; int bytes; } invalid[] = {
		// In more bytes than they need: null, "/", "\\", ".", U+007F, U+07FF, U+FFFF.
		{ "\xc0\x80", 2 }, { "\xc0\xaf", 2 }, { "\xc1\x9c", 2 }, { "\xc0\xae", 2 }, { "\xe0\x80\xaf", 3 }, { "\xf0\x80\x80\xaf", 4 },
		{ "\xc1\xbf", 2 }, { "\xe0\x9f\xbf", 3 }, { "\xf0\x8f\xbf\xbf", 4 },
		// Halves of surrogate pairs, numbers that are too large.
		{ "\xed\xa0\x80", 3 }, { "\xed\xbf\xbf", 3 }, { "\xf4\x90\x80\x80", 4 }, { "\xf7\xbf\xbf\xbf", 4 }, { "\xf8\x88\x80\x80\x80", 1 }, { "\xff", 1 },
		// Without the beginning or the end.
		{ "\x80", 1 }, { "\xbf\xbf", 1 }, { "\xc3", 1 }, { "\xe6\x97", 2 }, { "\xe6", 1 }, { "\xf0\x9f\x8e", 3 }, { "\xf0\x9f", 2 }, { "\xc3x", 1 },
		{ "\xe6\x97x", 2 }, { "\xc3\xc3\xa9", 1 }
	};
	for(auto& i: invalid) {
		char32_t c = 1;
		EXPECT_EQ(-i.bytes, Text::utf8ToCodePoint(i.text, c)) << Encoder::toBase32(reinterpret_cast<const uint8_t*>(i.text), strlen(i.text));
		EXPECT_EQ(0xfffdu, static_cast<uint32_t>(c));
		EXPECT_FALSE(Text::validateUtf8(i.text));
		EXPECT_EQ(string::npos, Text::toLower(string(i.text)).find_first_of("/\\.")) << i.bytes;
		// Whatever becomes of them, it is nothing that has a meaning in a path.
		EXPECT_EQ(string::npos, Text::sanitizeUtf8(i.text).find_first_of("/\\."));
	}
	// The end of the text counts, not a null in it.
	EXPECT_TRUE(Text::validateUtf8(string("a\0b", 3)));
	EXPECT_FALSE(Text::validateUtf8(string("a\0\x80", 3)));
	EXPECT_EQ(string::npos, Text::toLower("\xf0\xa0\x80\x80").find('\0'));
}

TEST(testtext, addresses_are_trimmed_without_cutting_a_letter)
{
	const string before = setlocale(LC_ALL, nullptr);
#ifdef _WIN32
	// In this one, the last bytes of the letters below are spaces.
	ASSERT_TRUE(setlocale(LC_ALL, ".1252"));
#endif
	for(const string address: { "dchub://hub.example.invalid/voil\xc3\xa0", "dchub://hub.example.invalid/\xc5\xa0", "\xe2\x80\x85.example.invalid", "x" }) {
		for(const string around: { "", " ", "\t\"", "<>\r\n\v\f " }) {
			auto url = around + address + around;
			Util::sanitizeUrl(url);
			EXPECT_EQ(address, url);
		}
	}
	for(string nothing: { "", " ", "<>", "\"\" \t" }) {
		Util::sanitizeUrl(nothing);
		EXPECT_EQ("", nothing);
	}
	setlocale(LC_ALL, before.c_str());
}

TEST(testtext, nmdc_text_uses_only_the_configured_charset)
{
	const string cp1251Nick("\xC2\xE0\xF1\xFF");               // "Vasya" in CP1251
	const string utf8Nick("\xD0\x92\xD0\xB0\xD1\x81\xD1\x8F"); // the same name in UTF-8

	EXPECT_TRUE(Text::isUtf8Charset("utf-8"));
	EXPECT_TRUE(Text::isUtf8Charset("UTF-8"));
	EXPECT_FALSE(Text::isUtf8Charset("1251 (ANSI - Cyrillic)"));
	EXPECT_FALSE(Text::isUtf8Charset("English_United States.1252"));
#ifdef _WIN32
	EXPECT_TRUE(Text::isUtf8Charset("65001 (UTF-8)"));
#endif

	// Valid UTF-8 on a CP1251 hub is still CP1251 text, so it cannot pose as the CP1251 nick.
	EXPECT_EQ(utf8Nick, Text::nmdcToUtf8(cp1251Nick, "1251 (ANSI - Cyrillic)"));
	EXPECT_NE(utf8Nick, Text::nmdcToUtf8(utf8Nick, "1251 (ANSI - Cyrillic)"));

	// UTF-8 hubs pass valid text through and replace invalid bytes.
	EXPECT_EQ(utf8Nick, Text::nmdcToUtf8(utf8Nick, "utf-8"));
	EXPECT_EQ("a\xEF\xBF\xBD" "b", Text::nmdcToUtf8("a\xFF" "b", "utf-8"));
#ifdef _WIN32
	EXPECT_EQ(utf8Nick, Text::nmdcToUtf8(utf8Nick, "65001 (UTF-8)"));
	EXPECT_EQ("a\xEF\xBF\xBD" "b", Text::nmdcToUtf8("a\xFF" "b", "65001 (UTF-8)"));
#endif
}

#ifndef _WIN32

// The name glibc gives the charset of the C locale has a number after a dot, which the Windows way of naming
// a code page also has: it must not be read as code page 4.
TEST(testtext, the_charset_of_the_c_locale_converts_plain_text)
{
	EXPECT_EQ("plain.txt", Text::fromUtf8("plain.txt", "ANSI_X3.4-1968"));
	EXPECT_EQ("plain.txt", Text::toUtf8("plain.txt", "ANSI_X3.4-1968"));
	EXPECT_EQ("plain.txt", Text::fromUtf8("plain.txt", "UTF-8"));
	EXPECT_EQ("caf\xC3\xA9", Text::fromUtf8("caf\xC3\xA9", "UTF-8"));
	EXPECT_EQ("caf\xC3\xA9", Text::toUtf8("caf\xE9", "ISO-8859-1"));
	EXPECT_EQ("caf\xE9", Text::fromUtf8("caf\xC3\xA9", "ISO-8859-1"));
	// The Windows names still map to the charsets iconv knows.
	EXPECT_EQ("caf\xC3\xA9", Text::toUtf8("caf\xE9", "1252 (ANSI - Latin I)"));
	EXPECT_EQ("caf\xC3\xA9", Text::toUtf8("caf\xE9", "English_United States.1252"));
}

// Names of files go through this where the system's charset is not UTF-8. What the charset doesn't have must leave
// a mark: without it, a folder ".X." in somebody's file list would become "..", the folder above the downloads.
TEST(testtext, characters_a_charset_lacks_do_not_go_missing)
{
	EXPECT_EQ("/x/._./._./y", Text::fromUtf8("/x/.\xE6\x97\xA5./.\xF0\x9F\x8E\xB5./y", "ISO-8859-1"));
	EXPECT_EQ("_", Text::fromUtf8("\xE6\x97\xA5", "ISO-8859-1"));
	EXPECT_EQ("caf\xE9_ caf\xE9", Text::fromUtf8("caf\xC3\xA9\xE6\x97\xA5 caf\xC3\xA9", "ISO-8859-1"));
	// Bytes that are no UTF-8, in the middle and at the end; also "/" and "." in two bytes.
	EXPECT_EQ("._.", Text::fromUtf8(".\xFF.", "ISO-8859-1"));
	EXPECT_EQ("a_", Text::fromUtf8("a\xE6\x97", "ISO-8859-1"));
	for(const char* hidden: { ".\xC0\xAE\xC0\xAFx", ".\xE0\x80\xAE\xE0\x80\xAFx" }) {
		const auto name = Text::fromUtf8(hidden, "ISO-8859-1");
		EXPECT_EQ(string::npos, name.find('/')) << name;
		EXPECT_EQ(string::npos, name.find("..")) << name;
	}
	EXPECT_EQ("a_b", Text::toUtf8("a\xFF" "b", "UTF-8"));
	// Longer than the room that is there at first, with a mark at every place where it can run out.
	for(size_t length = 1; length < 40; ++length) {
		EXPECT_EQ(string(length, '_'), Text::fromUtf8(string(length, '\xFF'), "ISO-8859-1"));
		EXPECT_EQ(string(length, 'x') + '_', Text::fromUtf8(string(length, 'x') + "\xE6\x97\xA5", "ISO-8859-1"));
	}
}

// A program with no locale set (a systemd service) must still read and write file names with accents.
TEST(testtext, a_program_without_a_locale_keeps_utf8_file_names)
{
	const char* oldAll = getenv("LC_ALL");
	const string saved = oldAll ? oldAll : "";
	setenv("LC_ALL", "C", 1);
	Text::initialize();

	const string name = "caf\xC3\xA9 \xE6\x97\xA5\xE6\x9C\xAC.txt";
	EXPECT_TRUE(Text::isUtf8Charset(Text::systemCharset)) << Text::systemCharset;
	EXPECT_EQ(name, Text::fromUtf8(name));
	EXPECT_EQ(name, Text::toUtf8(name));
	// Letters outside ASCII change case too (the character handling is that of a UTF-8 locale).
	if(string(nl_langinfo(CODESET)) == "UTF-8") {
		EXPECT_EQ("caf\xC3\xA9", Text::toLower("CAF\xC3\x89"));
	}

	if(oldAll) {
		setenv("LC_ALL", saved.c_str(), 1);
	} else {
		unsetenv("LC_ALL");
	}
	Text::initialize();
}

#endif
