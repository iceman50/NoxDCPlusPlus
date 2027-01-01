/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "SystemLogFrame.h"

#include "ChatView.h"
#include "Convert.h"
#include "Core.h"
#include "LinkActions.h"
#include "MenuTitle.h"
#include "frames/MagnetDialog.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#include "theme/Appearance.h"
#ifdef Q_OS_WIN
#include "win/ShellMenu.h"
#endif

#include <algorithm>
#include <deque>
#include <mutex>

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>

#include <dcpp/core/io/xml/SimpleXML.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/message/ChatMessage.h>
#include <dcpp/message/Tagger.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const SystemLogFrame::id = "SystemLog";

namespace {

QString levelName(int severity) {
	switch(severity) {
	case dcpp::LogMessage::SEV_VERBOSE: return QObject::tr("Verbose");
	case dcpp::LogMessage::SEV_INFO: return QObject::tr("Info");
	case dcpp::LogMessage::SEV_WARNING: return QObject::tr("Warning");
	case dcpp::LogMessage::SEV_ERROR: return QObject::tr("Error");
	default: return QObject::tr("Unknown");
	}
}

const char* levelIcon(int severity) {
	switch(severity) {
	case dcpp::LogMessage::SEV_VERBOSE: return "Logs";
	case dcpp::LogMessage::SEV_INFO: return "GetStarted";
	case dcpp::LogMessage::SEV_WARNING: return "Warning";
	case dcpp::LogMessage::SEV_ERROR: return "Exit";
	default: return "Help";
	}
}

/** Everything the look of the log depends on, so that a save of the settings that changed none of it is ignored. */
QString appearanceKey() {
	auto* settings = dcpp::SettingsManager::getInstance();
	QString key = qs(settings->get(dcpp::SettingsManager::LOG_FONT)) + QLatin1Char('\n');
	for(const auto setting : { dcpp::SettingsManager::LOG_COLOR, dcpp::SettingsManager::LOG_BG_COLOR, dcpp::SettingsManager::SYSTEM_LOG_VERBOSE_COLOR,
		dcpp::SettingsManager::SYSTEM_LOG_INFO_COLOR, dcpp::SettingsManager::SYSTEM_LOG_WARNING_COLOR, dcpp::SettingsManager::SYSTEM_LOG_ERROR_COLOR,
		dcpp::SettingsManager::SYSTEM_LOG_AREA_COLOR, dcpp::SettingsManager::MAX_SYSTEM_LOG_ITEMS }) {
		key += QString::number(settings->get(static_cast<dcpp::SettingsManager::IntSetting>(setting))) + QLatin1Char('\n');
	}
	return key;
}

/** Whether the path of a file can begin at a place of a line. */
bool startsPath(const QString& line, int at) {
	if(at > 0 && !line.at(at - 1).isSpace() && !QStringLiteral("\"'([").contains(line.at(at - 1))) {
		return false;
	}
#ifdef _WIN32
	const auto rest = QStringView(line).mid(at);
	return rest.startsWith(QLatin1String("\\\\"))
		|| (rest.size() > 3 && rest.at(0).isLetter() && rest.at(1) == QLatin1Char(':') && rest.at(2) == QLatin1Char('\\'));
#else
	return line.at(at) == QLatin1Char('/');
#endif
}

bool isFile(const QString& path) {
#ifdef _WIN32
	// Windows signs in to another computer to look at a file there, and a line of the log can name one that somebody else has
	// chosen: only the files that are shared are looked for.
	if(path.startsWith(QLatin1String("\\\\"))) {
		return dcpp::ShareManager::getInstance()->getTTHFromReal(ss(path)).has_value();
	}
#endif
	return QFileInfo(path).isFile();
}

/** A file that a line of the log names, where the point is on it (a path with spaces is taken as far as it is a file). */
QString pathAt(const QString& line, int position) {
	for(int start = 0; start <= position && start < line.size(); ++start) {
		if(!startsPath(line, start)) {
			continue;
		}
		const auto rest = line.mid(start);
		for(int end = rest.size(); end > 1; ) {
			auto candidate = rest.left(end);
			while(!candidate.isEmpty() && QStringLiteral(".,;:)]'\"").contains(candidate.back())) {
				candidate.chop(1);
			}
			if(candidate.size() > 1 && isFile(candidate) && start + candidate.size() >= position) {
				return candidate;
			}
			end = rest.lastIndexOf(QLatin1Char(' '), end - 1);
			if(end < 0) {
				break;
			}
		}
	}
	return QString();
}

} // namespace

