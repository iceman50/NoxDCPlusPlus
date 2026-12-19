// Copyright (C) 2026 iceman50
#include "testbase.h"

#include <dcpp/util/text/Text.h>
#include <dcpp/util/Util.h>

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
