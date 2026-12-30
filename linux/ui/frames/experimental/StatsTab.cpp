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

#include "Core.h"
#include "StatsTab.h"

#include "ChatMarkup.h"
#include "Convert.h"
#include "LiveSettings.h"
#include "SystemStats.h"
#include "settings/SettingsPage.h"

#include <QComboBox>
#include <QDateTime>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>

#include <algorithm>

#include <dcpp/message/RichText.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/StatsTemplate.h>

namespace nox {

using dcpp::Exception;
using dcpp::SettingsManager;
using dcpp::StatsTemplate;

/** How long the values in the preview are kept before they are read from the system again: reading them asks every
 * drive, which can wake a sleeping one, so it is not done on every key. */
struct StatsTab::Values {
	StatsTemplate::Values current;
	qint64 time = 0;
	static constexpr qint64 lifetime = 30000;
};

namespace {

const char* const statsHelp = "IDH_SETTINGS_EXPERIMENTAL_STATS";
const char* const insertHelp = "IDH_SETTINGS_EXPERIMENTAL_STATS_INSERT";
const char* const editorHelp = "IDH_SETTINGS_EXPERIMENTAL_STATS_EDITOR";
const char* const resetHelp = "IDH_SETTINGS_EXPERIMENTAL_STATS_RESET";
const char* const previewHelp = "IDH_SETTINGS_EXPERIMENTAL_STATS_PREVIEW";

bool isBlank(const QString& line) {
	return line.trimmed().isEmpty();
}

/** What the file keeps of a layout: no blank lines before or after it. */
QString trimBlankLines(const QString& text) {
	auto lines = text.split(QLatin1Char('\n'));
	int first = 0, last = static_cast<int>(lines.size());
	while(first < last && isBlank(lines[first])) ++first;
	while(last > first && isBlank(lines[last - 1])) --last;
	return lines.mid(first, last - first).join(QLatin1Char('\n'));
}

}

StatsTab::StatsTab(LiveSettings& live, QWidget* parent) : ExperimentalTab(tr("Chat reports"), live, parent), values(std::make_unique<Values>()) {
}

StatsTab::~StatsTab() = default;

void StatsTab::build() {
	{
		auto* group = addGroup(Left, tr("Report layout"), statsHelp, true);
		auto* grid = groupGrid(group);

		auto* selectors = new QHBoxLayout;
		selectors->addWidget(new QLabel(tr("Report"), group));
		reports = new QComboBox(group);
		reports->setAccessibleName(tr("Report to edit"));
		for(const auto& report: StatsTemplate::reports()) {
			reports->addItem(qs(report.title), qs(report.section));
		}
		setHelp(reports, statsHelp);
		selectors->addWidget(reports, 1);
		selectors->addWidget(new QLabel(tr("Format"), group));
		formats = new QComboBox(group);
		formats->setAccessibleName(tr("Report format to edit"));
		formats->addItem(tr("Plain chat (BDC++ layout)"));
		formats->addItem(tr("RTF0 (Markdown)"));
		setHelp(formats, statsHelp);
		selectors->addWidget(formats, 1);
		grid->addLayout(selectors, nextRow(group), 0, 1, 4);

		auto* insert = new QHBoxLayout;
		insert->addWidget(new QLabel(tr("Insert value"), group));
		inserts = new QComboBox(group);
		inserts->setAccessibleName(tr("Insert a value into the layout"));
		inserts->addItem(tr("Choose a value to insert at the cursor..."));
		for(const auto& token: StatsTemplate::tokens()) {
			inserts->addItem(QStringLiteral("%[") + QString::fromLatin1(token.name) + QStringLiteral("]   ") + qs(token.description), QString::fromLatin1(token.name));
		}
		setHelp(inserts, insertHelp);
		insert->addWidget(inserts, 1);
		grid->addLayout(insert, nextRow(group), 0, 1, 4);

		editor = new QPlainTextEdit(group);
		// Lines are not wrapped: a layout is made of lines, and a wrapped one reads as two.
		editor->setLineWrapMode(QPlainTextEdit::NoWrap);
		editor->setMinimumHeight(180);
		editor->setAccessibleName(tr("Report layout"));
		editor->installEventFilter(this);
		setHelp(editor, editorHelp);
		grid->addWidget(editor, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);

		auto* buttons = new QHBoxLayout;
		resetLayout = new QPushButton(tr("&Reset this layout"), group);
		resetAll = new QPushButton(tr("Reset &all layouts..."), group);
		openFile = new QPushButton(tr("&Open the file"), group);
		for(auto* button: { resetLayout, resetAll, openFile }) {
			setHelp(button, resetHelp);
			buttons->addWidget(button);
		}
		buttons->addStretch(1);
		grid->addLayout(buttons, nextRow(group), 0, 1, 4);

		// Two lines high already (a long message goes on the second), so nothing moves or is cut off when the first
		// message appears.
		editorStatus = new QLabel(QStringLiteral(" \n "), group);
		editorStatus->setTextFormat(Qt::PlainText);
		editorStatus->setWordWrap(true);
		setHelp(editorStatus, editorHelp);
		grid->addWidget(editorStatus, nextRow(group), 0, 1, 4);
	}

	{
		auto* group = addGroup(Right, tr("Preview"), previewHelp, true);
		auto* grid = groupGrid(group);
		preview = new QTextEdit(group);
		preview->setReadOnly(true);
		preview->setMinimumHeight(180);
		preview->setAccessibleName(tr("Report preview"));
		setHelp(preview, previewHelp);
		grid->addWidget(preview, nextRow(group), 0, 1, 4);
		grid->setRowStretch(grid->rowCount() - 1, 1);
		previewStatus = new QLabel(QStringLiteral(" \n "), group);
		previewStatus->setTextFormat(Qt::PlainText);
		previewStatus->setWordWrap(true);
		setHelp(previewStatus, previewHelp);
		grid->addWidget(previewStatus, nextRow(group), 0, 1, 4);
	}

	saveTimer = new QTimer(this);
	saveTimer->setSingleShot(true);
	saveTimer->setInterval(LiveSettings::typingPause);
	connect(saveTimer, &QTimer::timeout, this, [this] { save(); });

	connect(reports, QOverload<int>::of(&QComboBox::activated), this, [this](int) { handleSelectionChanged(); });
	connect(formats, QOverload<int>::of(&QComboBox::activated), this, [this](int) { handleSelectionChanged(); });
	connect(inserts, QOverload<int>::of(&QComboBox::activated), this, [this](int) { handleInsert(); });
	connect(editor, &QPlainTextEdit::textChanged, this, [this] { handleEdited(); });
	connect(resetLayout, &QPushButton::clicked, this, [this] { resetThisLayout(); });
	connect(resetAll, &QPushButton::clicked, this, [this] { askResetAll(); });
	connect(openFile, &QPushButton::clicked, this, [this] { openTheFile(); });

	// The file is read, and this computer asked for the values, once the tab is on screen.
	QTimer::singleShot(0, this, [this] {
		loadEditor();
		updatePreview();
		filled = true;
	});
}

bool StatsTab::eventFilter(QObject* watched, QEvent* event) {
	if(watched == editor && event->type() == QEvent::FocusOut) {
		save();
	}
	return ExperimentalTab::eventFilter(watched, event);
}

QString StatsTab::selectedSection() const {
	const auto& all = StatsTemplate::reports();
	const auto index = reports ? std::max(0, reports->currentIndex()) : 0;
	return qs(StatsTemplate::sectionName(all[std::min<size_t>(static_cast<size_t>(index), all.size() - 1)].section, selectedRich()));
}

QString StatsTab::editedSectionName() const {
	return editedSection;
}

bool StatsTab::selectedRich() const {
	return formats && formats->currentIndex() == 1;
}

void StatsTab::setEditorStatus(const QString& text) {
	editorStatus->setText(text.isEmpty() ? QStringLiteral(" ") : text);
}

void StatsTab::loadEditor() {
	std::string warning;
	const auto file = StatsTemplate::loadFile(StatsTemplate::filePath(), warning);
	fileUnusable = !warning.empty();
	editedSection = selectedSection();
	bool custom = false;
	storedText = qs(StatsTemplate::sectionText(file, ss(editedSection), &custom));

	loading = true;
	editor->setPlainText(storedText);
	loading = false;
	pending = false;
	saveTimer->stop();
	editor->setReadOnly(fileUnusable);
	resetLayout->setEnabled(!fileUnusable);
	inserts->setEnabled(!fileUnusable);

	if(fileUnusable) {
		setEditorStatus(tr("StatsTemplates.txt can't be used (unreadable, too large or not UTF-8), so the built-in layout is shown.\nOpen the file to fix it, or reset all layouts."));
	} else if(custom) {
		setEditorStatus(tr("Your layout, from StatsTemplates.txt. Changes are saved as you type."));
	} else {
		setEditorStatus(tr("The built-in layout. Changes are saved to StatsTemplates.txt as you type."));
	}
}

void StatsTab::handleSelectionChanged() {
	if(loading) {
		return;
	}
	// What was typed belongs to the layout that was shown.
	save();
	loadEditor();
	updatePreview();
}

void StatsTab::handleEdited() {
	if(loading || fileUnusable) {
		return;
	}
	pending = true;
	// Restarting the timer on every edit saves once typing pauses.
	saveTimer->start();
	updatePreview();
}

void StatsTab::save() {
	if(!editor) {
		return;
	}
	saveTimer->stop();
	// Compared with what is stored, not with a flag set by the edit's notification: a layout may be left (or the window
	// closed) before the pause is over.
	pending = false;
	if(fileUnusable) {
		return;
	}
	const auto body = trimBlankLines(editor->toPlainText());
	if(body == storedText) {
		return;
	}
	try {
		const auto path = StatsTemplate::filePath();
		StatsTemplate::saveSection(path, ss(editedSection), ss(body));
		// What the file now has for the layout, so that showing it again later finds nothing different.
		std::string warning;
		storedText = qs(StatsTemplate::sectionText(StatsTemplate::loadFile(path, warning), ss(editedSection)));
		setEditorStatus(tr("Saved to StatsTemplates.txt. The next report uses it."));
	} catch(const Exception& e) {
		// tried again when the field is left or the window closes
		pending = true;
		setEditorStatus(tr("Not saved: %1").arg(qs(e.getError())));
	}
}

void StatsTab::commit() {
	if(editor) {
		save();
	}
}

void StatsTab::forgetValues() {
	values->time = 0;
}

void StatsTab::updatePreview() {
	if(!preview) {
		return;
	}
	const auto now = QDateTime::currentMSecsSinceEpoch();
	if(values->current.single.empty() || now - values->time > Values::lifetime || now < values->time) {
		values->current = SystemStats::collect();
		values->time = now;
	}
	const bool rich = selectedRich();
	const auto text = StatsTemplate::expand(ss(editor->toPlainText()), values->current, rich);

	QString notes;
	const auto unknown = StatsTemplate::unknownNames(text);
	if(!unknown.empty()) {
		QStringList names;
		for(const auto& name: unknown) {
			names << QStringLiteral("%[") + qs(name) + QLatin1Char(']');
		}
		// On a line of its own, above what the preview says about the report.
		notes = tr("Not a known value: %1.").arg(names.join(QStringLiteral(", "))) + QLatin1Char('\n');
	}

	preview->clear();
	if(text.empty()) {
		previewStatus->setText(notes + tr("This layout produces nothing, so the report is not sent."));
		return;
	}

	if(!rich) {
		preview->setPlainText(qs(text));
		previewStatus->setText(notes + tr("%1 characters, sent to chat as written.").arg(text.size()));
	} else {
		const auto parsed = dcpp::RichText::parse(text, static_cast<size_t>(std::max(1, SETTING(CHAT_LINK_MAX_LENGTH))));
		if(parsed.valid) {
			// The same rendering as a received RTF0 message.
			MarkupOptions options;
			options.font = preview->font();
			options.text = preview->palette().color(QPalette::Text);
			options.background = preview->palette().color(QPalette::Base);
			options.links = false;
			QTextCursor cursor(preview->document());
			insertMarkup(cursor, parsed.html, options);
		}
		QString verdict;
		if(!parsed.valid) {
			verdict = tr("The Markdown is nested too deeply or cannot be parsed.");
		} else if(!parsed.safeToSend || !parsed.attachments.empty()) {
			verdict = tr("Links to files (magnets) are not allowed in a report, so /stats rtf will not send it.");
		} else if(!parsed.formatted) {
			verdict = tr("There is no Markdown formatting, so /stats rtf will not send it. Use a heading, bold text or a table.");
		} else if(!SETTING(ENABLE_RICH_TEXT)) {
			verdict = tr("RTF0 is turned off (Chat and sharing), so /stats rtf will not send it.");
		} else {
			auto prepared = text;
			verdict = dcpp::RichText::prepareOutgoingMessage(prepared, true, std::string())
				? tr("Ready to send with /stats rtf: %1 bytes.").arg(text.size())
				: tr("The report is too large for RTF0 messages, so /stats rtf will not send it.");
		}
		previewStatus->setText(notes + verdict);
	}
	preview->moveCursor(QTextCursor::Start);
}

void StatsTab::handleInsert() {
	const auto selected = inserts->currentIndex();
	if(selected <= 0 || fileUnusable) {
		return;
	}
	editor->insertPlainText(QStringLiteral("%[") + inserts->itemData(selected).toString() + QLatin1Char(']'));
	inserts->setCurrentIndex(0);
	editor->setFocus();
}

void StatsTab::resetThisLayout() {
	if(fileUnusable) {
		return;
	}
	const auto section = ss(selectedSection());
	try {
		StatsTemplate::saveSection(StatsTemplate::filePath(), section, StatsTemplate::defaultTemplate(section));
	} catch(const Exception& e) {
		setEditorStatus(tr("Not reset: %1").arg(qs(e.getError())));
		return;
	}
	loadEditor();
	updatePreview();
	setEditorStatus(tr("This layout is back to the built-in one."));
}

void StatsTab::askResetAll() {
	if(QMessageBox::question(this, tr("Reset report layouts"), tr("Replace every report layout, plain and RTF0, with the built-in ones?\n"
		"Your file is kept as StatsTemplates.txt.bak."), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
	{
		resetEveryLayout();
	}
}

void StatsTab::resetEveryLayout() {
	try {
		SystemStats::resetTemplates();
	} catch(const Exception& e) {
		setEditorStatus(tr("Not reset: %1").arg(qs(e.getError())));
		return;
	}
	loadEditor();
	updatePreview();
	setEditorStatus(tr("Every layout is back to the built-in one. Your previous file is StatsTemplates.txt.bak."));
}

void StatsTab::openTheFile() {
	// What was just typed is in the file the editor opens.
	save();
	try {
		SystemStats::openTemplateFile();
	} catch(const Exception& e) {
		setEditorStatus(tr("The file could not be opened: %1").arg(qs(e.getError())));
		return;
	}
	setEditorStatus(tr("Opened StatsTemplates.txt. Save it there; this tab shows the change when you return."));
}

void StatsTab::refresh() {
	if(!editor || pending) {
		return;
	}
	// The file may have been changed by /stats edit, /stats reset or a text editor.
	std::string warning;
	const auto file = StatsTemplate::loadFile(StatsTemplate::filePath(), warning);
	const auto text = qs(StatsTemplate::sectionText(file, ss(editedSection)));
	if(text != storedText || fileUnusable != !warning.empty()) {
		loadEditor();
		updatePreview();
	}
}

}
