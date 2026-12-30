// Copyright (C) 2026 iceman50
// The ASCII fast paths in Util::stricmp/strnicmp, Util::findSubString, noCaseStringHash and StringSearch::match
// must give exactly the results of the simple algorithms here, which look at whole texts, character by character;
// also for texts that are no UTF-8, and without reading anything behind them.
#include "testbase.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

#include <dcpp/util/Util.h>
#include <dcpp/util/text/StringSearch.h>
#include <dcpp/util/text/Text.h>

using namespace dcpp;

namespace {

typedef std::vector<char32_t> Characters;

char32_t referenceLower(char32_t c) {
	return sizeof(wchar_t) == 2 && c > 0xffff ? c : static_cast<char32_t>(Text::toLower(static_cast<wchar_t>(c)));
}

/** The characters of a text in lower case, and where in the text each one begins. A byte that is no UTF-8 is like
nothing but itself. */
Characters characters(const string& text, std::vector<size_t>* begins = nullptr) {
	Characters ret;
	for(size_t i = 0; i < text.size();) {
		char32_t c = 0;
		const auto bytes = Text::utf8ToCodePoint(text.c_str() + i, c);
		if(begins) begins->push_back(i);
		ret.push_back(bytes < 0 ? 0x110000 + static_cast<uint8_t>(text[i]) : referenceLower(c));
		i += bytes < 0 ? 1 : static_cast<size_t>(bytes);
	}
	return ret;
}

int referenceCompare(const Characters& a, const Characters& b) {
	return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end()) ? -1 :
		std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end()) ? 1 : 0;
}

/** As much of the text as a comparison of n bytes takes in: a character that n cuts through counts whole. */
string firstBytes(const string& text, size_t n) {
	std::vector<size_t> begins;
	characters(text, &begins);
	const auto next = std::lower_bound(begins.begin(), begins.end(), n);
	return next == begins.end() ? text : text.substr(0, *next);
}

size_t referenceHash(const string& s) {
	size_t x = 0;
	for(auto c: characters(s)) {
		x = x * 31 + c;
	}
	return x;
}

size_t referenceFind(const string& text, const string& pattern) {
	std::vector<size_t> begins;
	const auto t = characters(text, &begins), p = characters(pattern);
	for(size_t i = 0; i + p.size() <= t.size(); ++i) {
		// The search counts in bytes: it does not look where fewer bytes are left than the pattern has.
		if(text.size() - begins[i] >= pattern.size() && std::equal(p.begin(), p.end(), t.begin() + i)) {
			return begins[i];
		}
	}
	return string::npos;
}

/** A text in a block of memory of its exact size: a tool that watches memory reports every byte read beyond it. */
class Exact {
public:
	explicit Exact(const string& text) : data(new char[text.size() + 1]) { memcpy(data.get(), text.c_str(), text.size() + 1); }
	const char* get() const { return data.get(); }
private:
	std::unique_ptr<char[]> data;
};

bool referenceMatch(const string& pattern, const string& text) {
	const auto lower = Text::toLower(text);
	return lower.find(pattern) != string::npos;
}

int sign(int value) {
	return (value > 0) - (value < 0);
}

// Names mixing ASCII (both cases), accented and Turkish letters, other scripts, and invalid UTF-8.
string randomName(std::mt19937& rng) {
	static const char* const pieces[] = {
		"a", "B", "z", "Z", "0", "9", " ", "-", ".", "_", "[", "@", "`", "{", "~",
		"I", "i", "\xC4\xB0" /* İ */, "\xC4\xB1" /* ı */, "\xC3\x89" /* É */, "\xC3\xA9" /* é */,
		"\xC3\x84" /* Ä */, "\xC3\xA4" /* ä */, "\xCE\xA3" /* Σ */, "\xCF\x83" /* σ */,
		"\xE6\x97\xA5" /* 日 */, "\xF0\x9F\x8E\xB5" /* 🎵 */, "\xEF\x8E\xB5" /* U+F3B5, the end of 🎵 */,
		"\xF0\xA0\x80\x80" /* U+20000 */, "\xE2\x84\xAA" /* U+212A, k with three bytes */, "\xC2\xAD" /* U+00AD, weighs nothing */,
		"\xEF\xBF\xBD" /* U+FFFD */, "\xFF" /* invalid */, "\xC3" /* truncated */, "\xB1" /* a stray byte */,
		"\xC0\x80" /* null in two bytes */, "\xE0\x80\x80" /* and in three */, "\xED\xA0\x80" /* half a surrogate pair */,
	};
	std::uniform_int_distribution<size_t> length(0, 12), piece(0, sizeof(pieces) / sizeof(pieces[0]) - 1);
	string name;
	for(auto n = length(rng); n > 0; --n) {
		name += pieces[piece(rng)];
	}
	return name;
}

}

