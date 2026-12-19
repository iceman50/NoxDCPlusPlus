/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// What the core says about a connection or a transfer, as the list of transfers takes it. Kept apart from
// TransferView.h: the plugin header of the core defines Bool, which the code Qt generates for a header can not stand.

#pragma once

#include "Core.h"

#include <QMetaType>
#include <QString>

#include <dcpp/connection/ConnectionType.h>
#include <dcpp/hash/value/MerkleTree.h>
#include <dcpp/user/HintedUser.h>

namespace nox {

/** What the core says about a connection or a transfer, as the list takes it. The fields that are set are named
in `mask`. */
struct TransferUpdate {
	enum : quint32 {
		MaskStatus = 1 << 0,
		MaskStatusString = 1 << 1,
		MaskSpeed = 1 << 2,
		MaskTransferred = 1 << 3,
		MaskCipher = 1 << 4,
		MaskIp = 1 << 5,
		MaskCountry = 1 << 6,
		MaskPath = 1 << 7,
		MaskHttp = 1 << 8
	};

	TransferUpdate() = default;
	TransferUpdate(const dcpp::HintedUser& user, dcpp::ConnectionType type, const QString& token = QString(), bool failed = false) :
		user(user), type(type), transferFailed(failed), token(token) { }
	explicit TransferUpdate(dcpp::ConnectionType type) : type(type) { }

	void setFile(const QString& file) { path = file; mask |= MaskPath; }
	void setStatus(bool isRunning) { running = isRunning; mask |= MaskStatus; }
	void setStatusString(const QString& text) { statusString = text; mask |= MaskStatusString; }
	void setTransferred(qint64 done, qint64 onTheWire, qint64 total) { transferred = done; actual = onTheWire; size = total; mask |= MaskTransferred; }
	void setSpeed(qint64 bytesPerSecond) { speed = bytesPerSecond; mask |= MaskSpeed; }
	void setCipher(const QString& text) { cipher = text; mask |= MaskCipher; }
	void setIp(const QString& text) { ip = text; mask |= MaskIp; }
	void setCountry(const QString& text, const QString& code) { country = text; countryCode = code; mask |= MaskCountry; }
	void setHttp() { mask |= MaskHttp; }
	bool isHttp() const { return (mask & MaskHttp) != 0; }

	quint32 mask = 0;
	dcpp::HintedUser user;
	dcpp::ConnectionType type = dcpp::CONNECTION_TYPE_DOWNLOAD;
	bool transferFailed = false;
	QString token;
	dcpp::TTHValue tth;
	QString path, tempPath;
	bool running = false;
	qint64 transferred = 0, actual = 0, size = 0, speed = 0;
	QString statusString, cipher, ip, country, countryCode;
};

} // namespace nox
