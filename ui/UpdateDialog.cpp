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

#include "UpdateDialog.h"

#include "Convert.h"
#include "PlainText.h"
#include "Updates.h"

#include <QApplication>
#include <QClipboard>
#include <QDate>
#include <QDir>
#include <QLabel>
#include <QHBoxLayout>
#include <QLocale>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

#include <dcpp/core/version.h>

namespace nox {

UpdateDialog::UpdateDialog(Updates& updates_, QWidget* parent) : QDialog(parent), updates(updates_) {
	const auto& info = *updates.found();
	setObjectName(QStringLiteral("UpdateDialog"));
	setWindowTitle(tr("New version of NoxDC++"));
	setAttribute(Qt::WA_DeleteOnClose);

	auto* all = new QVBoxLayout(this);
	auto* title = new QLabel(tr("NoxDC++ %1 is available").arg(qs(info.version)), this);
	title->setTextFormat(Qt::PlainText);
	auto font = title->font();
	font.setBold(true);
	font.setPointSizeF(font.pointSizeF() * 1.2);
	title->setFont(font);
	all->addWidget(title);

	const auto date = QDate::fromString(qs(info.date), Qt::ISODate);
	auto about = tr("You have %1.").arg(qs(dcpp::versionString));
	if(date.isValid()) {
		about += QLatin1Char(' ') + tr("It was released on %1.").arg(QLocale().toString(date, QLocale::LongFormat));
	}
	const auto* package = updates.package();
	const auto way = package ? updates.way() : Updates::Way::Page;
	const auto size = package ? QLocale().formattedDataSize(package->size, 1) : QString();
	about += QStringLiteral("\n\n");
	switch(way) {
	case Updates::Way::Replace:
		about += tr("It can be downloaded now (%1). NoxDC++ then closes, replaces its program files and starts again. Your settings, downloads and lists stay as they are.").arg(size);
		break;
	case Updates::Way::Setup:
		about += tr("It can be downloaded now (%1). NoxDC++ then closes, and its setup program installs the new version.").arg(size);
		break;
	case Updates::Way::Package:
		about += tr("Its package for your system can be downloaded now (%1). You then install it with the command that appears here.").arg(size);
		break;
	default:
		about += tr("You can get it from its page.");
	}
	text = new QLabel(about, this);
	text->setTextFormat(Qt::PlainText);
	text->setWordWrap(true);
	all->addWidget(text);

	if(!info.notes.empty()) {
		auto* notes = new QPlainTextEdit(qs(info.notes), this);
		notes->setObjectName(QStringLiteral("UpdateNotes"));
		notes->setReadOnly(true);
		notes->setTabChangesFocus(true);
		notes->setAccessibleName(tr("What is new"));
		all->addWidget(notes, 1);
	}

	bar = new QProgressBar(this);
	bar->setRange(0, 1000);
	bar->hide();
	all->addWidget(bar);
	state = new QLabel(this);
	state->setTextFormat(Qt::PlainText);
	state->setWordWrap(true);
	state->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
	state->hide();
	all->addWidget(state);

	auto* buttons = new QHBoxLayout;
	all->addLayout(buttons);
	auto* page = new QPushButton(tr("Open its page"), this);
	page->setObjectName(QStringLiteral("UpdatePage"));
	connect(page, &QPushButton::clicked, this, [this, address = qs(info.page)] { Q_EMIT openPage(address); });
	buttons->addWidget(page);
	skip = new QPushButton(tr("Skip this version"), this);
	skip->setObjectName(QStringLiteral("UpdateSkip"));
	skip->setToolTip(tr("NoxDC++ says nothing of it again until there is a newer one."));
	connect(skip, &QPushButton::clicked, this, [this] {
		updates.skip();
		close();
	});
	buttons->addWidget(skip);
	buttons->addStretch(1);
	later = new QPushButton(tr("Later"), this);
	later->setObjectName(QStringLiteral("UpdateLater"));
	connect(later, &QPushButton::clicked, this, &QWidget::close);
	buttons->addWidget(later);
	go = new QPushButton(tr("Download"), this);
	go->setObjectName(QStringLiteral("UpdateGo"));
	connect(go, &QPushButton::clicked, this, &UpdateDialog::start);
	buttons->addWidget(go);
	go->setVisible(way != Updates::Way::Page);
	(way == Updates::Way::Page ? page : go)->setDefault(true);

	connect(&updates, &Updates::progress, this, &UpdateDialog::showProgress);
	connect(&updates, &Updates::downloaded, this, &UpdateDialog::finish);
	resize(520, info.notes.empty() ? sizeHint().height() : 420);
}

UpdateDialog::~UpdateDialog() {
	updates.cancel();
}

void UpdateDialog::start() {
	if(updates.ready()) {
		if(const auto command = updates.command(); !command.isEmpty()) {
			QApplication::clipboard()->setText(command);
			return;
		}
		Q_EMIT install();
		return;
	}
	go->setEnabled(false);
	skip->setEnabled(false);
	later->setText(tr("Cancel"));
	bar->setValue(0);
	bar->show();
	state->hide();
	updates.download();
}

void UpdateDialog::showProgress(qint64 done, qint64 size) {
	bar->setValue(size > 0 ? static_cast<int>(done * 1000 / size) : 0);
	state->setText(tr("%1 of %2").arg(QLocale().formattedDataSize(done, 1), QLocale().formattedDataSize(size, 1)));
	state->show();
}

void UpdateDialog::finish(const QString& error) {
	bar->hide();
	go->setEnabled(true);
	skip->setEnabled(true);
	later->setText(tr("Later"));
	state->show();
	if(!error.isEmpty()) {
		state->setText(tr("The download failed: %1").arg(error));
		go->setText(tr("Try again"));
		return;
	}
	const auto& plan = *updates.ready();
	switch(plan.way) {
	case Updates::Way::Replace:
		state->setText(tr("The new version is ready. Transfers that are running stop, and go on later."));
		go->setText(tr("Restart now"));
		break;
	case Updates::Way::Setup:
		state->setText(tr("The setup program is ready. Transfers that are running stop, and go on later."));
		go->setText(tr("Close and install"));
		break;
	default:
		state->setText(tr("The package is %1. This command installs it:").arg(QDir::toNativeSeparators(plan.path)) + QStringLiteral("\n\n") + updates.command());
		go->setText(tr("Copy the command"));
	}
	go->setFocus();
}

} // namespace nox
