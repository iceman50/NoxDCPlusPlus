// Copyright (C) 2026 iceman50
#include "testbase.h"

#include <dcpp/core/io/stream/Streams.h>
#include <dcpp/core/io/xml/SimpleXMLReader.h>
#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/util/text/Text.h>
#include <unordered_map>

using namespace dcpp;

typedef std::unordered_map<std::string, int> Counter;

class Collector : public SimpleXMLReader::CallBack {
public:

	void startTag(const std::string& name, dcpp::StringPairList& attribs, bool simple) {
		if(simple) {
			simpleTags[name]++;
		} else {
			startTags[name]++;
		}

		for(auto& i: attribs) {
			attribKeys[i.first]++;
			attribValues[i.second]++;
		}
	}

	void data(const std::string& data) {
		dataValues[data]++;
	}

	void endTag(const std::string& name) {
		endTags[name]++;
	}

	Counter simpleTags;
	Counter startTags;
	Counter endTags;
	Counter attribKeys;
	Counter attribValues;
	Counter dataValues;
};

TEST(testxml, test_simple)
{
	Collector collector;
    SimpleXMLReader reader(&collector);

    const char xml[] = "<?xml version='1.0' encoding='utf-8' ?><complex a='1'> data <simple b=\"2\"/><complex2> data </complex2></complex>";
    for(size_t i = 0, iend = sizeof(xml); i < iend; ++i) {
    	reader.parse(xml + i, 1);
    }

    ASSERT_EQ(collector.simpleTags["simple"], 1);
    ASSERT_EQ(collector.startTags["complex"], 1);
    ASSERT_EQ(collector.endTags["complex"], 1);
    ASSERT_EQ(collector.attribKeys["a"], 1);
    ASSERT_EQ(collector.attribValues["1"], 1);
    ASSERT_EQ(collector.attribKeys["b"], 1);
    ASSERT_EQ(collector.attribValues["2"], 1);
    ASSERT_EQ(collector.startTags["complex2"], 1);
    ASSERT_EQ(collector.endTags["complex2"], 1);
    ASSERT_EQ(collector.dataValues[" data "], 2);
}

TEST(testxml, test_entref)
{
	Collector collector;
	SimpleXMLReader reader(&collector);

    const char xml[] = "<root ab='&apos;&amp;&quot;'>&lt;&gt;</root>";
    for(size_t i = 0, iend = sizeof(xml); i < iend; ++i) {
    	reader.parse(xml + i, 1);
    }

    ASSERT_EQ(collector.startTags["root"], 1);
    ASSERT_EQ(collector.endTags["root"], 1);
    ASSERT_EQ(collector.attribKeys["ab"], 1);
    ASSERT_EQ(collector.attribValues["'&\""], 1);
    ASSERT_EQ(collector.dataValues["<>"], 1);
}

namespace {

// The text and the attribute of a root element, parsed in one piece and again one byte at a time: both give the same.
void parseBoth(const std::string& xml, std::string& text, std::string& attribute) {
	for(int bytewise = 0; bytewise < 2; ++bytewise) {
		Collector collector;
		SimpleXMLReader reader(&collector);
		if(bytewise) {
			for(size_t i = 0; i < xml.size(); ++i) {
				reader.parse(xml.data() + i, 1);
			}
		} else {
			reader.parse(xml);
		}
		ASSERT_EQ(collector.startTags["root"], 1);
		ASSERT_EQ(collector.dataValues.size(), size_t(1));
		ASSERT_EQ(collector.attribValues.size(), size_t(1));
		const auto data = collector.dataValues.begin()->first;
		const auto attrib = collector.attribValues.begin()->first;
		if(bytewise) {
			ASSERT_EQ(data, text);
			ASSERT_EQ(attrib, attribute);
		} else {
			text = data;
			attribute = attrib;
		}
	}
}

}

