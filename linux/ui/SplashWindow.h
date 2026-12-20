/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The window shown while the program starts: the Windows program's splash window (win32/SplashWindow). A 440 by 300
// pixel frameless window in the middle of the screen with the icon, the name, the version, what is being loaded and a
// thin bar of the progress. It is shown only when the start takes a while (a fast start never flashes it), and its
// colors are the theme's once the settings are loaded.

#pragma once

#include <QColor>
#include <QString>
#include <QWidget>

class QTimer;

namespace nox {

class SplashWindow : public QWidget {
	Q_OBJECT

public:
	/** The colors the splash is drawn with. */
	struct Palette {
		QColor background;
		QColor text;
		QColor disabledText;
		QColor border;
	};

	/** `visible` is false when there is no screen to show it on (the offscreen platform of the self-test). */
	explicit SplashWindow(bool visible = true);
	~SplashWindow() override;

	/** The settings are loaded: the theme's colors are read, and the splash may show. */
	void settingsLoaded();
	/** What is being loaded ("Loading: <stage>"). */
	void setStage(const QString& stage);
	/** How far the start is, from 0 to 1; it never goes back. */
	void setProgress(float value);
	/** The start is over: the splash goes. */
	void finish();

	QString status() const { return statusText; }
	float progress() const { return progressValue; }
	bool isFinished() const { return finished; }
	bool settingsAreLoaded() const { return settingsReady; }
	/** The colors it is drawn with now. */
	Palette palette() const { return colors; }
	/** Whether the time of showing came: the settings are loaded and the start took 350 ms. */
	bool dueToShow() const;
	/** Shows it when it is due, as the timer does every 50 ms. */
	void showWhenDue();

protected:
	void paintEvent(QPaintEvent* event) override;
	void closeEvent(QCloseEvent* event) override;

private:
	void place();

	bool wantShown;
	bool settingsReady = false;
	bool finished = false;
	QString statusText;
	float progressValue = 0;
	Palette colors;
	qint64 started;
	QTimer* timer;
};

} // namespace nox
