/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "NotepadFrame.h"

#include "Convert.h"
#include "Core.h"
#include "LinkActions.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QStringDecoder>
#include <QTextBlock>
#include <QVBoxLayout>

#include <dcpp/events/LogManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const NotepadFrame::id = "Notepad";

namespace {

/** The text of the notepad: a double click on a link opens it; the menu of the right button is made by the frame. */
class Pad : public QPlainTextEdit {
public:
	explicit Pad(QWidget* parent) : QPlainTextEdit(parent) { }

	std::function<bool (const QPoint&)> doubleClicked;
	std::function<void (const QPoint&)> menu;

protected:
	void mouseDoubleClickEvent(QMouseEvent* event) override {
		if(doubleClicked && doubleClicked(event->position().toPoint())) {
			event->accept();
			return;
		}
		QPlainTextEdit::mouseDoubleClickEvent(event);
	}

	void contextMenuEvent(QContextMenuEvent* event) override {
		menu(event->pos());
		event->accept();
	}
};

} // namespace

/** The settings are saved now and then (and when something is changed): the notepad goes with them. */
class NotepadFrame::Listener : public dcpp::SettingsManagerListener {
public:
	explicit Listener(NotepadFrame* frame) : frame(frame) { dcpp::SettingsManager::getInstance()->addListener(this); }
	~Listener() override { dcpp::SettingsManager::getInstance()->removeListener(this); }

private:
	void on(dcpp::SettingsManagerListener::Save, dcpp::SimpleXML&) noexcept override {
		QMetaObject::invokeMethod(frame, [frame = frame] { frame->save(); }, Qt::QueuedConnection);
	}

	NotepadFrame* frame;
};

NotepadFrame::NotepadFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent) {
	setTitle(tr("Notepad"));
	setIcon(resIcon("Notepad"));
	setHelpId("IDH_NOTEPAD");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	auto* pad = new Pad(this);
	pad->setAccessibleName(tr("Notepad"));
	view = pad;
	view->setObjectName(QStringLiteral("notepad"));
	view->setUndoRedoEnabled(true);
	setHelp(view, "IDH_NOTEPAD");
	layout->addWidget(view, 1);
	status = new QLabel(this);
	status->setObjectName(QStringLiteral("notepadStatus"));
	status->setContentsMargins(4, 2, 4, 2);
	status->hide();
	layout->addWidget(status);

	pad->doubleClicked = [this](const QPoint& at) {
		const auto cursor = view->cursorForPosition(at);
		const auto link = linkAt(cursor.block().text(), cursor.positionInBlock());
		if(link.isEmpty()) {
			return false;
		}
		Q_EMIT linkRequested(QUrl(link));
		return true;
	};
	pad->menu = [this](const QPoint& at) {
		std::unique_ptr<QMenu> menu(createMenu(at));
		menu->exec(view->viewport()->mapToGlobal(at));
	};

	QFile file(qs(dcpp::Util::getNotepadFile()));
	if(file.exists()) {
		if(file.open(QIODevice::ReadOnly)) {
			const auto data = file.readAll();
			QStringDecoder decoder(QStringDecoder::Utf8);
			QString text = decoder.decode(data);
			if(decoder.hasError()) {
				text = QString::fromLocal8Bit(data);
			}
			text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
			view->setPlainText(text);
		} else {
			status->setText(tr("Error loading the notepad file: %1").arg(file.errorString()));
			status->show();
			// What is typed now would replace the notes that are in the file.
			view->setReadOnly(true);
		}
	}
	view->document()->setModified(false);
	listener = std::make_unique<Listener>(this);
}

NotepadFrame::~NotepadFrame() {
	listener.reset();
	save();
}

QString NotepadFrame::statusText() const {
	return status->isVisible() ? status->text() : QString();
}

void NotepadFrame::save() {
	if(!view->document()->isModified()) {
		return;
	}
	const auto path = qs(dcpp::Util::getNotepadFile());
	auto text = view->toPlainText();
#ifdef _WIN32
	// The current program, which can use the same profile, shows a line break only where both characters are.
	text.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
#endif
	const auto bytes = text.toUtf8();
	const auto write = [&bytes](QFileDevice& file) { return file.write(bytes) == bytes.size() && file.flush(); };

	// The old notes stay until all of the new ones are written.
	QSaveFile whole(path);
	if(whole.open(QIODevice::WriteOnly) && write(whole) && whole.commit()) {
		view->document()->setModified(false);
		return;
	}
	auto error = whole.errorString();
	if(whole.error() != QFileDevice::WriteError && whole.error() != QFileDevice::ResourceError) {
		// It is not for want of room: no new file can be made there, or the old one cannot be replaced (another program has it open).
		QFile file(path);
		if(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && write(file)) {
			view->document()->setModified(false);
			return;
		}
		error = file.errorString();
	}
	if(auto* log = dcpp::LogManager::getInstance()) {
		log->message(ss(tr("The notepad could not be saved: %1").arg(error)), dcpp::LogMessage::SEV_ERROR, ss(tr("Notepad")));
	}
}

QMenu* NotepadFrame::createMenu(const QPoint& at) {
	auto* menu = view->createStandardContextMenu();
	// What is selected, or else the word under the pointer.
	QString text = view->textCursor().selectedText();
	if(text.isEmpty()) {
		const auto cursor = view->cursorForPosition(at);
		const auto line = cursor.block().text();
		text = linkAt(line, cursor.positionInBlock());
	}
	addSearchMenu(menu, text, QString(), [this](const QString& what, int type, const QString& hub) { Q_EMIT searchRequested(what, type, hub); });
	return menu;
}

} // namespace nox
