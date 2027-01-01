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
#include "ExperimentalFrame.h"

#include "ChatView.h"
#include "Convert.h"
#include "StatusRow.h"
#include "experimental/ExperimentalTab.h"
#include "experimental/EmoticonsTab.h"
#include "experimental/ExperimentalTabs.h"
#include "experimental/IconsTab.h"
#include "experimental/StatsTab.h"
#include "experimental/ThemesTab.h"
#include "experimental/WebServerTab.h"
#include "experimental/LiveSettings.h"
#include "settings/HelpTexts.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"
#include "theme/IconPacks.h"

#include <QApplication>
#include <QEvent>
#include <QHelpEvent>
#include <QFrame>
#include <QTabBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>

#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/private_chat/MessageOutboxManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/private/DirectTransferManager.h>
#include <dcpp/util/Util.h>

namespace nox {

using dcpp::SettingsManager;

const char* const ExperimentalFrame::id = "Experimental";

namespace {

/** How long after the last change the settings are written. */
constexpr int savePause = 1500;
/** How long after the window opens the other tabs are built, one at a time. */
constexpr int prebuildDelay = 250;

}

ExperimentalFrame::ExperimentalFrame(QWidget* parent) :
	Frame(QString::fromLatin1(id), parent),
	live(std::make_unique<LiveSettings>([this](int setting) { changed(setting); }))
{
	setTitle(tr("Experimental"));
	setIcon(resIcon("Expert"));
	setHelpId("IDH_EXPERIMENTALPAGE");

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 2);
	layout->setSpacing(4);

	tabs = new QTabWidget(this);
	setHelp(tabs, "IDH_EXPERIMENTALPAGE");
	layout->addWidget(tabs, 1);

	// In the order of Page. Each tab creates its controls when it is first shown.
	const auto add = [this](Page page, ExperimentalTab* tab) {
		pages.emplace_back(page, tab);
		tabs->addTab(tab, tab->title());
		connect(tab, &ExperimentalTab::builtNow, this, [this, tab] { built(tab); });
	};
	auto* themes = new ThemesTab(*live);
	add(Themes, themes);
	add(Icons, new IconsTab(*live));
	add(Emoticons, new EmoticonsTab(*live));
	connect(themes, &ThemesTab::userMatchingRequested, this, &ExperimentalFrame::userMatchingRequested);
	add(ChatSharing, new ChatSharingTab(*live));
	add(Stats, new StatsTab(*live));
	add(Transfers, new TransfersTab(*live));
	add(PrivateSend, new PrivateSendTab(*live));
	add(ProtocolLimits, new ProtocolLimitsTab(*live));
	add(WebServer, new WebServerTab(*live));
	add(Other, new OtherTab(*live));

	// The help for the option with the focus, as in the Settings dialog.
	help = new QTextBrowser(this);
	help->setFrameShape(QFrame::StyledPanel);
	help->setOpenLinks(false);
	help->setAccessibleName(tr("Help for the selected option"));
	help->setFixedHeight(help->fontMetrics().lineSpacing() * 5 + 2 * help->frameWidth() +
		static_cast<int>(help->document()->documentMargin()) * 2);
	layout->addWidget(help);
	showHelp(QStringLiteral("IDH_EXPERIMENTALPAGE"));

	// Whether a change was saved, in the row at the bottom.
	auto* row = new StatusRow(this);
	status = row->message();
	status->setText(tr("Changes apply at once and are saved automatically."));
	layout->addWidget(row);

	saveTimer = new QTimer(this);
	saveTimer->setSingleShot(true);
	saveTimer->setInterval(savePause);
	connect(saveTimer, &QTimer::timeout, this, [this] { saveNow(); });

	buildTimer = new QTimer(this);
	buildTimer->setSingleShot(true);
	connect(buildTimer, &QTimer::timeout, this, [this] { prebuildNext(); });

