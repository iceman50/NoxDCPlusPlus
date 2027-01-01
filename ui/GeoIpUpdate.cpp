/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "GeoIpUpdate.h"

#include "Core.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>

#include <QByteArray>

#ifdef _WIN32
#include <wincrypt.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

#include <dcpp/connection/http/HttpConnection.h>
#include <dcpp/connection/http/HttpManager.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/core/io/File.h>
#include <dcpp/core/thread/Thread.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/util/Util.h>

using namespace dcpp;

namespace nox {

namespace {

std::string base64(const std::string& data) {
	const auto encoded = QByteArray::fromRawData(data.data(), static_cast<qsizetype>(data.size())).toBase64();
	return std::string(encoded.constData(), static_cast<size_t>(encoded.size()));
}

std::string fromBase64(const std::string& text) {
	const auto decoded = QByteArray::fromBase64(QByteArray::fromRawData(text.data(), static_cast<qsizetype>(text.size())));
	return std::string(decoded.constData(), static_cast<size_t>(decoded.size()));
}

#ifndef _WIN32

/** What a protected key begins with here. */
const char* const Prefix = "v1:";
const size_t KeyBytes = 32, NonceBytes = 12, TagBytes = 16;

std::string keyFile() {
	return Util::getPath(Util::PATH_USER_CONFIG) + "GeoIP.key";
}

/** The key of this profile that protects the license key: 32 random bytes in a file only its owner can read. Made when
 * `create` is set and there is none yet. False when it is not there (or cannot be made, or is damaged). */
bool masterKey(std::array<unsigned char, KeyBytes>& key, bool create) {
	const auto path = keyFile();
	auto read = [&] {
		const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
		if(fd < 0) {
			return false;
		}
		unsigned char buffer[KeyBytes + 1];
		const auto got = ::read(fd, buffer, sizeof(buffer));
		::close(fd);
		if(got != static_cast<ssize_t>(KeyBytes)) {
			return false;
		}
		std::memcpy(key.data(), buffer, KeyBytes);
		return true;
	};
	if(read()) {
		return true;
	}
	if(!create) {
		return false;
	}
	std::array<unsigned char, KeyBytes> fresh;
	if(RAND_bytes(fresh.data(), static_cast<int>(fresh.size())) != 1) {
		return false;
	}
	const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	if(fd < 0) {
		// Made by another copy a moment ago.
		return read();
	}
	const bool written = ::write(fd, fresh.data(), fresh.size()) == static_cast<ssize_t>(fresh.size());
	::close(fd);
	if(!written) {
		::unlink(path.c_str());
		return false;
	}
	key = fresh;
	return true;
}

#endif

/** What a MaxMind license key looks like as typed (not the base 64 of a protected one). */
bool looksTyped(const std::string& value) {
	return value.size() >= 16 && value.size() <= 64 && std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
}

} // namespace

// HttpManager owns this transport and forwards its data and lifecycle events to the transfer list. The original public
// URL remains the transfer identity throughout redirects, so signed storage URLs and credentials never become interface
// or log text.
class GeoIpTransfer final :
	public HttpConnection,
	private Thread,
	public OutputStream
{
public:
	GeoIpTransfer(std::string source_, bool maxmind_, std::string account_, std::string key_, std::string proxy_) :
		source(std::move(source_)),
		account(std::move(account_)),
		key(std::move(key_)),
		proxy(std::move(proxy_)),
		maxmind(maxmind_)
	{ }

	~GeoIpTransfer() override { abort(); }

	void download() override {
		running = true;

		try {
			Thread::start();
		} catch(const Exception& e) {
			error = e.getError();
			fire(HttpConnectionListener::Failed(), this, error);
			running = false;
		}
	}

	void abort() override {
		cancelled = true;
#ifdef _WIN32
		const bool own = ::GetCurrentThreadId() == threadId;
#else
		const bool own = pthread_equal(pthread_self(), threadHandle);
#endif
		if(!own) {
			join();
		}
	}

	int64_t getSize() const override { return totalSize; }

	int64_t getDone() const override { return transferred; }

	double getSpeed() const override { return speed; }

	const std::string& getStatus() const override { return error; }

	size_t write(const void* data, size_t size) override {
		try {
			return output->write(data, size);
		} catch(const Exception& e) {
			writeError = e.getError();

			return 0;
		}
	}

	// The worker explicitly flushes before validation. This stream remains valid
	// for HttpManager's terminal event even after its staging file is closed.
	size_t flush() override { return 0; }

	std::atomic<bool> running { false }, cancelled { false };
	bool success = false;
	std::string error;

private:
	int run() override;
	void receive();
	std::string source, account, key, proxy, writeError;
	bool maxmind;
	std::unique_ptr<File> output;
	std::atomic<int64_t> totalSize { -1 }, transferred { 0 };
	std::atomic<double> speed { 0 };
};

#ifdef _WIN32

// With the data protection of Windows, which only the account of the user can undo, as the older program does it.

std::string GeoIpUpdate::protectKey(const std::string& key) {
	if(key.empty()) {
		return {};
	}
	DATA_BLOB in { static_cast<DWORD>(key.size()), reinterpret_cast<BYTE*>(const_cast<char*>(key.data())) }, out {};
	if(!::CryptProtectData(&in, L"" APPNAME " MaxMind license key", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
		throw Exception("Could not protect MaxMind license key");
	}
	const std::string sealed(reinterpret_cast<const char*>(out.pbData), out.cbData);
	::LocalFree(out.pbData);
	return base64(sealed);
}

std::string GeoIpUpdate::unprotectKey(const std::string& stored) {
	if(stored.empty() || stored.size() > 16384) {
		return {};
	}
	if(looksTyped(stored)) {
		return stored;   // typed in before the keys were protected
	}
	auto sealed = fromBase64(stored);
	DATA_BLOB in { static_cast<DWORD>(sealed.size()), reinterpret_cast<BYTE*>(&sealed[0]) }, out {};
	if(sealed.empty() || !::CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
		return {};
	}
	const std::string key(reinterpret_cast<const char*>(out.pbData), out.cbData);
	::SecureZeroMemory(out.pbData, out.cbData);
	::LocalFree(out.pbData);
	return key;
}

#else

std::string GeoIpUpdate::protectKey(const std::string& key) {
	if(key.empty()) {
		return {};
	}
	std::array<unsigned char, KeyBytes> master;
	if(!masterKey(master, true)) {
		throw Exception("Could not protect MaxMind license key");
	}
	std::array<unsigned char, NonceBytes> nonce;
	std::string sealed(key.size(), '\0');
	std::array<unsigned char, TagBytes> tag;
	if(RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) != 1) {
		throw Exception("Could not protect MaxMind license key");
	}
	std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
	int length = 0, total = 0;
	if(!context || EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, master.data(), nonce.data()) != 1 ||
		EVP_EncryptUpdate(context.get(), reinterpret_cast<unsigned char*>(&sealed[0]), &length, reinterpret_cast<const unsigned char*>(key.data()), static_cast<int>(key.size())) != 1)
	{
		throw Exception("Could not protect MaxMind license key");
	}
	total = length;
	if(EVP_EncryptFinal_ex(context.get(), reinterpret_cast<unsigned char*>(&sealed[0]) + total, &length) != 1 ||
		EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, static_cast<int>(tag.size()), tag.data()) != 1)
	{
		throw Exception("Could not protect MaxMind license key");
	}
	std::string blob(reinterpret_cast<const char*>(nonce.data()), nonce.size());
	blob += sealed;
	blob.append(reinterpret_cast<const char*>(tag.data()), tag.size());
	return Prefix + base64(blob);
}