TEST(StringCompare, comparisons_agree_with_those_of_whole_texts) {
	std::mt19937 rng(12345);
	for(int i = 0; i < 20000; ++i) {
		auto a = randomName(rng);
		auto b = (i % 4 == 0) ? a : randomName(rng);
		if(i % 7 == 0) {
			// Same text in another case.
			b = Text::toLower(a);
		} else if(i % 7 == 1) {
			// One is the beginning of the other.
			b = a + randomName(rng);
		}
		const Exact exactA(a), exactB(b);
		const auto expected = referenceCompare(characters(a), characters(b));
		ASSERT_EQ(expected, sign(Util::stricmp(exactA.get(), exactB.get()))) << a << " | " << b;
		ASSERT_EQ(-expected, sign(Util::stricmp(exactB.get(), exactA.get()))) << a << " | " << b;

		const auto n = std::uniform_int_distribution<size_t>(0, a.size() + 2)(rng);
		const auto beginning = firstBytes(a, n);
		const auto common = characters(beginning), other = characters(b);
		const auto cut = n <= a.size() && other.size() > common.size() ? Characters(other.begin(), other.begin() + common.size()) : other;
		ASSERT_EQ(referenceCompare(common, cut), sign(Util::strnicmp(exactA.get(), exactB.get(), n))) << a << " | " << b << " | " << n;

		ASSERT_EQ(referenceHash(a), noCaseStringHash()(a)) << a;
		if(expected == 0) {
			ASSERT_EQ(noCaseStringHash()(a), noCaseStringHash()(b)) << a << " | " << b;
		}
	}
}

TEST(StringCompare, a_text_ends_where_its_null_is) {
	// The null is followed by what a comparison that has passed it would take for more of the same text.
	const char ended[] = "a\0\xB1\xB1\xB1\xB1";
	for(const char* longer: { "a\xB1\xB1\xB1\xB1", "a\xFF", "a\xC0\x80", "a\xE0\x80\x80", "a\xF0\xA0\x80\x80", "a\xC2\xAD", "a\xE2\x80\x8B", "aa" }) {
		EXPECT_LT(0, Util::stricmp(longer, ended)) << longer;
		EXPECT_GT(0, Util::stricmp(ended, longer)) << longer;
		EXPECT_LT(0, Util::strnicmp(longer, ended, strlen(longer))) << longer;
		EXPECT_GT(0, Util::strnicmp(ended, longer, strlen(longer))) << longer;
		EXPECT_EQ(0, Util::strnicmp(longer, ended, 1)) << longer;
		EXPECT_LT(0, compare(longer, ended)) << longer;
		EXPECT_GT(0, compare(ended, longer)) << longer;
	}
	EXPECT_EQ(0, Util::stricmp(ended, "A"));
	EXPECT_EQ(0, compare(ended, "a"));
}

