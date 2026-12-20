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

// The layout of the chat reports (/stats, /netstat, ...): an editor for the plain and the RTF0 template of each report, and
// a preview of what the report would send, made from this computer's values as you type. Edits are saved to
// StatsTemplates.txt after a pause in typing; nothing else in that file is touched (win32/frames/experimental/StatsTab).

#pragma once

#include "ExperimentalTab.h"

#include <memory>

class QComboBox;
class QEvent;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTextEdit;
class QTimer;

namespace nox {

class StatsTab : public ExperimentalTab {
	Q_OBJECT

public:
	explicit StatsTab(LiveSettings& live, QWidget* parent = nullptr);
	~StatsTab() override;

	void refresh() override;
	void commit() override;

	// What the self-test drives.
	QComboBox* reportBox() const { return reports; }
	QComboBox* formatBox() const { return formats; }
	QComboBox* insertBox() const { return inserts; }
	QPlainTextEdit* editorBox() const { return editor; }
	QTextEdit* previewBox() const { return preview; }
	QPushButton* resetLayoutButton() const { return resetLayout; }
	QPushButton* resetAllButton() const { return resetAll; }
	QPushButton* openFileButton() const { return openFile; }
	QLabel* editorStatusLabel() const { return editorStatus; }
	QLabel* previewStatusLabel() const { return previewStatus; }
	/** Whether the layout was read and the preview made (they wait until the tab is on screen). */
	bool isFilled() const { return filled; }
	/** The section of the file being edited: "stats", "stats-rich", ... */
	QString editedSectionName() const;
	/** Whether the edit waits for its typing pause. */
	bool hasPendingEdit() const { return pending; }
	/** The same as the buttons, without the questions. */
	void resetThisLayout();
	void resetEveryLayout();
	void openTheFile();
	/** The values the preview was made from (kept for half a minute): asking the system wakes sleeping drives. */
	void forgetValues();

protected:
	void build() override;
	/** Leaving the editor saves what was typed. */
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	bool selectedRich() const;
	QString selectedSection() const;
	/** Show the stored layout of the selected section. */
	void loadEditor();
	void handleSelectionChanged();
	void handleEdited();
	/** Write the edited layout to the file. */
	void save();
	void updatePreview();
	void handleInsert();
	void askResetAll();
	void setEditorStatus(const QString& text);

	QComboBox* reports = nullptr;
	QComboBox* formats = nullptr;
	QComboBox* inserts = nullptr;
	QPlainTextEdit* editor = nullptr;
	QPushButton* resetLayout = nullptr;
	QPushButton* resetAll = nullptr;
	QPushButton* openFile = nullptr;
	QLabel* editorStatus = nullptr;
	QTextEdit* preview = nullptr;
	QLabel* previewStatus = nullptr;
	QTimer* saveTimer = nullptr;

	/** The section the editor's text belongs to, and the text as it is stored (so that an edit that changes nothing
	 * writes nothing). */
	QString editedSection;
	QString storedText;
	/** The layout file can't be used, so editing is off until it is fixed or reset. */
	bool fileUnusable = false;
	bool loading = false;
	bool pending = false;
	bool filled = false;

	struct Values;
	std::unique_ptr<Values> values;
};

}
