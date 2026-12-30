/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "testbase.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <optional>
#include <thread>

// What a connection tells of its TLS session: windows, transfers and other connections ask for it on threads of their own.
#define private public
#define protected public
#include <dcpp/connection/socket/SSLSocket.h>
#undef protected
#undef private

#include <dcpp/core/crypto/CryptoManager.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/text/Text.h>

using namespace dcpp;

namespace {

/** Both ends of a connection over the loopback address. */
struct Ends {
	SSLSocket client { CryptoManager::SSL_CLIENT, true, "", "" };
	SSLSocket server { CryptoManager::SSL_SERVER, true, "", "" };

	bool connect() {
		Socket listener(Socket::TYPE_TCP);
		listener.setV4only(true);
		listener.setLocalIp4("127.0.0.1");
		const auto port = listener.listen("0");
		client.setV4only(true);
		client.Socket::connect("127.0.0.1", port, "");
		if(!listener.wait(5000, true, false).first || !client.Socket::waitConnected(5000)) {
			return false;
		}
		server.accept(listener);
		bool a = false, b = false;
		for(int i = 0; i < 5000 && !(a && b); ++i) {
			a = a || client.waitConnected(1);
			b = b || server.waitAccepted(1);
		}
		return a && b;
	}

	/** What the client gets within some seconds, up to the end of a line. */
	string read() {
		string ret;
		char buf[256];
		for(int i = 0; i < 5000 && (ret.empty() || ret.back() != '|'); ++i) {
			const auto n = client.read(buf, sizeof(buf));
			if(n > 0) {
				ret.append(buf, n);
			} else {
				client.wait(1, true, false);
			}
		}
		return ret;
	}
};

class TlsDetailsTest : public ::testing::Test {
protected:
	void SetUp() override {
#ifdef _WIN32
		WSADATA data;
		ASSERT_EQ(0, WSAStartup(MAKEWORD(2, 2), &data));
#endif
		Text::initialize();
		configPath = (std::filesystem::temp_directory_path() / ("dcpp-tls-details-" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string() + PATH_SEPARATOR;
		std::filesystem::create_directories(configPath);
		Util::PathsMap paths;
		for(int path = 0; path < Util::PATH_LAST; ++path)
			paths[static_cast<Util::Paths>(path)] = configPath;
		Util::initialize(paths);
		SettingsManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::LOG_SYSTEM, false);
		LogManager::newInstance();
		TimerManager::newInstance();
		ClientManager::newInstance();
		CryptoManager::newInstance();
		SettingsManager::getInstance()->set(SettingsManager::TLS_CERTIFICATE_FILE, configPath + "local.crt");
		SettingsManager::getInstance()->set(SettingsManager::TLS_PRIVATE_KEY_FILE, configPath + "local.key");
		CryptoManager::getInstance()->loadCertificates();
		ASSERT_TRUE(CryptoManager::getInstance()->TLSOk());
		context = CryptoManager::getInstance()->getSSLContext(CryptoManager::SSL_SERVER);
	}

	void TearDown() override {
		CryptoManager::deleteInstance();
		ClientManager::deleteInstance();
		TimerManager::getInstance()->shutdown();
		TimerManager::deleteInstance();
		LogManager::deleteInstance();
		SettingsManager::deleteInstance();
		std::filesystem::remove_all(configPath);
#ifdef _WIN32
		WSACleanup();
#endif
	}

	string configPath;
	SSL_CTX* context = nullptr;
};

} // namespace

// Each session ticket of the other side makes the library put another session in the place of the one in use, and the end of the connection
// frees everything. Who asked at that moment read freed memory.
TEST_F(TlsDetailsTest, others_may_ask_while_a_connection_is_used_and_closed) {
	// (They come right after the handshake.)
	ASSERT_EQ(1, SSL_CTX_set_num_tickets(context, 30));
	const auto keyprint = CryptoManager::getInstance()->getKeyprint();
	ASSERT_FALSE(keyprint.empty());

	std::atomic<int> asked { 0 };
	for(int i = 0; i < 20; ++i) {
		Ends ends;
		std::atomic<bool> stop { false }, wrong { false };
		std::thread other([&] {
			while(!stop) {
				time_t expired = 0;
				const auto& c = ends.client;
				const auto known = c.getKeyprint();
				const auto info = c.getTlsInfo(), cipher = c.getCipherName();
				if((!known.empty() && known != keyprint) || (!info.empty() && info.compare(0, 4, "TLSv") != 0) ||
					(!cipher.empty() && cipher.compare(0, 4, "TLS_") != 0) || c.isTrusted() || c.getExpiredCertificate(expired))
				{
					wrong = true;
				}
				asked += c.isPrivateTransferSecure() || c.isPostQuantum();
			}
		});
		const auto connected = ends.connect();
		EXPECT_TRUE(connected);
		if(connected) {
			const auto info = ends.client.getTlsInfo();
			EXPECT_NE(string::npos, info.find(ends.client.getCipherName())) << info;
			EXPECT_TRUE(ends.client.isPrivateTransferSecure());
			ends.server.write("hello|", 6);
			EXPECT_EQ("hello|", ends.read());
			EXPECT_EQ(info, ends.client.getTlsInfo());
			EXPECT_EQ(keyprint, ends.client.getKeyprint());
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		ends.client.disconnect();
		EXPECT_EQ("", ends.client.getTlsInfo());
		EXPECT_EQ("", ends.client.getCipherName());
		EXPECT_TRUE(ends.client.getKeyprint().empty());
		EXPECT_FALSE(ends.client.isPrivateTransferSecure());
		EXPECT_FALSE(ends.client.isPostQuantum());
		stop = true;
		other.join();
		EXPECT_FALSE(wrong);
	}
	EXPECT_GT(asked, 0);
}

// Up to TLS 1.2 the other side could ask for another handshake, and come with another certificate than the one that was checked.
TEST_F(TlsDetailsTest, a_connection_has_one_handshake) {
	ASSERT_EQ(1, SSL_CTX_set_max_proto_version(context, TLS1_2_VERSION));
	Ends ends;
	ASSERT_TRUE(ends.connect());
	const auto info = ends.client.getTlsInfo();
	EXPECT_EQ(0u, info.find("TLSv1.2")) << info;

	SSL_clear_options(ends.server.ssl, SSL_OP_NO_RENEGOTIATION);
	ASSERT_EQ(1, SSL_renegotiate(ends.server.ssl));
	ASSERT_EQ(1, SSL_do_handshake(ends.server.ssl));
	char buf[16];
	try {
		for(int i = 0; i < 50; ++i) {
			ASSERT_LE(ends.client.read(buf, sizeof(buf)), 0);
			EXPECT_EQ(0, SSL_in_init(ends.client.ssl));
			ends.server.read(buf, sizeof(buf));
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
	} catch(const SocketException&) {
		// (The one that asked takes the refusal for the end.)
	}
	EXPECT_EQ(0, SSL_num_renegotiations(ends.client.ssl));
	EXPECT_EQ(info, ends.client.getTlsInfo());
}
