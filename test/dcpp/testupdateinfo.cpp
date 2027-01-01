/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <dcpp/core/classes/Exception.h>
#include <dcpp/core/update/UpdateInfo.h>

#include <memory>
#include <string>

#include <openssl/evp.h>

using namespace dcpp;

namespace {

std::string base64(const unsigned char* data, size_t size) {
	std::string text((size + 2) / 3 * 4 + 1, '\0');
	text.resize(static_cast<size_t>(EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&text[0]), data, static_cast<int>(size))));
	return text;
}

/** A key of the test, and what it signs. */
class Signer {
public:
	Signer() : key(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), EVP_PKEY_free) { }

	std::string publicKey() const {
		unsigned char raw[32];
		size_t size = sizeof(raw);
		EXPECT_EQ(EVP_PKEY_get_raw_public_key(key.get(), raw, &size), 1);
		return base64(raw, size);
	}

	std::string sign(const std::string& text) const {
		std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
		unsigned char raw[64];
		size_t size = sizeof(raw);
		EXPECT_EQ(EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key.get()), 1);
		EXPECT_EQ(EVP_DigestSign(context.get(), raw, &size, reinterpret_cast<const unsigned char*>(text.data()), text.size()), 1);
		return text + "<!-- signature: " + base64(raw, size) + " -->\n";
	}

private:
	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key;
};

const std::string HASH(64, 'a');

std::string package(const std::string& url = "https://example.org/get/NoxDCPlusPlus-0.2.5-x64-Portable.zip", const std::string& hash = HASH, const std::string& size = "1234") {
	return "\t<Package System=\"windows\" Kind=\"portable\" Size=\"" + size + "\" SHA256=\"" + hash + "\">" + url + "</Package>\n";
}

std::string body(const std::string& packages = package(), const std::string& version = "0.2.5", const std::string& page = "https://example.org/release") {
	return "<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<NoxDCPlusPlus>\n\t<Version>" + version + "</Version>\n\t<Date>2027-01-02</Date>\n"
		"\t<Page>" + page + "</Page>\n\t<Notes>Faster &amp; safer\n- a second line</Notes>\n" + packages + "</NoxDCPlusPlus>\n";
}

} // namespace

TEST(testupdateinfo, a_signed_file_is_read) {
	const Signer signer;
	const auto info = UpdateInfo::read(signer.sign(body(package() +
		"\t<Package System=\"linux\" Kind=\"deb\" Size=\"99\" SHA256=\"" + HASH + "\">https://example.org/get/noxdcpp_0.2.5-1_amd64.deb</Package>\n")), signer.publicKey());
	EXPECT_EQ(info.version, "0.2.5");
	EXPECT_EQ(info.date, "2027-01-02");
	EXPECT_EQ(info.page, "https://example.org/release");
	EXPECT_EQ(info.notes, "Faster & safer\n- a second line");
	ASSERT_EQ(info.packages.size(), 2u);
	const auto* portable = info.find("windows", "portable");
	ASSERT_TRUE(portable);
	EXPECT_EQ(portable->url, "https://example.org/get/NoxDCPlusPlus-0.2.5-x64-Portable.zip");
	EXPECT_EQ(portable->fileName(), "NoxDCPlusPlus-0.2.5-x64-Portable.zip");
	EXPECT_EQ(portable->sha256, HASH);
	EXPECT_EQ(portable->size, 1234);
	ASSERT_TRUE(info.find("linux", "deb"));
	EXPECT_EQ(info.find("linux", "deb")->fileName(), "noxdcpp_0.2.5-1_amd64.deb");
	EXPECT_FALSE(info.find("linux", "portable"));
}

