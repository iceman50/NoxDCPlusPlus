/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <QByteArray>
#include <QString>

namespace nox {

/** What a client gets from the web server of the program. */
struct WebAnswer {
	/** The certificate of the server: its SHA-256, in small hexadecimal digits. Empty when there was no connection. */
	QString fingerprint;
	/** The version of TLS that both agreed on. */
	QString protocol;
	/** The first line of the answer, and everything after its headers. */
	QByteArray status, body;
};

/** Asks the web server on this computer for a page, over HTTPS. The windows go on meanwhile, because the server can need their thread.
(With OpenSSL, as the program itself: the Qt that is in the program for Windows has no TLS.) */
WebAnswer askWebServer(int port, const QByteArray& path);

} // namespace nox