std::string GeoIpUpdate::unprotectKey(const std::string& stored) {
	if(stored.empty() || stored.size() > 16384) {
		return {};
	}
	if(stored.compare(0, std::strlen(Prefix), Prefix) != 0) {
		// Typed in before the keys were protected; anything else (such as what the older Windows program protects with its
		// own account) cannot be read here.
		return looksTyped(stored) ? stored : std::string();
	}
	const auto blob = fromBase64(stored.substr(std::strlen(Prefix)));
	if(blob.size() <= NonceBytes + TagBytes) {
		return {};
	}
	std::array<unsigned char, KeyBytes> master;
	if(!masterKey(master, false)) {
		return {};
	}
	const auto* data = reinterpret_cast<const unsigned char*>(blob.data());
	const size_t textBytes = blob.size() - NonceBytes - TagBytes;
	std::string key(textBytes, '\0');
	std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
	int length = 0;
	std::array<unsigned char, TagBytes> tag;
	std::memcpy(tag.data(), data + NonceBytes + textBytes, TagBytes);
	if(!context || EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, master.data(), data) != 1 ||
		EVP_DecryptUpdate(context.get(), reinterpret_cast<unsigned char*>(&key[0]), &length, data + NonceBytes, static_cast<int>(textBytes)) != 1 ||
		EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, static_cast<int>(tag.size()), tag.data()) != 1 ||
		EVP_DecryptFinal_ex(context.get(), reinterpret_cast<unsigned char*>(&key[0]) + length, &length) != 1)
	{
		return {};
	}
	return key;
}

