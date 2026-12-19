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

#include "TextFrame.h"

#include "Convert.h"
#include "Core.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QFontDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringDecoder>
#include <QVBoxLayout>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

const char* const TextFrame::id = "Text";
const int TextFrame::maxBytes = 64 * 1024;

QFont TextFrame::viewerFont() {
	QFont font = QApplication::font();
	const auto saved = qs(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::TEXT_VIEWER_FONT));
	// A setting that the Windows program wrote is not a font here; it stays unused rather than breaking the window.
	if(!saved.isEmpty()) {
		QFont chosen;
		if(chosen.fromString(saved)) {
			font = chosen;
		}
	}
	return font;
}

TextFrame::TextFrame(const QString& path, bool temporary, QWidget* parent) :
	Frame(QString::fromLatin1(id), parent), filePath(path), temporary(temporary)
{
	setTitle(QFileInfo(path).fileName());
	setIcon(resIcon("File"));
	setHelpId("IDH_TEXT_VIEWER");

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(4, 4, 4, 2);

	view = new QPlainTextEdit(this);
	view->setObjectName(QStringLiteral("textPad"));
	view->setReadOnly(true);
	view->setUndoRedoEnabled(false);
	view->setFont(viewerFont());
	setHelp(view, "IDH_TEXT_VIEWER");
	outer->addWidget(view, 1);

	auto* row = new QHBoxLayout();
	fontChange = new QPushButton(tr("Change the text viewer font"), this);
	fontChange->setObjectName(QStringLiteral("textFont"));
	setHelp(fontChange, "IDH_TEXT_FONT");
	connect(fontChange, &QPushButton::clicked, this, &TextFrame::chooseFont);
	row->addWidget(fontChange);
	row->addStretch(1);
	outer->addLayout(row);

	status = new QLabel(tr("Viewing text file: %1").arg(path), this);
	status->setObjectName(QStringLiteral("textStatus"));
	status->setTextInteractionFlags(Qt::TextSelectableByMouse);
	outer->addWidget(status);

	load();
}

TextFrame::~TextFrame() {
	if(temporary) {
		QFile::remove(filePath);
	}
}

void TextFrame::load() {
	QFile file(filePath);
	if(!file.open(QIODevice::ReadOnly)) {
		view->setPlainText(file.errorString());
		return;
	}
	// A few bytes more than the limit, so that the cut can be moved back to where a character begins.
	QByteArray data = file.read(maxBytes + 4);
	if(data.size() > maxBytes) {
		int cut = maxBytes;
		while(cut > 0 && (static_cast<uchar>(data[cut]) & 0xC0) == 0x80) {
			--cut;
		}
		data.truncate(cut);
	}
	QStringDecoder decoder(QStringDecoder::Utf8);
	QString text = decoder.decode(data);
	if(decoder.hasError()) {
		// Not UTF-8: what the system makes of it (old text files are mostly in the charset of their country).
		text = QString::fromLocal8Bit(data);
	}
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
	view->setPlainText(text);
}

QString TextFrame::text() const {
	return view->toPlainText();
}

QString TextFrame::statusText() const {
	return status->text();
}

void TextFrame::chooseFont() {
	bool ok = false;
	const QFont chosen = QFontDialog::getFont(&ok, view->font(), this, tr("Change the text viewer font"));
	if(ok) {
		view->setFont(chosen);
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::TEXT_VIEWER_FONT, ss(chosen.toString()));
	}
}

} // namespace nox