TEST(testxml, test_numeric_entref)
{
	std::string text, attribute;
	// ASCII, a BMP character (a bullet), a character of another plane (an emoji), in decimal, in hex of either case, with leading zeros.
	parseBoth("<root a='&#65;&#x42;&#x2022;&#X1f600;'>&#67;&#x44;&#0000069;&#x2502;&#128512;&#x2500;</root>", text, attribute);
	EXPECT_EQ(text, "CDE\xE2\x94\x82\xF0\x9F\x98\x80\xE2\x94\x80");
	EXPECT_EQ(attribute, "AB\xE2\x80\xA2\xF0\x9F\x98\x80");

	// The five named references and the numeric ones live together, and a decoded character is never read as markup.
	parseBoth("<root a='&#38;lt;&#60;&#34;'>&#38;amp;&#60;b&#62;&lt;&#x26;</root>", text, attribute);
	EXPECT_EQ(text, "&amp;<b><&");
	EXPECT_EQ(attribute, "&lt;<\"");

	// The characters XML allows: tab, the line breaks, the edges of the ranges.
	parseBoth("<root a='&#9;&#xD7FF;'>&#10;&#13;&#xE000;&#xFFFD;&#x10000;&#x10FFFF;</root>", text, attribute);
	EXPECT_EQ(text, "\n\r\xEE\x80\x80\xEF\xBF\xBD\xF0\x90\x80\x80\xF4\x8F\xBF\xBF");
	EXPECT_EQ(attribute, "\t\xED\x9F\xBF");
}

TEST(testxml, test_numeric_entref_skips_what_xml_forbids)
{
	std::string text, attribute;
	// A control character, a surrogate, a character past the last plane and the two non-characters are left out, as every
	// numeric reference was before; the text around them is kept.
	parseBoth("<root a='x&#0;&#xD800;y'>a&#1;b&#x1F;c&#xDFFF;d&#x110000;e&#xFFFE;f&#xFFFF;g&#8;h&#x7FFFFFFF;i</root>", text, attribute);
	EXPECT_EQ(text, "abcdefghi");
	EXPECT_EQ(attribute, "xy");
}

TEST(testxml, test_numeric_entref_malformed)
{
	const char* const bad[] = {
		"<root>&#;</root>", "<root>&#x;</root>", "<root>&#xyz;</root>", "<root>&#12a;</root>", "<root>&#x1G;</root>",
		"<root>&#-1;</root>", "<root>&#123456789;</root>", "<root>&#x000000041;</root>", "<root>&# 65;</root>", "<root>&#65 </root>",
		"<root a='&#;' b='c'/>", "<root>&unknown;</root>"
	};
	for(const auto xml: bad) {
		SCOPED_TRACE(xml);
		Collector collector;
		SimpleXMLReader reader(&collector);
		EXPECT_THROW(reader.parse(std::string(xml)), SimpleXMLException);
	}

	// Eight digits are still a number, a reference that never ends is not.
	std::string text, attribute;
	parseBoth("<root a='&#00000065;'>&#x00000041;</root>", text, attribute);
	EXPECT_EQ(text, "A");
	EXPECT_EQ(attribute, "A");
}

TEST(testxml, test_numeric_entref_in_the_declared_encoding)
{
	// The text of a value is converted from the encoding of the document once, so a character is put in that encoding first:
	// the euro sign is one byte of windows-1252, a Chinese character is not in it at all and is left out, and ASCII is as is.
	Collector collector;
	SimpleXMLReader reader(&collector);
	const std::string xml = "<?xml version='1.0' encoding='windows-1252'?><root>&#x20AC;&#65;&#x4E2D;&#x2022;</root>";
	reader.parse(xml);
	ASSERT_EQ(collector.dataValues.size(), size_t(1));
	EXPECT_EQ(collector.dataValues.begin()->first, "\xE2\x82\xAC" "A\xE2\x80\xA2");

	// Declared as UTF-8 the same text keeps the Chinese character.
	Collector utf8;
	SimpleXMLReader utf8Reader(&utf8);
	utf8Reader.parse(std::string("<?xml version='1.0' encoding='UTF-8'?><root>&#x20AC;&#x4E2D;</root>"));
	ASSERT_EQ(utf8.dataValues.size(), size_t(1));
	EXPECT_EQ(utf8.dataValues.begin()->first, "\xE2\x82\xAC\xE4\xB8\xAD");
}

