/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "SplashWindow.h"

#include "Core.h"
#include "Convert.h"
#include "settings/Icons.h"
#include "theme/ThemeManager.h"

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QPainter>
#include <QScreen>
#include <QStyleHints>
#include <QTimer>

#include <dcpp/core/version.h>
#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace {

constexpr int Width = 440;
constexpr int Height = 300;
// The blue of the bar, as the Windows splash has it.
const QColor Blue(22, 136, 240);

qint64 now() {
	static QElapsedTimer clock = [] { QElapsedTimer timer; timer.start(); return timer; }();
	return clock.elapsed();
}

} // namespace

SplashWindow::SplashWindow(bool visible) :
	QWidget(nullptr, Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus),
	wantShown(visible),
	statusText(tr("Starting up...")),
	started(now()),
	timer(new QTimer(this))
{
	setAttribute(Qt::WA_ShowWithoutActivating);
	setAttribute(Qt::WA_OpaquePaintEvent);
	setWindowTitle(QStringLiteral(APPNAME));
	setAccessibleName(QStringLiteral(APPNAME));
	setFixedSize(Width, Height);

	// Until the settings are known the colors are those of the platform, as the Windows splash's are of the system.
	const auto standard = QApplication::palette();
	colors = { standard.color(QPalette::Base), standard.color(QPalette::Text), standard.color(QPalette::Disabled, QPalette::Text), QColor(100, 100, 100) };

	// Fast startup never flashes a splash; slow startup has no minimum display time.
	connect(timer, &QTimer::timeout, this, &SplashWindow::showWhenDue);
	timer->start(50);
}

SplashWindow::~SplashWindow() = default;

void SplashWindow::settingsLoaded() {
	using dcpp::SettingsManager;
	const int mode = SettingsManager::getInstance()->get(SettingsManager::THEME_MODE);
	const bool systemDark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
	// The mode of the theme asks for its own colors (dark, or the system's when it is dark); else the platform's.
	if(mode == SettingsManager::THEME_DARK || (mode == SettingsManager::THEME_SYSTEM && systemDark)) {
		auto* settings = SettingsManager::getInstance();
		colors = { colorOf(settings->get(SettingsManager::THEME_BACKGROUND_COLOR)), colorOf(settings->get(SettingsManager::THEME_TEXT_COLOR)),
			colorOf(settings->get(SettingsManager::THEME_DISABLED_TEXT_COLOR)), colorOf(settings->get(SettingsManager::THEME_BORDER_COLOR)) };
	} else {
		colors = { QColor(Qt::white), QColor(Qt::black), QColor(109, 109, 109), QColor(100, 100, 100) };
	}
	settingsReady = true;
	update();
}

void SplashWindow::setStage(const QString& stage) {
	statusText = tr("Loading: %1").arg(stage);
	update();
}

void SplashWindow::setProgress(float value) {
	// Keep completed work visible even across stages and invalid or stale updates.
	if(!std::isfinite(value)) {
		return;
	}
	progressValue = std::max(progressValue, std::clamp(value, 0.0f, 1.0f));
	update();
}

void SplashWindow::finish() {
	finished = true;
	timer->stop();
	close();
}

bool SplashWindow::dueToShow() const {
	return wantShown && !finished && !isVisible() && settingsReady && now() - started >= 350;
}

void SplashWindow::showWhenDue() {
	if(dueToShow()) {
		place();
		show();
		timer->stop();
	}
}

void SplashWindow::place() {
	if(auto* screen = QGuiApplication::primaryScreen()) {
		const auto area = screen->availableGeometry();
		move(area.left() + (area.width() - Width) / 2, area.top() + (area.height() - Height) / 2);
	}
}

void SplashWindow::closeEvent(QCloseEvent* event) {
	// Only finish() takes it away.
	if(finished) {
		QWidget::closeEvent(event);
	} else {
		event->ignore();
	}
}

void SplashWindow::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const int w = width(), h = height();
	painter.fillRect(0, 0, w, h, colors.border);
	painter.fillRect(1, 1, w - 2, h - 2, colors.background);
	const auto icon = resIcon("DCPlusPlus").pixmap(80, 80);
	painter.drawPixmap((w - 80) / 2, 34, 80, 80, icon);

	QFont titleFont = font();
	titleFont.setPixelSize(26);
	titleFont.setWeight(QFont::DemiBold);
	QFont detailFont = font();
	detailFont.setPixelSize(13);
	detailFont.setWeight(QFont::Normal);
	const auto text = [&](const QString& value, int top, int rowHeight, const QFont& face, const QColor& color, Qt::Alignment align) {
		painter.setFont(face);
		painter.setPen(color);
		const QRect rect(32, top, w - 64, rowHeight);
		painter.drawText(rect, align | Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextDontClip, QFontMetrics(face).elidedText(value, Qt::ElideRight, rect.width()));
	};
	text(QStringLiteral(APPNAME), 128, 36, titleFont, colors.text, Qt::AlignHCenter);
	text(qs(dcpp::versionString), 168, 22, detailFont, colors.disabledText, Qt::AlignHCenter);
	text(tr("Starting up..."), 196, 22, detailFont, colors.disabledText, Qt::AlignHCenter);
	text(statusText, 240, 22, detailFont, colors.text, Qt::AlignLeft);

	const int left = 32, top = 272, barWidth = w - 64, barHeight = 4;
	const auto track = colorOf(blendColors(colorRefOf(colors.background), colorRefOf(colors.text), 32));
	painter.fillRect(left, top, barWidth, barHeight, track);
	painter.fillRect(left, top, static_cast<int>(barWidth * progressValue), barHeight, Blue);
}

} // namespace nox
