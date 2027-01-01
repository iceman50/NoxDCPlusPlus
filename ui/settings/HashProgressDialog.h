/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The dialog that shows the indexing (hashing) of the files that were added to the share.

#pragma once

#include <QDialog>

#include <cstddef>
#include <cstdint>

class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

namespace nox {

class HashProgressDialog : public QDialog {
	Q_OBJECT

public:
	/** With `autoClose` the dialog closes itself when there is nothing left to index. */
	explicit HashProgressDialog(QWidget* parent, bool autoClose = false);
	~HashProgressDialog() override;

	int exec() override;

protected:
	void keyPressEvent(QKeyEvent* event) override;

private:
	/** Shows the numbers; false when the dialog is done with. */
	bool updateStats();
	void handlePauseResume();
	void setButtonState();

	QLabel* file;
	QLabel* stat;
	QLabel* speed;
	QLabel* left;
	QProgressBar* progress;
	QPushButton* pauseResume;
	QTimer* timer;

	uint64_t startTime;
	uint64_t startBytes;
	size_t startFiles;
	bool autoClose;
};

}