TEST(testupdateinfo, nothing_is_taken_without_a_good_signature) {
	const Signer signer, other;
	const auto key = signer.publicKey();
	const auto good = signer.sign(body());
	EXPECT_NO_THROW(UpdateInfo::read(good, key));
	EXPECT_THROW(UpdateInfo::read(body(), key), Exception);
	EXPECT_THROW(UpdateInfo::read("", key), Exception);
	EXPECT_THROW(UpdateInfo::read("\n", key), Exception);
	EXPECT_THROW(UpdateInfo::read(other.sign(body()), key), Exception);
	EXPECT_THROW(UpdateInfo::read(good, other.publicKey()), Exception);
	// The key that is in the program is not that of the test.
	EXPECT_THROW(UpdateInfo::read(good), Exception);

	// One byte of it is another one, wherever that is.
	for(const auto& change: { std::make_pair("0.2.5", "0.2.6"), std::make_pair(HASH.c_str(), "b"), std::make_pair("example.org/get", "example.com/get") }) {
		auto text = good;
		text.replace(text.find(change.first), std::string(change.second).size(), change.second);
		ASSERT_NE(text, good);
		EXPECT_THROW(UpdateInfo::read(text, key), Exception) << change.first;
	}
	// Something comes after the signature, or there are two of them.
	EXPECT_THROW(UpdateInfo::read(good + "<NoxDCPlusPlus/>\n", key), Exception);
	EXPECT_THROW(UpdateInfo::read(good + "<!-- -->\n", key), Exception);
	EXPECT_THROW(UpdateInfo::read(good + good, key), Exception);
	const auto at = good.rfind("<!-- signature: ");
	for(const auto& line: { "<!-- signature: -->\n", "<!-- signature:  -->\n", "<!-- signature: AAAA -->\n", "<!-- signature: ", "<!-- signature" }) {
		EXPECT_THROW(UpdateInfo::read(good.substr(0, at) + line, key), Exception) << line;
	}
	EXPECT_THROW(UpdateInfo::read(good.substr(0, at) + "<!-- signature: " + std::string(86, 'A') + "== -->\n", key), Exception);
	for(const auto& wrong: { "", "AAAA", "not a key" }) {
		EXPECT_THROW(UpdateInfo::read(good, wrong), Exception) << wrong;
	}
}

TEST(testupdateinfo, a_signed_file_with_something_wrong_in_it_is_refused) {
	const Signer signer;
	const auto key = signer.publicKey();
	const auto refused = [&](const std::string& text) {
		try {
			UpdateInfo::read(signer.sign(text), key);
			return false;
		} catch(const Exception&) {
			return true;
		}
	};
	EXPECT_FALSE(refused(body()));
	EXPECT_FALSE(refused(body("")));
	EXPECT_TRUE(refused("\n"));
	EXPECT_TRUE(refused("<Other/>\n"));
	for(const auto& version: { "", "1", "0.2", "0.2.", "0.2.5.1", "0.2.5a", "-1.2.5", " 0.2.5", "0.2.99999999999" }) {
		EXPECT_TRUE(refused(body(package(), version))) << version;
	}
	for(const auto& page: { "", "http://example.org/", "file:///C:/Windows", "javascript:alert(1)" }) {
		EXPECT_TRUE(refused(body(package(), "0.2.5", page))) << page;
	}
	for(const auto& url: { "", "http://example.org/a.zip", "https://example.org/", "https://example.org/.zip", "https://example.org/a%5Cb.zip", "https://example.org/a b.zip" }) {
		EXPECT_TRUE(refused(body(package(url)))) << url;
	}
	EXPECT_TRUE(refused(body(package("https://example.org/a.zip", std::string(63, 'a')))));
	EXPECT_TRUE(refused(body(package("https://example.org/a.zip", std::string(64, 'A')))));
	EXPECT_TRUE(refused(body(package("https://example.org/a.zip", HASH, "0"))));
	EXPECT_TRUE(refused(body(package("https://example.org/a.zip", HASH, "-5"))));
	EXPECT_TRUE(refused(body(package("https://example.org/a.zip", HASH, "99999999999"))));
	EXPECT_TRUE(refused(body() + std::string(UpdateInfo::MAX_SIZE, ' ') + "\n"));
}

TEST(testupdateinfo, versions_are_compared_by_their_numbers) {
	EXPECT_TRUE(UpdateInfo::newer("0.1.1150", "0.1.1149"));
	EXPECT_TRUE(UpdateInfo::newer("0.1.1000", "0.1.999"));
	EXPECT_TRUE(UpdateInfo::newer("0.2.0", "0.1.9999"));
	EXPECT_TRUE(UpdateInfo::newer("1.0.0", "0.99.99"));
	EXPECT_FALSE(UpdateInfo::newer("0.1.1149", "0.1.1149"));
	EXPECT_FALSE(UpdateInfo::newer("0.1.999", "0.1.1000"));
	EXPECT_FALSE(UpdateInfo::newer("", "0.1.1"));
	EXPECT_FALSE(UpdateInfo::newer("0.1.2", ""));
	EXPECT_FALSE(UpdateInfo::newer("0.1.2-test", "0.1.1"));
}