TEST(StringCompare, characters_beyond_16_bits_are_not_cut) {
	// U+1F3B5 and U+F3B5 have the same lower 16 bits; those of U+20000 are zero.
	EXPECT_NE(0, Util::stricmp("\xF0\x9F\x8E\xB5", "\xEF\x8E\xB5"));
	EXPECT_NE(0, Util::stricmp("\xF0\xA0\x80\x80", ""));
	EXPECT_EQ(0, Util::stricmp("x\xF0\x9F\x8E\xB5", "X\xF0\x9F\x8E\xB5"));
	// Broken bytes are neither each other nor the character that stands for them when they are shown.
	EXPECT_NE(0, Util::stricmp("\xFF", "\xFE"));
	EXPECT_NE(0, Util::stricmp("\xFF", "\xEF\xBF\xBD"));
	EXPECT_EQ(0, Util::stricmp("x\xFF", "X\xFF"));
	EXPECT_FALSE(StringSearch("\xF0\xA0\x80\x80").match("any other text"));
	EXPECT_TRUE(StringSearch("\xF0\xA0\x80\x80").match("with \xF0\xA0\x80\x80 in it"));
}

TEST(StringCompare, comparison_for_lists_is_an_order) {
	Text::initialize();
	std::mt19937 rng(2468);
	std::vector<string> names;
	for(int i = 0; i < 150; ++i) {
		names.push_back(randomName(rng));
	}
	for(auto& a: names) {
		const Exact exactA(a);
		EXPECT_EQ(0, compare(exactA.get(), a.c_str()));
		for(auto& b: names) {
			const Exact exactB(b);
			ASSERT_EQ(sign(compare(exactA.get(), exactB.get())), -sign(compare(exactB.get(), exactA.get()))) << a << " | " << b;
		}
	}
	// An order that contradicts itself would not be the same from another beginning.
	auto other = names;
	std::shuffle(other.begin(), other.end(), rng);
	const auto before = [](const string& a, const string& b) {
		const auto order = compare(a, b);
		return order ? order < 0 : a < b;
	};
	std::sort(names.begin(), names.end(), before);
	std::sort(other.begin(), other.end(), before);
	EXPECT_EQ(names, other);
}

TEST(StringCompare, finding_a_part_agrees_with_whole_texts) {
	std::mt19937 rng(97531);
	for(int i = 0; i < 20000; ++i) {
		const auto text = randomName(rng) + randomName(rng);
		string part = randomName(rng);
		if(i % 3 == 0 && text.size() > 2) {
			const auto start = std::uniform_int_distribution<size_t>(0, text.size() - 1)(rng);
			part = text.substr(start, std::uniform_int_distribution<size_t>(1, text.size() - start)(rng));
		}
		if(part.empty()) {
			continue;
		}
		ASSERT_EQ(referenceFind(text, part), Util::findSubString(text, part)) << text << " | " << part;
	}

	// Each character of this text takes more bytes than the one of the pattern that it equals: the text ends first.
	const string text(string("a") + "\xE0\x80\x80" "\xE0\x80\x80" "\xE0\x80\x80");
	EXPECT_EQ(string::npos, Util::findSubString(text, "a" + string(9, '\xB1')));
	EXPECT_EQ(2u, Util::findSubString("x The.MATRIX", "the.matrix"));
	EXPECT_EQ(string::npos, Util::findSubString("abc", "abcd"));
	EXPECT_EQ(string::npos, Util::findSubString("abc", "a", 1));
}

TEST(StringCompare, string_search_agrees_with_lowercase_find) {
	std::mt19937 rng(54321);
	for(int i = 0; i < 20000; ++i) {
		const auto text = randomName(rng) + randomName(rng);
		string term = randomName(rng);
		if(i % 3 == 0 && text.size() > 2) {
			// A piece of the text itself, in another case.
			const auto start = std::uniform_int_distribution<size_t>(0, text.size() - 1)(rng);
			term = text.substr(start, std::uniform_int_distribution<size_t>(1, text.size() - start)(rng));
		}
		const StringSearch search(term);
		ASSERT_EQ(referenceMatch(search.getPattern(), text), search.match(text)) << term << " | " << text;
	}
	EXPECT_TRUE(StringSearch("matrix").match("The.MATRIX.1999.mkv"));
	EXPECT_TRUE(StringSearch("\xC3\xA9t\xC3\xA9").match("L'\xC3\x89T\xC3\x89 indien"));
	EXPECT_FALSE(StringSearch("summer").match("winter.flac"));
	EXPECT_TRUE(StringSearch("").match("anything"));
}
