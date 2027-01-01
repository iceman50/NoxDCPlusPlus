/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "HashProgressDialog.h"

#include "HelpViewer.h"
#include "Icons.h"
#include "SettingsPage.h"

#include <dcpp/core/thread/Thread.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/hash/HashManager.h>
#include <dcpp/util/Util.h>

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

using namespace dcpp;

namespace nox {

namespace {

const int progressBarMax = 10000;

QString fromStd(const std::string& text) {
	return QString::fromStdString(text);
}

}

HashProgressDialog::HashProgressDialog(QWidget* parent, bool autoClose_) :
QDialog(parent),
file(nullptr),
stat(nullptr),
speed(nullptr),
left(nullptr),
progress(nullptr),
pauseResume(nullptr),
timer(new QTimer(this)),
startTime(0),
startBytes(0),
startFiles(0),
autoClose(autoClose_)
{
	setHelp(this, "IDH_HASH_PROGRESS");
	setWindowTitle(tr("Creating file index..."));
	setWindowIcon(resIcon("Indexing"));
	setMinimumWidth(500);

	auto column = new QVBoxLayout(this);
	column->setSpacing(3);

	auto intro = new QLabel(tr("Please wait while NoxDC++ indexes your files (they won't be shared until they've been indexed)..."), this);
	intro->setWordWrap(true);
	column->addWidget(intro);

	file = new QLabel(this);
	file->setTextFormat(Qt::PlainText);
	column->addWidget(file);

	{
		auto group = new GroupBox(tr("Statistics"), this);
		column->addWidget(group);
		auto cur = vbox(group);
		stat = new QLabel(this);
		speed = new QLabel(this);
		left = new QLabel(this);
		cur->addWidget(stat);
		cur->addWidget(speed);
		cur->addWidget(left);
	}

	progress = new QProgressBar(this);
	progress->setRange(0, progressBarMax);
	progress->setTextVisible(false);
	column->addWidget(progress);

	{
		auto cur = new QHBoxLayout();
		cur->addStretch(1);

		auto background = new QPushButton(resIcon("OK"), tr("Run in background"), this);
		background->setDefault(true);
		connect(background, &QPushButton::clicked, this, &QDialog::accept);
		cur->addWidget(background);

		pauseResume = new QPushButton(this);
		pauseResume->setAutoDefault(false);
		connect(pauseResume, &QPushButton::clicked, this, [this] { handlePauseResume(); });
		cur->addWidget(pauseResume);

		column->addLayout(cur);
	}
	setButtonState();

	std::string tmp;
	startTime = GET_TICK();
	HashManager::getInstance()->getStats(tmp, startBytes, startFiles);
	updateStats();

	HashManager::getInstance()->setPriority(Thread::NORMAL);
	connect(timer, &QTimer::timeout, this, [this] {
		if(!updateStats()) {
			timer->stop();
			accept();
		}
	});
	timer->start(1000);
}

HashProgressDialog::~HashProgressDialog() {
	HashManager::getInstance()->setPriority(Thread::IDLE);
}

int HashProgressDialog::exec() {
	// nothing to wait for
	if(autoClose && !updateStats()) {
		return QDialog::Accepted;
	}
	return QDialog::exec();
}

void HashProgressDialog::keyPressEvent(QKeyEvent* event) {
	if(event->key() == Qt::Key_F1) {
		showHelp(this, QStringLiteral("IDH_HASH_PROGRESS"));
		return;
	}
	QDialog::keyPressEvent(event);
}

bool HashProgressDialog::updateStats() {
	std::string path;
	uint64_t bytes = 0;
	size_t files = 0;
	const uint64_t tick = GET_TICK();

	HashManager::getInstance()->getStats(path, bytes, files);

	if(bytes > startBytes) {
		startBytes = bytes;
	}

	if(files > startFiles) {
		startFiles = files;
	}

	if(autoClose && files == 0) {
		return false;
	}

	file->setText(files ? fromStd(path) : tr("Done"));

	const double timeDiff = static_cast<double>(tick - startTime);

	const bool paused = HashManager::getInstance()->isHashingPaused();
	if(timeDiff < 1000 || files == 0 || bytes == 0 || paused) {
		stat->setText(tr("-.-- files/h, %1 files left").arg(static_cast<uint32_t>(files)));
		speed->setText(tr("-.-- B/s, %1 left").arg(fromStd(Util::formatBytes(static_cast<int64_t>(bytes)))));
		if(paused) {
			left->setText(tr("Paused"));
		} else {
			left->setText(tr("%1 left").arg(tr("-:--:--")));
			progress->setValue(0);
		}

	} else {
		const double fileDiff = static_cast<double>(startFiles) - static_cast<double>(files);
		const double byteDiff = static_cast<double>(startBytes) - static_cast<double>(bytes);

		const double fileStat = fileDiff * 60. * 60. * 1000. / timeDiff;
		const double speedStat = byteDiff * 1000. / timeDiff;

		stat->setText(tr("%1 files/h, %2 files left").arg(fileStat, 0, 'g', 6).arg(static_cast<uint32_t>(files)));
		speed->setText(tr("%1/s, %2 left").arg(fromStd(Util::formatBytes(static_cast<int64_t>(speedStat)))).arg(fromStd(Util::formatBytes(static_cast<int64_t>(bytes)))));

		const double timeLeft = speedStat ? static_cast<double>(bytes) / speedStat : fileStat ? static_cast<double>(files) * 60. * 60. / fileStat : 0;
		left->setText(tr("%1 left").arg(timeLeft ? fromStd(Util::formatSeconds(static_cast<int64_t>(timeLeft))) : tr("-:--:--")));

		progress->setValue(static_cast<int>(progressBarMax * (startBytes ? byteDiff / static_cast<double>(startBytes) :
			startFiles ? fileDiff / static_cast<double>(startFiles) : 0)));
	}

	return true;
}

void HashProgressDialog::handlePauseResume() {
	if(HashManager::getInstance()->isHashingPaused()) {
		HashManager::getInstance()->resumeHashing();
	} else {
		HashManager::getInstance()->pauseHashing();
	}

	setButtonState();
}

void HashProgressDialog::setButtonState() {
	pauseResume->setText(HashManager::getInstance()->isHashingPaused() ? tr("Resume hashing") : tr("Pause hashing"));
}

}
