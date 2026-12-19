/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The Styles / User matching page and the dialog of a definition.

#pragma once

#include "SettingsPage.h"

#include <dcpp/user/UserMatch.h>

#include <QDialog>

#include <vector>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace nox {

/** A user matching definition: who it matches and what happens to their chat messages. */
class UserMatchDialog : public QDialog {
	Q_OBJECT

public:
	explicit UserMatchDialog(QWidget* parent, const dcpp::UserMatch* initialMatcher = nullptr);

	const dcpp::UserMatch& getResult() const { return result; }

private:
	void handleOKClicked();
	void addRow(const dcpp::UserMatch::Rule* rule = nullptr);

	QLineEdit* name;
	QCheckBox* favs;
	QCheckBox* ops;
	QCheckBox* bots;
	QVBoxLayout* rules;
	QCheckBox* forceChat;
	QCheckBox* ignoreChat;

	dcpp::UserMatch result;
};

class UserMatchPage : public SettingsPage {
	Q_OBJECT

public:
	explicit UserMatchPage(QWidget* parent);

	void write() override;

protected:
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void setDirty() { dirty = true; }
	void handleSelectionChanged();
	void handleAddClicked();
	void handleEditClicked();
	void handleMoveClicked(int delta);
	void handleRemoveClicked();

	void addEntry(const dcpp::UserMatch& matcher, int index = -1);
	static QString tooltipOf(const dcpp::UserMatch& matcher);
	/** The rows that are selected, by index, from the first. */
	std::vector<int> selection() const;

	Table* table;
	QPushButton* edit;
	QPushButton* up;
	QPushButton* down;
	QPushButton* remove;

	std::vector<dcpp::UserMatch> list;
	bool dirty;
};

}
