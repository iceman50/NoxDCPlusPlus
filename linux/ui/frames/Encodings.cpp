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

#include "Encodings.h"

#include "Core.h"

#include <QComboBox>
#include <QStringList>

#include <dcpp/util/text/Text.h>

namespace nox {

namespace {

// The code pages Windows lists as installed by default, with its names for them.
const char* const names[] = {
	"437 (OEM - United States)",
	"720 (Arabic - DOS)",
	"737 (OEM - Greek 437G)",
	"775 (OEM - Baltic)",
	"850 (OEM - Multilingual Latin I)",
	"852 (OEM - Latin II)",
	"855 (OEM - Cyrillic)",
	"857 (OEM - Turkish)",
	"858 (OEM - Multilingual Latin I + Euro)",
	"862 (OEM - Hebrew)",
	"866 (OEM - Russian)",
	"874 (ANSI/OEM - Thai)",
	"932 (ANSI/OEM - Japanese Shift-JIS)",
	"936 (ANSI/OEM - Simplified Chinese GBK)",
	"949 (ANSI/OEM - Korean)",
	"950 (ANSI/OEM - Traditional Chinese Big5)",
	"1250 (ANSI - Central Europe)",
	"1251 (ANSI - Cyrillic)",
	"1252 (ANSI - Latin I)",
	"1253 (ANSI - Greek)",
	"1254 (ANSI - Turkish)",
	"1255 (ANSI - Hebrew)",
	"1256 (ANSI - Arabic)",
	"1257 (ANSI - Baltic)",
	"1258 (ANSI/OEM - Vietnam)",
	"20866 (Russian - KOI8)",
	"21866 (Ukrainian - KOI8-U)",
	"28591 (ISO 8859-1 Latin I)",
	"28592 (ISO 8859-2 Central Europe)",
	"28595 (ISO 8859-5 Cyrillic)",
	"28597 (ISO 8859-7 Greek)",
	"28599 (ISO 8859-9 Turkish)",
	"28605 (ISO 8859-15 Latin 9)",
	"51932 (EUC - Japanese)",
	"51949 (EUC - Korean)",
	"54936 (GB18030 Simplified Chinese)",
	"65001 (UTF-8)",
};

} // namespace

void fillEncodings(QComboBox* box, const QString& defaultLabel, const QString& current) {
	box->clear();
	box->addItem(defaultLabel);
	const int currentPage = current.isEmpty() ? 0 : dcpp::Text::getCodePage(current.toStdString());
	int selected = 0;
	int index = 1;
	for(const char* name : names) {
		const QString text = QString::fromLatin1(name);
		box->addItem(text);
		if(currentPage > 0 && text.section(QLatin1Char(' '), 0, 0).toInt() == currentPage) {
			selected = index;
		}
		++index;
	}
	// A name this list does not have (a profile from elsewhere) is kept rather than lost.
	if(!current.isEmpty() && selected == 0) {
		box->addItem(current);
		selected = index;
	}
	box->setCurrentIndex(selected);
}

QString selectedEncoding(const QComboBox* box) {
	return box->currentIndex() <= 0 ? QString() : box->currentText();
}

} // namespace nox