struct SystemLogFrame::Data {
	/** The messages shown, the oldest first. */
	std::deque<dcpp::LogMessagePtr> messages;
	/** What the core said that is not shown yet. */
	std::mutex lock;
	std::deque<dcpp::LogMessagePtr> pending;
	bool flushQueued = false;
	QString shownAppearance;
};

class SystemLogFrame::Listener : public dcpp::LogManagerListener, public dcpp::SettingsManagerListener {
public:
	explicit Listener(SystemLogFrame* frame) : frame(frame) {
		dcpp::LogManager::getInstance()->addListener(this);
		dcpp::SettingsManager::getInstance()->addListener(this);
	}
	~Listener() override {
		dcpp::LogManager::getInstance()->removeListener(this);
		dcpp::SettingsManager::getInstance()->removeListener(this);
	}

private:
	void on(dcpp::LogManagerListener::Message, const dcpp::LogMessagePtr& message) noexcept override {
		if(!message) {
			return;
		}
		bool queue = false;
		{
			std::lock_guard<std::mutex> guard(frame->data->lock);
			const auto limit = dcpp::LogManager::getHistoryLimit();
			while(frame->data->pending.size() >= limit) {
				frame->data->pending.pop_front();
			}
			frame->data->pending.push_back(message);
			queue = !frame->data->flushQueued;
			frame->data->flushQueued = true;
		}
		if(queue) {
			QMetaObject::invokeMethod(frame, [frame = frame] { frame->flush(); }, Qt::QueuedConnection);
		}
	}

	void on(dcpp::SettingsManagerListener::Save, dcpp::SimpleXML&) noexcept override {
		// Saved every few minutes, and after each change in the settings: the log is built again only when its look changed.
		QMetaObject::invokeMethod(frame, [frame = frame] {
			if(appearanceKey() != frame->data->shownAppearance) {
				frame->refresh();
			}
		}, Qt::QueuedConnection);
	}

	SystemLogFrame* frame;
};

SystemLogFrame::SystemLogFrame(QWidget* parent) : Frame(QString::fromLatin1(id), parent), data(std::make_unique<Data>()) {
	setTitle(tr("System Log"));
	setIcon(resIcon("DCPlusPlus"));
	setHelpId("IDH_SYSTEM_LOG");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	log = new ChatView(this);
	log->setAccessibleName(tr("System Log"));
	log->setObjectName(QStringLiteral("systemLog"));
	log->setOpenLinks(false);
	setHelp(log, "IDH_SYSTEM_LOG");
	layout->addWidget(log);

	connect(log, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) { Q_EMIT linkRequested(url); });
	log->setMenuBuilder([this](const QPoint& at) { return createMenu(at); });
	log->viewport()->installEventFilter(this);

	// The listener first, then the history: a message that comes in between is in both, and is shown once.
	listener = std::make_unique<Listener>(this);
	for(const auto& message : dcpp::LogManager::getInstance()->getLastLogs()) {
		data->messages.push_back(message);
	}
	refresh();
}

SystemLogFrame::~SystemLogFrame() {
	listener.reset();
}

QString SystemLogFrame::text() const {
	return log->toPlainText();
}

std::string SystemLogFrame::line(int index) const {
	// The line the older Windows program makes of a message (SystemFrame::addLines): a span of the style of its severity, the
	// icon of the severity, then the level, the time and the area, and the text.
	const auto& message = data->messages.at(static_cast<size_t>(index));
	const int severity = static_cast<int>(message->getSeverity());
	const auto escape = [](const std::string& text) {
		std::string tmp;
		return dcpp::SimpleXML::escape(text, tmp, false);
	};
	const char* style = "log";
	switch(severity) {
	case dcpp::LogMessage::SEV_VERBOSE: style = "systemLogVerbose"; break;
	case dcpp::LogMessage::SEV_INFO: style = "systemLogInfo"; break;
	case dcpp::LogMessage::SEV_WARNING: style = "systemLogWarning"; break;
	case dcpp::LogMessage::SEV_ERROR: style = "systemLogError"; break;
	default: break;
	}
	// The links of a message are made by the core's formatter, as in a chat.
	std::string tmp;
	dcpp::Tagger tags(message->getText());
	dcpp::ChatMessage::format(tags, tmp);
	return "<span id=\"" + std::string(style) + "\" style=\"white-space: pre-wrap;\"><resourceicon id=\"" + std::string(levelIcon(severity)) + "\"/> [" +
		escape(ss(levelName(severity))) + "] " + escape("[" + dcpp::Util::getShortTimeString(message->getTime()) + "]") + " " +
		"<span id=\"systemLogArea\">" + escape("[" + message->getArea() + "]") + "</span> " + tags.merge(tmp) + "</span>";
}