#endif

void GeoIpUpdate::protectStoredKey() {
	auto* settings = SettingsManager::getInstance();
	const auto stored = settings->get(SettingsManager::MAXMIND_LICENSE_KEY);
	// (What is protected is longer than a key, or has other signs in it.)
	if(stored.empty() || !looksTyped(stored)) {
		return;
	}
	try {
		settings->set(SettingsManager::MAXMIND_LICENSE_KEY, protectKey(stored));
	} catch(const Exception& e) {
		LogManager::getInstance()->message(e.getError(), LogMessage::SEV_WARNING, "GeoIP");
	}
}

GeoIpUpdate::~GeoIpUpdate() {
	stop();
}

void GeoIpUpdate::stop() {
	if(transfer) {
		transfer->abort();
	}
	transfer.reset();
	pending = false;
}

bool GeoIpUpdate::running() const {
	return pending && transfer && transfer->running;
}

bool GeoIpUpdate::validHostedUrl(const std::string& value) {
	try {
		return HttpConnection::parseUrl(value).scheme == "https";
	} catch(...) {
		return false;
	}
}

bool GeoIpUpdate::poll() {
	if(!pending || transfer->running) {
		return false;
	}

	pending = false;
	if(transfer->success) {
		SettingsManager::getInstance()->set(SettingsManager::GEOIP_LAST_SUCCESS, static_cast<int64_t>(GET_TIME()));
		LogManager::getInstance()->message(_("GeoLite2 Country database updated successfully"), LogMessage::SEV_INFO, "GeoIP");
	} else if(!transfer->cancelled) {
		LogManager::getInstance()->message(transfer->error, LogMessage::SEV_WARNING, "GeoIP");
	}

	return transfer->success;
}