	watch(tabs);
	connect(tabs, &QTabWidget::currentChanged, this, [this](int index) {
		if(auto* tab = qobject_cast<ExperimentalTab*>(tabs->widget(index))) {
			tab->ensureBuilt();
			tab->refresh();
		}
	});
	if(auto* first = qobject_cast<ExperimentalTab*>(tabs->currentWidget())) {
		first->ensureBuilt();
	}
}

ExperimentalFrame::~ExperimentalFrame() {
	// A field still waiting for its typing pause applies now, and nothing waits to be saved.
	live->commitAll();
	for(auto& entry: pages) {
		if(entry.second->isBuilt()) {
			entry.second->commit();
		}
	}
	saveTimer->stop();
	saveNow();
}

void ExperimentalFrame::showEvent(QShowEvent* event) {
	Frame::showEvent(event);
	// Settings may have changed elsewhere while another window was in front.
	refresh();
	if(!buildTimer->isActive()) {
		buildTimer->start(prebuildDelay);
	}
}

void ExperimentalFrame::prebuildNext() {
	// Once the window is up, build the other tabs while it is idle, so switching to one is quick.
	for(auto& entry: pages) {
		if(!entry.second->isBuilt()) {
			entry.second->ensureBuilt();
			buildTimer->start(0);
			return;
		}
	}
}

void ExperimentalFrame::built(ExperimentalTab* tab) {
	watch(tab);
}

void ExperimentalFrame::watch(QWidget* root) {
	root->installEventFilter(this);
	for(auto* child: root->findChildren<QWidget*>()) {
		child->installEventFilter(this);
	}
}

bool ExperimentalFrame::eventFilter(QObject* watched, QEvent* event) {
	auto* widget = qobject_cast<QWidget*>(watched);
	if(!widget || widget == help || help->isAncestorOf(widget)) {
		return Frame::eventFilter(watched, event);
	}
	switch(event->type()) {
	case QEvent::FocusIn:
		showHelp(helpIdOf(widget));
		break;
	case QEvent::KeyRelease:
	case QEvent::MouseButtonRelease:
		// the current row of a list or table has changed
		if(widget->hasFocus() || (widget->parentWidget() && widget->parentWidget()->hasFocus())) {
			showHelp(helpIdOf(widget));
		}
		break;
	case QEvent::ToolTip: {
		auto position = static_cast<QHelpEvent*>(event)->pos();
		const auto text = helpText(helpIdOf(widget, &position));
		if(!text.isEmpty()) {
			QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), text, widget);
			return true;
		}
		QToolTip::hideText();
		break;
	}
	default:
		break;
	}
	return Frame::eventFilter(watched, event);
}

void ExperimentalFrame::showHelp(const QString& helpId) {
	const auto text = helpText(helpId);
	if(text.isEmpty()) {
		const auto none = tr("No help information available");
		if(help->toPlainText() != none) {
			help->setPlainText(none);
		}
	} else if(help->property("helpId").toString() != helpId) {
		help->setHtml(text);
	}
	help->setProperty("helpId", text.isEmpty() ? QString() : helpId);
}

void ExperimentalFrame::showPage(Page page) {
	for(auto& entry: pages) {
		if(entry.first == page) {
			tabs->setCurrentWidget(entry.second);
			entry.second->ensureBuilt();
			return;
		}
	}
}

ExperimentalFrame::Page ExperimentalFrame::currentPage() const {
	for(const auto& entry: pages) {
		if(entry.second == tabs->currentWidget()) {
			return entry.first;
		}
	}
	return PageCount;
}

ExperimentalTab* ExperimentalFrame::tab(Page page) const {
	for(const auto& entry: pages) {
		if(entry.first == page) {
			return entry.second;
		}
	}
	return nullptr;
}

void ExperimentalFrame::refresh() {
	live->reload();
	for(auto& entry: pages) {
		if(entry.second->isBuilt()) {
			entry.second->refresh();
		}
	}
}

