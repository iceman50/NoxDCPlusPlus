/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// A hub can put half a million characters into one line. What is done with such a text takes the time of going through it some times,
// and not that of going through all that follows at each of its characters: that would keep a thread busy for minutes.

#include "testbase.h"

#include <chrono>
#include <functional>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/hub/NmdcHub.h>
#include <dcpp/hub/user_command/UserCommand.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/RichText.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/protocol/AdcCommand.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>

using namespace dcpp;

namespace {

const size_t MANY = 100 * 1000;

/** A piece of text, again and again. */
string many(const string& piece, size_t times = MANY) {
	string ret;
	ret.reserve(piece.size() * times);
	for(size_t i = 0; i < times; ++i) {
		ret += piece;
	}
	return ret;
}

/** What a text becomes, in far less time than the slow way takes (seconds to minutes; this takes some milliseconds). */
string quickly(const std::function<string ()>& make) {
	const auto start = std::chrono::steady_clock::now();
	auto ret = make();
	EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), 1.0);
	return ret;
}

string xml(string text, bool attribute, bool loading) {
	return SimpleXML::escape(text, attribute, loading);
}

string chat(const string& text) {
	Tagger tags(text);
	string scratch;
	ChatMessage::format(tags, scratch, "me");
	return tags.merge(scratch);
}

} // namespace

TEST(testlongtexts, texts_of_hubs) {
	EXPECT_EQ(many("$"), quickly([] { return NmdcHub::unescape(many("&#36;")); }));
	EXPECT_EQ(many("|&"), quickly([] { return NmdcHub::unescape(many("&#124;&amp;")); }));
	EXPECT_EQ(many("&#36;&amp;#36;&#124;"), quickly([] { return NmdcHub::escape(many("$&#36;|")); }));
	// One pass: what comes out is not looked at again.
	EXPECT_EQ("&#36;", NmdcHub::unescape("&amp;#36;"));
	EXPECT_EQ("&amp;amp;&amp;#36;&amp;#124;&", NmdcHub::escape("&amp;&#36;&#124;&"));

	EXPECT_EQ(many("\\s\\n\\\\"), quickly([] { return AdcCommand::escape(many(" \n\\"), false); }));
	EXPECT_EQ("a\\ b\\\\\\\n", AdcCommand::escape("a b\\\n", true));
}

TEST(testlongtexts, texts_in_xml) {
	EXPECT_EQ(many("&lt;&amp;&gt;"), quickly([] { return xml(many("<&>"), false, false); }));
	EXPECT_EQ(many("&apos;&quot;"), quickly([] { return xml(many("'\""), true, false); }));
	EXPECT_EQ("'\"", xml("'\"", false, false));
	EXPECT_EQ(many("<&>"), quickly([] { return xml(many("&lt;&amp;&gt;"), false, true); }));
	EXPECT_EQ(many("'\"&"), quickly([] { return xml(many("&apos;&quot;&"), true, true); }));
	EXPECT_EQ("&apos;&lt;", xml("&apos;&amp;lt;", false, true));
	EXPECT_EQ(many("a\r\n"), quickly([] { return xml(many("a\n"), false, true); }));
	EXPECT_EQ("a\r\nb\r\n\r\nc", xml("a\nb\r\n\nc", false, true));
	EXPECT_EQ("a\r\nb\nc", xml("a\r\nb\nc", false, true));
}

TEST(testlongtexts, texts_for_files) {
	EXPECT_EQ(many("a\r\n"), quickly([] { return Text::toDOS(many("a\n")); }));
	EXPECT_EQ("a\r\n\r\nb\r\n\r\nc\r\n", Text::toDOS("a\r\rb\n\r\nc\n"));
	EXPECT_EQ(L"a\r\nb", Text::toDOS(L"a\nb"));
	EXPECT_EQ("", Text::toDOS(string()));

	EXPECT_EQ(PATH_SEPARATOR_STR "a", quickly([] { return Util::validateFileName(many(PATH_SEPARATOR_STR ".") + PATH_SEPARATOR_STR "a"); }));
	EXPECT_EQ("a" PATH_SEPARATOR_STR "b", quickly([] { return Util::validateFileName("a" + many(PATH_SEPARATOR_STR) + "b"); }));
	// (The first two stay: they are the start of the name of another computer.)
	EXPECT_EQ(PATH_SEPARATOR_STR PATH_SEPARATOR_STR "a", Util::validateFileName(PATH_SEPARATOR_STR PATH_SEPARATOR_STR PATH_SEPARATOR_STR "a"));

	EXPECT_EQ(many("A b"), quickly([] { return Util::encodeURI(many("%41+b"), true); }));
	EXPECT_EQ(many("%2F+b"), quickly([] { return Util::encodeURI(many("/ b")); }));
	EXPECT_EQ("a\nb%", Util::encodeURI(Util::encodeURI("a\nb%"), true));

	ParamMap params;
	params["name"] = string("50% [of]");
	params["made"] = std::function<string ()>([] { return "%[name]"; });
	EXPECT_EQ(many("50% [of].", MANY / 10), quickly([&] { return Util::formatParams(many("%[name].%[none]", MANY / 10), params); }));
	// What a value has in it is no parameter.
	EXPECT_EQ("%[name] 50% [of]", Util::formatParams("%[made] %[name]", params));
}

