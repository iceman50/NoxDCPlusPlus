/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// Help > About NoxDC++, laid out as the Windows program's about window (win32/dialog/AboutDlg): the icon, name, version and
// revision, the address of the project, the TTH of the program, the build and runtime information with Refresh and
// Copy information, the totals of all runs, and OK.

#pragma once

#include <QDialog>
#include <QUrl>

#include <functional>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTimer;

namespace nox {

class AboutDialog : public QDialog {
	Q_OBJECT

public:
	explicit AboutDialog(QWidget* parent = nullptr);
	~AboutDialog() override;

	/** Starts reading the program file for its TTH (the Windows program does it at its start); the about window shows
	 * it when it is done. Harmless to call again. */
	static void startHashingProgram();
	/** The TTH of the program file (base 32), empty until it is known. */
	static QString programHash();

	/** The text of the build and runtime information, made now (the Refresh button puts it in the window again). */
	static QString runtimeInformation();

	/** How a click on the address of the project opens it (the desktop's browser by default). */
	void setUrlOpener(std::function<void (const QUrl&)> opener) { urlOpener = std::move(opener); }

	// For the self-test.
	QString infoText() const;
	QString tthText() const;
	QStringList totalsTexts() const;
	QLabel* titleLabel() const { return caption; }
	QLabel* linkLabel() const { return link; }
	QPushButton* refreshButton() const { return refresh; }
	QPushButton* copyButton() const { return copy; }
	QPushButton* okButton() const { return ok; }
	QPlainTextEdit* infoBox() const { return info; }

private:
	void showHash();

	QLabel* caption;
	QLabel* link;
	QLineEdit* tth;
	QPlainTextEdit* info;
	QPushButton* refresh;
	QPushButton* copy;
	QPushButton* ok;
	QLabel* uploaded;
	QLabel* ratio;
	QTimer* hashTimer;
	std::function<void (const QUrl&)> urlOpener;
};

} // namespace nox
