/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "HelpTexts.h"

#include <QHash>

namespace nox {

QString helpText(const QString& id) {
	static const QHash<QString, QString> table = [] {
		QHash<QString, QString> all;
		for(int i = 0; i < helpTextCount; ++i) {
			all.insert(QString::fromLatin1(helpTexts[i].id), QString::fromUtf8(helpTexts[i].html));
		}
		return all;
	}();
	return table.value(id);
}

QString helpTip(const QString& id) {
	const auto text = helpText(id);
	return text.isEmpty() ? text : QStringLiteral("<div>") + text + QStringLiteral("</div>");
}

}