TEST(testlongtexts, names_of_commands) {
	const auto name = many("/", 100000) + "a//b/c";
	const auto start = std::chrono::steady_clock::now();
	const UserCommand command(1, UserCommand::TYPE_RAW, UserCommand::CONTEXT_HUB, 0, name, "x", "", "");
	const UserCommand copy(command);
	EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), 1.0);
	EXPECT_EQ("c", copy.getDisplayName().back());
	EXPECT_EQ(StringList({ "a/b", "c" }), UserCommand(1, 0, 0, 0, "a//b/c", "", "", "").getDisplayName());
}

TEST(testlongtexts, chat) {
	SettingsManager::newInstance();
	EXPECT_EQ(many("a:"), quickly([] { return chat(many("a:")); }));
	EXPECT_EQ(many("&lt;"), quickly([] { return chat(many("<")); }));
	const auto links = quickly([] { return chat(many("x:y a://b ", MANY / 10)); });
	EXPECT_EQ(0U, links.find("x:y <a href=\"a://b\">a://b</a> x:y <a"));
	EXPECT_EQ(many("x:y <a href=\"a://b\">a://b</a> ", MANY / 10).size(), links.size());

	// The links of a message are links, however many: their names are shown for as many as people write.
	const auto magnets = quickly([] { return chat(many("magnet:?kt=a&dn=b ", MANY / 10)); });
	const auto count = [](const string& text, const string& what) {
		size_t ret = 0;
		for(auto i = text.find(what); i != string::npos; i = text.find(what, i + what.size())) {
			++ret;
		}
		return ret;
	};
	EXPECT_EQ(MANY / 10, count(magnets, "<a "));
	EXPECT_EQ(500U, count(magnets, "[b]"));
	EXPECT_EQ("<a href=\"magnet:?kt=a&amp;dn=b\">magnet:?kt=a&amp;dn=b</a> [b] a:b <a href=\"c://dd\">c://dd</a>", [&] {
		string scratch;
		Tagger tags("magnet:?kt=a&dn=b a:b c://dd");
		ChatMessage::format(tags, scratch, "me");
		return tags.merge(scratch);
	}());
	SettingsManager::deleteInstance();
}

/** What others write in the format of ADC RTF0: the longest text that is taken, made of one piece. */
TEST(testlongtexts, formatted_text) {
	const size_t size = 64 * 1024;
	const std::pair<const char*, const char*> texts[] = {
		{ "", "|a|b|\n|-|-|\n|c|d|\n\n" }, { "|a|b|\n|-|-|\n", "|c|d|\n" }, { "|a|\n|-|\n", "|b|\n" }, { "|a|\n|-|\n", "|b|c|d|e|f|g|h|i|j|k|\n" }, { "", "- a\n" },
		{ "", "- a\n  - b\n    - c\n" }, { "", "1. a\n" }, { "", "> a\n\nb\n\n" }, { "", ">" }, { "", "# a\n" }, { "", "---\n" }, { "", "*a* **b** " }, { "", "*a" }, { "", "**a*b" }, { "", "_a_ " },
		{ "", "~~a~~ " }, { "", "`a` " }, { "", "`" }, { "", "``` a" }, { "", "```\na\n```\n" }, { "", "&amp;" }, { "", "&#32;" }, { "", "[a](http://a.b) " }, { "", "[" }, { "", "[a](" }, { "", "![" },
		{ "", "![a](magnet:?xt=urn:tree:tiger:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA&xl=5&dn=a) " }, { "", "http://a.b " }, { "", "<" }, { "", "<a>" }, { "", "\\" }, { "", "a\n" }, { "", "    a\n" }, { "", "\n" },
		{ "", "[a]: b\n" }
	};
	for(const auto& [start, piece]: texts) {
		const auto text = start + many(piece, size / strlen(piece));
		const auto begin = std::chrono::steady_clock::now();
		// (Thousands of quotes inside each other are not shown as such.)
		EXPECT_EQ(RichText::parse(text, 256).valid, strcmp(piece, ">") != 0) << start << piece;
		EXPECT_LT(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(), 0.3) << start << piece;
	}
}