TEST(testxml, test_documents_that_are_cut_off)
{
	// Wherever a document stops, reading it comes to an end, and the rest may come later. (An encoding that stopped at a reference was read for ever.)
	const std::string xml = "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"&#117;tf&#45;8\" standalone=\"yes\"?><!-- c --><root a=\"&amp;1&#50;\"><b c='&lt;'/>x&gt;y<![CDATA[z]]>&#65;</root>";
	for(size_t length = 0; length <= xml.size(); ++length) {
		SCOPED_TRACE(xml.substr(0, length));
		Collector collector;
		SimpleXMLReader reader(&collector);
		reader.parse(xml.substr(0, length));
		reader.parse(xml.substr(length));
		EXPECT_EQ(collector.startTags["root"], 1);
		EXPECT_EQ(collector.endTags["root"], 1);
		EXPECT_EQ(collector.simpleTags["b"], 1);
		EXPECT_EQ(collector.attribValues["&12"], 1);
		EXPECT_EQ(collector.attribValues["<"], 1);

		Collector nothing;
		MemoryInputStream stream(xml.substr(0, length));
		try {
			SimpleXMLReader(&nothing).parse(stream);
		} catch(const SimpleXMLException&) { }
	}
	for(const std::string end: { "&", "&a", "&#", "&#x41", "x&", "utf-8&amp" }) {
		SCOPED_TRACE(end);
		Collector collector;
		MemoryInputStream stream("<?xml version=\"1.0\" encoding=\"" + end);
		SimpleXMLReader(&collector).parse(stream);
	}
}

TEST(testxml, test_numeric_entref_of_rich_text)
{
	// The bullets, bars and rules of rich text are numeric references, and the file lists of other clients may have them.
	Collector collector;
	SimpleXMLReader reader(&collector);
	reader.parse(std::string("<span>&#x2022; one<br/>&#x2502; two</span>"));
	ASSERT_EQ(collector.dataValues.size(), size_t(2));
	EXPECT_EQ(collector.dataValues["\xE2\x80\xA2 one"], 1);
	EXPECT_EQ(collector.dataValues["\xE2\x94\x82 two"], 1);
}

TEST(testxml, test_comment)
{
	Collector collector;
	SimpleXMLReader reader(&collector);

    const char xml[] = "<root><!-- comment <i>,;&--></root>";
    for(size_t i = 0, iend = sizeof(xml); i < iend; ++i) {
    	reader.parse(xml + i, 1);
    }

    ASSERT_EQ(collector.startTags["root"], 1);
    ASSERT_EQ(collector.endTags["root"], 1);
}

TEST(testxml, test_cdata)
{
	Collector collector;
	SimpleXMLReader reader(&collector);

    const char xml[] = "<root><![CDATA[Within this Character Data block I can use double dashes as much as I want (along with <, &, ', and \") ... however, I can't use the CEND sequence (if I need to use it I must escape one of the brackets or the greater-than sign).]]></root>";
    for(size_t i = 0, iend = sizeof(xml); i < iend; ++i) {
    	reader.parse(xml + i, 1);
    }

    ASSERT_EQ(collector.startTags["root"], 1);
    ASSERT_EQ(collector.endTags["root"], 1);
}

#include <dcpp/core/io/File.h>

TEST(testxml, test_file)
{
	if(File::getSize("test.xml") != -1) {
		Collector collector;
		SimpleXMLReader reader(&collector);
		File f("test.xml", File::READ, File::OPEN);
		reader.parse(f);
	} else {
		SUCCEED() << "test.xml not found";
	}
}

TEST(testxml, test_utf_validation)
{
	const char xml[] = "<Hub Name='\xc3Name'/>";

	Collector collector;
	SimpleXMLReader reader(&collector, SimpleXMLReader::FLAG_REPLACE_INVALID_UTF8);

	for (size_t i = 0, iend = sizeof(xml); i < iend; ++i) {
		reader.parse(xml + i, 1);
	}

	const auto expected = Text::sanitizeUtf8("\xc3Name");
	ASSERT_EQ(collector.attribValues[expected], 1);
}

