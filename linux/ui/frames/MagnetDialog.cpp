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

#include "MagnetDialog.h"

#include "Convert.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <dcpp/hash/value/Encoder.h>
#include <dcpp/util/Util.h>

namespace nox {

namespace magnet {

QString make(const QString& hash, const QString& file, qint64 size) {
	QString result = QStringLiteral("magnet:?xt=urn:tree:tiger:") + hash;
	if(size >= 0) {
		result += QStringLiteral("&xl=") + QString::number(size);
	}
	return result + QStringLiteral("&dn=") + qs(dcpp::Util::encodeURI(ss(file)));
}

bool isTth(const QString& text) {
	const auto value = ss(text);
	return value.size() == 39 && dcpp::Encoder::isBase32(value);
}

} // namespace magnet

namespace {

QLabel* wrapped(const QString& text, QWidget* parent) {
	auto* label = new QLabel(text, parent);
	label->setTextFormat(Qt::PlainText);
	label->setWordWrap(true);
	return label;
}

QLineEdit* readOnly(const QString& text, QWidget* parent) {
	auto* edit = new QLineEdit(text, parent);
	edit->setReadOnly(true);
	return edit;
}

} // namespace

MagnetDialog::MagnetDialog(QWidget* parent, const dcpp::Magnet::Metadata& metadata, const QString& target, bool hubOnly) : QDialog(parent) {
	setObjectName(QStringLiteral("magnetDialog"));
	setWindowTitle(tr("Magnet link"));
	setMinimumWidth(560);
	auto* layout = new QVBoxLayout(this);
	layout->setSpacing(8);

	layout->addWidget(wrapped(!metadata.hash.empty()
		? tr("Search for this file or add it to the download queue. Downloads start when a matching source is found.")
		: hubOnly
			? tr("This magnet link contains search keywords. Search this hub for matching files.")
			: tr("This magnet link contains search keywords. Search connected hubs for matching files."), this));

	auto* details = new QFormLayout();
	details->addRow(tr("Filename:"), readOnly(metadata.name.empty() ? tr("Not supplied") : qs(metadata.name), this));
	details->addRow(metadata.hash.empty() ? tr("Search keywords:") : tr("File hash:"), readOnly(qs(metadata.hash.empty() ? metadata.key : metadata.hash), this));
	details->addRow(tr("Size:"), readOnly(metadata.size < 0 ? tr("Unknown")
		: tr("%1 (%2 bytes)").arg(qs(dcpp::Util::formatBytes(metadata.size))).arg(metadata.size), this));
	layout->addLayout(details);

	auto* location = new QHBoxLayout();
	auto* saveAs = new QLabel(tr("Save as:"), this);
	location->addWidget(saveAs);
	destination = new QLineEdit(target, this);
	saveAs->setBuddy(destination);
	destination->setObjectName(QStringLiteral("destination"));
	destination->setEnabled(metadata.canDownload());
	location->addWidget(destination, 1);
	auto* browse = new QPushButton(tr("Browse..."), this);
	browse->setEnabled(metadata.canDownload());
	connect(browse, &QPushButton::clicked, this, [this] {
		const auto path = QFileDialog::getSaveFileName(this, tr("Download magnet file"), destination->text(), tr("All files (*)"));
		if(!path.isEmpty()) {
			destination->setText(path);
		}
	});
	location->addWidget(browse);
	layout->addLayout(location);

	layout->addWidget(wrapped((metadata.canDownload()
		? tr("Connect to a hub to find sources. Further source searches follow your download queue settings.")
		: tr("Downloading requires a file hash and size. Search to find the missing information."))
		+ QLatin1Char('\n') + tr("Remembered downloads use the default download directory."), this));
	remember = new QCheckBox(tr("Remember this action"), this);
	remember->setObjectName(QStringLiteral("remember"));
	layout->addWidget(remember);

	auto* buttons = new QHBoxLayout();
	buttons->addStretch(1);
	auto* search = new QPushButton(tr("Search"), this);
	search->setObjectName(QStringLiteral("search"));
	search->setDefault(true);
	connect(search, &QPushButton::clicked, this, [this] { choose(Action::Search); });
	buttons->addWidget(search);
	auto* download = new QPushButton(tr("Download"), this);
	download->setObjectName(QStringLiteral("download"));
	download->setEnabled(metadata.canDownload());
	connect(download, &QPushButton::clicked, this, [this] { choose(Action::Download); });
	buttons->addWidget(download);
	auto* cancel = new QPushButton(tr("Cancel"), this);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	buttons->addWidget(cancel);
	layout->addLayout(buttons);
	search->setFocus();
}

QString MagnetDialog::target() const {
	return destination->text();
}

bool MagnetDialog::remembered() const {
	return remember->isChecked();
}

void MagnetDialog::choose(Action action) {
	if(action == Action::Download && destination->text().isEmpty()) {
		destination->setFocus();
		return;
	}
	chosen = action;
	accept();
}

} // namespace nox