void SystemLogFrame::refresh() {
	auto* settings = dcpp::SettingsManager::getInstance();
	data->shownAppearance = appearanceKey();
	const auto limit = dcpp::LogManager::getHistoryLimit();
	while(data->messages.size() > limit) {
		data->messages.pop_front();
	}
	log->clearChat();
	log->setMaxLines(static_cast<int>(limit));

	// The ground and the text of the log, and its font, as the older Windows program's log box has them.
	QPalette palette = log->palette();
	palette.setColor(QPalette::Text, colorOf(settings->get(dcpp::SettingsManager::LOG_COLOR)));
	palette.setColor(QPalette::Base, colorOf(settings->get(dcpp::SettingsManager::LOG_BG_COLOR)));
	log->setPalette(palette);
	log->setFont(Appearance::font(dcpp::SettingsManager::LOG_FONT));

	for(int i = 0; i < static_cast<int>(data->messages.size()); ++i) {
		log->addMarkup(line(i));
	}
}

void SystemLogFrame::flush() {
	const auto limit = dcpp::LogManager::getHistoryLimit();
	bool added = false;
	// (A few hundredths of a second at a time: when a thousand messages come at once the keys and the mouse have their turn in between.)
	QElapsedTimer spent;
	spent.start();
	while(true) {
		dcpp::LogMessagePtr message;
		{
			std::lock_guard<std::mutex> guard(data->lock);
			if(data->pending.empty()) {
				data->flushQueued = false;
				break;
			}
			if(spent.hasExpired(25)) {
				QMetaObject::invokeMethod(this, [this] { flush(); }, Qt::QueuedConnection);
				break;
			}
			message = std::move(data->pending.front());
			data->pending.pop_front();
		}
		if(std::find(data->messages.begin(), data->messages.end(), message) != data->messages.end()) {
			continue;
		}
		while(data->messages.size() >= limit) {
			data->messages.pop_front();
		}
		data->messages.push_back(message);
		log->addMarkup(line(static_cast<int>(data->messages.size()) - 1));
		added = true;
	}
	if(added) {
		markDirty(dcpp::SettingsManager::BOLD_SYSTEM_LOG);
	}
}

bool SystemLogFrame::eventFilter(QObject* watched, QEvent* event) {
	// A double click on a file that a message names opens it.
	if(watched == log->viewport() && event->type() == QEvent::MouseButtonDblClick) {
		const auto at = static_cast<QMouseEvent*>(event)->position().toPoint();
		const auto cursor = log->cursorForPosition(at);
		const auto path = pathAt(cursor.block().text(), cursor.positionInBlock());
		if(!path.isEmpty()) {
			Q_EMIT fileRequested(path);
			return true;
		}
	}
	return Frame::eventFilter(watched, event);
}

QMenu* SystemLogFrame::createMenu(const QPoint& at) {
	const auto cursor = log->cursorForPosition(at);
	const auto lineText = cursor.block().text();
	const auto path = pathAt(lineText, cursor.positionInBlock());
	auto* menu = new QMenu(this);
	if(!path.isEmpty()) {
		setMenuTitle(menu, fileIcon(path), path);
		const auto tth = dcpp::ShareManager::getInstance()->getTTHFromReal(ss(path));
		if(tth) {
			const auto hash = qs(tth.value().toBase32());
			const auto name = QFileInfo(path).fileName();
			const auto size = QFileInfo(path).size();
			menu->addAction(resIcon("Search"), tr("Search for alternates"), menu, [this, hash] {
				Q_EMIT searchRequested(hash, dcpp::SearchManager::TYPE_TTH, QString());
			});
			menu->addAction(resIcon("Magnet"), tr("Copy magnet link to clipboard"), menu, [hash, name, size] {
				QGuiApplication::clipboard()->setText(magnet::make(hash, name, size));
			});
		}
		auto* open = menu->addAction(tr("&Open"), menu, [this, path] { Q_EMIT fileRequested(path); });
		auto font = open->font();
		font.setBold(true);
		open->setFont(font);
		menu->addAction(tr("Open &folder"), menu, [path] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath())); });
#ifdef Q_OS_WIN
		shellmenu::add(menu, { path }, this);
#endif
		return menu;
	}
	delete menu;
	menu = log->createBasicMenu();
	QString selected = log->textCursor().selectedText();
	if(selected.isEmpty()) {
		selected = linkAt(lineText, cursor.positionInBlock());
	}
	addSearchMenu(menu, selected, QString(), [this](const QString& what, int type, const QString& hub) { Q_EMIT searchRequested(what, type, hub); });
	return menu;
}

} // namespace nox