TEST(testxml, test_text_that_breaks_off_is_told_from_a_whole_one)
{
	for(const string text: { "<A/>", "<A></A>", "<A><B/>some text</A>", "<?xml version=\"1.0\"?>\n<A>\n</A>\n", "<A></A>and more" }) {
		SimpleXML xml;
		EXPECT_TRUE(xml.fromXML(text)) << text;
		EXPECT_TRUE(xml.findChild("A")) << text;
	}
	for(const string text: { "<A>", "<A><B/>", "<A><B>some te", "<A><B/></", "<A><B/></A", "<A><B/><C x=\"1" }) {
		SimpleXML xml;
		EXPECT_FALSE(xml.fromXML(text)) << text;
		EXPECT_TRUE(xml.findChild("A")) << text;
	}
	SimpleXML xml;
	EXPECT_THROW(xml.fromXML("<A"), SimpleXMLException);
	EXPECT_THROW(xml.fromXML(""), SimpleXMLException);
}

TEST(testxml, test_selected_child_children)
{
	SimpleXML xml;
	xml.addTag("Favorites");
	xml.stepIn();
	xml.addTag("Hubs");
	xml.stepIn();

	xml.addTag("Hub");
	xml.addChildAttrib("Server", string("adc://first.example"));
	xml.addChildAttrib("ShareProfile", true);
	xml.addChildTag("ShareDirectory", "C:\\First\\");
	xml.addChildTag("ShareDirectory", "D:\\Second\\");

	xml.addTag("Hub");
	xml.addChildAttrib("Server", string("adc://second.example"));
	xml.addChildAttrib("ShareProfile", true);

	xml.stepOut();
	xml.addTag("Users");
	xml.stepOut();

	SimpleXML loaded;
	loaded.fromXML(xml.toXML());
	ASSERT_TRUE(loaded.findChild("Favorites"));
	loaded.stepIn();
	ASSERT_TRUE(loaded.findChild("Hubs"));
	loaded.stepIn();

	ASSERT_TRUE(loaded.findChild("Hub"));
	auto directories = loaded.getChildDataList("ShareDirectory");
	ASSERT_EQ(directories.size(), 2);
	ASSERT_EQ(directories[0], "C:\\First\\");
	ASSERT_EQ(directories[1], "D:\\Second\\");

	ASSERT_TRUE(loaded.findChild("Hub"));
	ASSERT_TRUE(loaded.getBoolChildAttrib("ShareProfile"));
	ASSERT_TRUE(loaded.getChildDataList("ShareDirectory").empty());

	loaded.stepOut();
	loaded.resetCurrentChild();
	ASSERT_TRUE(loaded.findChild("Users"));
}

namespace {
std::string roundTrip(const std::string& value) {
	SimpleXML xml(SimpleXML::FLAG_CHECK_VALUE_SIZE | SimpleXML::FLAG_TRUNCATE_VALUE);
	xml.addTag("Settings", value);
	xml.addChildAttrib("Value", value);

	SimpleXML loaded;
	loaded.fromXML(xml.toXML());
	EXPECT_TRUE(loaded.findChild("Settings"));
	EXPECT_EQ(loaded.getChildData(), loaded.getChildAttrib("Value"));
	return loaded.getChildData();
}
}

// Saved settings must always be loadable again; an oversized value used to make
// the whole file unreadable, resetting every setting and the client's CID.
TEST(testxml, test_saved_values_are_loadable)
{
	const auto limit = SimpleXMLReader::MAX_SAFE_VALUE_SIZE;
	EXPECT_EQ(limit, roundTrip(std::string(70000, 'x')).size());
	EXPECT_EQ(limit, roundTrip(std::string(limit, '&')).size());
	EXPECT_EQ(limit, roundTrip(std::string(limit - 1, 'x') + "&").size());

	// A two-byte character straddling the limit is dropped, not split.
	const auto split = roundTrip(std::string(limit - 1, 'x') + "\xc3\xa9" "tail");
	EXPECT_EQ(limit - 1, split.size());
	EXPECT_TRUE(Text::validateUtf8(split));

	SimpleXML strict(SimpleXML::FLAG_CHECK_VALUE_SIZE);
	EXPECT_THROW(strict.addTag("Settings", std::string(limit + 1, 'x')), SimpleXMLException);
}
