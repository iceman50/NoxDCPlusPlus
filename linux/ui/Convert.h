/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Text between the core (std::string, UTF-8 throughout) and Qt (QString, UTF-16).

#pragma once

#include <string>

#include <QString>

namespace nox {

inline QString qs(const std::string& text) {
	return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

inline std::string ss(const QString& text) {
	const QByteArray bytes = text.toUtf8();
	return std::string(bytes.constData(), static_cast<size_t>(bytes.size()));
}

} // namespace nox
