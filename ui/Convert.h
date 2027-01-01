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

#include <QColor>
#include <QString>

namespace nox {

inline QString qs(const std::string& text) {
	return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

inline std::string ss(const QString& text) {
	const QByteArray bytes = text.toUtf8();
	return std::string(bytes.constData(), static_cast<size_t>(bytes.size()));
}

/** A color of the core (0x00BBGGRR) as a Qt color. */
inline QColor colorOf(int colorref) {
	return QColor(colorref & 0xFF, (colorref >> 8) & 0xFF, (colorref >> 16) & 0xFF);
}

/** A Qt color as a color of the core. */
inline int colorRefOf(const QColor& color) {
	return color.red() | (color.green() << 8) | (color.blue() << 16);
}

} // namespace nox