void ExperimentalFrame::changed(int setting) {
	auto* settings = SettingsManager::getInstance();
	bool sendInfo = false;
	switch(setting) {
	case SettingsManager::ENABLE_RICH_TEXT:
	case SettingsManager::ENABLE_RTF_TEMP_SHARES:
		sendInfo = true;
		break;
	case SettingsManager::ENABLE_PRIVATE_SEND:
		sendInfo = true;
		if(dcpp::DirectTransferManager::available()) {
			dcpp::DirectTransferManager::getInstance()->configure();
		}
		break;
	case SettingsManager::PFT_REQUIRE_VERIFICATION:
	case SettingsManager::PFT_OFFER_MINUTES:
	case SettingsManager::PFT_TRANSFER_MINUTES:
		if(dcpp::DirectTransferManager::available()) {
			dcpp::DirectTransferManager::getInstance()->configure();
		}
		break;
	case SettingsManager::OUTBOX_MAX_ENTRIES:
	case SettingsManager::OUTBOX_MAX_MESSAGE_BYTES:
	case SettingsManager::OUTBOX_EXPIRY_DAYS:
		if(dcpp::MessageOutboxManager::available()) {
			dcpp::MessageOutboxManager::getInstance()->configure();
		}
		break;
	case SettingsManager::ENABLE_MESSAGE_OUTBOX:
		// Starts or stops the outbox's sender.
		if(dcpp::MessageOutboxManager::available()) {
			dcpp::MessageOutboxManager::getInstance()->setEnabled(SETTING(ENABLE_MESSAGE_OUTBOX));
		}
		break;
	case SettingsManager::ALLOW_PRIVATE_PEERS:
		// Sending the hubs our information also makes them reload their settings.
		sendInfo = true;
		break;
	case SettingsManager::CCPM_RECONNECT_BASE_DELAY:
	case SettingsManager::CCPM_RECONNECT_MAX_DELAY:
		// The longest delay is never shorter than the first one.
		if(SETTING(CCPM_RECONNECT_MAX_DELAY) < SETTING(CCPM_RECONNECT_BASE_DELAY)) {
			settings->set(SettingsManager::CCPM_RECONNECT_MAX_DELAY, SETTING(CCPM_RECONNECT_BASE_DELAY));
			live->reload();
		}
		break;
	case SettingsManager::ICON_PACK:
		// Windows opened from now on use the new icons.
		IconPacks::reload();
		break;
	case SettingsManager::ENABLE_EMOTICONS:
	case SettingsManager::EMOTICON_PACK:
	case SettingsManager::EMOTICON_SIZE:
	case SettingsManager::EMOTICON_BIT_DEPTH:
		// The package is read again, so lines that come after use the new one.
		dcpp::EmoticonManager::reload();
		break;
	case SettingsManager::EMOJI_SIZE:
		// Unlike the emoticons, which are for the lines that come after, emoji change in the lines that are there, too.
		for(auto* widget: QApplication::allWidgets()) {
			if(auto* chat = qobject_cast<ChatView*>(widget)) {
				chat->redrawSoon();
			}
		}
		break;
	case SettingsManager::ANIMATE_CHAT_PICTURES:
		// A chat lets its pictures move when it is painted.
		for(auto* widget: QApplication::allWidgets()) {
			if(auto* chat = qobject_cast<ChatView*>(widget)) {
				chat->viewport()->update();
			}
		}
		break;
	default:
		break;
	}
	if(sendInfo) {
		if(auto* clients = dcpp::ClientManager::getInstance()) {
			clients->infoUpdated();
		}
	}
	Q_EMIT settingApplied(setting);

	// Typing pauses already batch edits; this batches a burst of clicks into one write.
	savePending = true;
	saveTimer->start();
}

void ExperimentalFrame::saveNow() {
	if(!savePending) {
		return;
	}
	savePending = false;
	SettingsManager::getInstance()->save();
	status->setText(tr("Changes apply at once; saved at %1").arg(qs(dcpp::Util::getShortTimeString())));
}

QString ExperimentalFrame::statusText() const {
	return status->text();
}

}