void GeoIpUpdate::startUpdate(bool force) {
	if(pending || !SETTING(GET_USER_COUNTRY)) {
		return;
	}

	const auto now = static_cast<int64_t>(GET_TIME());
	if(!force &&
		((GeoManager::getInstance()->buildEpoch() && now - SETTING(GEOIP_LAST_SUCCESS) < 24 * 3600) ||
			now - SETTING(GEOIP_LAST_ATTEMPT) < 6 * 3600))
	{
		return;
	}

	const bool maxmind = SETTING(GEOIP_USE_MAXMIND);
	auto source = SETTING(GEOIP_DOWNLOAD_URL);
	Util::trim(source);
	std::string account, key;
	if(maxmind) {
		account = SETTING(MAXMIND_ACCOUNT_ID);
		Util::trim(account);
		key = unprotectKey(SETTING(MAXMIND_LICENSE_KEY));
		if(account.empty() || key.empty() || !std::all_of(account.begin(), account.end(), [](char c) { return c >= '0' && c <= '9'; })) {
			if(force) {
				LogManager::getInstance()->message(
					_("Enter your MaxMind account ID and license key in View > Experimental > Other."), LogMessage::SEV_WARNING, "GeoIP");
			}
			return;
		}

		source = "https://download.maxmind.com/geoip/databases/GeoLite2-Country/download?suffix=tar.gz";
	} else if(!validHostedUrl(source)) {
		if(force) {
			LogManager::getInstance()->message(
				_("Enter an HTTPS country database URL in View > Experimental > Other."), LogMessage::SEV_WARNING, "GeoIP");
		}
		return;
	}

	auto proxy = SETTING(HTTP_PROXY);
	transfer = std::make_shared<GeoIpTransfer>(source, maxmind, std::move(account), std::move(key), std::move(proxy));
	pending = true;
	SettingsManager::getInstance()->set(SettingsManager::GEOIP_LAST_ATTEMPT, now);
	LogManager::getInstance()->message(_("Downloading GeoLite2 Country database..."), LogMessage::SEV_INFO, "GeoIP");

	// Queries may contain tokens on a custom host. Show only the public path.
	HttpManager::getInstance()->download(transfer, source.substr(0, source.find_first_of("?#")), transfer.get());
}

void GeoIpTransfer::receive() {
	HttpConnection connection(APPNAME " GeoLite2 Updater");
	HttpConnection::Options options;
	options.maxBody = 32 * 1024 * 1024;
	options.httpsOnly = true;
	options.proxy = proxy;
	options.cancelled = [this] { return cancelled.load(); };
	if(maxmind) {
		options.allowedUrl = [](const HttpConnection::Url& url) {
			return url.port == "443" && (url.host == "download.maxmind.com" ||
				url.host == "mm-prod-geoip-databases.a2649acb697e2c09b632799562c076f2.r2.cloudflarestorage.com");
		};
		options.authorization = "Basic " + base64(account + ":" + key);
		options.authorizationOrigin = "https://download.maxmind.com";
	}
	try {
		connection.downloadBlocking(source, options, [&](const HttpConnection& http, const uint8_t* data, size_t count) {
			totalSize = http.getSize();
			transferred = http.getDone();
			speed = http.getSpeed();
			fire(HttpConnectionListener::Data(), this, data, count);
			if(!writeError.empty()) {
				throw Exception(writeError);
			}
		});
	} catch(const Exception&) {
		if(maxmind && connection.getStatusCode() == 401) {
			throw Exception(_("GeoLite2 authentication failed (HTTP 401): check your numeric MaxMind account ID, active license key and HTTP proxy settings."));
		}
		throw;
	}
	output->flush();
}

int GeoIpTransfer::run() {
	const auto staging = GeoManager::getDbPath() + "." + CID::generate().toBase32();

	try {
		output = std::make_unique<File>(staging + ".download", File::WRITE, File::CREATE | File::TRUNCATE);
		receive();
		output.reset();
		if(cancelled) {
			throw Exception("GeoLite2 download canceled");
		}

		const auto magic = File(staging + ".download", File::READ, File::OPEN).read(2);
		const bool archive =
			magic.size() == 2 && static_cast<unsigned char>(magic[0]) == 0x1f && static_cast<unsigned char>(magic[1]) == 0x8b;
		if(archive) {
			GeoIP::extractCountry(staging + ".download", staging);
		}
		if(cancelled) {
			throw Exception("GeoLite2 download canceled");
		}

		GeoManager::getInstance()->install(archive ? staging : staging + ".download");
		success = true;
	} catch(const Exception& e) {
		error = e.getError();
	} catch(...) {
		error = "GeoLite2 Country update failed";
	}

	output.reset();
	File::deleteFile(staging + ".download");
	File::deleteFile(staging);
	std::fill(key.begin(), key.end(), '\0');
	key.clear();
	if(success) {
		fire(HttpConnectionListener::Complete(), this);
	} else {
		fire(HttpConnectionListener::Failed(), this, error);
	}
	running = false;

	return 0;
}

} // namespace nox
