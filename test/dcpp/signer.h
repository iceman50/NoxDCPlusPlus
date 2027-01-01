/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// What signs a file for a test, as the tools that make version.xml and plugins.xml do.

#ifndef DCPP_TEST_SIGNER_H
#define DCPP_TEST_SIGNER_H

#include "testbase.h"

#include <memory>
#include <string>

#include <openssl/evp.h>

inline std::string base64(const unsigned char* data, size_t size) {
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

#endif
