/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "WebClient.h"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <memory>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

namespace nox {

WebAnswer askWebServer(int port, const QByteArray& path) {
	WebAnswer answer;
	const std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> context(SSL_CTX_new(TLS_client_method()), &SSL_CTX_free);
	const std::unique_ptr<BIO, decltype(&BIO_free_all)> connection(context ? BIO_new_ssl_connect(context.get()) : nullptr, &BIO_free_all);
	if(!connection) {
		return answer;
	}
	auto* bio = connection.get();
	const auto address = QByteArray("127.0.0.1:") + QByteArray::number(port);
	BIO_set_conn_hostname(bio, address.constData());
	BIO_set_nbio(bio, 1);

	QElapsedTimer timer;
	timer.start();
	const auto again = [&] {
		if(!BIO_should_retry(bio) || timer.elapsed() > 15000) {
			return false;
		}
		QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 5);
		return true;
	};
	int done = 0;
	while((done = static_cast<int>(BIO_do_handshake(bio))) <= 0 && again()) { }
	if(done <= 0) {
		return answer;
	}

	SSL* tls = nullptr;
	BIO_get_ssl(bio, &tls);
	answer.protocol = QString::fromLatin1(SSL_get_version(tls));
	const std::unique_ptr<X509, decltype(&X509_free)> certificate(SSL_get1_peer_certificate(tls), &X509_free);
	unsigned char digest[EVP_MAX_MD_SIZE];
	unsigned int length = 0;
	if(certificate && X509_digest(certificate.get(), EVP_sha256(), digest, &length) == 1) {
		answer.fingerprint = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(digest), static_cast<qsizetype>(length)).toHex());
	}

	const auto request = QByteArray("GET ") + path + " HTTP/1.1\r\nHost: localhost:" + QByteArray::number(port) + "\r\nConnection: close\r\n\r\n";
	while((done = BIO_write(bio, request.constData(), static_cast<int>(request.size()))) <= 0 && again()) { }
	QByteArray said;
	char part[4096];
	while(done > 0 && said.size() < 4 * 1024 * 1024) {
		while((done = BIO_read(bio, part, sizeof(part))) <= 0 && again()) { }
		if(done > 0) {
			said.append(part, done);
		}
	}
	const auto headers = said.indexOf("\r\n\r\n");
	answer.status = said.left(said.indexOf("\r\n"));
	answer.body = headers < 0 ? QByteArray() : said.mid(headers + 4);
	return answer;
}

} // namespace nox
