/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "LockPassword.h"

#include "Convert.h"

#include <openssl/crypto.h>

#include <dcpp/core/crypto/PasswordHash.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace lockpassword {

namespace {

/** A password in a std::string that is wiped when it goes out of scope. */
class Secret {
public:
	explicit Secret(const QString& text) : value(ss(text)) { }
	~Secret() { OPENSSL_cleanse(&value[0], value.size()); }
	Secret(const Secret&) = delete;
	Secret& operator=(const Secret&) = delete;

	const std::string& get() const { return value; }

private:
	std::string value;
};

} // namespace

bool isSet() {
	return dcpp::PasswordHash::isValid(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::LOCK_PASSWORD));
}

bool matches(const QString& password) {
	if(password.isEmpty()) {
		return false;
	}
	Secret secret(password);
	return dcpp::PasswordHash::verify(secret.get(), dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::LOCK_PASSWORD));
}

bool set(const QString& password) {
	Secret secret(password);
	const auto hash = dcpp::PasswordHash::create(secret.get());
	if(hash.empty()) {
		return false;
	}
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::LOCK_PASSWORD, hash);
	return true;
}

void clear() {
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::LOCK_PASSWORD, std::string());
}

} // namespace lockpassword

} // namespace nox
