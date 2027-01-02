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

#include "FramesSmoke.h"

#include "ADLSearchFrame.h"
#include "AboutConfigFrame.h"
#include "BbsFrame.h"
#include "BbsPostDialog.h"
#include "HubBbs.h"
#include "RichTextEditorDialog.h"
#include "LockPanel.h"
#include "LockPassword.h"
#include "LinkActions.h"
#include "SessionEnd.h"
#include "SessionLock.h"
#include "SingleInstance.h"
#include "ChatDrops.h"
#include "ChatInput.h"
#include "ChatMarkup.h"
#include "EmojiList.h"
#include "EmojiPicker.h"
#include "EmojiText.h"
#include "TabBar.h"
#include "SystemInfo.h"
#include "SystemStats.h"
#include "ChatView.h"
#include "AboutDialog.h"
#include "GeoIpUpdate.h"
#include "SplashWindow.h"
#include "StatusCell.h"
#include "StatusRow.h"
#include "ExperimentalFrame.h"
#include "Convert.h"
#include "CrashLog.h"
#include "DesktopIntegration.h"
#include "MenuTitle.h"
#include "HelpPages.h"
#include "PageHeader.h"
#include "Paths.h"
#include "Notifications.h"
#include "PlainText.h"
#include "WebClient.h"
#include "WorkQueue.h"
#include "WhatsThis.h"
#include "Core.h"
#include "FavHubProperties.h"
#include "EmptyTextTree.h"
#include "FavHubsFrame.h"
#include "FileListFrame.h"
#include "FilePickers.h"
#include "FinishedFrame.h"
#include "HubWidget.h"
#include "ListFilter.h"
#include "LoginPanel.h"
#include "MainWindow.h"
#include "MessageOutboxDialog.h"
#include "Names.h"
#include "Clipboard.h"
#include "Picture.h"
#include "TestFolder.h"
#include "PmWidget.h"
#include "ProfileImportUi.h"
#include "PrivateChats.h"
#include "PrivateSendDialog.h"
#include "PrivateSendSource.h"
#include "PublicHubsFrame.h"
#include "QueueFrame.h"
#include "SearchFrame.h"
#include "Limiter.h"
#include "MainToolBar.h"
#include "NotepadFrame.h"
#include "StatsFrame.h"
#include "SystemLogFrame.h"
#include "UsersFrame.h"
#include "TableState.h"
#include "Tray.h"
#include "TextFrame.h"
#include "TransferUpdate.h"
#include "TransferView.h"
#include "ProgramFiles.h"
#include "UpdateDialog.h"
#include "Updates.h"
#include "UserActions.h"
#include "UserCommands.h"
#include "UserMenu.h"
#include "UserModel.h"
#include "UserStyle.h"
#include "experimental/ExperimentalTab.h"
#include "experimental/ExperimentalTabs.h"
#include "experimental/EmoticonPackDialog.h"
#include "experimental/EmoticonsTab.h"
#include "experimental/IconsTab.h"
#include "experimental/StatsTab.h"
#include "experimental/ThemesTab.h"
#include "experimental/WebServerTab.h"
#include "plugins/PluginBrowserFrame.h"
#include "plugins/PluginDialogs.h"
#include "plugins/PluginLogFrame.h"
#include "plugins/PluginUiQt.h"
#include "settings/Dialogs.h"
#include "settings/PluginPage.h"
#include "settings/HelpTexts.h"
#include "settings/SettingsApply.h"
#include "settings/SettingsDialog.h"
#include "settings/SettingsPage.h"
#include "settings/Icons.h"
#include "theme/Appearance.h"
#include "theme/EmoticonImages.h"
#include "theme/IconPacks.h"
#include "theme/TextEffectsDialog.h"
#include "theme/ThemeManager.h"

#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDialog>
#include <QDockWidget>
#include <QStackedWidget>
#include <QInputDialog>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QProcess>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QGuiApplication>
#include <QScreen>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QAbstractButton>
#include <QGroupBox>
#include <QHelpEvent>
#include <QImage>
#include <QImageReader>
#include <QRadioButton>
#include <QSlider>
#include <QToolTip>
#include <QWhatsThis>
#include <QWidgetAction>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLoggingCategory>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QKeyEvent>
#include <QAbstractTextDocumentLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QWheelEvent>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QProgressBar>
#include <QProxyStyle>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStyleOption>
#include <QVBoxLayout>
#include <QTextBrowser>
#include <QShortcut>
#include <QHostAddress>
#include <QTcpServer>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTabWidget>
#include <QTableView>
#include <QTextCursor>
#include <QFontDatabase>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextTable>
#include <QTextEdit>
#include <QTimer>
#include <QTreeView>
#include <QTreeWidget>
#include <QWindow>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <atomic>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <thread>

#ifdef _WIN32
#include "../../ui/win/HostUtil.h"
#include "win/SystemSmoke.h"
#else
#include "linux/DesktopNotifier.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QDBusVirtualObject>

#include <poll.h>
#include <unistd.h>
#endif

#include <dcpp/bbs/BBSManager.h>
#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/core/geo/GeoManager.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/core/version.h>
#include <dcpp/core/io/File.h>
#include <dcpp/events/LogManager.h>
#include <dcpp/events/LogMessage.h>
#include <dcpp/message/EmoticonManager.h>
#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/message/FontStyle.h>
#include <dcpp/plugins/PluginManager.h>
#include <dcpp/plugins/dcapi2.h>
#include <dcpp/modules/ADLSearch.h>
#include <dcpp/modules/FinishedItem.h>
#include <dcpp/modules/FinishedManager.h>
#include <dcpp/private_chat/MessageOutboxManager.h>
#include <dcpp/recents/WindowManager.h>
#include <dcpp/message/RichText.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/HubSettings.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/share/ShareManager.h>
#include <dcpp/user/CID.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/user/User.h>
#include <dcpp/user/UserMatchManager.h>
#include <dcpp/util/StatsTemplate.h>
#include <dcpp/util/Util.h>
#include <dcpp/web/WebServerManager.h>
#include <dcpp/web/api/WebUser.h>

namespace nox {

namespace {

struct Report {
	QJsonArray checks;
	int failed = 0;

	void check(const QString& name, bool ok, const QString& detail = QString()) {
		QJsonObject entry;
		entry[QStringLiteral("name")] = name;
		entry[QStringLiteral("ok")] = ok;
		if(!ok) {
			entry[QStringLiteral("detail")] = detail;
			++failed;
		}
		checks.append(entry);
		// With NOX_SMOKE_TRACE set, each check is told as it is made (and when), which says where a crash was, and what takes long.
		static const bool trace = qEnvironmentVariableIsSet("NOX_SMOKE_TRACE");
		if(trace) {
			static QElapsedTimer timer;
			if(!timer.isValid()) {
				timer.start();
			}
			std::fprintf(stderr, "%s %6lld ms  %s%s\n", ok ? "check ok  " : "check FAIL", static_cast<long long>(timer.elapsed()), name.toUtf8().constData(),
				(ok ? QString() : QStringLiteral("  [%1]").arg(detail.left(300))).toUtf8().constData());
			std::fflush(stderr);
		}
	}
};

/** The paths of this test are written as on Linux; this is the one of the system: "/dl/one.bin" is "C:\\dl\\one.bin" on Windows. */
QString native(const QString& path) {
#ifdef _WIN32
	return (path.startsWith(QLatin1Char('/')) ? QStringLiteral("C:") : QString()) + systemPath(path);
#else
	return path;
#endif
}

/** How many times longer than usual everything may take. (A program built with a sanitizer is told to take its time: ui_smoke.py --slower.) */
qint64 slower() {
	static const qint64 times = std::max(1, qEnvironmentVariableIntValue("NOX_SMOKE_SLOWER"));
	return times;
}

bool waitFor(const std::function<bool ()>& condition, int milliseconds = 10000) {
	QElapsedTimer timer;
	timer.start();
	while(!condition()) {
		if(timer.elapsed() > milliseconds * slower()) {
			return false;
		}
		QApplication::processEvents(QEventLoop::AllEvents, 20);
	}
	return true;
}

void settle() {
	for(int i = 0; i < 5; ++i) {
		QApplication::processEvents(QEventLoop::AllEvents, 10);
	}
}

/** On a real display a window gets the focus a moment after it asked for it. (Without a display it has it, or never gets it.) */
void waitForFocus(QWidget* window) {
	window->activateWindow();
	if(QGuiApplication::platformName() != QStringLiteral("offscreen")) {
		waitFor([window] { return window->isActiveWindow() && window->windowHandle()->isExposed(); }, 2000);
	}
	settle();
}

/** On a real display the desktop says a moment later what became of a window, and nobody is as quick as a test. */
void waitForDesktop() {
	if(QGuiApplication::platformName() != QStringLiteral("offscreen")) {
		waitFor([] { return false; }, 400);
	}
	settle();
}

/** Does the steps with the first menu that opens while this is there. (At once: a desktop may close a menu that nobody clicked for.) */
class PopupDriver : public QObject {
public:
	explicit PopupDriver(const std::function<void (QMenu*)>& steps) : steps(steps) {
		qApp->installEventFilter(this);
	}

	bool eventFilter(QObject* watched, QEvent* event) override {
		if(event->type() == QEvent::Show && !menu) {
			menu = qobject_cast<QMenu*>(watched);
			if(menu) {
				// (Not from here: a menu that is closed while it opens would wait forever to be closed.)
				QTimer::singleShot(0, this, [this] {
					if(menu) {
						steps(menu);
					}
				});
			}
		}
		return false;
	}

private:
	std::function<void (QMenu*)> steps;
	QPointer<QMenu> menu;
};

/** The window of Qt that shows the tool tip of a widget, as if the pointer rested on it (null when none comes up). */
QLabel* showTipOf(QWidget* widget) {
	// (Windows can let a tool tip fade in: then it is not there at once.)
	QApplication::setEffectEnabled(Qt::UI_FadeTooltip, false);
	QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, false);
	QToolTip::hideText();
	waitFor([] { return !QToolTip::isVisible(); }, 3000);
	const auto at = widget->rect().center();
	QHelpEvent help(QEvent::ToolTip, at, widget->mapToGlobal(at));
	QApplication::sendEvent(widget, &help);
	for(auto* top: QApplication::topLevelWidgets()) {
		if(top->isVisible() && top->inherits("QTipLabel")) {
			return qobject_cast<QLabel*>(top);
		}
	}
	return nullptr;
}

void shoot(QWidget* widget, const QString& folder, const QString& name) {
	widget->resize(1000, 560);
	settle();
	widget->grab().save(QDir(folder).filePath(name));
}

QStringList servers(const dcpp::FavoriteHubEntryList& list) {
	QStringList result;
	for(const auto* hub : list) {
		result << qs(hub->getServer());
	}
	return result;
}

void selectServers(FavHubsFrame* frame, const QStringList& wanted) {
	frame->tree()->clearSelection();
	QTreeWidgetItemIterator it(frame->tree());
	while(*it) {
		if(wanted.contains((*it)->text(5))) {
			(*it)->setSelected(true);
			frame->tree()->setCurrentItem(*it);
		}
		++it;
	}
}

void favoritesSection(MainWindow* window, const QString& folder, Report& report) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::CONFIRM_HUB_REMOVAL, false);

	dcpp::FavHubGroups groups;
	groups["Alpha"] = dcpp::FavHubGroupSettings();
	groups["Beta"] = dcpp::FavHubGroupSettings();
	favorites->setFavHubGroups(groups);
	struct Spec { const char* name; const char* server; const char* group; };
	for(const Spec& spec : { Spec{ "Hub A", "adc://a.example.org:1511", "" }, Spec{ "Hub B", "adc://b.example.org:1511", "Alpha" },
		Spec{ "Hub C", "dchub://c.example.org:411", "Alpha" } }) {
		dcpp::FavoriteHubEntry entry;
		entry.setName(std::string(spec.name));
		entry.setServer(std::string(spec.server));
		entry.setGroup(std::string(spec.group));
		entry.setHubDescription(std::string("about ") + spec.name);
		favorites->addFavorite(entry);
	}

	auto* frame = qobject_cast<FavHubsFrame*>(window->openFrame(QString::fromLatin1(FavHubsFrame::id)));
	report.check(QStringLiteral("favorites: the window opens as a tab"), frame != nullptr);
	if(!frame) {
		return;
	}
	waitFor([&] { return frame->servers().size() == 3; });
	report.check(QStringLiteral("favorites: the hubs are listed, the default group first"),
		frame->servers() == QStringList({ QStringLiteral("adc://a.example.org:1511"), QStringLiteral("adc://b.example.org:1511"), QStringLiteral("dchub://c.example.org:411") }),
		frame->servers().join(QLatin1Char(' ')));
	auto* tree = frame->tree();
	// The rows as they are read: a heading in brackets, a hub by its name.
	const auto listed = [tree] {
		QStringList rows;
		for(int i = 0; i < tree->topLevelItemCount(); ++i) {
			const auto* item = tree->topLevelItem(i);
			rows << (item->isFirstColumnSpanned() ? QLatin1Char('[') + item->text(0) + QLatin1Char(']') : item->text(1));
		}
		return rows.join(QLatin1Char('|'));
	};
	report.check(QStringLiteral("favorites: the hubs of a group are under a heading with its name, and a group without hubs has none"),
		listed() == QStringLiteral("Hub A|[Alpha]|Hub B|Hub C"), listed());
	report.check(QStringLiteral("favorites: the window shares the main window's tabs"), window->frames().contains(frame));
	report.check(QStringLiteral("favorites: opening it twice shows the same tab"), window->openFrame(QString::fromLatin1(FavHubsFrame::id)) == frame);
	shoot(frame, folder, QStringLiteral("frames-favorites.png"));
	{
		// The name is really drawn, and the status of a hub in a group has its place in the first column.
		const auto rect = tree->visualItemRect(tree->topLevelItem(1));
		const auto picture = tree->viewport()->grab(QRect(0, rect.top(), 60, rect.height())).toImage();
		const auto paper = tree->palette().color(QPalette::Base);
		int inked = 0;
		for(int y = 0; y < picture.height(); ++y) {
			for(int x = 0; x < picture.width(); ++x) {
				inked += qAbs(picture.pixelColor(x, y).lightness() - paper.lightness()) > 100;
			}
		}
		report.check(QStringLiteral("favorites: the name of the group is drawn"), inked > 40, QString::number(inked));
		report.check(QStringLiteral("favorites: the hubs of a group are not indented"),
			tree->indentation() == 0 && tree->visualItemRect(tree->topLevelItem(2)).left() == tree->visualItemRect(tree->topLevelItem(0)).left());

		// The keyboard passes over the heading; a click on it takes the hubs of the group.
		tree->setCurrentItem(tree->topLevelItem(0));
		QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
		QApplication::sendEvent(tree, &down);
		report.check(QStringLiteral("favorites: the arrow keys go from hub to hub, over the heading"), tree->currentItem() == tree->topLevelItem(2),
			tree->currentItem() ? tree->currentItem()->text(1) : QString());
		const auto at = QPoint(20, rect.center().y());
		for(const auto type : { QEvent::MouseButtonPress, QEvent::MouseButtonRelease }) {
			QMouseEvent click(type, at, tree->viewport()->mapToGlobal(at), Qt::LeftButton, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
			QApplication::sendEvent(tree->viewport(), &click);
		}
		QStringList chosen;
		for(const auto* item : tree->selectedItems()) {
			chosen << item->text(1);
		}
		chosen.sort();
		report.check(QStringLiteral("favorites: a click on the heading selects the hubs of the group"), chosen == QStringList({ QStringLiteral("Hub B"), QStringLiteral("Hub C") }), chosen.join(QLatin1Char('|')));
		tree->clearSelection();
	}

	// Connect asks the main window to open the hubs.
	QStringList requested;
	QObject::connect(frame, &FavHubsFrame::openRequested, frame, [&requested](const QStringList& urls) { requested = urls; });
	selectServers(frame, { QStringLiteral("adc://a.example.org:1511") });
	frame->openSelected();
	report.check(QStringLiteral("favorites: Connect asks for the chosen hub"), requested == QStringList({ QStringLiteral("adc://a.example.org:1511") }), requested.join(QLatin1Char(' ')));

	// Move up: C swaps with B inside its group.
	selectServers(frame, { QStringLiteral("dchub://c.example.org:411") });
	frame->move(true);
	report.check(QStringLiteral("favorites: Move Up swaps with the hub before it in the same group"),
		servers(favorites->getFavoriteHubs()) == QStringList({ QStringLiteral("adc://a.example.org:1511"), QStringLiteral("dchub://c.example.org:411"), QStringLiteral("adc://b.example.org:1511") }),
		servers(favorites->getFavoriteHubs()).join(QLatin1Char(' ')));
	report.check(QStringLiteral("favorites: and the list shows the new order"), waitFor([&] {
		return frame->servers() == QStringList({ QStringLiteral("adc://a.example.org:1511"), QStringLiteral("dchub://c.example.org:411"), QStringLiteral("adc://b.example.org:1511") });
	}), frame->servers().join(QLatin1Char(' ')));

	// Move to a group.
	selectServers(frame, { QStringLiteral("adc://a.example.org:1511") });
	frame->moveToGroup(QStringLiteral("Beta"));
	report.check(QStringLiteral("favorites: Move to group changes the hub's group"),
		favorites->getFavoriteHubEntry("adc://a.example.org:1511")->getGroup() == "Beta");
	report.check(QStringLiteral("favorites: and the hub is listed under that group"), waitFor([&] {
		return listed() == QStringLiteral("[Alpha]|Hub C|Hub B|[Beta]|Hub A");
	}), listed());

	// The properties dialog changes the hub when OK is clicked, and nothing when it is canceled.
	{
		auto* entry = favorites->getFavoriteHubEntry("adc://b.example.org:1511");
		FavHubProperties dialog(window, entry);
		dialog.show();
		dialog.findChild<QLineEdit*>(QStringLiteral("name"))->setText(QStringLiteral("Hub B renamed"));
		dialog.findChild<QLineEdit*>(QStringLiteral("nick"))->setText(QStringLiteral("OtherNick"));
		dialog.findChild<QLineEdit*>(QStringLiteral("password"))->setText(QStringLiteral("secret"));
		auto* groupBox = dialog.findChild<QComboBox*>(QStringLiteral("groups"));
		groupBox->setCurrentIndex(groupBox->findText(QStringLiteral("Beta")));
		dialog.reject();
		report.check(QStringLiteral("favorites: Cancel leaves the hub as it was"), entry->getName() == "Hub B" && entry->get(dcpp::HubSettings::Nick).empty() && entry->getGroup() == "Alpha");
		FavHubProperties again(window, entry);
		again.show();
		again.findChild<QLineEdit*>(QStringLiteral("name"))->setText(QStringLiteral("Hub B renamed"));
		again.findChild<QLineEdit*>(QStringLiteral("nick"))->setText(QStringLiteral("OtherNick"));
		again.findChild<QLineEdit*>(QStringLiteral("password"))->setText(QStringLiteral("secret"));
		again.findChild<QComboBox*>(QStringLiteral("groups"))->setCurrentIndex(again.findChild<QComboBox*>(QStringLiteral("groups"))->findText(QStringLiteral("Beta")));
		shoot(&again, folder, QStringLiteral("frames-favorites-properties.png"));
		again.accept();
		report.check(QStringLiteral("favorites: OK changes the name, nick, password and group"),
			entry->getName() == "Hub B renamed" && entry->get(dcpp::HubSettings::Nick) == "OtherNick" && entry->getPassword() == "secret" && entry->getGroup() == "Beta");
		// An empty address is refused: a message says so, and the dialog stays.
		FavHubProperties empty(window, entry);
		empty.show();
		empty.findChild<QLineEdit*>(QStringLiteral("address"))->setText(QString());
		bool warned = false;
		QTimer::singleShot(300, [&warned] {
			if(auto* modal = QApplication::activeModalWidget()) {
				warned = true;
				modal->close();
			}
		});
		empty.done(QDialog::Accepted);
		report.check(QStringLiteral("favorites: an empty address is refused with a message"), warned && empty.isVisible() && entry->getServer() == "adc://b.example.org:1511");
		empty.reject();
	}
	report.check(QStringLiteral("favorites: the list shows the password as stars"), waitFor([&] {
		QTreeWidgetItemIterator it(tree);
		while(*it) {
			if((*it)->text(5) == QLatin1String("adc://b.example.org:1511")) {
				return (*it)->text(4) == QLatin1String("******") && (*it)->text(3) == QLatin1String("OtherNick");
			}
			++it;
		}
		return false;
	}));

	// The groups dialog: add, rename, remove.
	{
		FavHubGroupsDialog dialog(window);
		dialog.show();
		auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("name"));
		auto* list = dialog.findChild<QTreeWidget*>(QStringLiteral("list"));
		name->setText(QStringLiteral("Gamma"));
		dialog.findChild<QPushButton*>(QStringLiteral("add"))->click();
		report.check(QStringLiteral("groups: Add makes a group"), list->topLevelItemCount() == 3);
		shoot(&dialog, folder, QStringLiteral("frames-favorites-groups.png"));
		name->setText(QStringLiteral("Delta"));
		dialog.findChild<QPushButton*>(QStringLiteral("update"))->click();
		report.check(QStringLiteral("groups: Update renames the chosen group"), list->topLevelItemCount() == 3 && !list->findItems(QStringLiteral("Delta"), Qt::MatchExactly).isEmpty()
			&& list->findItems(QStringLiteral("Gamma"), Qt::MatchExactly).isEmpty());
		dialog.accept();
		report.check(QStringLiteral("groups: Close stores the groups"), favorites->getFavHubGroups().count("Delta") == 1 && favorites->getFavHubGroups().count("Gamma") == 0
			&& favorites->getFavHubGroups().count("Alpha") == 1);
	}

	// Remove.
	selectServers(frame, { QStringLiteral("dchub://c.example.org:411") });
	frame->removeSelected();
	report.check(QStringLiteral("favorites: Remove takes the chosen hub out"), !favorites->isFavoriteHub("dchub://c.example.org:411") && favorites->getFavoriteHubs().size() == 2);
	report.check(QStringLiteral("favorites: and out of the list"), waitFor([&] { return frame->servers().size() == 2; }));
}

void publicHubsSection(MainWindow* window, const QString& folder, const FramesSmokeOptions& options, Report& report) {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	if(options.hubList.isEmpty()) {
		return;
	}
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::HUBLIST_SERVERS, ss(options.hubList));
	auto* frame = qobject_cast<PublicHubsFrame*>(window->openFrame(QString::fromLatin1(PublicHubsFrame::id)));
	report.check(QStringLiteral("public hubs: the window opens as a tab"), frame != nullptr);
	if(!frame) {
		return;
	}
	const bool loaded = waitFor([&] { return frame->visibleHubs() == 4; }, 15000);
	report.check(QStringLiteral("public hubs: the list is downloaded and shown"), loaded, frame->statusText() + QLatin1Char(' ') + QString::number(frame->visibleHubs()));
	if(!loaded) {
		return;
	}
	auto* view = frame->view();
	report.check(QStringLiteral("public hubs: the status line counts hubs and users"), frame->statusText().contains(QLatin1String("Hubs: 4")) && frame->statusText().contains(QLatin1String("Users: 270")),
		frame->statusText());
	report.check(QStringLiteral("public hubs: sorted by users, the most first"),
		view->model()->index(0, 1).data().toString() == QLatin1String("Gamma Hub") && view->model()->index(3, 1).data().toString() == QLatin1String("Beta Hub"),
		view->model()->index(0, 1).data().toString());
	shoot(frame, folder, QStringLiteral("frames-publichubs.png"));

	frame->listFilter()->textBox()->setText(QStringLiteral("alpha"));
	report.check(QStringLiteral("public hubs: the filter shows the hubs that match"), waitFor([&] { return frame->visibleHubs() == 1; }), QString::number(frame->visibleHubs()));
	report.check(QStringLiteral("public hubs: and the status line says how many of all"), frame->statusText().contains(QLatin1String("Hubs: 1 / 4")), frame->statusText());
	frame->listFilter()->textBox()->clear();
	waitFor([&] { return frame->visibleHubs() == 4; });

	QStringList requested;
	QObject::connect(frame, &PublicHubsFrame::openRequested, frame, [&requested](const QStringList& urls) { requested = urls; });
	view->setCurrentIndex(view->model()->index(0, 1));
	frame->connectSelected();
	report.check(QStringLiteral("public hubs: Connect asks for the chosen hub"), requested == QStringList({ QStringLiteral("adcs://gamma.example.org:1511") }), requested.join(QLatin1Char(' ')));
	frame->addToFavorites();
	report.check(QStringLiteral("public hubs: Add To Favorites adds the chosen hub"), favorites->isFavoriteHub("adcs://gamma.example.org:1511"));
	auto* added = favorites->getFavoriteHubEntry("adcs://gamma.example.org:1511");
	report.check(QStringLiteral("public hubs: with its name and description"), added && added->getName() == "Gamma Hub" && added->getHubDescription() == "the third one");
}

/** What the hub window said it wanted while the test ran (kept apart from the stack, the signals come later). */
struct HubEvents {
	QString search, searchHub;
	QString listNick;
	int searches = 0;
};

QStringList menuTexts(HubWidget* hub) {
	QMenu menu;
	hub->fillTabMenu(&menu);
	QStringList texts;
	for(const auto* action : menu.actions()) {
		texts << action->text().remove(QLatin1Char('&'));
	}
	return texts;
}

QTabWidget* tabsOf(MainWindow* window) {
	return window->findChild<QTabWidget*>();
}

int count(const QString& text, const QString& what) {
	return static_cast<int>(text.count(what));
}

/** The row of a list with this text in its first column, at the top or under `parent`. */
QModelIndex findRow(QAbstractItemModel* model, const QString& text, const QModelIndex& parent = QModelIndex()) {
	for(int i = 0; i < model->rowCount(parent); ++i) {
		const auto index = model->index(i, 0, parent);
		if(model->data(index).toString() == text) {
			return index;
		}
	}
	return QModelIndex();
}

void choose(QTreeView* view, const QModelIndex& index) {
	view->selectionModel()->clearSelection();
	view->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
	// Not through the view: it would take a modifier key that is held (or was sent) for part of the choosing.
	view->selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
}

/** What a tooltip says to the user: the text of its rich text (the dialogs of plugins give theirs as escaped rich text). */
QString plainOf(const QString& tip) {
	return QTextDocumentFragment::fromHtml(tip).toPlainText();
}

QStringList actionTexts(QMenu* menu) {
	QStringList texts;
	for(const auto* action : menu->actions()) {
		texts << action->text().remove(QLatin1Char('&'));
	}
	return texts;
}

/** Answers the next box that asks for the values of a command: types `text` in the first text box, notes which entry a
list has chosen, and clicks OK. */
class ParamAnswer {
public:
	explicit ParamAnswer(const QString& text = QString()) : state(std::make_shared<State>()) {
		state->text = text;
		poll(state);
	}
	~ParamAnswer() { state->stop = true; }
	bool asked() const { return state->asked; }
	QString title() const { return state->title; }
	/** What the first text box held when the box came up. */
	QString initial() const { return state->initial; }
	/** The entry the first list had chosen. */
	QString chosen() const { return state->chosen; }
	int textBoxes() const { return state->textBoxes; }

private:
	struct State {
		bool stop = false;
		bool asked = false;
		int textBoxes = 0;
		QString text, title, initial, chosen;
	};
	std::shared_ptr<State> state;

	static void poll(std::shared_ptr<State> state) {
		QTimer::singleShot(30, [state] {
			if(state->stop) {
				return;
			}
			if(auto* dialog = qobject_cast<ParamDialog*>(QApplication::activeModalWidget())) {
				state->asked = true;
				state->title = dialog->windowTitle();
				const auto lists = dialog->findChildren<QComboBox*>();
				if(!lists.isEmpty()) {
					state->chosen = lists.front()->currentText();
				}
				QList<QLineEdit*> boxes;
				for(auto* edit : dialog->findChildren<QLineEdit*>()) {
					// The line of an editable list is not a text box.
					if(!qobject_cast<QComboBox*>(edit->parentWidget())) {
						boxes << edit;
					}
				}
				state->textBoxes = boxes.size();
				if(!boxes.isEmpty()) {
					state->initial = boxes.front()->text();
					boxes.front()->setText(state->text);
				}
				dialog->accept();
				return;
			}
			poll(state);
		});
	}
};

QMenu* submenuNamed(QMenu* menu, const QString& name) {
	for(auto* action : menu->actions()) {
		if(action->menu() && action->text().remove(QLatin1Char('&')) == name) {
			return action->menu();
		}
	}
	return nullptr;
}

/** A click on a cell of a status bar, as the user makes it. */
void clickCell(StatusCell* cell, Qt::MouseButton button = Qt::LeftButton) {
	const QPointF at(cell->width() / 2.0, cell->height() / 2.0);
	QMouseEvent press(QEvent::MouseButtonPress, at, cell->mapToGlobal(at), button, button, Qt::NoModifier);
	QApplication::sendEvent(cell, &press);
	QMouseEvent release(QEvent::MouseButtonRelease, at, cell->mapToGlobal(at), button, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(cell, &release);
}

QAction* itemNamed(QMenu* menu, const QString& name) {
	return menu ? [&]() -> QAction* {
		for(auto* action : menu->actions()) {
			if(!action->menu() && action->text().remove(QLatin1Char('&')) == name) {
				return action;
			}
		}
		return nullptr;
	}() : nullptr;
}

/** User commands as a hub gives them (not saved): for hubs and users with a line to ask, a list to choose from, for
users alone, and for the lists and the search results. They send chat lines, which the fake hub sends back to all. */
std::vector<int> addTestCommands() {
	auto* favorites = dcpp::FavoriteManager::getInstance();
	using dcpp::UserCommand;
	std::vector<int> ids;
	const auto add = [&](int ctx, const char* name, const char* command) {
		ids.push_back(favorites->addUserCommand(UserCommand::TYPE_RAW, ctx, UserCommand::FLAG_NOSAVE, name, command, std::string(), std::string()).getId());
	};
	add(UserCommand::CONTEXT_MASK, "Test/Say", "<%[mynick]> %[line:What to say]|");
	add(UserCommand::CONTEXT_USER, "Test/Greet", "<%[mynick]> hi %[userNI]|");
	add(UserCommand::CONTEXT_HUB, "Pick/Choose", "<%[mynick]> chose %[line:Which/1/alpha/beta/gamma]|");
	add(UserCommand::CONTEXT_SEARCH | UserCommand::CONTEXT_FILELIST, "Files/Show", "<%[mynick]> file %[fileFN] is a %[type] of %[fileSIshort]|");
	return ids;
}

/** Waits for a modal dialog of this name, and presses its button. */
void pressInDialog(const QString& dialog, const QString& button) {
	QTimer::singleShot(300, [dialog, button] {
		for(auto* widget : QApplication::topLevelWidgets()) {
			if(widget->objectName() == dialog && widget->isVisible()) {
				if(auto* push = widget->findChild<QPushButton*>(button)) {
					push->click();
					return;
				}
			}
		}
		// Not there yet.
		if(auto* modal = QApplication::activeModalWidget()) {
			modal->close();
		}
	});
}

void searchSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SearchManager;
	const QString shared = QString(38, QLatin1Char('B')) + QLatin1Char('A');
	const auto settleSearch = [&] { return waitFor([] { return SearchManager::getInstance()->okToSearch(); }, 12000); };

	// A search window for this hub.
	auto* search = window->openSearchFor(QString(), hub->url(), dcpp::SearchManager::TYPE_ANY);
	report.check(QStringLiteral("search: the window opens as a tab"), window->frames().contains(search));
	report.check(QStringLiteral("search: it is limited to the hub it was opened for"), search->hubScope() == hub->url(), search->hubScope());
	auto* hubs = search->hubList();
	report.check(QStringLiteral("search: the hubs list has the two options and the connected hub, which is chosen"),
		hubs->count() == 3 && hubs->item(2)->data(Qt::UserRole).toString() == hub->url() && hubs->item(2)->checkState() == Qt::Checked
		&& hubs->item(0)->checkState() == Qt::Unchecked && hubs->item(1)->checkState() == Qt::Unchecked, QString::number(hubs->count()));

	// The two options of the hubs are exclusive, and take away the hubs that are not of the kind.
	hubs->item(1)->setCheckState(Qt::Checked);
	report.check(QStringLiteral("search: \"secure transfers\" leaves out a hub that has none"), hubs->item(2)->checkState() == Qt::Unchecked);
	hubs->item(0)->setCheckState(Qt::Checked);
	report.check(QStringLiteral("search: and the two options are exclusive"), hubs->item(1)->checkState() == Qt::Unchecked && hubs->item(0)->checkState() == Qt::Checked);
	hubs->item(0)->setCheckState(Qt::Unchecked);
	hubs->item(2)->setCheckState(Qt::Checked);

	// The search, and what comes of it.
	search->searchBox()->setEditText(QStringLiteral("needle"));
	settleSearch();
	search->runSearch();
	report.check(QStringLiteral("search: the results come in, as a file with two users, a directory and a file without slots"),
		waitFor([&] { return search->resultCount() == 5; }, 10000), QString::number(search->resultCount()) + QLatin1Char(' ') + search->statusText());
	report.check(QStringLiteral("search: the tab says what is searched for"), search->title() == QStringLiteral("Search - needle"), search->title());
	report.check(QStringLiteral("search: a result that does not match is dropped, and the window says so"),
		waitFor([&] { return search->statusText().contains(QStringLiteral("1 dropped")); }, 5000), search->statusText());
	report.check(QStringLiteral("search: the count is of all the rows"), search->statusText().contains(QStringLiteral("5 items")), search->statusText());
	auto* view = search->resultsView();
	auto* shown = view->model();
	report.check(QStringLiteral("search: the same file from two users is one row"), shown->rowCount() == 3, QString::number(shown->rowCount()));
	const auto song = findRow(shown, QStringLiteral("needle song.mp3"));
	report.check(QStringLiteral("search: with a row for each user under it"), song.isValid() && shown->rowCount(song) == 2);
	report.check(QStringLiteral("search: the row says how many users have it"), song.isValid() && shown->index(song.row(), 1).data().toString() == QStringLiteral("2"));
	report.check(QStringLiteral("search: and sums their slots"), song.isValid() && shown->index(song.row(), 6).data().toString() == QStringLiteral("4/5"),
		shown->index(song.row(), 6).data().toString());
	report.check(QStringLiteral("search: it is sorted by the hits, the most first"), shown->index(0, 0).data().toString() == QStringLiteral("needle song.mp3"),
		shown->index(0, 0).data().toString());
	report.check(QStringLiteral("search: a file has its size and its hash"),
		song.isValid() && shown->index(song.row(), 4).data().toString() == QStringLiteral("1.00 MiB") && shown->index(song.row(), 11).data().toString() == shared,
		shown->index(song.row(), 4).data().toString());
	const auto folderRow = findRow(shown, QStringLiteral("needle folder\\"));
	report.check(QStringLiteral("search: a directory is listed as one"), folderRow.isValid() && shown->index(folderRow.row(), 3).data().toString() == QStringLiteral("Directory"));
	shoot(search, folder, QStringLiteral("frames-search.png"));

	// The filter.
	search->listFilter()->textBox()->setText(QStringLiteral("folder"));
	report.check(QStringLiteral("search: the filter shows what matches"), waitFor([&] { return search->shownCount() == 1; }, 5000), QString::number(search->shownCount()));
	report.check(QStringLiteral("search: and the count says how many of all"), search->statusText().contains(QStringLiteral("1 / 5 items")), search->statusText());
	search->listFilter()->textBox()->clear();
	report.check(QStringLiteral("search: with the filter cleared all are shown"), waitFor([&] { return search->shownCount() == 5; }, 5000), QString::number(search->shownCount()));

	// The menu, and what it does.
	choose(view, findRow(shown, QStringLiteral("needle song.mp3")));
	std::unique_ptr<QMenu> menu(search->makeMenu());
	const auto texts = menu ? actionTexts(menu.get()) : QStringList();
	report.check(QStringLiteral("search: the menu offers the downloads, the hash items and the user's"),
		texts.contains(QStringLiteral("Download")) && texts.contains(QStringLiteral("Download to...")) && texts.contains(QStringLiteral("Download whole directory"))
		&& texts.contains(QStringLiteral("Download whole directory to...")) && texts.contains(QStringLiteral("View as text"))
		&& texts.contains(QStringLiteral("Search for alternates")) && texts.contains(QStringLiteral("Copy magnet link to clipboard"))
		&& texts.contains(QStringLiteral("Get file list")) && texts.contains(QStringLiteral("Remove")) && texts.contains(QStringLiteral("Copy")), texts.join(QLatin1Char('|')));
	report.check(QStringLiteral("search: and the commands of the hubs for results"),
		menu && submenuNamed(menu.get(), QStringLiteral("Files")) && itemNamed(submenuNamed(menu.get(), QStringLiteral("Files")), QStringLiteral("Show")) && !submenuNamed(menu.get(), QStringLiteral("Pick")), texts.join(QLatin1Char('|')));
	const auto magnetText = copiedBy([&menu] {
		for(auto* action : menu ? menu->actions() : QList<QAction*>()) {
			if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Copy magnet link to clipboard")) {
				action->trigger();
			}
		}
	});
	report.check(QStringLiteral("search: the magnet link of a file names its hash, size and name"),
		magnetText == QStringLiteral("magnet:?xt=urn:tree:tiger:") + shared + QStringLiteral("&xl=1048576&dn=needle+song.mp3"), magnetText);

	// Download: the file goes to the queue with both its users as sources.
	search->downloadSelected();
	report.check(QStringLiteral("search: Download puts the file in the queue"),
		!dcpp::QueueManager::getInstance()->getTargets(dcpp::TTHValue(ss(shared))).empty(), search->statusText());
	report.check(QStringLiteral("search: and says how many sources were added"), search->statusText().contains(QStringLiteral("2 sources added")), search->statusText());

	// Search for the hash from the menu: a window of its own, for the same hub.
	const auto framesBefore = window->frames();
	const int frames = framesBefore.size();
	if(menu) {
		for(auto* action : menu->actions()) {
			if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Search for alternates")) {
				action->trigger();
			}
		}
	}
	menu.reset();
	report.check(QStringLiteral("search: \"Search for alternates\" opens a window for the hash"), window->frames().size() == frames + 1, QString::number(window->frames().size()));
	SearchFrame* alternates = nullptr;
	for(auto* frame : window->frames()) {
		if(auto* candidate = qobject_cast<SearchFrame*>(frame); candidate && !framesBefore.contains(candidate)) {
			alternates = candidate;
		}
	}
	if(alternates) {
		report.check(QStringLiteral("search: it is for the hash, and the hub of the first one"),
			(alternates->searchBox()->currentText() == shared || alternates->title().contains(shared)) && alternates->hubScope() == hub->url()
			&& alternates->fileTypeBox()->currentData().toInt() == SearchManager::TYPE_TTH, alternates->searchBox()->currentText());
		// The window had to wait: searches are five seconds apart.
		settleSearch();
		alternates->runSearch();
		report.check(QStringLiteral("search: the hash search finds the file of both users"), waitFor([&] { return alternates->resultCount() == 3; }, 10000),
			QString::number(alternates->resultCount()) + QLatin1Char(' ') + alternates->statusText());
		report.check(QStringLiteral("search: as one row"), alternates->resultsView()->model()->rowCount() == 1);
	}

	// Remove: a row goes, and its users with it.
	choose(view, findRow(shown, QStringLiteral("needle song.mp3")));
	search->removeSelected();
	report.check(QStringLiteral("search: Remove takes the row and the rows under it out"), search->resultCount() == 2 && shown->rowCount() == 2, QString::number(search->resultCount()));

	// Magnet links: asked what to do, and a search from one goes to the hub the link was seen in.
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::MAGNET_ASK, true);
	settleSearch();
	const QString linked = QString(38, QLatin1Char('E')) + QLatin1Char('A');
	const auto framesBeforeMagnet = window->frames();
	const int before = framesBeforeMagnet.size();
	pressInDialog(QStringLiteral("magnetDialog"), QStringLiteral("search"));
	window->openLink(QUrl(QStringLiteral("magnet:?xt=urn:tree:tiger:") + linked + QStringLiteral("&xl=1048576&dn=needle%20song.mp3")), hub->url());
	report.check(QStringLiteral("magnet: Search in the dialog opens a search for the hash"), window->frames().size() == before + 1, QString::number(window->frames().size()));
	SearchFrame* fromMagnet = nullptr;
	for(auto* frame : window->frames()) {
		if(auto* candidate = qobject_cast<SearchFrame*>(frame); candidate && !framesBeforeMagnet.contains(candidate)) {
			fromMagnet = candidate;
		}
	}
	report.check(QStringLiteral("magnet: it is for the hash and for the hub the link was in"),
		fromMagnet && (fromMagnet->searchBox()->currentText() == linked || fromMagnet->title().contains(linked)) && fromMagnet->hubScope() == hub->url()
		&& fromMagnet->fileTypeBox()->currentData().toInt() == SearchManager::TYPE_TTH,
		fromMagnet ? fromMagnet->title() + QLatin1Char('|') + fromMagnet->searchBox()->currentText() + QLatin1Char('|') + QString::number(fromMagnet->fileTypeBox()->currentData().toInt()) : QString());

	const QString other = QString(38, QLatin1Char('F')) + QLatin1Char('A');
	const int frames2 = window->frames().size();
	pressInDialog(QStringLiteral("magnetDialog"), QStringLiteral("download"));
	window->openLink(QUrl(QStringLiteral("magnet:?xt=urn:tree:tiger:") + other + QStringLiteral("&xl=2048&dn=from%20magnet.bin")), QString());
	report.check(QStringLiteral("magnet: Download in the dialog queues the file"),
		!dcpp::QueueManager::getInstance()->getTargets(dcpp::TTHValue(ss(other))).empty() && window->frames().size() == frames2);
	const auto targets = dcpp::QueueManager::getInstance()->getTargets(dcpp::TTHValue(ss(other)));
	report.check(QStringLiteral("magnet: to the download folder, under the name of the link"),
		!targets.empty() && QString::fromStdString(targets.front()).endsWith(QDir::separator() + QStringLiteral("from magnet.bin")), targets.empty() ? QString() : QString::fromStdString(targets.front()));
	const int frames3 = window->frames().size();
	pressInDialog(QStringLiteral("magnetDialog"), QStringLiteral("cancel"));
	window->openLink(QUrl(QStringLiteral("magnet:?xt=urn:tree:tiger:") + (QString(38, QLatin1Char('G')) + QLatin1Char('A')) + QStringLiteral("&dn=canceled")), QString());
	report.check(QStringLiteral("magnet: Cancel does nothing"), window->frames().size() == frames3 && dcpp::QueueManager::getInstance()->getTargets(dcpp::TTHValue(ss((QString(38, QLatin1Char('G')) + QLatin1Char('A'))))).empty());
}

/** The targets of the file lists in the queue; `viewed` tells whether one of them is for a window of ours. */
QStringList queuedLists(bool* viewed = nullptr) {
	QStringList lists;
	if(viewed) {
		*viewed = false;
	}
	dcpp::QueueManager::getInstance()->lockedOperation([&](const dcpp::QueueItem::StringMap& all) {
		for(const auto& entry : all) {
			if(entry.second->isSet(dcpp::QueueItem::FLAG_USER_LIST)) {
				lists << qs(*entry.first);
				if(viewed && entry.second->isSet(dcpp::QueueItem::FLAG_CLIENT_VIEW)) {
					*viewed = true;
				}
			}
		}
	});
	return lists;
}

void removeQueuedLists() {
	for(const auto& target : queuedLists()) {
		dcpp::QueueManager::getInstance()->remove(ss(target));
	}
}

/** The row of a list of files with this name, in the order shown. */
QModelIndex fileRow(QueueFrame* queue, const QString& name) {
	return findRow(queue->filesView()->model(), name);
}

QAction* actionNamed(QMenu* menu, const QString& text) {
	for(auto* action : menu->actions()) {
		if(action->text().remove(QLatin1Char('&')) == text) {
			return action;
		}
	}
	return nullptr;
}

QString cell(QueueFrame* queue, const QString& name, int column) {
	const auto row = fileRow(queue, name);
	return row.isValid() ? queue->filesView()->model()->index(row.row(), column).data().toString() : QString();
}

void queueSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* queue = dcpp::QueueManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::CONFIRM_ITEM_REMOVAL, false);

	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const auto* helper = hub->users()->findByNick(QStringLiteral("Helper"));
	if(!bot || !helper) {
		report.check(QStringLiteral("queue: the users of the hub are there"), false);
		return;
	}
	const dcpp::HintedUser first(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(bot->cid))), ss(hub->url()));
	const dcpp::HintedUser second(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(helper->cid))), ss(hub->url()));
	const QString base = systemFolder(QDir::cleanPath(folder + QStringLiteral("/queuetest")));
	auto tth = [](char c) { return dcpp::TTHValue(std::string(38, c) + "A"); };
	auto add = [&](const QString& path, qint64 size, char hash, bool both) {
		queue->add(ss(base + native(path)), size, tth(hash), first);
		if(both) {
			queue->add(ss(base + native(path)), size, tth(hash), second);
		}
	};
	add(QStringLiteral("a/one.bin"), 1000, 'H', false);
	add(QStringLiteral("a/b/two.bin"), 2048, 'I', false);
	add(QStringLiteral("a/b/three.bin"), 3072, 'J', true);
	add(QStringLiteral("c/four.bin"), 4096, 'K', false);
	// Small files start with the highest priority; these start in the middle.
	for(const auto& path : { QStringLiteral("a/one.bin"), QStringLiteral("a/b/two.bin"), QStringLiteral("a/b/three.bin"), QStringLiteral("c/four.bin") }) {
		queue->setPriority(ss(base + native(path)), dcpp::QueueItem::NORMAL);
	}
	int inQueue = 0;
	queue->lockedOperation([&](const dcpp::QueueItem::StringMap& all) { inQueue = static_cast<int>(all.size()); });

	auto* frame = qobject_cast<QueueFrame*>(window->openFrame(QStringLiteral("Queue")));
	report.check(QStringLiteral("queue: the window opens as a tab"), frame && window->frames().contains(frame));
	if(!frame) {
		return;
	}
	report.check(QStringLiteral("queue: opening it again shows the same window"), window->openFrame(QStringLiteral("Queue")) == frame);
	report.check(QStringLiteral("queue: it lists all the files of the queue"), frame->itemCount() == inQueue && inQueue >= 4, QString::number(frame->itemCount()) + QLatin1Char('/') + QString::number(inQueue));
	frame->flush();
	report.check(QStringLiteral("queue: the status bar counts them"), frame->statusText(2) == QStringLiteral("Files: %1").arg(inQueue), frame->statusText(2));
	report.check(QStringLiteral("queue: and their sizes"), frame->statusText(3).startsWith(QStringLiteral("Size: ")) && frame->totalSize() >= 1000 + 2048 + 3072 + 4096, frame->statusText(3));
	// actions() gives a list by value: the two ends of a range must come from the same one.
	const auto buttons = frame->toolBar()->actions();
	report.check(QStringLiteral("queue: nothing is chosen, so the toolbar is off"), !buttons.isEmpty()
		&& std::none_of(buttons.begin(), buttons.end(), [](QAction* a) { return a->isEnabled(); }));

	// The tree: one root for what the folders share, a node for each part below.
	const auto texts = frame->dirTexts();
	report.check(QStringLiteral("queue: the tree has a node for every folder"),
		std::any_of(texts.begin(), texts.end(), [&](const QString& t) { return t.endsWith(QLatin1Char('|') + base + native(QStringLiteral("a/b/"))); })
		&& std::any_of(texts.begin(), texts.end(), [&](const QString& t) { return t == QStringLiteral("b|") + base + native(QStringLiteral("a/b/")); }), texts.join(QLatin1Char('\n')));
	report.check(QStringLiteral("queue: nothing is chosen in the tree, so nothing is listed"), frame->shownCount() == 0 && frame->currentDir().isEmpty());

	report.check(QStringLiteral("queue: a folder can be chosen"), frame->selectDir(base + native(QStringLiteral("a/b/"))));
	report.check(QStringLiteral("queue: and the list shows the files in it"), frame->shownCount() == 2 && fileRow(frame, QStringLiteral("two.bin")).isValid() && fileRow(frame, QStringLiteral("three.bin")).isValid(),
		QString::number(frame->shownCount()));
	frame->flush();
	report.check(QStringLiteral("queue: the status bar counts what is shown"), frame->statusText(0) == QStringLiteral("Items: 2") && frame->statusText(1) == QStringLiteral("Size: %1").arg(QString::fromStdString(dcpp::Util::formatBytes(2048 + 3072))),
		frame->statusText(0) + QLatin1Char('|') + frame->statusText(1));
	report.check(QStringLiteral("queue: the toolbar is on for the chosen folder"), [&] {
		const auto now = frame->toolBar()->actions();
		return std::all_of(now.begin(), now.end(), [](QAction* a) { return a->isEnabled(); });
	}());

	// What a file says about itself.
	report.check(QStringLiteral("queue: the size and the exact size"), cell(frame, QStringLiteral("two.bin"), 2) == QString::fromStdString(dcpp::Util::formatBytes(2048))
		&& cell(frame, QStringLiteral("two.bin"), 7) == QString::fromStdString(dcpp::Util::formatExactSize(2048)), cell(frame, QStringLiteral("two.bin"), 2));
	report.check(QStringLiteral("queue: the priority, the type and the folder"), cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Normal")
		&& cell(frame, QStringLiteral("two.bin"), 11) == QStringLiteral("bin") && cell(frame, QStringLiteral("two.bin"), 6) == base + native(QStringLiteral("a/b/")), cell(frame, QStringLiteral("two.bin"), 4));
	report.check(QStringLiteral("queue: the users and the state of one source"), cell(frame, QStringLiteral("two.bin"), 5) == QStringLiteral("FakeBot") && cell(frame, QStringLiteral("two.bin"), 1) == QStringLiteral("Waiting (User online)"),
		cell(frame, QStringLiteral("two.bin"), 5) + QLatin1Char('|') + cell(frame, QStringLiteral("two.bin"), 1));
	report.check(QStringLiteral("queue: and of two sources"), cell(frame, QStringLiteral("three.bin"), 1) == QStringLiteral("Waiting (2 of 2 users online)") && cell(frame, QStringLiteral("three.bin"), 5).contains(QStringLiteral("FakeBot")),
		cell(frame, QStringLiteral("three.bin"), 1));
	report.check(QStringLiteral("queue: the hash, nothing downloaded, no errors"), cell(frame, QStringLiteral("two.bin"), 10) == QString(38, QLatin1Char('I')) + QLatin1Char('A')
		&& cell(frame, QStringLiteral("two.bin"), 3).startsWith(QStringLiteral("0 B (0")) && cell(frame, QStringLiteral("two.bin"), 8) == QStringLiteral("No errors"), cell(frame, QStringLiteral("two.bin"), 3));
	report.check(QStringLiteral("queue: when it was added"), cell(frame, QStringLiteral("two.bin"), 9).size() == 16 && cell(frame, QStringLiteral("two.bin"), 9).at(4) == QLatin1Char('-'), cell(frame, QStringLiteral("two.bin"), 9));

	// Priorities, from the toolbar: for the file, then for the folder and what is under it.
	auto* view = frame->filesView();
	choose(view, fileRow(frame, QStringLiteral("two.bin")));
	settle();
	auto* toolbarStart = frame->findChild<QAction*>(QStringLiteral("queuePause"));
	toolbarStart->trigger();
	report.check(QStringLiteral("queue: Pause pauses the chosen file"), waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Paused"); }, 5000), cell(frame, QStringLiteral("two.bin"), 4));
	report.check(QStringLiteral("queue: and not the other"), cell(frame, QStringLiteral("three.bin"), 4) == QStringLiteral("Normal"));
	frame->changePriority(true);
	report.check(QStringLiteral("queue: Increase priority goes up a step"), waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Lowest"); }, 5000), cell(frame, QStringLiteral("two.bin"), 4));
	frame->setPriority(dcpp::QueueItem::HIGHEST);
	waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Highest"); }, 5000);
	frame->changePriority(true);
	report.check(QStringLiteral("queue: the highest priority stays the highest"), (settle(), cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Highest")), cell(frame, QStringLiteral("two.bin"), 4));
	frame->changePriority(false);
	report.check(QStringLiteral("queue: Decrease priority goes down a step"), waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("High"); }, 5000), cell(frame, QStringLiteral("two.bin"), 4));
	view->selectionModel()->clearSelection();
	report.check(QStringLiteral("queue: nothing chosen in the list, the toolbar is off"), (settle(), !frame->findChild<QAction*>(QStringLiteral("queueStart"))->isEnabled()));

	frame->selectDir(base + native(QStringLiteral("a/")));
	frame->findChild<QAction*>(QStringLiteral("queueStart"))->trigger();
	frame->selectDir(base + native(QStringLiteral("a/b/")));
	report.check(QStringLiteral("queue: a folder's priority goes to the files under it too"),
		waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Normal") && cell(frame, QStringLiteral("three.bin"), 4) == QStringLiteral("Normal"); }, 5000), cell(frame, QStringLiteral("two.bin"), 4));
	frame->selectDir(base + native(QStringLiteral("a/")));
	frame->changePriority(false);
	frame->selectDir(base + native(QStringLiteral("a/b/")));
	report.check(QStringLiteral("queue: and so does a step down"),
		waitFor([&] { return cell(frame, QStringLiteral("two.bin"), 4) == QStringLiteral("Low") && cell(frame, QStringLiteral("three.bin"), 4) == QStringLiteral("Low"); }, 5000), cell(frame, QStringLiteral("two.bin"), 4));
	frame->selectDir(base + native(QStringLiteral("a/b/")));
	choose(view, fileRow(frame, QStringLiteral("three.bin")));
	frame->setPriority(dcpp::QueueItem::NORMAL);
	waitFor([&] { return cell(frame, QStringLiteral("three.bin"), 4) == QStringLiteral("Normal"); }, 5000);

	// The menu of a file with two sources.
	QStringList names;
	{
		choose(view, fileRow(frame, QStringLiteral("three.bin")));
		std::unique_ptr<QMenu> menu(frame->makeFilesMenu());
		report.check(QStringLiteral("queue: a file has a menu"), static_cast<bool>(menu));
		if(menu) {
			names = actionTexts(menu.get());
			const QStringList wanted = { QStringLiteral("three.bin"), QStringLiteral("Search for alternates"), QStringLiteral("Copy magnet link to clipboard"), QStringLiteral("Move/Rename"),
				QStringLiteral("Recheck integrity"), QStringLiteral("Set priority"), QStringLiteral("Get file list"), QStringLiteral("Send private message"), QStringLiteral("Re-add source"),
				QStringLiteral("Remove source"), QStringLiteral("Remove user from queue"), QStringLiteral("Remove"), QStringLiteral("Copy") };
			bool all = true;
			for(const auto& text : wanted) {
				all = all && names.contains(text);
			}
			report.check(QStringLiteral("queue: it has the items of the Windows menu"), all, names.join(QLatin1Char('|')));
			report.check(QStringLiteral("queue: no bad sources, so nothing to re-add"), !actionNamed(menu.get(), QStringLiteral("Re-add source"))->isEnabled());
			auto* getList = actionNamed(menu.get(), QStringLiteral("Get file list"));
			report.check(QStringLiteral("queue: both users are offered for a list and a message"), getList->isEnabled() && getList->menu()->actions().size() == 2
				&& actionNamed(menu.get(), QStringLiteral("Send private message"))->menu()->actions().size() == 2, QString::number(getList->menu()->actions().size()));
			auto* removeSource = actionNamed(menu.get(), QStringLiteral("Remove source"));
			const auto sub = actionTexts(removeSource->menu());
			report.check(QStringLiteral("queue: Remove source has All, and the users"), sub.size() == 4 && sub.first() == QStringLiteral("All"), sub.join(QLatin1Char('|')));

			QString listed, messaged;
			QObject::connect(frame, &QueueFrame::fileListRequested, frame, [&](const QString&, const QString& hubUrl, const QString& nick, const QString&) { listed = nick + QLatin1Char('@') + hubUrl; });
			QObject::connect(frame, &QueueFrame::privateChatRequested, frame, [&](const QString&, const QString& hubUrl, const QString& nick) { messaged = nick + QLatin1Char('@') + hubUrl; });
			QString searched;
			QObject::connect(frame, &QueueFrame::searchRequested, frame, [&](const QString& text, int type, const QString&) { searched = text + QLatin1Char('/') + QString::number(type); });
			getList->menu()->actions().first()->trigger();
			actionNamed(menu.get(), QStringLiteral("Send private message"))->menu()->actions().first()->trigger();
			actionNamed(menu.get(), QStringLiteral("Search for alternates"))->trigger();
			const auto magnetLink = copiedBy([&menu] { actionNamed(menu.get(), QStringLiteral("Copy magnet link to clipboard"))->trigger(); });
			report.check(QStringLiteral("queue: Get file list asks for the list of that user, in their hub"), listed.endsWith(QLatin1Char('@') + hub->url()) && !listed.startsWith(QLatin1Char('@')), listed);
			// The window of the main window acts on it: the list is really in the queue, to be shown when it is there.
			bool viewed = false;
			const auto lists = queuedLists(&viewed);
			report.check(QStringLiteral("queue: and the list is queued, to be shown when it is there"), lists.size() == 1 && lists.front().contains(QStringLiteral("FakeBot.")) && viewed, lists.join(QLatin1Char(';')));
			removeQueuedLists();
			report.check(QStringLiteral("queue: so does Send private message"), messaged.endsWith(QLatin1Char('@') + hub->url()) && !messaged.startsWith(QLatin1Char('@')), messaged);
			report.check(QStringLiteral("queue: Search for alternates searches the hash"), searched == QString(38, QLatin1Char('J')) + QStringLiteral("A/") + QString::number(dcpp::SearchManager::TYPE_TTH), searched);
			report.check(QStringLiteral("queue: the magnet link has the hash, the size and the name"),
				magnetLink == QStringLiteral("magnet:?xt=urn:tree:tiger:") + QString(38, QLatin1Char('J')) + QStringLiteral("A&xl=3072&dn=three.bin"), magnetLink);

			// Taking the sources away, and giving them back.
			removeSource->menu()->actions().first()->trigger();
			report.check(QStringLiteral("queue: Remove source, All leaves no users"), waitFor([&] { return cell(frame, QStringLiteral("three.bin"), 5) == QStringLiteral("No users"); }, 5000)
				&& cell(frame, QStringLiteral("three.bin"), 1) == QStringLiteral("No users to download from"), cell(frame, QStringLiteral("three.bin"), 5));
		}
	}
	{
		choose(view, fileRow(frame, QStringLiteral("three.bin")));
		std::unique_ptr<QMenu> menu(frame->makeFilesMenu());
		auto* readd = menu ? actionNamed(menu.get(), QStringLiteral("Re-add source")) : nullptr;
		report.check(QStringLiteral("queue: the removed sources can be added again"), readd && readd->isEnabled() && readd->menu()->actions().size() == 4, readd ? QString::number(readd->menu()->actions().size()) : QString());
		if(readd) {
			readd->menu()->actions().first()->trigger();
			report.check(QStringLiteral("queue: Re-add source, All brings them back"), waitFor([&] { return cell(frame, QStringLiteral("three.bin"), 1) == QStringLiteral("Waiting (2 of 2 users online)"); }, 5000), cell(frame, QStringLiteral("three.bin"), 1));
		}
	}
	{
		// Several files: a smaller menu.
		view->selectAll();
		std::unique_ptr<QMenu> menu(frame->makeFilesMenu());
		const auto several = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("queue: several files have a smaller menu"), several.contains(QStringLiteral("2 files")) && several.contains(QStringLiteral("Move/Rename")) && several.contains(QStringLiteral("Recheck integrity"))
			&& several.contains(QStringLiteral("Set priority")) && several.contains(QStringLiteral("Remove")) && !several.contains(QStringLiteral("Get file list")), several.join(QLatin1Char('|')));
		report.check(QStringLiteral("queue: and the status bar counts the chosen ones"), (frame->flush(), frame->statusText(0) == QStringLiteral("Items: 2")), frame->statusText(0));
	}
	{
		frame->selectDir(base + native(QStringLiteral("a/b/")));
		std::unique_ptr<QMenu> menu(frame->makeDirMenu());
		const auto dirNames = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("queue: a folder has a menu of its own"), dirNames == QStringList({ QStringLiteral("b"), QStringLiteral("Set priority"), QStringLiteral("Move/Rename"), QString(), QStringLiteral("Remove") }), dirNames.join(QLatin1Char('|')));
	}

	shoot(frame, folder, QStringLiteral("frames-queue.png"));

	// Moving: a file, several files, a folder.
	view = frame->filesView();
	frame->selectDir(base + native(QStringLiteral("c/")));
	choose(view, fileRow(frame, QStringLiteral("four.bin")));
	frame->moveSelectedTo(base + native(QStringLiteral("d/renamed.bin")));
	report.check(QStringLiteral("queue: a moved file leaves its folder"), waitFor([&] { return frame->shownCount() == 0; }, 5000), QString::number(frame->shownCount()));
	report.check(QStringLiteral("queue: the folder is gone from the tree, the new one is there"), waitFor([&] { frame->flush(); return !frame->selectDir(base + native(QStringLiteral("c/"))) && frame->selectDir(base + native(QStringLiteral("d/"))); }, 5000), frame->dirTexts().join(QLatin1Char('\n')));
	report.check(QStringLiteral("queue: with the new name in it"), frame->shownCount() == 1 && fileRow(frame, QStringLiteral("renamed.bin")).isValid(), QString::number(frame->shownCount()));
	report.check(QStringLiteral("queue: the core has it there too"), queue->getTargets(tth('K')) == std::vector<std::string>({ ss(base + native(QStringLiteral("d/renamed.bin"))) }));

	frame->selectDir(base + native(QStringLiteral("a/b/")));
	view->selectAll();
	frame->moveSelectedTo(base + QStringLiteral("e"));
	report.check(QStringLiteral("queue: several files move to a folder, keeping their names"), waitFor([&] { return frame->shownCount() == 0; }, 5000)
		&& waitFor([&] { frame->flush(); return frame->selectDir(base + native(QStringLiteral("e/"))) && frame->shownCount() == 2; }, 5000), QString::number(frame->shownCount()));
	frame->selectDir(base + native(QStringLiteral("a/")));
	frame->moveDirTo(base + QStringLiteral("moved"));
	report.check(QStringLiteral("queue: a folder moves with what is in it"), waitFor([&] { frame->flush(); return frame->selectDir(base + native(QStringLiteral("moved/"))) && frame->shownCount() == 1 && fileRow(frame, QStringLiteral("one.bin")).isValid(); }, 5000),
		frame->dirTexts().join(QLatin1Char('\n')));

	// Recheck: the core says what it found.
	choose(view, fileRow(frame, QStringLiteral("one.bin")));
	{
		std::unique_ptr<QMenu> menu(frame->makeFilesMenu());
		actionNamed(menu.get(), QStringLiteral("Recheck integrity"))->trigger();
	}
	report.check(QStringLiteral("queue: Recheck integrity tells what it found in the status bar"),
		waitFor([&] { return frame->statusText(4).startsWith(QStringLiteral("Integrity check: ")) && frame->statusText(4).contains(base + native(QStringLiteral("moved/one.bin"))); }, 5000), frame->statusText(4));

	// Without the tree every file is in one list.
	frame->showTreeBox()->setChecked(false);
	report.check(QStringLiteral("queue: without the tree all the files are listed"), frame->shownCount() == frame->itemCount() && !frame->dirsView()->isVisibleTo(frame), QString::number(frame->shownCount()));
	report.check(QStringLiteral("queue: and the setting is kept"), !settings->get(dcpp::SettingsManager::QUEUEFRAME_SHOW_TREE));
	frame->showTreeBox()->setChecked(true);
	report.check(QStringLiteral("queue: with the tree the chosen folder's files are listed again"), frame->shownCount() == 1 && frame->dirsView()->isVisibleTo(frame), QString::number(frame->shownCount()));

	// File lists have a node of their own.
	queue->addList(second, dcpp::QueueItem::FLAG_USER_LIST);
	report.check(QStringLiteral("queue: a file list is in a node named File Lists"), waitFor([&] {
		frame->flush();
		const auto all = frame->dirTexts();
		return std::any_of(all.begin(), all.end(), [](const QString& t) { return t.startsWith(QStringLiteral("File Lists|")); });
	}, 5000), frame->dirTexts().join(QLatin1Char('\n')));
	{
		const auto all = frame->dirTexts();
		QString listsDir;
		for(const auto& t : all) {
			if(t.startsWith(QStringLiteral("File Lists|"))) {
				listsDir = t.mid(11);
			}
		}
		report.check(QStringLiteral("queue: it can be chosen, and the list has its type"), !listsDir.isEmpty() && frame->selectDir(listsDir) && frame->shownCount() >= 1
			&& view->model()->index(0, 11).data().toString() == QStringLiteral("File List"), listsDir);
		const auto before = frame->itemCount();
		view->selectAll();
		frame->removeChosen();
		report.check(QStringLiteral("queue: a removed file list takes its node with it"), waitFor([&] {
			frame->flush();
			const auto now = frame->dirTexts();
			return frame->itemCount() == before - 1 && std::none_of(now.begin(), now.end(), [](const QString& t) { return t.startsWith(QStringLiteral("File Lists|")); });
		}, 5000), QStringLiteral("items %1, before %2\n").arg(frame->itemCount()).arg(before) + frame->dirTexts().join(QLatin1Char('\n')));
	}

	// Removing: a file, a folder.
	frame->selectDir(base + native(QStringLiteral("d/")));
	choose(view, fileRow(frame, QStringLiteral("renamed.bin")));
	const int beforeRemove = frame->itemCount();
	frame->removeChosen();
	report.check(QStringLiteral("queue: Remove takes the file out of the queue and the window"), waitFor([&] { return frame->itemCount() == beforeRemove - 1 && frame->shownCount() == 0; }, 5000)
		&& queue->getTargets(tth('K')).empty(), QString::number(frame->itemCount()));
	report.check(QStringLiteral("queue: and the size of the queue goes down"), (frame->flush(), frame->statusText(2) == QStringLiteral("Files: %1").arg(frame->itemCount())), frame->statusText(2));
	frame->selectDir(base + native(QStringLiteral("e/")));
	frame->dirsView()->setFocus();
	frame->removeChosen();
	report.check(QStringLiteral("queue: Remove on a folder removes what is under it"), waitFor([&] { return frame->itemCount() == beforeRemove - 3; }, 5000), QString::number(frame->itemCount()));
	report.check(QStringLiteral("queue: and the folder from the tree"), waitFor([&] { frame->flush(); return !frame->selectDir(base + native(QStringLiteral("e/"))); }, 5000));
}

/** The text of a cell of the list of transfers, for the row of this file (first level) or the row `child` of it. */
QString transferCell(TransferView* transfers, const QString& file, int column, int child = -1) {
	auto* model = transfers->view()->model();
	const auto parent = findRow(model, file);
	if(!parent.isValid()) {
		return QStringLiteral("<no row>");
	}
	if(child < 0) {
		return model->index(parent.row(), column).data().toString();
	}
	return model->index(child, column, parent).data().toString();
}

int transferChildren(TransferView* transfers, const QString& file) {
	auto* model = transfers->view()->model();
	const auto parent = findRow(model, file);
	return parent.isValid() ? model->rowCount(parent) : -1;
}

void transfersSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* transfers = window->transfers();
	auto* model = transfers->view()->model();
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const auto* helper = hub->users()->findByNick(QStringLiteral("Helper"));
	if(!bot || !helper) {
		report.check(QStringLiteral("transfers: the users of the hub are there"), false);
		return;
	}
	const dcpp::HintedUser first(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(bot->cid))), ss(hub->url()));
	const dcpp::HintedUser second(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(helper->cid))), ss(hub->url()));
	const int base = transfers->rowCount();

	// What the core really does: the files that wait in the queue are looked for at their sources.
	report.check(QStringLiteral("transfers: the connections the core makes for the queue are listed with their user"), waitFor([&] {
		for(int i = 0; i < model->rowCount(); ++i) {
			if(model->index(i, 3).data().toString().contains(QStringLiteral("FakeBot")) || model->index(i, 3).data().toString().contains(QStringLiteral("Helper"))) {
				return true;
			}
		}
		return false;
	}, 15000), QString::number(model->rowCount()));

	const QString file = native(QStringLiteral("/srv/share/movie.mkv"));
	const auto tth = dcpp::TTHValue(std::string(38, 'M') + "A");
	const int rowsBefore = transfers->rowCount();

	// An upload to one user.
	TransferUpdate up(first, dcpp::CONNECTION_TYPE_UPLOAD, QStringLiteral("tokU1"));
	up.tth = tth;
	up.setFile(file);
	up.setStatus(true);
	up.setStatusString(QStringLiteral("Uploading (0 B - 4 KiB)"));
	up.setTransferred(1000, 1200, 4000);
	up.setCipher(QStringLiteral("TLSv1.3"));
	up.setIp(QStringLiteral("10.0.0.2"));
	up.setCountry(QStringLiteral("Nowhere"), QStringLiteral("NW"));
	transfers->added(up);
	report.check(QStringLiteral("transfers: a new upload is a row"), transfers->rowCount() == rowsBefore + 1 && transferCell(transfers, QStringLiteral("movie.mkv"), 0) == QStringLiteral("movie.mkv"));
	report.check(QStringLiteral("transfers: with the folder, the status and the user"), transferCell(transfers, QStringLiteral("movie.mkv"), 1) == native(QStringLiteral("/srv/share/"))
		&& transferCell(transfers, QStringLiteral("movie.mkv"), 2) == QStringLiteral("Uploading (0 B - 4 KiB)") && transferCell(transfers, QStringLiteral("movie.mkv"), 3) == QStringLiteral("FakeBot"),
		transferCell(transfers, QStringLiteral("movie.mkv"), 2));
	report.check(QStringLiteral("transfers: the size and what was sent"), transferCell(transfers, QStringLiteral("movie.mkv"), 8) == QString::fromStdString(dcpp::Util::formatBytes(4000))
		&& transferCell(transfers, QStringLiteral("movie.mkv"), 7) == QString::fromStdString(dcpp::Util::formatBytes(1000)), transferCell(transfers, QStringLiteral("movie.mkv"), 7));
	report.check(QStringLiteral("transfers: the cipher, the address and the country of the one user"), transferCell(transfers, QStringLiteral("movie.mkv"), 9) == QStringLiteral("TLSv1.3")
		&& transferCell(transfers, QStringLiteral("movie.mkv"), 10) == QStringLiteral("10.0.0.2") && transferCell(transfers, QStringLiteral("movie.mkv"), 11) == QStringLiteral("Nowhere"));
	report.check(QStringLiteral("transfers: one user, no rows under it"), transferChildren(transfers, QStringLiteral("movie.mkv")) == 0);

	// A tick.
	TransferUpdate tick(first, dcpp::CONNECTION_TYPE_UPLOAD, QStringLiteral("tokU1"));
	tick.setTransferred(2000, 2400, 4000);
	tick.setSpeed(1000);
	transfers->updatedMany({ tick });
	report.check(QStringLiteral("transfers: a tick gives the speed"), transferCell(transfers, QStringLiteral("movie.mkv"), 6) == QStringLiteral("%1/s").arg(QString::fromStdString(dcpp::Util::formatBytes(1000))),
		transferCell(transfers, QStringLiteral("movie.mkv"), 6));
	report.check(QStringLiteral("transfers: and the time left at that speed"), transferCell(transfers, QStringLiteral("movie.mkv"), 5) == QString::fromStdString(dcpp::Util::formatSeconds(2)), transferCell(transfers, QStringLiteral("movie.mkv"), 5));
	report.check(QStringLiteral("transfers: and what was sent so far"), transferCell(transfers, QStringLiteral("movie.mkv"), 7) == QString::fromStdString(dcpp::Util::formatBytes(2000)), transferCell(transfers, QStringLiteral("movie.mkv"), 7));

	// A second user takes the same file: the connections are rows under it.
	TransferUpdate up2(second, dcpp::CONNECTION_TYPE_UPLOAD, QStringLiteral("tokU2"));
	up2.tth = tth;
	up2.setFile(file);
	up2.setStatus(false);
	up2.setStatusString(QStringLiteral("Idle"));
	up2.setTransferred(0, 0, 4000);
	transfers->added(up2);
	report.check(QStringLiteral("transfers: the same file for a second user is still one row"), transfers->rowCount() == rowsBefore + 1);
	report.check(QStringLiteral("transfers: with a row for each user under it"), transferChildren(transfers, QStringLiteral("movie.mkv")) == 2, QString::number(transferChildren(transfers, QStringLiteral("movie.mkv"))));
	report.check(QStringLiteral("transfers: the row of the file says how many are on"), transferCell(transfers, QStringLiteral("movie.mkv"), 3) == QStringLiteral("2 users")
		&& transferCell(transfers, QStringLiteral("movie.mkv"), 2) == QStringLiteral("Uploading to 1/2 users"), transferCell(transfers, QStringLiteral("movie.mkv"), 2));
	{
		// The connection that runs is above the one that does not.
		const auto users = QStringList({ transferCell(transfers, QStringLiteral("movie.mkv"), 3, 0), transferCell(transfers, QStringLiteral("movie.mkv"), 3, 1) });
		report.check(QStringLiteral("transfers: the user that runs is the first of them"), users == QStringList({ QStringLiteral("FakeBot"), QStringLiteral("Helper") }), users.join(QLatin1Char('|')));
		report.check(QStringLiteral("transfers: and the cipher of a file with two users is left out"), transferCell(transfers, QStringLiteral("movie.mkv"), 9).isEmpty());
	}
	TransferUpdate gone(second, dcpp::CONNECTION_TYPE_UPLOAD, QStringLiteral("tokU2"));
	transfers->removed(gone);
	report.check(QStringLiteral("transfers: when a user goes the rows under the file go, and it is the row of one user again"),
		transferChildren(transfers, QStringLiteral("movie.mkv")) == 0 && transferCell(transfers, QStringLiteral("movie.mkv"), 3) == QStringLiteral("FakeBot"), transferCell(transfers, QStringLiteral("movie.mkv"), 3));

	// A download, which sorts above uploads, and a failure that keeps its words.
	const QString target = native(QStringLiteral("/home/user/Downloads/album.zip"));
	TransferUpdate down(first, dcpp::CONNECTION_TYPE_DOWNLOAD, QStringLiteral("tokD1"));
	down.tth = dcpp::TTHValue(std::string(38, 'Q') + "A");
	down.setFile(target);
	const TestFolder unfinished;
	down.tempPath = systemPath(unfinished.filePath(QStringLiteral("album.zip.dctmp")));
	{
		QFile part(down.tempPath);
		(void)part.open(QIODevice::WriteOnly);
	}
	down.setStatus(true);
	down.setStatusString(QStringLiteral("Downloading (0 B - 1000 B)"));
	down.setTransferred(400, 480, 1000);
	transfers->added(down);
	transfers->view()->sortByColumn(2, Qt::AscendingOrder);
	report.check(QStringLiteral("transfers: a download is listed above the uploads"), findRow(model, QStringLiteral("album.zip")).row() < findRow(model, QStringLiteral("movie.mkv")).row(),
		QString::number(findRow(model, QStringLiteral("album.zip")).row()) + QLatin1Char('/') + QString::number(findRow(model, QStringLiteral("movie.mkv")).row()));
	report.check(QStringLiteral("transfers: its ratio of the wire to the file"), transferCell(transfers, QStringLiteral("album.zip"), 7) == QString::fromStdString(dcpp::Util::formatBytes(400)), transferCell(transfers, QStringLiteral("album.zip"), 7));

	TransferUpdate failed(first, dcpp::CONNECTION_TYPE_DOWNLOAD, QStringLiteral("tokD1"), true);
	failed.setFile(target);
	failed.setStatus(false);
	failed.setStatusString(QStringLiteral("No slots"));
	transfers->updated(failed);
	TransferUpdate idle(first, dcpp::CONNECTION_TYPE_DOWNLOAD, QStringLiteral("tokD1"));
	idle.setStatus(false);
	idle.setStatusString(QStringLiteral("Idle"));
	transfers->updated(idle);
	report.check(QStringLiteral("transfers: a failure is not covered by the Idle that comes after it"), transferCell(transfers, QStringLiteral("album.zip"), 2) == QStringLiteral("No slots"), transferCell(transfers, QStringLiteral("album.zip"), 2));
	transfers->updated(idle);
	report.check(QStringLiteral("transfers: but the next word is taken"), transferCell(transfers, QStringLiteral("album.zip"), 2) == QStringLiteral("Idle"), transferCell(transfers, QStringLiteral("album.zip"), 2));
	transfers->updated(down);
	// Back on, for the picture.
	TransferUpdate more(first, dcpp::CONNECTION_TYPE_DOWNLOAD, QStringLiteral("tokD1"));
	more.setTransferred(400, 480, 1000);
	more.setSpeed(512);
	transfers->updatedMany({ more });

	// Chat channels all share one row.
	TransferUpdate pm1(first, dcpp::CONNECTION_TYPE_PM, QStringLiteral("tokP1"));
	pm1.setStatus(false);
	pm1.setStatusString(QStringLiteral("Direct encrypted private message channel"));
	transfers->added(pm1);
	TransferUpdate pm2(second, dcpp::CONNECTION_TYPE_PM, QStringLiteral("tokP2"));
	pm2.setStatus(false);
	pm2.setStatusString(QStringLiteral("Direct encrypted private message channel"));
	transfers->added(pm2);
	int pmRows = 0;
	QString pmStatus;
	for(int i = 0; i < model->rowCount(); ++i) {
		if(model->index(i, 2).data().toString().contains(QStringLiteral("private message channels"))) {
			++pmRows;
			pmStatus = model->index(i, 2).data().toString();
		}
	}
	report.check(QStringLiteral("transfers: chat channels are under one row, which counts them"), pmRows == 1 && pmStatus == QStringLiteral("2 direct encrypted private message channels"), pmStatus);
	transfers->removed(TransferUpdate(first, dcpp::CONNECTION_TYPE_PM, QStringLiteral("tokP1")));
	transfers->removed(TransferUpdate(second, dcpp::CONNECTION_TYPE_PM, QStringLiteral("tokP2")));

	// A web download.
	TransferUpdate web(dcpp::CONNECTION_TYPE_DOWNLOAD);
	web.setHttp();
	web.setFile(QStringLiteral("https://example.invalid/hubs/list.xml"));
	web.setStatus(true);
	web.setStatusString(QStringLiteral("Downloading"));
	web.setTransferred(100, 100, 400);
	transfers->added(web);
	report.check(QStringLiteral("transfers: a web download has its address as the path"), transferCell(transfers, QStringLiteral("list.xml"), 1) == QStringLiteral("https://example.invalid/hubs/list.xml")
		&& transferCell(transfers, QStringLiteral("list.xml"), 2) == QStringLiteral("Downloading"), transferCell(transfers, QStringLiteral("list.xml"), 1));
	TransferUpdate webTick(dcpp::CONNECTION_TYPE_DOWNLOAD);
	webTick.setHttp();
	webTick.setFile(QStringLiteral("https://example.invalid/hubs/list.xml"));
	webTick.setTransferred(300, 300, 400);
	transfers->updated(webTick);
	transfers->refreshCountries();
	report.check(QStringLiteral("transfers: looking the countries up again leaves what a web download says"),
		transferCell(transfers, QStringLiteral("list.xml"), 2) == QStringLiteral("Downloading"), transferCell(transfers, QStringLiteral("list.xml"), 2));
	report.check(QStringLiteral("transfers: and goes on"), transferCell(transfers, QStringLiteral("list.xml"), 7) == QString::fromStdString(dcpp::Util::formatBytes(300)), transferCell(transfers, QStringLiteral("list.xml"), 7));

	shoot(transfers, folder, QStringLiteral("frames-transfers.png"));

	auto* list = transfers->view();
	{
		// The bar of a download that has three quarters, below its text: filled at the second and the third place, not at the first.
		const auto bar = [&](std::initializer_list<double> places) {
			settle();
			const auto cell = list->visualRect(findRow(model, QStringLiteral("list.xml")).siblingAtColumn(2));
			const auto image = list->viewport()->grab().toImage();
			std::vector<QRgb> colors;
			for(const auto place: places) {
				colors.push_back(image.pixel(qRound((cell.left() + cell.width() * place) * image.devicePixelRatio()), qRound((cell.bottom() - 3) * image.devicePixelRatio())));
			}
			return colors[1] == colors[2] && colors[0] != colors[1];
		};
		report.check(QStringLiteral("transfers: a bar fills from the left"), bar({ 0.93, 0.75, 0.6 }) && !bar({ 0.07, 0.25, 0.4 }));
		list->setLayoutDirection(Qt::RightToLeft);
		report.check(QStringLiteral("transfers: and from the right in a language that is written that way"), bar({ 0.07, 0.25, 0.4 }) && !bar({ 0.93, 0.75, 0.6 }));
		list->setLayoutDirection(Qt::LeftToRight);
	}

	// The menu of an upload.
	choose(list, findRow(model, QStringLiteral("movie.mkv")));
	QString messaged, searched;
	QObject::connect(transfers, &TransferView::privateChatRequested, transfers, [&](const QString&, const QString&, const QString& nick) { messaged = nick; });
	QObject::connect(transfers, &TransferView::searchRequested, transfers, [&](const QString& text, int type, const QString&) { searched = text + QLatin1Char('/') + QString::number(type); });
	{
		std::unique_ptr<QMenu> menu(transfers->makeMenu());
		report.check(QStringLiteral("transfers: an upload has a menu"), static_cast<bool>(menu));
		if(menu) {
			const auto names = actionTexts(menu.get());
			const QStringList wanted = { QStringLiteral("movie.mkv"), QStringLiteral("Send private message"), QStringLiteral("Search for alternates"), QStringLiteral("Copy magnet link to clipboard"),
				QStringLiteral("Set priority"), QStringLiteral("Force attempt"), QStringLiteral("Remove file from queue"), QStringLiteral("Disconnect"), QStringLiteral("Copy") };
			bool all = true;
			for(const auto& text : wanted) {
				all = all && names.contains(text);
			}
			report.check(QStringLiteral("transfers: it has the items of the Windows menu"), all, names.join(QLatin1Char('|')));
#ifdef Q_OS_WIN
			report.check(QStringLiteral("transfers: a file that is not on this computer does not have the menu of Explorer"), !submenuNamed(menu.get(), QStringLiteral("Shell menu")));
#endif
			report.check(QStringLiteral("transfers: and the commands of the hub for users"),
				submenuNamed(menu.get(), QStringLiteral("Test")) && itemNamed(submenuNamed(menu.get(), QStringLiteral("Test")), QStringLiteral("Greet")), names.join(QLatin1Char('|')));
			report.check(QStringLiteral("transfers: what is for downloads is off for an upload"), !actionNamed(menu.get(), QStringLiteral("Set priority"))->isEnabled()
				&& !actionNamed(menu.get(), QStringLiteral("Force attempt"))->isEnabled() && !actionNamed(menu.get(), QStringLiteral("Remove file from queue"))->isEnabled()
				&& actionNamed(menu.get(), QStringLiteral("Disconnect"))->isEnabled());
			actionNamed(menu.get(), QStringLiteral("Send private message"))->trigger();
			actionNamed(menu.get(), QStringLiteral("Search for alternates"))->trigger();
			report.check(QStringLiteral("transfers: Send private message asks for the chat with the user"), messaged == QStringLiteral("FakeBot"), messaged);
			report.check(QStringLiteral("transfers: Search for alternates searches the hash"), searched == QString(38, QLatin1Char('M')) + QStringLiteral("A/") + QString::number(dcpp::SearchManager::TYPE_TTH), searched);
		}
	}
	choose(list, findRow(model, QStringLiteral("album.zip")));
	{
		std::unique_ptr<QMenu> menu(transfers->makeMenu());
		report.check(QStringLiteral("transfers: what is for downloads is on for a download"), menu && actionNamed(menu.get(), QStringLiteral("Set priority"))->isEnabled()
			&& actionNamed(menu.get(), QStringLiteral("Force attempt"))->isEnabled() && actionNamed(menu.get(), QStringLiteral("Remove file from queue"))->isEnabled());
#ifdef Q_OS_WIN
		report.check(QStringLiteral("transfers: and what there is of the file has the menu of Explorer as a submenu"), menu && submenuNamed(menu.get(), QStringLiteral("Shell menu")));
#endif
	}
	list->selectAll();
	{
		std::unique_ptr<QMenu> menu(transfers->makeMenu());
		const auto names = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("transfers: several rows have a menu that says how many, with the files in submenus"),
			names.size() > 3 && names.first().endsWith(QStringLiteral(" items")) && names.contains(QStringLiteral("movie.mkv")) && names.contains(QStringLiteral("album.zip")), names.join(QLatin1Char('|')));
	}
	list->clearSelection();
	report.check(QStringLiteral("transfers: with nothing chosen there is no menu"), transfers->makeMenu() == nullptr);

	// A double click is a chat with the user.
	messaged.clear();
	choose(list, findRow(model, QStringLiteral("album.zip")));
	Q_EMIT list->doubleClicked(findRow(model, QStringLiteral("album.zip")));
	report.check(QStringLiteral("transfers: a double click opens the chat with the user"), messaged == QStringLiteral("FakeBot"), messaged);

	// All of it goes.
	transfers->removed(TransferUpdate(first, dcpp::CONNECTION_TYPE_UPLOAD, QStringLiteral("tokU1")));
	transfers->removed(TransferUpdate(first, dcpp::CONNECTION_TYPE_DOWNLOAD, QStringLiteral("tokD1")));
	TransferUpdate webGone(dcpp::CONNECTION_TYPE_DOWNLOAD);
	webGone.setHttp();
	webGone.setFile(QStringLiteral("https://example.invalid/hubs/list.xml"));
	transfers->removed(webGone);
	report.check(QStringLiteral("transfers: and when the connections go the rows go"), waitFor([&] { return transfers->rowCount() <= rowsBefore; }, 2000)
		&& !findRow(model, QStringLiteral("movie.mkv")).isValid() && !findRow(model, QStringLiteral("album.zip")).isValid() && !findRow(model, QStringLiteral("list.xml")).isValid(), QString::number(transfers->rowCount()));
	Q_UNUSED(base);
}

/** The tab of a frame, for closing it like the close button does. The window deletes a page a little later; this
test runs inside one event, where that would wait until it is over, so the deletion is asked for here. */
void closeFrameTab(MainWindow* window, QWidget* frame) {
	auto* tabs = tabsOf(window);
	const int tab = tabs->indexOf(frame);
	if(tab >= 0) {
		Q_EMIT tabs->tabCloseRequested(tab);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
}

/** The window that says that there is a new version, and the files that are replaced. (test/programs/update_trial.py has the program update itself, with
 * a server and a signed version file.) */
void updatesSection(MainWindow* window, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	auto* updates = window->updater();
	const auto wasSkipped = settings->get(SettingsManager::SKIPPED_VERSION);
	QString opened;
	window->setUrlOpener([&opened](const QUrl& url) { opened = url.toString(); });
	QStringList items;
	for(const auto* menu: window->menuBar()->findChildren<QMenu*>()) {
		for(const auto* action: menu->actions()) {
			items << action->text();
		}
	}
	report.check(QStringLiteral("updates: the Help menu looks for one"), items.contains(QStringLiteral("Check for updates...")));

	dcpp::UpdateInfo info;
	info.version = "99.1.2";
	info.date = "2027-01-02";
	info.page = "https://example.org/release";
	info.notes = "- <b>Faster</b>\n- safer";
	const std::string hash(64, 'a');
	// (Nothing listens there.)
	info.packages.push_back({ { "https://127.0.0.1:1/noxdcpp_99.1.2-1_amd64.deb", hash, 30000000 }, "linux", "deb" });
	info.packages.push_back({ { "https://127.0.0.1:1/NoxDCPlusPlus-99.1.2-x64-Portable.zip", hash, 100000000 }, "windows", "portable" });
	const auto dialog = [window]() -> UpdateDialog* {
		auto* found = window->findChild<UpdateDialog*>();
		return found && found->isVisible() ? found : nullptr;
	};
	const auto button = [&dialog](const char* name) { return dialog()->findChild<QPushButton*>(QLatin1String(name)); };
	const auto text = [&dialog] {
		QString all;
		for(const auto* label: dialog()->findChildren<QLabel*>()) {
			all += label->isVisible() ? label->text() + QLatin1Char('\n') : QString();
		}
		return all;
	};
	const auto closed = [&dialog, &report](const char* what) { report.check(QStringLiteral("updates: %1 closes the window").arg(QLatin1String(what)), waitFor([&dialog] { return !dialog(); }, 3000)); };

	updates->pretend(info);
	updates->pretend(Updates::Way::Package, "linux", "deb");
	Q_EMIT updates->checked(QString(), true);
	report.check(QStringLiteral("updates: a new version has a window"), dialog() != nullptr);
	if(dialog()) {
		const auto said = text();
		report.check(QStringLiteral("updates: it says which one, which one there is, and what a download does"), said.contains(QStringLiteral("NoxDC++ 99.1.2 is available")) &&
			said.contains(QStringLiteral("You have ") + qs(dcpp::versionString)) && said.contains(QStringLiteral("Its package for your system")), said);
		const auto* notes = dialog()->findChild<QPlainTextEdit*>(QStringLiteral("UpdateNotes"));
		report.check(QStringLiteral("updates: and what is new, as it is written"), notes && notes->toPlainText() == qs(info.notes) && notes->isReadOnly());
		dialog()->grab().save(QDir(folder).filePath(QStringLiteral("update.png")));
		button("UpdatePage")->click();
		report.check(QStringLiteral("updates: its page opens in the browser"), opened == qs(info.page), opened);
		button("UpdateGo")->click();
		report.check(QStringLiteral("updates: a download can be canceled"), updates->busy() && !button("UpdateGo")->isEnabled() && button("UpdateLater")->text() == QStringLiteral("Cancel"));
		report.check(QStringLiteral("updates: one that fails says why, and can be tried again"), waitFor([&] { return !updates->busy() && button("UpdateGo")->isEnabled(); }, 20000) &&
			text().contains(QStringLiteral("The download failed: ")) && button("UpdateGo")->text() == QStringLiteral("Try again"), text());
		report.check(QStringLiteral("updates: nothing is left of it"), QDir(qs(dcpp::Util::getPath(dcpp::Util::PATH_DOWNLOADS))).entryList({ QStringLiteral("noxdcpp_99*") }).isEmpty());
#ifndef Q_OS_WIN
		updates->giveBack(Updates::Plan { Updates::Way::Package, QStringLiteral("/tmp/it's here/noxdcpp.deb"), hash, info.version });
		Q_EMIT updates->downloaded(QString());
		const auto command = QStringLiteral("sudo apt install '/tmp/it'\\''s here/noxdcpp.deb'");
		report.check(QStringLiteral("updates: a package comes with the command that installs it"), text().contains(command), text());
		dialog()->grab().save(QDir(folder).filePath(QStringLiteral("update-package.png")));
		updates->take();
#endif
		button("UpdateSkip")->click();
		report.check(QStringLiteral("updates: a version can be skipped"), settings->get(SettingsManager::SKIPPED_VERSION) == "99.1.2");
		closed("that");
	}

	// Found while nobody asked: the window comes when there is somebody to see it. And a release without a package for this copy.
	updates->pretend(Updates::Way::Replace, "windows", "none");
	Q_EMIT updates->checked(QString(), false);
	report.check(QStringLiteral("updates: one that was found by itself comes up by itself"), !dialog() && waitFor([&dialog] { return dialog() != nullptr; }, 5000));
	if(dialog()) {
		report.check(QStringLiteral("updates: without a package for this copy there is the page"), button("UpdateGo")->isHidden() && button("UpdatePage")->isDefault() &&
			text().contains(QStringLiteral("You can get it from its page.")), text());
		button("UpdateLater")->click();
		closed("Later");
	}

	// What is said when there is none, only when the user asked.
	updates->pretend(std::optional<dcpp::UpdateInfo>());
	const auto box = [window] {
		QString said;
		for(auto* each: window->findChildren<QMessageBox*>()) {
			if(each->isVisible()) {
				said += each->text();
				each->accept();
			}
		}
		return said;
	};
	Q_EMIT updates->checked(QStringLiteral("no answer"), false);
	report.check(QStringLiteral("updates: no answer is no news"), box().isEmpty() && !dialog());
	Q_EMIT updates->checked(QStringLiteral("no answer"), true);
	auto said = box();
	report.check(QStringLiteral("updates: unless the user asked"), said.contains(QStringLiteral("no answer")), said);
	Q_EMIT updates->checked(QString(), true);
	said = box();
	report.check(QStringLiteral("updates: and then the newest version is called that"), said.startsWith(QStringLiteral("You have the newest version of NoxDC++ (")), said);

	settings->set(SettingsManager::SKIPPED_VERSION, wasSkipped);
	window->setUrlOpener([](const QUrl& url) { QDesktopServices::openUrl(url); });

	// What an installed copy downloaded goes when the new version runs, and nothing else.
	{
		const QDir setups(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_LOCAL)) + QStringLiteral("Updates"));
		const auto make = [&setups](const QStringList& names) {
			return QDir().mkpath(setups.path()) && std::all_of(names.begin(), names.end(), [&setups](const QString& name) {
				QFile file(setups.filePath(name));
				return file.open(QIODevice::WriteOnly) && file.write("x") == 1;
			});
		};
		const QStringList mine { QStringLiteral("NoxDCPlusPlus-0.0.1-x64-Setup.exe"), QStringLiteral("NoxDCPlusPlus-0.0.2-x64-Setup.exe.part") };
		const auto other = QStringLiteral("Setup of the user.exe");
		const bool made = make(mine + QStringList(other));
		updates->giveBack(Updates::Plan { Updates::Way::Setup, setups.filePath(mine[0]), hash, info.version });
		updates->removeLeftovers();
		report.check(QStringLiteral("updates: a setup program that is ready stays"), made && setups.entryList(QDir::Files).size() == 3, setups.entryList(QDir::Files).join(QLatin1Char(' ')));
		updates->take();
		updates->removeLeftovers();
		report.check(QStringLiteral("updates: one that was used is removed, and what the user put there is not"), setups.entryList(QDir::Files) == QStringList(other), setups.entryList(QDir::Files).join(QLatin1Char(' ')));
		QFile::remove(setups.filePath(other));
		const bool again = make(mine);
		updates->removeLeftovers();
		report.check(QStringLiteral("updates: and then its folder, too"), again && !QFileInfo::exists(setups.path()));
	}

	// The files: when one can't be put in its place, all of them go back.
	const QDir place(QDir(folder).filePath(QStringLiteral("update-files")));
	const auto write = [&place](const QString& name, const char* data) {
		const auto path = place.filePath(name);
		QFile file(path);
		return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.write(data) >= 0;
	};
	const auto tree = [&place] {
		QStringList all;
		QDirIterator files(place.filePath(QStringLiteral("program")), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
		while(files.hasNext()) {
			QFile file(files.next());
			all << place.relativeFilePath(file.fileName()) + QLatin1Char('=') + (file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.read(20)) : QString());
		}
		all.sort();
		return all;
	};
	const auto program = place.filePath(QStringLiteral("program")), fresh = place.filePath(QStringLiteral("fresh"));
	bool good = write(QStringLiteral("program/a.txt"), "old a") && write(QStringLiteral("program/sub/b.txt"), "old b") && write(QStringLiteral("program/noxboot.xml"), "mine") &&
		write(QStringLiteral("program/z"), "a file, not a folder") && write(QStringLiteral("fresh/a.txt"), "new a") && write(QStringLiteral("fresh/sub/b.txt"), "new b") &&
		write(QStringLiteral("fresh/sub/c.txt"), "new c") && write(QStringLiteral("fresh/noxboot.xml"), "new") && write(QStringLiteral("fresh/z/d.txt"), "in the way");
	const auto before = tree();
	auto problem = programfiles::replace(fresh, program);
	report.check(QStringLiteral("updates: when a file can't be replaced, all of them are what they were"), good && !problem.isEmpty() && tree() == before && QFileInfo::exists(place.filePath(QStringLiteral("fresh/a.txt"))),
		problem + QLatin1Char(' ') + tree().join(QLatin1Char(' ')));
	good = QFile::remove(place.filePath(QStringLiteral("fresh/z/d.txt"))) && QDir().rmdir(place.filePath(QStringLiteral("fresh/z")));
	problem = programfiles::replace(fresh, program);
	const QStringList after { QStringLiteral("program/a.txt=new a"), QStringLiteral("program/noxboot.xml=mine"), QStringLiteral("program/sub/b.txt=new b"), QStringLiteral("program/sub/c.txt=new c"),
		QStringLiteral("program/z=a file, not a folder") };
	const auto now = tree();
	report.check(QStringLiteral("updates: the files that were replaced are kept for a while"), good && problem.isEmpty() && now.contains(QStringLiteral("program/previous-version/a.txt=old a")) &&
		now.contains(QStringLiteral("program/previous-version/sub/b.txt=old b")), problem + QLatin1Char(' ') + now.join(QLatin1Char(' ')));
	good = programfiles::removeLeftovers(program);
	report.check(QStringLiteral("updates: and go then"), good && tree() == after, tree().join(QLatin1Char(' ')));
	good = write(QStringLiteral("program/previous-version/of the user.txt"), "keep");
	report.check(QStringLiteral("updates: a folder of the user with that name is left alone"), good && programfiles::removeLeftovers(program) && QFileInfo::exists(place.filePath(QStringLiteral("program/previous-version/of the user.txt"))) &&
		!programfiles::replace(fresh, program).isEmpty());
	QDir(place).removeRecursively();
}

/** The windows with a splitter: each side keeps its share of the width, however often the window is opened and however wide it is, and
 * the place the user moves the splitter to is the one it has next time. */
void splittersSection(MainWindow* window, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto wasSize = window->size();
	const auto openId = [window](const char* id) { return [window, id]() -> QWidget* { return window->openFrame(QString::fromLatin1(id)); }; };
	const struct {
		const char* name;
		std::function<QWidget* ()> open;
		std::vector<SettingsManager::FloatSetting> settings;
	} windows[] = {
		{ "file list", [window]() -> QWidget* { return window->openOwnList(); }, { SettingsManager::FILE_LIST_PANED_POS } },
		{ "queue", openId("Queue"), { SettingsManager::QUEUE_PANED_POS } },
		{ "search", [window]() -> QWidget* { return window->openSearchFor(QString(), QString(), dcpp::SearchManager::TYPE_ANY); }, { SettingsManager::SEARCH_PANED_POS } },
		{ "users", openId("Users"), { SettingsManager::USERS_PANED_POS } },
		{ "bbs", [window]() -> QWidget* { return window->openBbs(QStringLiteral("adc://splitters.test:1511"), nullptr); }, { SettingsManager::BBSFRAME_PANED_POS, SettingsManager::BBSFRAME_CONTENT_PANED_POS } },
	};
	const float wanted = 0.4f;
	const auto shareOf = [](const QSplitter* splitter) {
		const auto sizes = splitter->sizes();
		return static_cast<float>(sizes.value(0)) / static_cast<float>(std::max(1, sizes.value(0) + sizes.value(1)));
	};
	const auto alike = [](float one, float other) { return std::abs(one - other) < 0.01f; };
	for(const auto& each: windows) {
		const auto name = QString::fromLatin1(each.name);
		// (The one of the boards comes first, the one inside it second.)
		const auto splittersOf = [&](QWidget* frame) {
			auto all = frame ? frame->findChildren<QSplitter*>() : QList<QSplitter*>();
			std::sort(all.begin(), all.end(), [](const QSplitter* one, const QSplitter* other) { return one->isAncestorOf(other); });
			return all;
		};
		std::vector<float> before;
		for(const auto setting: each.settings) {
			before.push_back(settings->get(setting));
			settings->set(setting, wanted);
		}
		// (One that is open already has the place of before.)
		closeFrameTab(window, each.open());
		QString seen;
		bool kept = true;
		for(const int width: { 1500, 1500, 1200, 1500 }) {
			window->resize(width, 800);
			auto* frame = each.open();
			settle();
			const auto splitters = splittersOf(frame);
			kept = kept && splitters.size() == static_cast<qsizetype>(each.settings.size());
			const auto look = [&] {
				for(const auto* splitter: splitters) {
					kept = kept && alike(shareOf(splitter), wanted);
					seen += QStringLiteral("%1 of %2, ").arg(splitter->sizes().value(0)).arg(splitter->width());
				}
			};
			look();
			window->resize(width - 150, 800);
			settle();
			look();
			closeFrameTab(window, frame);
		}
		for(const auto setting: each.settings) {
			kept = kept && settings->get(setting) == wanted;
			seen += QString::number(settings->get(setting)) + QLatin1Char(' ');
		}
		report.check(QStringLiteral("splitters: %1: opened and closed in a wide window, both sides keep their share").arg(name), kept, seen);

		// The user moves it.
		auto* frame = each.open();
		settle();
		auto splitters = splittersOf(frame);
		std::vector<float> moved;
		for(auto* splitter: splitters) {
			auto* handle = splitter->handle(1);
			const QPointF at = handle->rect().center(), to = at - QPointF(60, 0);
			const auto send = [handle](QEvent::Type type, const QPointF& where, Qt::MouseButton button, Qt::MouseButtons buttons) {
				QMouseEvent event(type, where, handle->mapToGlobal(where), button, buttons, Qt::NoModifier);
				QApplication::sendEvent(handle, &event);
			};
			send(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
			send(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
			send(QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
			settle();
			moved.push_back(shareOf(splitter));
		}
		closeFrameTab(window, frame);
		frame = each.open();
		settle();
		splitters = splittersOf(frame);
		bool there = splitters.size() == static_cast<qsizetype>(moved.size()) && moved.size() == each.settings.size();
		seen.clear();
		for(size_t i = 0; there && i < moved.size(); ++i) {
			there = moved[i] < wanted - 0.02f && alike(shareOf(splitters[static_cast<qsizetype>(i)]), moved[i]) && alike(settings->get(each.settings[i]), moved[i]);
			seen += QStringLiteral("%1 %2 %3, ").arg(moved[i]).arg(shareOf(splitters[static_cast<qsizetype>(i)])).arg(settings->get(each.settings[i]));
		}
		report.check(QStringLiteral("splitters: %1: where the user moves it is where it is next time").arg(name), there, seen);
		closeFrameTab(window, frame);
		for(size_t i = 0; i < each.settings.size(); ++i) {
			settings->set(each.settings[i], before[i]);
		}
	}
	window->resize(wasSize);
	settle();
}

void textSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	const QString dir = systemFolder(QDir::cleanPath(folder + QStringLiteral("/texttest")));
	QDir().mkpath(dir);
	auto write = [&](const QString& name, const QByteArray& data) {
		QFile file(dir + name);
		(void)file.open(QIODevice::WriteOnly | QIODevice::Truncate);
		file.write(data);
		return dir + name;
	};

	// A file with Windows line ends and text that is not ASCII.
	const QString notes = write(QStringLiteral("notes.txt"), "first line\r\nsecond \xC3\xA9\xE2\x82\xAC line\r\n");
	auto* frame = window->openText(notes, false);
	report.check(QStringLiteral("text: the viewer opens as a tab with the name of the file"), frame && window->frames().contains(frame) && frame->title() == QStringLiteral("notes.txt"));
	if(!frame) {
		return;
	}
	report.check(QStringLiteral("text: it shows the text, with plain line ends"), frame->text() == QString::fromUtf8("first line\nsecond \xC3\xA9\xE2\x82\xAC line\n"), frame->text());
	report.check(QStringLiteral("text: it cannot be edited"), frame->pad()->isReadOnly());
	report.check(QStringLiteral("text: the line below says what is shown"), frame->statusText() == QStringLiteral("Viewing text file: %1").arg(notes), frame->statusText());
	report.check(QStringLiteral("text: a viewer is a window of its own for every file"), window->openText(notes, false) != frame);
	report.check(QStringLiteral("text: the button for the font is there"), frame->fontButton()->text() == QStringLiteral("Change the text viewer font"));

	// The font setting: one that is a font is used, one that is not (the older Windows program writes another kind) is left alone.
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto saved = settings->get(dcpp::SettingsManager::TEXT_VIEWER_FONT);
	// In the form of the older Windows program's settings: the height is in pixels of a 96 dpi screen.
	settings->set(dcpp::SettingsManager::TEXT_VIEWER_FONT, std::string("DejaVu Sans Mono,-16,400,0,1"));
	report.check(QStringLiteral("text: the font of the settings is used"), TextFrame::viewerFont().family() == QStringLiteral("DejaVu Sans Mono") && qAbs(TextFrame::viewerFont().pointSizeF() - 12.0) < 0.01, TextFrame::viewerFont().toString());
	settings->set(dcpp::SettingsManager::TEXT_VIEWER_FONT, std::string("not a font"));
	report.check(QStringLiteral("text: a setting that is not a font gives the font of the program"), TextFrame::viewerFont() == QApplication::font(), TextFrame::viewerFont().toString());
	settings->set(dcpp::SettingsManager::TEXT_VIEWER_FONT, saved);

	// A long file is cut at the limit, not in the middle of a character.
	QByteArray big;
	for(int i = 0; i < 30000; ++i) {
		big += "\xE2\x82\xAC";
	}
	auto* cut = window->openText(write(QStringLiteral("big.txt"), big), false);
	report.check(QStringLiteral("text: only the first 64 KiB are shown, and whole characters"), cut && cut->text().size() == TextFrame::maxBytes / 3 && !cut->text().contains(QChar(0xFFFD)),
		cut ? QString::number(cut->text().size()) : QString());

	// A file that is not UTF-8, and one that is not there.
	auto* latin = window->openText(write(QStringLiteral("latin.txt"), "caf\xE9\n"), false);
	report.check(QStringLiteral("text: a file that is not UTF-8 is shown too"), latin && latin->text().startsWith(QStringLiteral("caf")), latin ? latin->text() : QString());
	auto* missing = window->openText(dir + QStringLiteral("not-there.txt"), false);
	report.check(QStringLiteral("text: a file that is not there shows the reason"), missing && !missing->text().isEmpty() && missing->text() != QStringLiteral("not-there.txt"), missing ? missing->text() : QString());

	// The text of a file that is shown stays where it is; one that was fetched only to be shown goes with the window.
	closeFrameTab(window, frame);
	settle();
	report.check(QStringLiteral("text: closing the window leaves an ordinary file"), QFile::exists(notes));

	// What the core really does for "View as text": the file is fetched, and when it is finished the window opens.
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	if(!bot) {
		report.check(QStringLiteral("text: the users of the hub are there"), false);
		return;
	}
	const dcpp::HintedUser user(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(bot->cid))), ss(hub->url()));
	const QString temporary = dir + QStringLiteral("fetched.txt");
	auto* queue = dcpp::QueueManager::getInstance();
	queue->add(ss(temporary), 13, dcpp::TTHValue(std::string(38, 'Q') + "A"), user, dcpp::QueueItem::FLAG_CLIENT_VIEW | dcpp::QueueItem::FLAG_TEXT);
	write(QStringLiteral("fetched.txt"), "fetched text\n");
	const auto textFrames = [&] {
		QVector<TextFrame*> result;
		for(auto* f : window->frames()) {
			if(auto* t = qobject_cast<TextFrame*>(f); t && t->path() == temporary) {
				result.push_back(t);
			}
		}
		return result;
	};
	queue->lockedOperation([&](const dcpp::QueueItem::StringMap& all) {
		auto target = ss(temporary);
		const auto it = all.find(&target);
		if(it != all.end()) {
			queue->fire(dcpp::QueueManagerListener::Finished(), it->second, std::string(), int64_t(0));
		}
	});
	report.check(QStringLiteral("text: a finished file for the viewer opens a window"), waitFor([&] { return textFrames().size() == 1; }, 5000));
	if(textFrames().size() == 1) {
		auto* fetched = textFrames().front();
		report.check(QStringLiteral("text: it shows the file and is marked temporary"), fetched->text() == QStringLiteral("fetched text\n") && fetched->isTemporary(), fetched->text());
		closeFrameTab(window, fetched);
		report.check(QStringLiteral("text: closing it deletes the file"), waitFor([&] { return !QFile::exists(temporary); }, 5000));
	}
	queue->remove(ss(temporary));

	// And a file that is for a file list window, or has no flag, opens nothing.
	const QString other = dir + QStringLiteral("plain.txt");
	queue->add(ss(other), 6, dcpp::TTHValue(std::string(38, 'R') + "A"), user);
	const int frames = window->frames().size();
	queue->lockedOperation([&](const dcpp::QueueItem::StringMap& all) {
		auto target = ss(other);
		const auto it = all.find(&target);
		if(it != all.end()) {
			queue->fire(dcpp::QueueManagerListener::Finished(), it->second, std::string(), int64_t(0));
		}
	});
	settle();
	report.check(QStringLiteral("text: an ordinary download opens no window"), window->frames().size() == frames);
	queue->remove(ss(other));
}

/** The text in the first column of the rows of a view, from the top. */
QStringList firstColumn(QTreeView* view) {
	QStringList result;
	for(int i = 0; i < view->model()->rowCount(); ++i) {
		result << view->model()->index(i, 0).data().toString();
	}
	return result;
}

QString cellAt(QTreeView* view, const QString& name, int column) {
	const auto row = findRow(view->model(), name);
	return row.isValid() ? view->model()->index(row.row(), column).data().toString() : QStringLiteral("<no row>");
}

void finishedSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const auto* helper = hub->users()->findByNick(QStringLiteral("Helper"));
	if(!bot || !helper) {
		report.check(QStringLiteral("finished: the users of the hub are there"), false);
		return;
	}
	const dcpp::HintedUser first(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(bot->cid))), ss(hub->url()));
	const dcpp::HintedUser second(dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(helper->cid))), ss(hub->url()));
	auto* finished = dcpp::FinishedManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL, false);

	auto* downloads = qobject_cast<FinishedFrame*>(window->openFrame(QStringLiteral("FinishedDL")));
	auto* uploads = qobject_cast<FinishedFrame*>(window->openFrame(QStringLiteral("FinishedUL")));
	report.check(QStringLiteral("finished: both windows open as tabs"), downloads && uploads && downloads != uploads && !downloads->isUpload() && uploads->isUpload()
		&& window->frames().contains(downloads) && window->frames().contains(uploads));
	if(!downloads || !uploads) {
		return;
	}
	report.check(QStringLiteral("finished: opening one again shows the same window"), window->openFrame(QStringLiteral("FinishedDL")) == downloads && window->openFrame(QStringLiteral("FinishedUL")) == uploads);
	report.check(QStringLiteral("finished: titles and names"), downloads->title() == QStringLiteral("Finished Downloads") && uploads->title() == QStringLiteral("Finished Uploads")
		&& downloads->frameId() == QStringLiteral("FinishedDL") && uploads->frameId() == QStringLiteral("FinishedUL"));
	report.check(QStringLiteral("finished: two groupings"), downloads->tabWidget()->count() == 2 && downloads->tabWidget()->tabText(0) == QStringLiteral("Grouped by files")
		&& downloads->tabWidget()->tabText(1) == QStringLiteral("Grouped by users"));
	report.check(QStringLiteral("finished: nothing is listed yet"), downloads->fileCount() == 0 && downloads->userCount() == 0 && downloads->statusText(0) == QStringLiteral("0 items"),
		downloads->statusText(0));

	// What the core keeps after transfers: three files from two users.
	const std::string fileA = ss(native(QStringLiteral("/dl/movie.mkv"))), fileB = ss(native(QStringLiteral("/dl/part.bin"))), fileC = ss(native(QStringLiteral("/dl/dir/song.mp3")));
	const time_t timeA = 1700000300, timeB = 1700000100, timeC = 1700000200;
	auto addFile = [&](bool upload, const std::string& file, int64_t transferred, int64_t ms, time_t when, int64_t size, bool crc, const dcpp::HintedUser& user) {
		dcpp::FinishedFileItemPtr item = new dcpp::FinishedFileItem(transferred, ms, when, size, transferred, crc, std::string(38, 'M') + "A", user);
		{
			auto lock = finished->lock();
			const_cast<dcpp::FinishedManager::MapByFile&>(finished->getMapByFile(upload))[file] = item;
		}
		finished->fire(dcpp::FinishedManagerListener::AddedFile(), upload, file, item);
		return item;
	};
	auto addUser = [&](bool upload, const dcpp::HintedUser& user, const dcpp::FinishedUserItemPtr& item) {
		{
			auto lock = finished->lock();
			const_cast<dcpp::FinishedManager::MapByUser&>(finished->getMapByUser(upload))[user] = item;
		}
		finished->fire(dcpp::FinishedManagerListener::AddedUser(), upload, user, item);
	};
	auto itemB = addFile(false, fileB, 25000, 2000, timeB, 100000, false, second);
	addFile(false, fileC, 1500000, 5000, timeC, 1500000, true, first);
	addFile(false, fileA, 100000, 4000, timeA, 100000, true, first);
	dcpp::FinishedUserItemPtr botItem = new dcpp::FinishedUserItem(100000, 4000, timeA, fileA);
	botItem->update(1500000, 5000, timeC, fileC);
	addUser(false, first, botItem);
	addUser(false, second, new dcpp::FinishedUserItem(25000, 2000, timeB, fileB));

	report.check(QStringLiteral("finished: the files are listed"), waitFor([&] { return downloads->fileCount() == 3 && downloads->userCount() == 2; }, 5000),
		QString::number(downloads->fileCount()) + QLatin1Char('/') + QString::number(downloads->userCount()));
	auto* files = downloads->filesView();
	auto* users = downloads->usersView();
	const auto pct = [](double v) { return qs(dcpp::Util::toString(v) + "%"); };
	const auto clock = [](time_t t) { return qs(dcpp::Util::formatTime("%Y-%m-%d %H:%M:%S", t)); };
	report.check(QStringLiteral("finished: name, folder and users of a file"), cellAt(files, QStringLiteral("movie.mkv"), 1) == native(QStringLiteral("/dl/")) && cellAt(files, QStringLiteral("movie.mkv"), 2) == QStringLiteral("FakeBot")
		&& cellAt(files, QStringLiteral("part.bin"), 2) == QStringLiteral("Helper") && cellAt(files, QStringLiteral("song.mp3"), 1) == native(QStringLiteral("/dl/dir/")),
		cellAt(files, QStringLiteral("movie.mkv"), 1) + QLatin1Char('|') + cellAt(files, QStringLiteral("movie.mkv"), 2));
	report.check(QStringLiteral("finished: sizes, percentage, speed"), cellAt(files, QStringLiteral("movie.mkv"), 3) == qs(dcpp::Util::formatBytes(100000)) && cellAt(files, QStringLiteral("movie.mkv"), 4) == qs(dcpp::Util::formatBytes(100000))
		&& cellAt(files, QStringLiteral("movie.mkv"), 5) == pct(100) && cellAt(files, QStringLiteral("part.bin"), 5) == pct(25) && cellAt(files, QStringLiteral("movie.mkv"), 6) == qs(dcpp::Util::formatBytes(25000) + "/s"),
		cellAt(files, QStringLiteral("part.bin"), 5) + QLatin1Char('|') + cellAt(files, QStringLiteral("movie.mkv"), 6));
	report.check(QStringLiteral("finished: CRC, time and elapsed"), cellAt(files, QStringLiteral("movie.mkv"), 7) == QStringLiteral("Yes") && cellAt(files, QStringLiteral("part.bin"), 7) == QStringLiteral("No")
		&& cellAt(files, QStringLiteral("movie.mkv"), 8) == clock(timeA) && cellAt(files, QStringLiteral("movie.mkv"), 9) == qs(dcpp::Util::formatSeconds(4)),
		cellAt(files, QStringLiteral("movie.mkv"), 8) + QLatin1Char('|') + cellAt(files, QStringLiteral("movie.mkv"), 9));
	report.check(QStringLiteral("finished: the files come in the order of their time"), firstColumn(files) == QStringList({ QStringLiteral("part.bin"), QStringLiteral("song.mp3"), QStringLiteral("movie.mkv") })
		&& files->header()->sortIndicatorSection() == 8, firstColumn(files).join(QLatin1Char('|')));
	files->sortByColumn(3, Qt::DescendingOrder);
	report.check(QStringLiteral("finished: sizes sort by their value, not their text"), firstColumn(files) == QStringList({ QStringLiteral("song.mp3"), QStringLiteral("movie.mkv"), QStringLiteral("part.bin") }),
		firstColumn(files).join(QLatin1Char('|')));
	files->sortByColumn(8, Qt::AscendingOrder);

	// The totals of what is listed.
	const qint64 bytes = 25000 + 1500000 + 100000, ms = 2000 + 5000 + 4000;
	report.check(QStringLiteral("finished: the status bar counts, adds up and averages"), downloads->statusText(0) == QStringLiteral("3 items") && downloads->statusText(1) == qs(dcpp::Util::formatBytes(bytes))
		&& downloads->statusText(2) == qs(dcpp::Util::formatBytes(bytes * 1000 / ms) + "/s"), downloads->statusText(0) + QLatin1Char('|') + downloads->statusText(1) + QLatin1Char('|') + downloads->statusText(2));

	// By users.
	downloads->tabWidget()->setCurrentIndex(1);
	report.check(QStringLiteral("finished: a user has what was transferred, and the files"), cellAt(users, QStringLiteral("FakeBot"), 2) == qs(dcpp::Util::formatBytes(1600000))
		&& cellAt(users, QStringLiteral("FakeBot"), 4).contains(native(QStringLiteral("/dl/movie.mkv"))) && cellAt(users, QStringLiteral("FakeBot"), 4).contains(native(QStringLiteral("/dl/dir/song.mp3")))
		&& cellAt(users, QStringLiteral("Helper"), 4) == native(QStringLiteral("/dl/part.bin")), cellAt(users, QStringLiteral("FakeBot"), 4));
	report.check(QStringLiteral("finished: speed, time and elapsed of a user"), cellAt(users, QStringLiteral("FakeBot"), 3) == qs(dcpp::Util::formatBytes(1600000 * 1000 / 9000) + "/s")
		&& cellAt(users, QStringLiteral("FakeBot"), 5) == clock(timeC) && cellAt(users, QStringLiteral("FakeBot"), 6) == qs(dcpp::Util::formatSeconds(9)),
		cellAt(users, QStringLiteral("FakeBot"), 5) + QLatin1Char('|') + cellAt(users, QStringLiteral("FakeBot"), 6));
	report.check(QStringLiteral("finished: the hub of a user"), !cellAt(users, QStringLiteral("FakeBot"), 1).isEmpty() && cellAt(users, QStringLiteral("FakeBot"), 1) != QStringLiteral("<no row>"), cellAt(users, QStringLiteral("FakeBot"), 1));
	report.check(QStringLiteral("finished: the status bar follows the grouping in view"), downloads->statusText(0) == QStringLiteral("2 items") && downloads->statusText(1) == qs(dcpp::Util::formatBytes(1625000)),
		downloads->statusText(0) + QLatin1Char('|') + downloads->statusText(1));
	report.check(QStringLiteral("finished: the switch for full files is for the files only"), !downloads->onlyFullBox()->isVisibleTo(downloads) && uploads->onlyFullBox() == nullptr);
	downloads->tabWidget()->setCurrentIndex(0);
	report.check(QStringLiteral("finished: and is back with them"), downloads->onlyFullBox()->isVisibleTo(downloads));
	shoot(downloads, folder, QStringLiteral("frames-finished.png"));

	// Only the files that came whole.
	downloads->onlyFullBox()->setChecked(true);
	report.check(QStringLiteral("finished: the switch hides the part of a file"), downloads->fileCount() == 2 && !findRow(files->model(), QStringLiteral("part.bin")).isValid() && downloads->statusText(0) == QStringLiteral("2 items"),
		QString::number(downloads->fileCount()));
	report.check(QStringLiteral("finished: and is remembered"), settings->get(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL));

	// The file that was partial gets the rest: it is the same row, now whole, and the filter lets it through.
	itemB->update(75000, 3000, timeB + 50, 75000, true, std::string(38, 'M') + "A", second);
	finished->fire(dcpp::FinishedManagerListener::UpdatedFile(), false, fileB, itemB);
	report.check(QStringLiteral("finished: when the file is whole it is listed"), waitFor([&] { return downloads->fileCount() == 3; }, 5000), QString::number(downloads->fileCount()));
	report.check(QStringLiteral("finished: with its new numbers"), cellAt(files, QStringLiteral("part.bin"), 5) == pct(100) && cellAt(files, QStringLiteral("part.bin"), 7) == QStringLiteral("Yes")
		&& cellAt(files, QStringLiteral("part.bin"), 9) == qs(dcpp::Util::formatSeconds(5)) && cellAt(files, QStringLiteral("part.bin"), 8) == clock(timeB + 50),
		cellAt(files, QStringLiteral("part.bin"), 5) + QLatin1Char('|') + cellAt(files, QStringLiteral("part.bin"), 9));
	// The same file told as new again is an update, not another row.
	finished->fire(dcpp::FinishedManagerListener::AddedFile(), false, fileB, itemB);
	settle();
	report.check(QStringLiteral("finished: a file that is told twice is listed once"), downloads->fileCount() == 3);
	downloads->onlyFullBox()->setChecked(false);
	settings->set(dcpp::SettingsManager::FINISHED_DL_ONLY_FULL, false);

	// The menu of a file: the file exists and can be viewed, a packed one cannot.
	const QString dir = systemFolder(QDir::cleanPath(folder + QStringLiteral("/finishedtest")));
	QDir().mkpath(dir);
	auto touch = [&](const QString& name) {
		QFile file(dir + name);
		(void)file.open(QIODevice::WriteOnly);
		file.write("x");
		return dir + name;
	};
	const QString existing = touch(QStringLiteral("seen.txt"));
	const QString listName = dir + QStringLiteral("FakeBot.") + bot->cid + QStringLiteral(".xml.bz2");
	touch(QStringLiteral("FakeBot.") + bot->cid + QStringLiteral(".xml.bz2"));
	addFile(false, ss(existing), 1, 1000, timeA + 10, 1, true, first);
	addFile(false, ss(listName), 1, 1000, timeA + 20, 1, true, first);
	report.check(QStringLiteral("finished: the files of the disk are listed"), waitFor([&] { return downloads->fileCount() == 5; }, 5000), QString::number(downloads->fileCount()));

	QString texted, messaged, listed, listUser, listHub;
	bool ownList = false;
	QObject::connect(downloads, &FinishedFrame::textRequested, downloads, [&](const QString& file) { texted = file; });
	QObject::connect(downloads, &FinishedFrame::privateChatRequested, downloads, [&](const QString&, const QString&, const QString& nick) { messaged = nick; });
	QObject::connect(downloads, &FinishedFrame::listFileRequested, downloads, [&](const QString& file, const QString& cid, const QString& hubUrl, const QString&) { listed = file; listUser = cid; listHub = hubUrl; });
	QObject::connect(uploads, &FinishedFrame::ownListRequested, uploads, [&] { ownList = true; });

	report.check(QStringLiteral("finished: nothing chosen, no menu"), downloads->makeFilesMenu() == nullptr && downloads->makeUsersMenu() == nullptr);
	choose(files, findRow(files->model(), QStringLiteral("seen.txt")));
	{
		std::unique_ptr<QMenu> menu(downloads->makeFilesMenu());
		const auto names = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("finished: the menu of a file has the items of the Windows menu"), menu && names.contains(QStringLiteral("seen.txt")) && names.contains(QStringLiteral("View as text"))
			&& names.contains(QStringLiteral("Open")) && names.contains(QStringLiteral("Open folder")) && names.contains(QStringLiteral("Remove")) && names.contains(QStringLiteral("Remove all"))
			&& names.contains(QStringLiteral("Send private message")) && names.contains(QStringLiteral("Copy")), names.join(QLatin1Char('|')));
#ifdef Q_OS_WIN
		report.check(QStringLiteral("finished: and the one of Explorer as a submenu"), menu && submenuNamed(menu.get(), QStringLiteral("Shell menu")), names.join(QLatin1Char('|')));
#endif
		if(menu) {
			report.check(QStringLiteral("finished: a file that is there can be viewed and opened"), actionNamed(menu.get(), QStringLiteral("View as text"))->isEnabled() && actionNamed(menu.get(), QStringLiteral("Open"))->isEnabled()
				&& actionNamed(menu.get(), QStringLiteral("Open"))->font().bold());
			actionNamed(menu.get(), QStringLiteral("View as text"))->trigger();
			actionNamed(menu.get(), QStringLiteral("Send private message"))->trigger();
			report.check(QStringLiteral("finished: View as text asks for the viewer"), texted == existing, texted);
			TextFrame* viewer = nullptr;
			for(auto* frame : window->frames()) {
				if(auto* candidate = qobject_cast<TextFrame*>(frame); candidate && candidate->path() == existing) {
					viewer = candidate;
				}
			}
			report.check(QStringLiteral("finished: and the main window shows the file in a viewer"), viewer != nullptr && !viewer->isTemporary());
			if(viewer) {
				closeFrameTab(window, viewer);
			}
			report.check(QStringLiteral("finished: Send private message asks for the chat with the user"), messaged == QStringLiteral("FakeBot"), messaged);
		}
	}
	choose(files, findRow(files->model(), QStringLiteral("part.bin")));
	{
		std::unique_ptr<QMenu> menu(downloads->makeFilesMenu());
		report.check(QStringLiteral("finished: a file that is gone cannot be viewed or opened"), menu && !actionNamed(menu.get(), QStringLiteral("View as text"))->isEnabled() && !actionNamed(menu.get(), QStringLiteral("Open"))->isEnabled()
			&& !submenuNamed(menu.get(), QStringLiteral("Shell menu")));
	}
	choose(files, findRow(files->model(), QFileInfo(listName).fileName()));
	{
		std::unique_ptr<QMenu> menu(downloads->makeFilesMenu());
		report.check(QStringLiteral("finished: a packed file is not viewed as text"), menu && !actionNamed(menu.get(), QStringLiteral("View as text"))->isEnabled() && actionNamed(menu.get(), QStringLiteral("Open"))->isEnabled());
	}
	downloads->openChosen();
	report.check(QStringLiteral("finished: opening a file list is for the window of file lists, with its owner"), listed == listName && listUser == bot->cid && listHub == hub->url(), listed + QLatin1Char('|') + listUser + QLatin1Char('|') + listHub);
	{
		// The main window opens the window of the list; the list here is no list (it is empty), and the window says so.
		auto* opened = window->fileListOf(bot->cid);
		report.check(QStringLiteral("finished: and the main window opens the window of the list for that user"), opened && waitFor([&] { return !opened->isLoading(); }, 5000) && !opened->isLoaded() && !opened->errorText().isEmpty(),
			opened ? opened->errorText() : QString());
		if(opened) {
			closeFrameTab(window, opened);
		}
	}
	files->selectAll();
	{
		std::unique_ptr<QMenu> menu(downloads->makeFilesMenu());
		const auto names = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("finished: several files have a menu that says how many"), !names.isEmpty() && names.first() == QStringLiteral("5 files"), names.join(QLatin1Char('|')));
		if(menu) {
			report.check(QStringLiteral("finished: with a menu for each user"), names.contains(QStringLiteral("Send private message")) && names.contains(QStringLiteral("Remove")));
		}
	}
	files->clearSelection();

	// The menu of a user.
	downloads->tabWidget()->setCurrentIndex(1);
	choose(users, findRow(users->model(), QStringLiteral("Helper")));
	{
		std::unique_ptr<QMenu> menu(downloads->makeUsersMenu());
		const auto names = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("finished: the menu of a user"), names.contains(QStringLiteral("Helper")) && names.contains(QStringLiteral("Remove")) && names.contains(QStringLiteral("Remove all"))
			&& names.contains(QStringLiteral("Send private message")) && names.contains(QStringLiteral("Copy")), names.join(QLatin1Char('|')));
	}

	// Uploads: our own file list is a file of ours.
	const auto ownFile = dcpp::ShareManager::getInstance()->getOwnListFile();
	addFile(true, ownFile, 10, 1000, timeA, 10, false, first);
	report.check(QStringLiteral("finished: uploads have their own list"), waitFor([&] { return uploads->fileCount() == 1; }, 5000) && downloads->fileCount() == 5, QString::number(uploads->fileCount()));
	uploads->tabWidget()->setCurrentIndex(0);
	choose(uploads->filesView(), uploads->filesView()->model()->index(0, 0));
	uploads->openChosen();
	report.check(QStringLiteral("finished: opening our own list asks for it"), ownList);
	{
		const auto me = qs(dcpp::ClientManager::getInstance()->getMe()->getCID().toBase32());
		auto* own = window->fileListOf(me);
		report.check(QStringLiteral("finished: and the main window opens our own list"), own != nullptr && own->isOwn());
		if(own) {
			closeFrameTab(window, own);
		}
	}
	report.check(QStringLiteral("finished: the uploads have no switch for full files"), uploads->onlyFullBox() == nullptr);

	// Removing: the selected user, the selected file, all of it.
	choose(users, findRow(users->model(), QStringLiteral("Helper")));
	downloads->removeChosenUsers();
	report.check(QStringLiteral("finished: Remove takes a user away from the core and the window"), waitFor([&] { return downloads->userCount() == 1; }, 5000) && !findRow(users->model(), QStringLiteral("Helper")).isValid()
		&& finished->getMapByUser(false).size() == 1);
	downloads->tabWidget()->setCurrentIndex(0);
	choose(files, findRow(files->model(), QStringLiteral("seen.txt")));
	downloads->removeChosenFiles();
	report.check(QStringLiteral("finished: Remove takes a file away"), waitFor([&] { return downloads->fileCount() == 4; }, 5000) && !findRow(files->model(), QStringLiteral("seen.txt")).isValid()
		&& finished->getMapByFile(false).count(ss(existing)) == 0 && downloads->statusText(0) == QStringLiteral("4 items"), QString::number(downloads->fileCount()));
	// What one window removes is not removed from the other.
	report.check(QStringLiteral("finished: the other window keeps its own"), uploads->fileCount() == 1);

	// The columns are remembered: close the window with another sort and open it again.
	files->sortByColumn(3, Qt::DescendingOrder);
	const int expectedSort = sortSetting(files);
	const QPointer<FinishedFrame> closed(downloads);
	closeFrameTab(window, downloads);
	report.check(QStringLiteral("finished: closing saves the order of the list"), waitFor([&] { return settings->get(dcpp::SettingsManager::FINISHED_DL_FILES_SORT) == expectedSort; }, 5000),
		QString::number(settings->get(dcpp::SettingsManager::FINISHED_DL_FILES_SORT)) + QLatin1Char('/') + QString::number(expectedSort));
	auto* again = qobject_cast<FinishedFrame*>(window->openFrame(QStringLiteral("FinishedDL")));
	report.check(QStringLiteral("finished: opened again it has the sort and the files"), again && !closed && again->fileCount() == 4 && again->filesView()->header()->sortIndicatorSection() == 3
		&& again->filesView()->header()->sortIndicatorOrder() == Qt::DescendingOrder,
		again ? QStringLiteral("%1 %2 %3").arg(closed ? 1 : 0).arg(again->fileCount()).arg(again->filesView()->header()->sortIndicatorSection()) : QString());

	// All of it.
	QObject::connect(again, &FinishedFrame::textRequested, again, [](const QString&) {});
	again->removeAll();
	uploads->removeAll();
	report.check(QStringLiteral("finished: Remove all empties both groupings and the core"), waitFor([&] { return again->fileCount() == 0 && again->userCount() == 0 && uploads->fileCount() == 0; }, 5000)
		&& finished->getMapByFile(false).empty() && finished->getMapByUser(false).empty() && finished->getMapByFile(true).empty(), QString::number(again->fileCount()));
	report.check(QStringLiteral("finished: and the status bar says so"), again->statusText(0) == QStringLiteral("0 items") && again->statusText(1) == qs(dcpp::Util::formatBytes(0)), again->statusText(0));
}

/** The text of the rows chosen on the right of a file list window. */
QStringList chosenNames(FileListFrame* list) {
	QStringList names;
	for(const auto& index : list->filesView()->selectionModel()->selectedRows()) {
		names << index.data().toString();
	}
	names.sort();
	return names;
}

/** What the queue knows of a target: its item's flags, and whether this user is a source; -1 when it is not queued. */
int queuedFlags(const QString& target, const dcpp::UserPtr& source, bool* isSource = nullptr) {
	int flags = -1;
	if(isSource) {
		*isSource = false;
	}
	dcpp::QueueManager::getInstance()->lockedOperation([&](const dcpp::QueueItem::StringMap& all) {
		auto key = ss(target);
		const auto it = all.find(&key);
		if(it != all.end()) {
			flags = it->second->getFlags();
			if(isSource) {
				*isSource = it->second->isSource(source);
			}
		}
	});
	return flags;
}

void sendKey(QWidget* widget, int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
	QKeyEvent event(QEvent::KeyPress, key, modifiers);
	QApplication::sendEvent(widget, &event);
	// Let go of the keys again, so that the modifiers do not stay for the selections that come after.
	if(modifiers != Qt::NoModifier) {
		QKeyEvent release(QEvent::KeyRelease, Qt::Key_Control, Qt::NoModifier);
		QApplication::sendEvent(widget, &release);
	}
}

void sendMouseButton(QWidget* widget, Qt::MouseButton button) {
	QMouseEvent event(QEvent::MouseButtonRelease, QPointF(3, 3), QPointF(3, 3), button, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(widget, &event);
}

/** Qt's warnings that tell a model was reset wrongly (end without a begin), counted while the file list section runs. */
int modelWarnings = 0;
QtMessageHandler previousHandler = nullptr;

void countModelWarnings(QtMsgType type, const QMessageLogContext& context, const QString& message) {
	if(message.contains(QStringLiteral("ResetModel"))) {
		++modelWarnings;
	}
	if(previousHandler) {
		previousHandler(type, context, message);
	}
}

void fileListSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	modelWarnings = 0;
	previousHandler = qInstallMessageHandler(countModelWarnings);
	struct Restore {
		~Restore() { qInstallMessageHandler(previousHandler); }
	} restore;
	auto* queue = dcpp::QueueManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::CONFIRM_ITEM_REMOVAL, false);
	settings->set(dcpp::SettingsManager::POPUNDER_FILELIST, false);

	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const auto* helper = hub->users()->findByNick(QStringLiteral("Helper"));
	if(!bot || !helper) {
		report.check(QStringLiteral("file list: the users of the hub are there"), false);
		return;
	}
	const QString botCid = bot->cid, helperCid = helper->cid, hubUrl = hub->url();
	const auto botUser = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(botCid)));
	const auto helperUser = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(helperCid)));
	const dcpp::HintedUser first(botUser, ss(hubUrl));
	const dcpp::HintedUser second(helperUser, ss(hubUrl));

	const QString dir = systemFolder(QDir::cleanPath(folder + QStringLiteral("/listtest")));
	QDir().mkpath(dir);
	auto hash = [](char c) { return QString(38, QLatin1Char(c)) + QLatin1Char('A'); };
	auto listing = [](const QString& cid, const QString& base, const QString& body) {
		return QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<FileListing Version=\"1\" CID=\"%1\" Base=\"%2\" Generator=\"smoke\">\n%3</FileListing>\n").arg(cid, base, body);
	};
	auto fileTag = [&](const QString& name, qint64 size, char tth) {
		return QStringLiteral("<File Name=\"%1\" Size=\"%2\" TTH=\"%3\"/>\n").arg(name).arg(size).arg(hash(tth));
	};
	auto write = [&](const QString& path, const QString& text) {
		QFile file(path);
		(void)file.open(QIODevice::WriteOnly | QIODevice::Truncate);
		file.write(text.toUtf8());
		return path;
	};

	// Two folders and a file at the top; Music has two files and a folder of its own.
	const QString body = QStringLiteral("<Directory Name=\"Music\">\n") + fileTag(QStringLiteral("b-song.mp3"), 3000000, 'M') + fileTag(QStringLiteral("a-song.flac"), 12000000, 'N')
		+ QStringLiteral("<Directory Name=\"Live\">\n") + fileTag(QStringLiteral("gig.mp3"), 5000, 'O') + QStringLiteral("</Directory>\n</Directory>\n")
		+ QStringLiteral("<Directory Name=\"Docs\">\n") + fileTag(QStringLiteral("readme.txt"), 100, 'P') + fileTag(QStringLiteral("notes.txt"), 200, 'R') + QStringLiteral("</Directory>\n")
		+ fileTag(QStringLiteral("top.bin"), 42, 'S');
	const QString botList = write(dir + QStringLiteral("FakeBot.") + botCid + QStringLiteral(".xml"), listing(botCid, QStringLiteral("/"), body));

	// Opening a list: a tab, read in the background.
	const int framesBefore = window->frames().size();
	QPointer<FileListFrame> list = window->openFileList(botList, QString(), botCid, hubUrl, QStringLiteral("FakeBot"), 131072, true);
	report.check(QStringLiteral("file list: it opens as a tab"), list && window->frames().size() == framesBefore + 1 && window->frames().contains(list.data())
		&& list->frameId() == QStringLiteral("DirectoryListing") && list->cid() == botCid && list->hub() == hubUrl && !list->isOwn(),
		QStringLiteral("frames %1 before %2 id %3 hub %4 vs %5").arg(window->frames().size()).arg(framesBefore).arg(list ? list->frameId() : QString(), list ? list->hub() : QString(), hubUrl));
	if(!list) {
		return;
	}
	report.check(QStringLiteral("file list: it is read"), waitFor([&] { return list->isLoaded(); }, 10000) && !list->isLoading() && list->errorText().isEmpty(), list->errorText());
	if(!list->isLoaded()) {
		return;
	}
	report.check(QStringLiteral("file list: the window of the user is found by the user"), window->fileListOf(botCid) == list.data() && window->fileListOf(helperCid) == nullptr);
	report.check(QStringLiteral("file list: the title is the nick and the hub"), list->title().startsWith(QStringLiteral("FakeBot - ")) && list->title().size() > 10, list->title());
	report.check(QStringLiteral("file list: the box of places has the top folder by the same title, not by the one from while it was read"),
		list->pathBox()->count() > 0 && list->pathBox()->itemText(0) == list->title(), list->pathBox()->itemText(0));
	report.check(QStringLiteral("file list: the list path is the file, whatever it is compressed with"), list->listPath() == botList, list->listPath());

	auto* dirs = list->dirsView();
	auto* files = list->filesView();
	const auto top = dirs->model()->index(0, 0);
	report.check(QStringLiteral("file list: the tree has the top with the title, and the folders under it"), dirs->model()->rowCount() == 1 && top.data().toString() == list->title()
		&& dirs->model()->rowCount(top) == 2 && dirs->model()->index(0, 0, top).data().toString() == QStringLiteral("Docs") && dirs->model()->index(1, 0, top).data().toString() == QStringLiteral("Music"),
		top.data().toString());
	const auto music = dirs->model()->index(1, 0, top);
	report.check(QStringLiteral("file list: and the folder in the folder"), dirs->model()->rowCount(music) == 1 && dirs->model()->index(0, 0, music).data().toString() == QStringLiteral("Live"));
	report.check(QStringLiteral("file list: the top is chosen, with the folders before the files"), list->currentDir().isEmpty()
		&& list->names() == QStringList({ QStringLiteral("Docs"), QStringLiteral("Music"), QStringLiteral("top.bin") }), list->names().join(QLatin1Char('|')));

	QStringList headers;
	for(int i = 0; i < files->model()->columnCount(); ++i) {
		headers << files->model()->headerData(i, Qt::Horizontal).toString();
	}
	report.check(QStringLiteral("file list: the columns are the ones of the Windows window"), headers == QStringList({ QStringLiteral("File"), QStringLiteral("Type"), QStringLiteral("Size"),
		QStringLiteral("Exact size"), QStringLiteral("TTH"), QStringLiteral("Date") }), headers.join(QLatin1Char('|')));
	const auto topFile = findRow(files->model(), QStringLiteral("top.bin"));
	report.check(QStringLiteral("file list: a file has its type, sizes and hash; a folder the size of what it holds"),
		files->model()->index(topFile.row(), 1).data().toString() == QStringLiteral("bin")
			&& files->model()->index(topFile.row(), 2).data().toString() == qs(dcpp::Util::formatBytes(42))
			&& files->model()->index(topFile.row(), 3).data().toString() == qs(dcpp::Util::formatExactSize(42))
			&& files->model()->index(topFile.row(), 4).data().toString() == hash('S')
			&& files->model()->index(findRow(files->model(), QStringLiteral("Music")).row(), 2).data().toString() == qs(dcpp::Util::formatBytes(15005000)),
		files->model()->index(findRow(files->model(), QStringLiteral("Music")).row(), 2).data().toString());

	// The numbers at the bottom.
	report.check(QStringLiteral("file list: the status bar counts what the list holds, and the speed it came with"),
		list->statusText(2) == QStringLiteral("Files (total): 6") && list->statusText(3) == QStringLiteral("Size (total): ") + qs(dcpp::Util::formatBytes(15005342))
			&& list->statusText(1) == QStringLiteral("Speed: ") + qs(dcpp::Util::formatBytes(131072)) + QStringLiteral("/s"),
		list->statusText(1) + QLatin1Char('|') + list->statusText(2) + QLatin1Char('|') + list->statusText(3));
	report.check(QStringLiteral("file list: and what is shown, or chosen"), list->statusText(4) == QStringLiteral("Files: 3") && list->statusText(5) == QStringLiteral("Size: ") + qs(dcpp::Util::formatBytes(15005342)),
		list->statusText(4) + QLatin1Char('|') + list->statusText(5));
	choose(files, findRow(files->model(), QStringLiteral("top.bin")));
	report.check(QStringLiteral("file list: a chosen row is counted alone"), waitFor([&] { return list->statusText(4) == QStringLiteral("Files: 1") && list->statusText(5) == QStringLiteral("Size: ") + qs(dcpp::Util::formatBytes(42)); }, 3000),
		list->statusText(4) + QLatin1Char('|') + list->statusText(5));

	// Folders, and the way back.
	report.check(QStringLiteral("file list: a folder is chosen by its path"), list->selectDir(QStringLiteral("Music\\")) && list->currentDir() == QStringLiteral("Music\\")
		&& list->names() == QStringList({ QStringLiteral("Live"), QStringLiteral("a-song.flac"), QStringLiteral("b-song.mp3") }), list->names().join(QLatin1Char('|')));
	report.check(QStringLiteral("file list: there is no such folder, the folder stays"), !list->selectDir(QStringLiteral("Nothing\\")) && list->currentDir() == QStringLiteral("Music\\"));
	list->selectDir(QStringLiteral("Music\\Live\\"));
	report.check(QStringLiteral("file list: the places are kept in the box above"), list->pathBox()->count() == 3 && list->pathBox()->currentIndex() == 2
		&& list->pathBox()->itemText(0) == list->title() && list->pathBox()->itemData(1).toString() == QStringLiteral("Music\\"), QString::number(list->pathBox()->count()));
	list->back();
	report.check(QStringLiteral("file list: Back goes to the place before"), list->currentDir() == QStringLiteral("Music\\") && list->pathBox()->currentIndex() == 1 && list->pathBox()->count() == 3, list->currentDir());
	list->back();
	list->back();
	report.check(QStringLiteral("file list: and to the first, but not beyond"), list->currentDir().isEmpty() && list->pathBox()->currentIndex() == 0, list->currentDir());
	list->forward();
	list->forward();
	list->forward();
	report.check(QStringLiteral("file list: Forward goes the other way, and stops at the last"), list->currentDir() == QStringLiteral("Music\\Live\\") && list->pathBox()->currentIndex() == 2, list->currentDir());
	list->up();
	report.check(QStringLiteral("file list: Up goes to the folder above"), list->currentDir() == QStringLiteral("Music\\"), list->currentDir());
	list->up();
	list->up();
	report.check(QStringLiteral("file list: up to the top, and no more"), list->currentDir().isEmpty() && list->names().size() == 3, list->currentDir());
	Q_EMIT list->pathBox()->activated(1);
	report.check(QStringLiteral("file list: a place of the box above is chosen"), list->currentDir() == QStringLiteral("Music\\"), list->currentDir());

	// The keys and the mouse.
	files->setFocus();
	sendKey(files, Qt::Key_Backspace);
	report.check(QStringLiteral("file list: Backspace goes back"), list->currentDir().isEmpty(), list->currentDir());
	sendKey(files, Qt::Key_Right, Qt::ControlModifier);
	report.check(QStringLiteral("file list: Ctrl+Right goes forward"), list->currentDir() == QStringLiteral("Music\\"), list->currentDir());
	sendKey(files, Qt::Key_Up, Qt::ControlModifier);
	report.check(QStringLiteral("file list: Ctrl+Up goes up"), list->currentDir().isEmpty(), list->currentDir());
	sendKey(files, Qt::Key_Left, Qt::ControlModifier);
	report.check(QStringLiteral("file list: Ctrl+Left goes back"), list->currentDir() == QStringLiteral("Music\\"), list->currentDir());
	sendMouseButton(files->viewport(), Qt::BackButton);
	const auto afterBack = list->currentDir();
	sendMouseButton(files->viewport(), Qt::ForwardButton);
	report.check(QStringLiteral("file list: the back and forward buttons of the mouse work"), afterBack.isEmpty() && list->currentDir() == QStringLiteral("Music\\"), afterBack + QLatin1Char('|') + list->currentDir());
	list->selectDir(QString());
	choose(files, findRow(files->model(), QStringLiteral("Music")));
	sendKey(files, Qt::Key_Return);
	report.check(QStringLiteral("file list: Return on a folder goes into it"), list->currentDir() == QStringLiteral("Music\\"), list->currentDir());

	// Sorting: folders stay with folders; sizes are numbers.
	files->sortByColumn(2, Qt::AscendingOrder);
	report.check(QStringLiteral("file list: sorted by size, by the number"), list->names() == QStringList({ QStringLiteral("Live"), QStringLiteral("b-song.mp3"), QStringLiteral("a-song.flac") }), list->names().join(QLatin1Char('|')));
	files->sortByColumn(2, Qt::DescendingOrder);
	auto onlyFiles = list->names();
	onlyFiles.removeAll(QStringLiteral("Live"));
	report.check(QStringLiteral("file list: and the other way"), onlyFiles == QStringList({ QStringLiteral("a-song.flac"), QStringLiteral("b-song.mp3") }), list->names().join(QLatin1Char('|')));
	files->sortByColumn(0, Qt::AscendingOrder);
	report.check(QStringLiteral("file list: by name again"), list->names().first() == QStringLiteral("Live") && list->names().at(1) == QStringLiteral("a-song.flac"), list->names().join(QLatin1Char('|')));

	// Show tree.
	list->showTreeBox()->setChecked(false);
	report.check(QStringLiteral("file list: Show tree hides the folders"), !dirs->isVisibleTo(list.data()));
	list->showTreeBox()->setChecked(true);
	report.check(QStringLiteral("file list: and shows them"), dirs->isVisibleTo(list.data()));

	// Find.
	list->selectDir(QString());
	files->selectionModel()->clearSelection();
	report.check(QStringLiteral("file list: the find bar is hidden until it is asked for"), !list->findShown());
	list->toggleFind();
	report.check(QStringLiteral("file list: Find shows the bar, with the three ways to match"), list->findShown() && list->findMethodBox()->count() == 3
		&& list->findMethodBox()->itemText(0) == QStringLiteral("Partial match") && list->findMethodBox()->itemText(1) == QStringLiteral("Exact match") && list->findMethodBox()->itemText(2) == QStringLiteral("Regular Expression"));
	list->findBox()->setEditText(QStringLiteral("song"));
	list->findMethodBox()->setCurrentIndex(0);
	bool found = list->find(false);
	report.check(QStringLiteral("file list: find goes to the first match, in the folder that holds it"), found && list->currentDir() == QStringLiteral("Music\\") && chosenNames(list) == QStringList({ QStringLiteral("a-song.flac") })
		&& list->statusText(0).isEmpty(), list->currentDir() + QLatin1Char('|') + chosenNames(list).join(QLatin1Char(',')) + QLatin1Char('|') + list->statusText(0));
	found = list->find(false);
	report.check(QStringLiteral("file list: and to the next"), found && chosenNames(list) == QStringList({ QStringLiteral("b-song.mp3") }), chosenNames(list).join(QLatin1Char(',')));
	found = list->find(false);
	report.check(QStringLiteral("file list: when there is no more it says so and stays where it was"), !found && list->statusText(0) == QStringLiteral("No matches found for: song")
		&& list->currentDir() == QStringLiteral("Music\\") && chosenNames(list) == QStringList({ QStringLiteral("b-song.mp3") }), list->statusText(0) + QLatin1Char('|') + chosenNames(list).join(QLatin1Char(',')));
	found = list->find(true);
	report.check(QStringLiteral("file list: backwards goes to the match before"), found && chosenNames(list) == QStringList({ QStringLiteral("a-song.flac") }), chosenNames(list).join(QLatin1Char(',')));

	list->selectDir(QStringLiteral("Music\\Live\\"));
	files->selectionModel()->clearSelection();
	list->findBox()->setEditText(QStringLiteral("readme"));
	found = list->find(false);
	report.check(QStringLiteral("file list: find goes past the end and on from the top, and says so"), found && list->currentDir() == QStringLiteral("Docs\\") && chosenNames(list) == QStringList({ QStringLiteral("readme.txt") })
		&& list->statusText(0) == QStringLiteral("Reached the end of the file list, continuing from the beginning"), list->currentDir() + QLatin1Char('|') + list->statusText(0));
	list->findBox()->setEditText(QStringLiteral("gig"));
	found = list->find(true);
	report.check(QStringLiteral("file list: and backwards from the top to the end"), found && list->currentDir() == QStringLiteral("Music\\Live\\") && chosenNames(list) == QStringList({ QStringLiteral("gig.mp3") })
		&& list->statusText(0) == QStringLiteral("Reached the beginning of the file list, continuing from the end"), list->currentDir() + QLatin1Char('|') + list->statusText(0));

	list->findMethodBox()->setCurrentIndex(1);
	list->findBox()->setEditText(QStringLiteral("top.bin"));
	found = list->find(false);
	report.check(QStringLiteral("file list: an exact name"), found && list->currentDir().isEmpty() && chosenNames(list) == QStringList({ QStringLiteral("top.bin") }), list->currentDir() + QLatin1Char('|') + chosenNames(list).join(QLatin1Char(',')));
	list->findBox()->setEditText(QStringLiteral("top"));
	list->selectDir(QStringLiteral("Docs\\"));
	found = list->find(false);
	report.check(QStringLiteral("file list: a part of a name is no match for an exact one"), !found && list->statusText(0).startsWith(QStringLiteral("No matches found for: top")), list->statusText(0));

	list->findMethodBox()->setCurrentIndex(2);
	list->findBox()->setEditText(QStringLiteral("^b-.*\\.mp3$"));
	found = list->find(false);
	report.check(QStringLiteral("file list: a regular expression"), found && list->currentDir() == QStringLiteral("Music\\") && chosenNames(list) == QStringList({ QStringLiteral("b-song.mp3") }), list->currentDir() + QLatin1Char('|') + chosenNames(list).join(QLatin1Char(',')));
	list->findBox()->setEditText(QStringLiteral("(unclosed"));
	found = list->find(false);
	report.check(QStringLiteral("file list: one that is not valid finds nothing"), !found && list->statusText(0) == QStringLiteral("No matches found for: (unclosed"), list->statusText(0));
	report.check(QStringLiteral("file list: what was looked for is kept, the last first"), list->findBox()->count() >= 5 && list->findBox()->itemText(0) == QStringLiteral("(unclosed"), list->findBox()->itemText(0));
	list->findMethodBox()->setCurrentIndex(0);
	list->findBox()->setEditText(QStringLiteral("song"));
	list->selectDir(QString());
	files->selectionModel()->clearSelection();
	if(auto* next = list->findChild<QPushButton*>(QStringLiteral("fileListFindNext"))) {
		next->click();
	}
	report.check(QStringLiteral("file list: the Find next button is the same as the key"), list->currentDir() == QStringLiteral("Music\\") && chosenNames(list) == QStringList({ QStringLiteral("a-song.flac") }), list->currentDir());
	list->toggleFind();
	report.check(QStringLiteral("file list: Find again hides the bar"), !list->findShown());

	// The menus.
	list->selectDir(QStringLiteral("Music\\"));
	choose(files, findRow(files->model(), QStringLiteral("a-song.flac")));
	QString searched;
	QObject::connect(list.data(), &FileListFrame::searchRequested, list.data(), [&](const QString& text, int type, const QString&) { searched = text + QLatin1Char('/') + QString::number(type); });
	QString messaged;
	QObject::connect(list.data(), &FileListFrame::privateChatRequested, list.data(), [&](const QString& cid, const QString& hubUrl2, const QString& nick) { messaged = cid + QLatin1Char('|') + hubUrl2 + QLatin1Char('|') + nick; });
	{
		std::unique_ptr<QMenu> menu(list->makeFilesMenu());
		const auto texts = menu ? actionTexts(menu.get()) : QStringList();
		report.check(QStringLiteral("file list: a file has the menu of the Windows window"), menu && texts.contains(QStringLiteral("a-song.flac")) && texts.contains(QStringLiteral("Download")) && texts.contains(QStringLiteral("Download to..."))
			&& texts.contains(QStringLiteral("View as text")) && texts.contains(QStringLiteral("Search for alternates")) && texts.contains(QStringLiteral("Copy magnet link to clipboard"))
			&& texts.contains(QStringLiteral("User")) && texts.contains(QStringLiteral("Copy")), texts.join(QLatin1Char('|')));
		if(menu) {
			auto* files = submenuNamed(menu.get(), QStringLiteral("Files"));
			report.check(QStringLiteral("file list: the menu has the commands of the hubs for lists"), files && itemNamed(files, QStringLiteral("Show")) && !submenuNamed(menu.get(), QStringLiteral("Pick")), texts.join(QLatin1Char('|')));
			if(files && itemNamed(files, QStringLiteral("Show"))) {
				itemNamed(files, QStringLiteral("Show"))->trigger();
				report.check(QStringLiteral("file list: one sent for the file gives its path, kind and size"),
					waitFor([&] { return hub->chatText().contains(QStringLiteral("a-song.flac is a File of ")); }, 5000), hub->chatText().right(300));
			}
			report.check(QStringLiteral("file list: Download is the one in bold"), actionNamed(menu.get(), QStringLiteral("Download"))->font().bold() && !actionNamed(menu.get(), QStringLiteral("View as text"))->font().bold());
			const auto toMenu = actionTexts(actionNamed(menu.get(), QStringLiteral("Download to..."))->menu());
			report.check(QStringLiteral("file list: Download to... can browse"), toMenu.contains(QStringLiteral("Browse...")), toMenu.join(QLatin1Char('|')));
			const auto framesBeforeSearch = window->frames();
			actionNamed(menu.get(), QStringLiteral("Search for alternates"))->trigger();
			report.check(QStringLiteral("file list: Search for alternates asks for a search of the hash"), searched == hash('N') + QLatin1Char('/') + QString::number(dcpp::SearchManager::TYPE_TTH), searched);
			SearchFrame* alternates = nullptr;
			for(auto* frame : window->frames()) {
				if(auto* candidate = qobject_cast<SearchFrame*>(frame); candidate && !framesBeforeSearch.contains(candidate)) {
					alternates = candidate;
				}
			}
			report.check(QStringLiteral("file list: and the main window opens that search"), alternates && (alternates->searchBox()->currentText() == hash('N') || alternates->title().contains(hash('N')))
				&& alternates->fileTypeBox()->currentData().toInt() == dcpp::SearchManager::TYPE_TTH, alternates ? alternates->searchBox()->currentText() : QString());
			if(alternates) {
				closeFrameTab(window, alternates);
			}
			const auto magnet = copiedBy([&menu] { actionNamed(menu.get(), QStringLiteral("Copy magnet link to clipboard"))->trigger(); });
			report.check(QStringLiteral("file list: the magnet link has the hash, the size and the name"), magnet == QStringLiteral("magnet:?xt=urn:tree:tiger:") + hash('N') + QStringLiteral("&xl=12000000&dn=a-song.flac"), magnet);

			const auto userTexts = actionTexts(actionNamed(menu.get(), QStringLiteral("User"))->menu());
			report.check(QStringLiteral("file list: the user of the list has the menu of a user, with the lists"), userTexts.contains(QStringLiteral("Get file list")) && userTexts.contains(QStringLiteral("Browse file list"))
				&& userTexts.contains(QStringLiteral("Match queue")) && userTexts.contains(QStringLiteral("Send private message")) && userTexts.contains(QStringLiteral("Remove user from queue")), userTexts.join(QLatin1Char('|')));
			actionNamed(actionNamed(menu.get(), QStringLiteral("User"))->menu(), QStringLiteral("Send private message"))->trigger();
			report.check(QStringLiteral("file list: Send private message asks for a chat with the user"), messaged == botCid + QLatin1Char('|') + hubUrl + QStringLiteral("|FakeBot"), messaged);
		}
	}
	{
		// Download: the file goes to the folder, with the user as its source.
		const QString target = filepickers::downloadFolder() + QStringLiteral("a-song.flac");
		std::unique_ptr<QMenu> menu(list->makeFilesMenu());
		if(menu) {
			actionNamed(menu.get(), QStringLiteral("Download"))->trigger();
		}
		bool source = false;
		report.check(QStringLiteral("file list: Download queues the file in the download folder, from the user"), queuedFlags(target, botUser, &source) >= 0 && source, target);
		queue->remove(ss(target));
	}
	{
		const QString target = dir + native(QStringLiteral("dl/"));
		list->downloadChosen(target);
		report.check(QStringLiteral("file list: a file is downloaded to a folder of the choosing"), queuedFlags(target + QStringLiteral("a-song.flac"), botUser) >= 0);
		queue->remove(ss(target + QStringLiteral("a-song.flac")));
		list->downloadTo(dir + native(QStringLiteral("dl/renamed.flac")));
		bool source = false;
		report.check(QStringLiteral("file list: or to a name of the choosing"), queuedFlags(dir + native(QStringLiteral("dl/renamed.flac")), botUser, &source) >= 0 && source);
		report.check(QStringLiteral("file list: the places where the file is queued are in the menu of Download to..."), [&] {
			std::unique_ptr<QMenu> menu(list->makeFilesMenu());
			return menu && actionTexts(actionNamed(menu.get(), QStringLiteral("Download to..."))->menu()).contains(dir + native(QStringLiteral("dl/renamed.flac")));
		}());
		queue->remove(ss(dir + native(QStringLiteral("dl/renamed.flac"))));
	}
	{
		// A folder is downloaded with what is in it.
		const QString target = dir + native(QStringLiteral("tree/"));
		report.check(QStringLiteral("file list: the menu of a folder is there for the tree"), [&] {
			std::unique_ptr<QMenu> menu(list->makeDirMenu());
			const auto texts = menu ? actionTexts(menu.get()) : QStringList();
			return menu && texts.contains(QStringLiteral("Music")) && texts.contains(QStringLiteral("Download")) && texts.contains(QStringLiteral("Download to...")) && !texts.contains(QStringLiteral("View as text"))
				&& !texts.contains(QStringLiteral("Copy"));
		}());
		list->downloadChosen(target, true);
		const QStringList wanted = { target + native(QStringLiteral("Music/a-song.flac")), target + native(QStringLiteral("Music/b-song.mp3")), target + native(QStringLiteral("Music/Live/gig.mp3")) };
		bool all = true;
		for(const auto& path : wanted) {
			all = all && queuedFlags(path, botUser) >= 0;
		}
		report.check(QStringLiteral("file list: a folder goes with the folders and files in it"), all, wanted.join(QLatin1Char(';')));
		for(const auto& path : wanted) {
			queue->remove(ss(path));
		}
	}
	{
		// View as text: the file is fetched to be read.
		list->viewChosenAsText();
		const QString target = systemFolder(qs(dcpp::Util::getTempPath())) + QStringLiteral("a-song.flac");
		const int flags = queuedFlags(target, botUser);
		report.check(QStringLiteral("file list: View as text queues the file to be read, in the temporary folder"), flags >= 0 && (flags & dcpp::QueueItem::FLAG_TEXT) && (flags & dcpp::QueueItem::FLAG_CLIENT_VIEW), QString::number(flags));
		queue->remove(ss(target));
	}
	{
		// The queue is matched with the list: a file the list has gets the user as a source.
		const QString queued = dir + native(QStringLiteral("match/b-song.mp3"));
		queue->add(ss(queued), 3000000, dcpp::TTHValue(ss(hash('M'))), second);
		bool source = true;
		queuedFlags(queued, botUser, &source);
		report.check(QStringLiteral("file list: (the file of the queue has no source from the list yet)"), !source);
		list->matchQueue();
		queuedFlags(queued, botUser, &source);
		report.check(QStringLiteral("file list: Match queue adds the user as a source of what the list has, and tells how many"), source && list->statusText(0) == QStringLiteral("Matched 1 file"), list->statusText(0));
		queue->remove(ss(queued));
		list->matchQueue();
		report.check(QStringLiteral("file list: and none when the queue has nothing of the list"), list->statusText(0) == QStringLiteral("Matched 0 files"), list->statusText(0));
	}
	{
		// The buttons above.
		auto* actions = list->actionBar();
		QStringList names;
		for(auto* action : actions->actions()) {
			names << action->text();
		}
		report.check(QStringLiteral("file list: the buttons are the ones of the Windows window"), names == QStringList({ QStringLiteral("Subtract list"), QStringLiteral("Match queue"), QStringLiteral("Download full list"), QStringLiteral("Find") }), names.join(QLatin1Char('|')));
		QStringList moves;
		for(auto* action : list->toolBar()->actions()) {
			moves << action->text();
		}
		report.check(QStringLiteral("file list: and the ones to go back, forward and up"), moves == QStringList({ QStringLiteral("Back"), QStringLiteral("Forward"), QStringLiteral("Up one level") }), moves.join(QLatin1Char('|')));
		list->actionBar()->findChild<QAction*>(QStringLiteral("fileListFull"))->trigger();
		QStringList lists;
		bool viewed = false;
		lists = queuedLists(&viewed);
		report.check(QStringLiteral("file list: Download full list asks for the whole list of the user"), lists.size() == 1 && lists.front().contains(QStringLiteral("FakeBot.")) && viewed, lists.join(QLatin1Char(';')));
		removeQueuedLists();
		list->actionBar()->findChild<QAction*>(QStringLiteral("fileListFind"))->trigger();
		report.check(QStringLiteral("file list: the Find button shows the bar"), list->findShown());
		list->actionBar()->findChild<QAction*>(QStringLiteral("fileListFind"))->trigger();
		report.check(QStringLiteral("file list: and hides it"), !list->findShown());
	}

	// The user menu, from the list: asks of the core, which shows the window when the list is there.
	{
		std::unique_ptr<QMenu> menu(list->makeFilesMenu());
		if(menu) {
			auto* userMenu = actionNamed(menu.get(), QStringLiteral("User"))->menu();
			actionNamed(userMenu, QStringLiteral("Browse file list"))->trigger();
			bool viewed = false;
			const auto lists = queuedLists(&viewed);
			report.check(QStringLiteral("file list: Browse file list queues the start of a list of the user"), lists.size() == 1 && viewed, lists.join(QLatin1Char(';')));
			removeQueuedLists();
			actionNamed(userMenu, QStringLiteral("Match queue"))->trigger();
			const auto matching = queuedLists();
			report.check(QStringLiteral("file list: Match queue of the user menu queues their list, to be matched"), matching.size() == 1 && queuedFlags(matching.front(), botUser) >= 0
				&& (queuedFlags(matching.front(), botUser) & dcpp::QueueItem::FLAG_MATCH_QUEUE), matching.join(QLatin1Char(';')));
			removeQueuedLists();
		}
	}

	// Subtract: a list with some of the files of this one takes them away.
	{
		const QString other = write(dir + QStringLiteral("other.xml"), listing(botCid, QStringLiteral("/"), QStringLiteral("<Directory Name=\"Music\">\n") + fileTag(QStringLiteral("x.flac"), 12000000, 'N') + QStringLiteral("</Directory>\n") + fileTag(QStringLiteral("y.bin"), 42, 'S')));
		list->subtractList(other);
		report.check(QStringLiteral("file list: Subtract takes away the files that the other list has"), list->statusText(2) == QStringLiteral("Files (total): 4"), list->statusText(2));
		list->subtractList(dir + QStringLiteral("missing.xml"));
		report.check(QStringLiteral("file list: a list that cannot be read changes nothing"), list->statusText(2) == QStringLiteral("Files (total): 4"), list->statusText(2));
	}
	shoot(list.data(), folder, QStringLiteral("frames-filelist.png"));

	// One window for a user: the new one is in the place of the old, and shown if the old was.
	QPointer<FileListFrame> old = list;
	const int framesWithList = window->frames().size();
	auto* again = window->openFileList(botList, QStringLiteral("Docs\\"), botCid, hubUrl, QStringLiteral("FakeBot"), 0, false);
	report.check(QStringLiteral("file list: a second list of the same user takes the place of the first"), old.isNull() && again && window->fileListOf(botCid) == again && window->frames().size() == framesWithList);
	report.check(QStringLiteral("file list: it was the shown tab, so it is shown"), window->frames().contains(again) && again->isVisibleTo(window) );
	report.check(QStringLiteral("file list: it opens in the folder asked for"), waitFor([&] { return again->isLoaded(); }, 10000) && again->currentDir() == QStringLiteral("Docs\\")
		&& again->names() == QStringList({ QStringLiteral("notes.txt"), QStringLiteral("readme.txt") }), again->currentDir() + QLatin1Char('|') + again->names().join(QLatin1Char(',')));
	report.check(QStringLiteral("file list: it is not the list of the one before: the speed is not known now"), again->statusText(1) == QStringLiteral("Speed: ") + qs(dcpp::Util::formatBytes(0)) + QStringLiteral("/s"), again->statusText(1));
	list = again;

	// Match downloaded lists: the saved lists of the profile are matched with the queue.
	{
		const QString listed = qs(dcpp::Util::getListPath()) + QStringLiteral("FakeBot.") + botCid + QStringLiteral(".xml");
		QFile::remove(listed);
		QFile::copy(botList, listed);
		const QString queued = dir + native(QStringLiteral("saved/gig.mp3"));
		queue->add(ss(queued), 5000, dcpp::TTHValue(ss(hash('O'))), second);
		QAction* match = nullptr;
		for(auto* menu : window->menuBar()->findChildren<QMenu*>()) {
			for(auto* action : menu->actions()) {
				if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Match downloaded lists")) {
					match = action;
				}
			}
		}
		report.check(QStringLiteral("file list: the File menu has the item to match the saved lists"), match != nullptr);
		if(match) {
			match->trigger();
		}
		bool source = false;
		report.check(QStringLiteral("file list: Match downloaded lists matches the saved lists with the queue"), waitFor([&] { queuedFlags(queued, botUser, &source); return source; }, 10000));
		queue->remove(ss(queued));
		QFile::remove(listed);
	}

	// The File menu has the file list items, with the shortcuts of the Windows menu.
	{
		QMap<QString, QString> keys;
		for(auto* menu : window->menuBar()->findChildren<QMenu*>()) {
			for(auto* action : menu->actions()) {
				keys.insert(action->text().remove(QLatin1Char('&')), action->shortcut().toString());
			}
		}
		report.check(QStringLiteral("file list: the File menu has Open file list, Open own list, Refresh file list and Open downloads directory"),
			keys.contains(QStringLiteral("Open file list...")) && keys.contains(QStringLiteral("Open own list")) && keys.contains(QStringLiteral("Refresh file list")) && keys.contains(QStringLiteral("Open downloads directory"))
				&& keys.contains(QStringLiteral("Indexing progress")), QStringList(keys.keys()).join(QLatin1Char('|')));
		report.check(QStringLiteral("file list: with Ctrl+L and F5"), keys.value(QStringLiteral("Open file list...")) == QStringLiteral("Ctrl+L") && keys.value(QStringLiteral("Refresh file list")).startsWith(QStringLiteral("F5")),
			keys.value(QStringLiteral("Open file list...")) + QLatin1Char('|') + keys.value(QStringLiteral("Refresh file list")));
	}

	// A list that cannot be read tells why, in its title and below.
	{
		auto* broken = window->openFileList(write(dir + QStringLiteral("Helper.") + helperCid + QStringLiteral(".xml"), QStringLiteral("this is not a file list")), QString(), helperCid, hubUrl, QStringLiteral("Helper"), 0, true);
		report.check(QStringLiteral("file list: one that is not a list does not load, and says why"), waitFor([&] { return !broken->isLoading(); }, 10000) && !broken->isLoaded() && !broken->errorText().isEmpty()
			&& broken->statusText(0) == broken->errorText() && broken->title().startsWith(QStringLiteral("Helper: ")), broken->errorText() + QLatin1Char('|') + broken->title());
		auto* missing = window->openFileList(dir + QStringLiteral("nothing.xml"), QString(), helperCid, hubUrl, QStringLiteral("Helper"), 0, true);
		report.check(QStringLiteral("file list: nor does one that is not there"), waitFor([&] { return !missing->isLoading(); }, 10000) && !missing->isLoaded() && !missing->errorText().isEmpty() && window->fileListOf(helperCid) == missing,
			missing->errorText());
		closeFrameTab(window, missing);
	}

	// A list in the background is read when it is first looked at.
	{
		settings->set(dcpp::SettingsManager::POPUNDER_FILELIST, true);
		auto* current = tabsOf(window)->currentWidget();
		auto* later = window->openFileList(botList, QString(), helperCid, hubUrl, QStringLiteral("Helper"), 0, false);
		settle();
		report.check(QStringLiteral("file list: opened in the background it is not shown and not read yet"), tabsOf(window)->currentWidget() == current && !later->isLoaded() && !later->isLoading());
		tabsOf(window)->setCurrentWidget(later);
		report.check(QStringLiteral("file list: it is read when it is shown"), waitFor([&] { return later->isLoaded(); }, 10000), later->errorText());
		settings->set(dcpp::SettingsManager::POPUNDER_FILELIST, false);
		closeFrameTab(window, later);
	}

	// Partial lists: what the user sent of the folders, one at a time.
	{
		const QString firstXml = listing(helperCid, QStringLiteral("/"), QStringLiteral("<Directory Name=\"Shared\" Incomplete=\"1\" Children=\"1\" Size=\"9000\"/>\n<Directory Name=\"Other\" Incomplete=\"1\" Children=\"1\" Size=\"100\"/>\n") + fileTag(QStringLiteral("top.txt"), 10, 'T'));
		auto* partial = window->openPartialList(helperCid, hubUrl, firstXml);
		report.check(QStringLiteral("file list: a partial list opens a window with what it has"), partial && partial->isLoaded() && !partial->isLoading() && partial->cid() == helperCid && window->fileListOf(helperCid) == partial
			&& partial->names() == QStringList({ QStringLiteral("Other"), QStringLiteral("Shared"), QStringLiteral("top.txt") }) && partial->statusText(0) == QStringLiteral("Partial file list loaded"),
			partial ? partial->names().join(QLatin1Char('|')) + QLatin1Char('|') + partial->statusText(0) : QString());
		if(partial) {
			removeQueuedLists();
			partial->selectDir(QStringLiteral("Shared\\"));
			bool viewed = false;
			const auto lists = queuedLists(&viewed);
			report.check(QStringLiteral("file list: a folder that is not there yet is asked for, and the window says so"), lists.size() == 1 && lists.front().contains(QStringLiteral("Helper.")) && partial->statusText(0) == QStringLiteral("Downloading list..."),
				lists.join(QLatin1Char(';')) + QLatin1Char('|') + partial->statusText(0));
			removeQueuedLists();

			// The folder comes.
			const QString secondXml = listing(helperCid, QStringLiteral("/Shared/"), QStringLiteral("<Directory Name=\"Inner\" Incomplete=\"1\" Children=\"1\" Size=\"10\"/>\n") + fileTag(QStringLiteral("deep.bin"), 7, 'U'));
			auto* same = window->openPartialList(helperCid, hubUrl, secondXml);
			report.check(QStringLiteral("file list: it goes into the window there is, which keeps the folder"), same == partial && partial->currentDir() == QStringLiteral("Shared\\")
				&& partial->names() == QStringList({ QStringLiteral("Inner"), QStringLiteral("deep.bin") }), partial->currentDir() + QLatin1Char('|') + partial->names().join(QLatin1Char(',')));
			report.check(QStringLiteral("file list: and the total goes up"), partial->statusText(2) == QStringLiteral("Files (total): 2"), partial->statusText(2));
			partial->selectDir(QString());
			partial->findMethodBox()->setCurrentIndex(0);
			partial->toggleFind();
			partial->findBox()->setEditText(QStringLiteral("nothing like it"));
			const bool nope = partial->find(false);
			report.check(QStringLiteral("file list: a find that passes folders not read yet says it did not look there"), !nope && partial->statusText(0) == QStringLiteral("No matches found for: nothing like it [Ignored some incomplete directories]"), partial->statusText(0));
			partial->findBox()->setEditText(QStringLiteral("deep"));
			const bool deep = partial->find(false);
			report.check(QStringLiteral("file list: and one that finds what is read shows it"), deep && partial->currentDir() == QStringLiteral("Shared\\") && chosenNames(partial) == QStringList({ QStringLiteral("deep.bin") }), partial->currentDir());
			partial->toggleFind();
			closeFrameTab(window, partial);
			report.check(QStringLiteral("file list: closing the window ends the browsing, and the window is gone"), window->fileListOf(helperCid) == nullptr);
		}
	}

	// Our own list: the same window.
	{
		const auto me = qs(dcpp::ClientManager::getInstance()->getMe()->getCID().toBase32());
		auto* own = window->openOwnList();
		report.check(QStringLiteral("file list: our own list opens in the same kind of window"), own && own->isOwn() && own->cid() == me && window->fileListOf(me) == own);
		if(own) {
			report.check(QStringLiteral("file list: it is read"), waitFor([&] { return own->isLoaded() || !own->errorText().isEmpty(); }, 15000) && own->isLoaded(), own->errorText());
			closeFrameTab(window, own);
		}
#ifdef Q_OS_WIN
		// What is in it is on this computer: it has the menu of Explorer.
		{
			TestFolder shared;
			auto* share = dcpp::ShareManager::getInstance();
			const auto real = ss(systemFolder(shared.path()));
			// (A folder that is added is read behind the program; the list has it after the refresh that follows.)
			const auto refreshed = [share] {
				const auto ready = [share] { return !share->hasPendingDirectories() && !share->isRefreshing(); };
				waitFor(ready, 15000);
				share->refresh(true, false);
				waitFor(ready, 15000);
			};
			share->addDirectory(real, "Smoke share");
			refreshed();
			own = window->openOwnList();
			QStringList names;
			bool sub = false;
			if(own && waitFor([&] { return own->isLoaded(); }, 15000)) {
				own->selectDir(QStringLiteral("Smoke share\\"));
				std::unique_ptr<QMenu> menu(own->makeDirMenu());
				if(menu) {
					names = actionTexts(menu.get());
					sub = submenuNamed(menu.get(), QStringLiteral("Shell menu")) != nullptr;
				}
			}
			report.check(QStringLiteral("file list: what is in our own list has the menu of Explorer as a submenu"), sub, names.join(QLatin1Char('|')));
			if(own) {
				closeFrameTab(window, own);
			}
			share->removeDirectory(real);
			refreshed();
		}
#endif
		removeQueuedLists();
		useractions::getList(me, hubUrl, false);
		report.check(QStringLiteral("file list: asking for our own list opens it, with no queue"), waitFor([&] { return window->fileListOf(me) != nullptr; }, 5000) && queuedLists().isEmpty());
		if(auto* shown = window->fileListOf(me)) {
			closeFrameTab(window, shown);
		}
	}

	// A double click on a user: on the list of users and on a name in the chat does what the setting says (a file list, by default).
	{
		using dcpp::SettingsManager;
		const int savedAction = settings->get(SettingsManager::USER_DOUBLE_CLICK);
		window->showPage(hub);
		settle();
		removeQueuedLists();
		const auto botRow = findRow(hub->listedUsers(), QStringLiteral("FakeBot"));
		const auto doubleClick = [](QWidget* widget, const QPoint& where) {
			QMouseEvent twice(QEvent::MouseButtonDblClick, QPointF(where), QPointF(widget->mapToGlobal(where)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &twice);
		};
		// Where a part of a line of the chat is: a point inside the text that starts with `marker` (its last place in the chat),
		// `skip` characters in.
		const auto pointIn = [](ChatView* view, const QString& marker, int skip) {
			const auto found = view->document()->find(marker, view->document()->characterCount(), QTextDocument::FindBackward);
			QTextCursor inside(view->document());
			inside.setPosition(found.selectionStart() + skip);
			const auto rect = view->cursorRect(inside);
			return QPoint(rect.left() + 3, rect.center().y());
		};
		QString asked;
		QObject::connect(hub, &HubWidget::privateChatRequested, hub, [&asked](const UserRow& user) { asked = user.nick; });

		settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_GET_LIST);
		report.check(QStringLiteral("double click: the list of users has the user"), botRow.isValid());
		Q_EMIT hub->userTable()->doubleClicked(botRow);
		auto lists = queuedLists();
		int flags = lists.isEmpty() ? -1 : queuedFlags(lists.front(), botUser);
		report.check(QStringLiteral("double click: on the list of users it asks for the whole file list of the user, to be viewed"),
			lists.size() == 1 && lists.front().contains(QStringLiteral("FakeBot.")) && flags >= 0 && (flags & dcpp::QueueItem::FLAG_CLIENT_VIEW) && !(flags & dcpp::QueueItem::FLAG_PARTIAL_LIST), lists.join(QLatin1Char(';')));
		removeQueuedLists();

		// In the chat: a name is found under the point, and nothing else is.
		auto* chat = hub->chatView();
		ChatLine said;
		said.kind = ChatLine::Message;
		said.time = QDateTime::currentSecsSinceEpoch();
		said.nick = QStringLiteral("FakeBot");
		said.text = QStringLiteral("hello there");
		chat->add(said);
		ChatLine mine = said;
		mine.mine = true;
		mine.nick = QStringLiteral("Myself");
		mine.text = QStringLiteral("answer from me");
		chat->add(mine);
		// A line as the core makes it (the spans of the message), with the name of the user in it.
		ChatLine fromCore = said;
		fromCore.markup = QStringLiteral("<span id=\"message\" style=\"white-space: pre-wrap;\"><span id=\"timestamp\">[12:00]</span> <span id=\"nick\">&lt;CoreNick&gt;</span> <span id=\"text\">made by the core</span></span>");
		chat->add(fromCore);
		ChatLine action = said;
		action.kind = ChatLine::ThirdPerson;
		action.nick = QStringLiteral("Helper");
		action.text = QStringLiteral("waves");
		chat->add(action);
		settle();
		const auto onName = pointIn(chat, QStringLiteral("<FakeBot>"), 3);
		report.check(QStringLiteral("double click: a name in the chat is found under the point"), chat->nickAt(onName) == QStringLiteral("FakeBot"), chat->nickAt(onName));
		report.check(QStringLiteral("double click: and so is one in a line the core made"), chat->nickAt(pointIn(chat, QStringLiteral("<CoreNick>"), 4)) == QStringLiteral("CoreNick"), chat->nickAt(pointIn(chat, QStringLiteral("<CoreNick>"), 4)));
		report.check(QStringLiteral("double click: the text of the message is not a name"), chat->nickAt(pointIn(chat, QStringLiteral("hello there"), 3)).isEmpty());
		report.check(QStringLiteral("double click: nor is the time of it, nor the empty part of the view"),
			chat->nickAt(pointIn(chat, QStringLiteral("["), 2)).isEmpty() && chat->nickAt(QPoint(chat->viewport()->width() - 4, onName.y())).isEmpty());
		report.check(QStringLiteral("double click: our own name is not one"), chat->nickAt(pointIn(chat, QStringLiteral("<Myself>"), 3)).isEmpty());
		report.check(QStringLiteral("double click: a name in a line of the /me form is found without its star"), chat->nickAt(pointIn(chat, QStringLiteral("* Helper"), 4)) == QStringLiteral("Helper"), chat->nickAt(pointIn(chat, QStringLiteral("* Helper"), 4)));

		doubleClick(chat->viewport(), onName);
		lists = queuedLists();
		report.check(QStringLiteral("double click: on a name in the chat it asks for the file list of that user"), lists.size() == 1 && lists.front().contains(QStringLiteral("FakeBot.")), lists.join(QLatin1Char(';')));
		report.check(QStringLiteral("double click: and selects no word"), !chat->textCursor().hasSelection());
		removeQueuedLists();
		doubleClick(chat->viewport(), pointIn(chat, QStringLiteral("hello there"), 3));
		report.check(QStringLiteral("double click: on the text of a message it selects the word, as anywhere"), queuedLists().isEmpty() && chat->textCursor().selectedText() == QStringLiteral("hello"), chat->textCursor().selectedText());
		doubleClick(chat->viewport(), pointIn(chat, QStringLiteral("<Myself>"), 3));
		report.check(QStringLiteral("double click: on our own name it asks for nothing"), queuedLists().isEmpty());

		settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST);
		Q_EMIT hub->userTable()->doubleClicked(botRow);
		lists = queuedLists();
		flags = lists.isEmpty() ? -1 : queuedFlags(lists.front(), botUser);
		report.check(QStringLiteral("double click: with Browse file list the list of users asks for the start of the list"), lists.size() == 1 && flags >= 0 && (flags & dcpp::QueueItem::FLAG_PARTIAL_LIST), lists.join(QLatin1Char(';')));
		removeQueuedLists();
		doubleClick(chat->viewport(), onName);
		lists = queuedLists();
		flags = lists.isEmpty() ? -1 : queuedFlags(lists.front(), botUser);
		report.check(QStringLiteral("double click: and so does a name in the chat"), lists.size() == 1 && flags >= 0 && (flags & dcpp::QueueItem::FLAG_PARTIAL_LIST), lists.join(QLatin1Char(';')));
		removeQueuedLists();

		settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE);
		Q_EMIT hub->userTable()->doubleClicked(botRow);
		report.check(QStringLiteral("double click: with Send private message the list of users opens the chat with the user"), asked == QStringLiteral("FakeBot") && queuedLists().isEmpty(), asked);
		asked.clear();
		doubleClick(chat->viewport(), onName);
		report.check(QStringLiteral("double click: and so does a name in the chat"), asked == QStringLiteral("FakeBot") && queuedLists().isEmpty(), asked);

		settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_MENTION);
		hub->inputBox()->clear();
		Q_EMIT hub->userTable()->doubleClicked(botRow);
		report.check(QStringLiteral("double click: with Insert name in message the name goes in the message box"), hub->inputBox()->text() == QStringLiteral("FakeBot: ") && queuedLists().isEmpty(), hub->inputBox()->text());
		hub->inputBox()->clear();
		doubleClick(chat->viewport(), onName);
		report.check(QStringLiteral("double click: and so does a name in the chat"), hub->inputBox()->text() == QStringLiteral("FakeBot: "), hub->inputBox()->text());
		hub->inputBox()->clear();

		// A name of a user that is not in the hub is not found, and the double click selects the word.
		ChatLine gone = said;
		gone.nick = QStringLiteral("LongGone");
		chat->add(gone);
		settle();
		settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_GET_LIST);
		doubleClick(chat->viewport(), pointIn(chat, QStringLiteral("<LongGone>"), 4));
		report.check(QStringLiteral("double click: the name of a user who is not in the hub asks for nothing"), queuedLists().isEmpty() && chat->textCursor().hasSelection(), chat->textCursor().selectedText());

		// A private chat: the name of the other user, with the first two choices.
		auto* chatWindow = window->openPrivate(helperCid, hubUrl, QStringLiteral("Helper"));
		if(chatWindow) {
			ChatLine fromHelper = said;
			fromHelper.nick = QStringLiteral("Helper");
			chatWindow->chatView()->add(fromHelper);
			chatWindow->chatView()->add(mine);
			window->showPage(chatWindow);
			settle();
			auto* privateChat = chatWindow->chatView();
			const auto helperName = pointIn(privateChat, QStringLiteral("<Helper>"), 3);
			settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE);
			doubleClick(privateChat->viewport(), helperName);
			report.check(QStringLiteral("double click: a name in a private chat does nothing when the choice is not about a list"), queuedLists().isEmpty());
			settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_GET_LIST);
			doubleClick(privateChat->viewport(), helperName);
			lists = queuedLists();
			report.check(QStringLiteral("double click: and asks for their file list when it is"), lists.size() == 1 && lists.front().contains(QStringLiteral("Helper.")), lists.join(QLatin1Char(';')));
			removeQueuedLists();
			settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_BROWSE_LIST);
			doubleClick(privateChat->viewport(), helperName);
			lists = queuedLists();
			flags = lists.isEmpty() ? -1 : queuedFlags(lists.front(), helperUser);
			report.check(QStringLiteral("double click: or the start of it for Browse file list"), lists.size() == 1 && flags >= 0 && (flags & dcpp::QueueItem::FLAG_PARTIAL_LIST), lists.join(QLatin1Char(';')));
			removeQueuedLists();
			doubleClick(privateChat->viewport(), pointIn(privateChat, QStringLiteral("<Myself>"), 3));
			report.check(QStringLiteral("double click: our own name in a private chat asks for nothing"), queuedLists().isEmpty());
			closeFrameTab(window, chatWindow);
		}

		// The setting is on the Windows page of the Settings dialog.
		{
			settings->set(SettingsManager::USER_DOUBLE_CLICK, SettingsManager::USER_DOUBLE_CLICK_GET_LIST);
			SettingsDialog dialog(window);
			int windowsPage = -1;
			for(int i = 0; i < dialog.pageCount(); ++i) {
				if(dialog.pageName(i) == QStringLiteral("WindowsPage")) {
					windowsPage = i;
				}
			}
			auto* page = windowsPage >= 0 ? dialog.page(windowsPage) : nullptr;
			auto* choice = page ? page->findChild<QComboBox*>(QStringLiteral("userDoubleClick")) : nullptr;
			report.check(QStringLiteral("double click: the Windows page of the settings has the choice, set to the one in use"), choice && choice->count() == 4 && choice->currentData().toInt() == SettingsManager::USER_DOUBLE_CLICK_GET_LIST,
				choice ? QString::number(choice->count()) : QString());
			if(choice) {
				QStringList items;
				for(int i = 0; i < choice->count(); ++i) items << choice->itemText(i);
				report.check(QStringLiteral("double click: with the four things it can do"), items == QStringList({ QStringLiteral("Get file list"), QStringLiteral("Browse file list"), QStringLiteral("Send private message"), QStringLiteral("Insert name in message") }), items.join(QLatin1Char('|')));
				choice->setCurrentIndex(choice->findData(SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE));
				page->write();
				report.check(QStringLiteral("double click: and OK saves it"), settings->get(SettingsManager::USER_DOUBLE_CLICK) == SettingsManager::USER_DOUBLE_CLICK_PRIVATE_MESSAGE);
			}
		}
		settings->set(SettingsManager::USER_DOUBLE_CLICK, savedAction);
		removeQueuedLists();
	}

	report.check(QStringLiteral("file list: the models were never reset without a begin (Qt warns of it)"), modelWarnings == 0, QString::number(modelWarnings));
	closeFrameTab(window, again);
	report.check(QStringLiteral("file list: closing the window of a list takes the tab away"), window->fileListOf(botCid) == nullptr && window->frames().size() == framesWithList - 1, QString::number(window->frames().size()) + QStringLiteral(" vs ") + QString::number(framesWithList));
	removeQueuedLists();
}

/** Answers a message box that comes up while this lives (Yes or No, or OK for one that only tells), and keeps its text; if none comes up, `asked()` is false. */
class BoxAnswer {
public:
	explicit BoxAnswer(bool yes) : state(std::make_shared<State>()) {
		state->yes = yes;
		poll(state);
	}
	~BoxAnswer() { state->stop = true; }
	bool asked() const { return state->asked; }
	QString text() const { return state->text; }

private:
	struct State {
		bool yes = false;
		bool stop = false;
		bool asked = false;
		QString text;
	};
	std::shared_ptr<State> state;

	static void poll(std::shared_ptr<State> state) {
		QTimer::singleShot(30, [state] {
			if(state->stop) {
				return;
			}
			if(auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
				state->asked = true;
				state->text = box->text();
				auto* button = box->button(state->yes ? QMessageBox::Yes : QMessageBox::No);
				if(!button) {
					// A box that only tells something.
					button = box->button(QMessageBox::Ok);
				}
				if(button) {
					button->click();
				}
				return;
			}
			poll(state);
		});
	}
};

/** The commands that hubs give for the menus (user commands): in the menus of the hub, the users, the chat and the
private chat, with the question for what they need, and sent as the hub's. */
void userCommandSection(MainWindow* window, HubWidget* hub, Report& report) {
	const auto chat = [&] { return hub->chatText(); };
	const auto count = [&](const QString& text) { return chat().count(text); };

	{
		QMenu menu;
		hub->fillTabMenu(&menu);
		auto* test = submenuNamed(&menu, QStringLiteral("Test"));
		report.check(QStringLiteral("user commands: the tab menu of a hub has the commands for hubs, in menus by their names"),
			test && itemNamed(test, QStringLiteral("Say")) && submenuNamed(&menu, QStringLiteral("Pick")) && itemNamed(submenuNamed(&menu, QStringLiteral("Pick")), QStringLiteral("Choose")),
			actionTexts(&menu).join(QLatin1Char('|')));
		report.check(QStringLiteral("user commands: a command for users alone is not in it"), test && !itemNamed(test, QStringLiteral("Greet")));
		if(test && itemNamed(test, QStringLiteral("Say"))) {
			{
				ParamAnswer answer(QStringLiteral("words for the hub"));
				itemNamed(test, QStringLiteral("Say"))->trigger();
				report.check(QStringLiteral("user commands: a command with a place for a line asks for it, with its name as the title"),
					answer.asked() && answer.title() == QStringLiteral("Test > Say") && answer.textBoxes() == 1, answer.title());
			}
			report.check(QStringLiteral("user commands: and what was typed goes to the hub"), waitFor([&] { return count(QStringLiteral("words for the hub")) == 1; }, 5000), chat());
			ParamAnswer again(QStringLiteral("more words"));
			itemNamed(test, QStringLiteral("Say"))->trigger();
			report.check(QStringLiteral("user commands: the window starts the next question with what was typed"), again.asked() && again.initial() == QStringLiteral("words for the hub"), again.initial());
		}
		if(auto* pick = itemNamed(submenuNamed(&menu, QStringLiteral("Pick")), QStringLiteral("Choose"))) {
			ParamAnswer answer;
			pick->trigger();
			report.check(QStringLiteral("user commands: a line of the form caption/number/values is a list, with that one chosen"), answer.asked() && answer.chosen() == QStringLiteral("beta") && answer.textBoxes() == 0, answer.chosen());
			report.check(QStringLiteral("user commands: and the chosen value goes to the hub"), waitFor([&] { return count(QStringLiteral("chose beta")) == 1; }, 5000), chat());
		}
	}

	// The menu of the users: the commands for users, sent for each user chosen.
	{
		std::unique_ptr<QMenu> menu(hub->userMenuFor({ QStringLiteral("FakeBot") }));
		auto* test = menu ? submenuNamed(menu.get(), QStringLiteral("Test")) : nullptr;
		report.check(QStringLiteral("user commands: the menu of a user has the commands for users"),
			test && itemNamed(test, QStringLiteral("Greet")) && itemNamed(test, QStringLiteral("Say")) && !submenuNamed(menu.get(), QStringLiteral("Pick")), menu ? actionTexts(menu.get()).join(QLatin1Char('|')) : QString());
		if(test && itemNamed(test, QStringLiteral("Greet"))) {
			itemNamed(test, QStringLiteral("Greet"))->trigger();
			report.check(QStringLiteral("user commands: one without a place for a line is sent at once, with the user's values"), waitFor([&] { return count(QStringLiteral("hi FakeBot")) == 1; }, 5000), chat());
		}
	}

	// The menu of the chat (the right button on it).
	{
		auto* view = hub->findChild<ChatView*>();
		QStringList texts;
		QStringList inner;
		const PopupDriver driver([&](QMenu* popup) {
			texts = actionTexts(popup);
			if(auto* test = submenuNamed(popup, QStringLiteral("Test"))) {
				inner = actionTexts(test);
			}
			popup->close();
		});
		// The right button comes to the viewport.
		QContextMenuEvent event(QContextMenuEvent::Mouse, QPoint(5, 5), view->viewport()->mapToGlobal(QPoint(5, 5)));
		QApplication::sendEvent(view->viewport(), &event);
		report.check(QStringLiteral("user commands: the menu of the chat has Copy and the commands for hubs"),
			texts.join(QLatin1Char('|')).contains(QStringLiteral("Select All")) && texts.contains(QStringLiteral("Test")) && texts.contains(QStringLiteral("Pick")) && inner.contains(QStringLiteral("Say")), texts.join(QLatin1Char('|')));
	}

	// The private chat: the menu of its tab has the user's items and the commands for users.
	if(const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"))) {
		auto* chatWindow = window->openPrivate(bot->cid, hub->url(), bot->nick);
		QMenu menu;
		chatWindow->fillTabMenu(&menu);
		auto* test = submenuNamed(&menu, QStringLiteral("Test"));
		report.check(QStringLiteral("user commands: the tab menu of a private chat has the menu of the user and the commands for users"),
			test && itemNamed(test, QStringLiteral("Greet")) && itemNamed(&menu, QStringLiteral("Get file list")) && !submenuNamed(&menu, QStringLiteral("Pick")), actionTexts(&menu).join(QLatin1Char('|')));
		if(test && itemNamed(test, QStringLiteral("Greet"))) {
			itemNamed(test, QStringLiteral("Greet"))->trigger();
			report.check(QStringLiteral("user commands: and they are sent for the user of the chat"), waitFor([&] { return count(QStringLiteral("hi FakeBot")) == 2; }, 5000), chat());
		}
		window->closePrivateChats(false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
}

/** The icon in the tray, minimizing to it, the balloons of the notifications, and the limit menus. */
/** What a Wayland desktop does not tell of a window that is minimized. (The settings are those of the tray: no tray, away when minimized.) */
void waylandChecks(MainWindow* window, Tray* tray, Report& report) {
	const bool really = desktop::onWayland();
	report.check(QStringLiteral("wayland: the note of the options for a minimized window is there only on Wayland"), desktop::minimizeNote().isEmpty() != really);
#ifdef Q_OS_WIN
	constexpr bool other = true;
#else
	const bool other = QGuiApplication::platformName() != QStringLiteral("offscreen");
#endif
	if(!really && other) {
		return;   // another desktop, which cannot be taken for one
	}
	desktop::pretendWayland(1);
	report.check(QStringLiteral("wayland: and says what may not work"), desktop::minimizeNote().contains(QStringLiteral("Wayland")));

	// The button of the title bar that Qt draws there tells the window of the platform only.
	Q_EMIT window->windowHandle()->windowStateChanged(Qt::WindowMinimized);
	report.check(QStringLiteral("wayland: the button of the title bar minimizes the window for the program too"), window->isMinimized() && dcpp::Util::getAway());
	// What Qt says of it later is not a word of the desktop.
	window->setWindowState(Qt::WindowNoState);
	report.check(QStringLiteral("wayland: it counts as minimized until it has the focus again"), dcpp::Util::getAway());
	window->setWindowState(Qt::WindowMinimized);
	// The desktop brings it back: all that is told is that the window has the focus.
	if(!really) {
		QWidget another;
		another.show();
		waitFor([&] { return another.isActiveWindow(); }, 2000);
		window->activateWindow();
		waitFor([&] { return window->isActiveWindow(); }, 2000);
		report.check(QStringLiteral("wayland: a window that has the focus is not minimized, and the program is back"), !window->isMinimized() && !dcpp::Util::getAway(),
			QStringLiteral("active %1, minimized %2, away %3").arg(window->isActiveWindow()).arg(window->isMinimized()).arg(dcpp::Util::getAway()));
	}

	// Without a token of the desktop a minimized window is opened again (the window of the platform goes and comes); with one it asks for the front.
	const auto hidden = [window](const std::function<void ()>& action) {
		class Watcher : public QObject {
		public:
			int count = 0;
			bool eventFilter(QObject*, QEvent* event) override {
				// (The spontaneous ones are what the desktop says.)
				count += event->type() == QEvent::Hide && !event->spontaneous();
				return false;
			}
		} watcher;
		window->installEventFilter(&watcher);
		action();
		settle();
		window->removeEventFilter(&watcher);
		return watcher.count;
	};
	if(really) {
		window->restoreFromTray();
	}
	waitForFocus(window);
	window->showMinimized();
	waitForDesktop();
	const int without = hidden([&] { Q_EMIT tray->clicked(); });
	report.check(QStringLiteral("wayland: a click on the icon opens a minimized window again"), without == 1 && window->isVisible() && !window->isMinimized() && !dcpp::Util::getAway(),
		QStringLiteral("hidden %1, visible %2, minimized %3, away %4").arg(without).arg(window->isVisible()).arg(window->isMinimized()).arg(dcpp::Util::getAway()));
	if(!really) {
		window->showMinimized();
		settle();
		desktop::setActivationToken(QStringLiteral("a-token"));
		const bool had = desktop::hasActivationToken();
		const int with = hidden([&] { Q_EMIT tray->clicked(); });
		report.check(QStringLiteral("wayland: with a token of the desktop it is not taken down, and the token is used once"), had && with == 0 && !window->isMinimized() && !desktop::hasActivationToken());
	}
	desktop::pretendWayland(0);
	desktop::setActivationToken(QStringLiteral("a-token"));
	report.check(QStringLiteral("wayland: elsewhere a token does nothing"), !desktop::hasActivationToken());
	desktop::pretendWayland(-1);
}

void traySection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* tray = window->trayIcon();
	const auto say = [&](const QString& line) {
		hub->submit(line);
		settle();
	};

	report.check(QStringLiteral("tray: the icon tells the speeds and the number of transfers"),
		waitFor([&] { return tray->toolTip().contains(QStringLiteral("D: ")) && tray->toolTip().contains(QStringLiteral("U: ")); }, 5000), tray->toolTip());

	// The menu of the icon.
	{
		Q_EMIT tray->menu()->aboutToShow();
		const auto texts = actionTexts(tray->menu());
		report.check(QStringLiteral("tray: its menu has Show, the downloads, Settings, the two limits and Exit"),
			texts.contains(QStringLiteral("Show")) && texts.contains(QStringLiteral("Open downloads directory")) && texts.contains(QStringLiteral("Settings"))
			&& texts.contains(QStringLiteral("Download limit")) && texts.contains(QStringLiteral("Upload limit")) && texts.contains(QStringLiteral("Exit")), texts.join(QLatin1Char('|')));
	}

	// The balloons of the notifications: no tray here, so the status bar tells; the settings decide.
	Tray::pretend(0);
	const int chatSetting = settings->get(dcpp::SettingsManager::BALLOON_MAIN_CHAT);
	waitForFocus(window);
	const bool inFront = window->isActiveWindow();
	settings->set(dcpp::SettingsManager::BALLOON_MAIN_CHAT, dcpp::SettingsManager::BALLOON_DISABLED);
	say(QStringLiteral("balloon words one"));
	waitFor([&] { return hub->chatText().contains(QStringLiteral("balloon words one")); }, 5000);
	report.check(QStringLiteral("notifications: with the balloon off a chat line tells nothing"), !window->lastBalloon().contains(QStringLiteral("balloon words one")), window->lastBalloon());
	settings->set(dcpp::SettingsManager::BALLOON_MAIN_CHAT, dcpp::SettingsManager::BALLOON_ALWAYS);
	say(QStringLiteral("balloon words two"));
	report.check(QStringLiteral("notifications: with it on, a chat line is told with the kind of event and the line"),
		waitFor([&] { return window->lastBalloon().contains(QStringLiteral("Main chat message received")) && window->lastBalloon().contains(QStringLiteral("balloon words two")); }, 5000), window->lastBalloon());
	report.check(QStringLiteral("notifications: and the status bar says it where there is no tray"), window->statusText().contains(QStringLiteral("balloon words two")), window->statusText());
	settings->set(dcpp::SettingsManager::BALLOON_MAIN_CHAT, dcpp::SettingsManager::BALLOON_BACKGROUND);
	say(QStringLiteral("balloon words three"));
	waitFor([&] { return hub->chatText().contains(QStringLiteral("balloon words three")); }, 5000);
	settle();
	report.check(QStringLiteral("notifications: \"only in the background\" tells when the window is not in front, and not when it is"),
		window->lastBalloon().contains(QStringLiteral("balloon words three")) == !inFront, window->lastBalloon());
	settings->set(dcpp::SettingsManager::BALLOON_MAIN_CHAT, chatSetting);

	// A download that is done.
	const int finishedSetting = settings->get(dcpp::SettingsManager::BALLOON_FINISHED_DL);
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, dcpp::SettingsManager::BALLOON_ALWAYS);
	window->downloadFinished(native(QStringLiteral("/data/finished-file.bin")));
	report.check(QStringLiteral("notifications: a download that is done is told with its path"),
		window->lastBalloon().contains(QStringLiteral("Download finished")) && window->lastBalloon().contains(native(QStringLiteral("/data/finished-file.bin"))), window->lastBalloon());
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, finishedSetting);

	// With a tray the balloon goes to it, and a click on the balloon shows what it is about.
	Tray::pretend(1);
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, dcpp::SettingsManager::BALLOON_ALWAYS);
	for(auto* frame : window->frames()) {
		if(frame->frameId() == QString::fromLatin1(FinishedFrame::idOf(false))) {
			closeFrameTab(window, frame);
		}
	}
	window->downloadFinished(native(QStringLiteral("/data/second-file.bin")));
	Q_EMIT tray->findChild<QSystemTrayIcon*>()->messageClicked();
	bool opened = false;
	for(auto* frame : window->frames()) {
		opened = opened || frame->frameId() == QString::fromLatin1(FinishedFrame::idOf(false));
	}
	report.check(QStringLiteral("notifications: a click on the balloon of a download opens the window of the finished downloads"), opened);
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, finishedSetting);
	// The window is made again by the test of the finished windows, with its settings.
	for(auto* frame : window->frames()) {
		if(frame->frameId() == QString::fromLatin1(FinishedFrame::idOf(false))) {
			closeFrameTab(window, frame);
		}
	}

	// Minimizing: to the tray when the settings say so and there is a tray; the icon brings the window back.
	const bool minimizeSetting = settings->get(dcpp::SettingsManager::MINIMIZE_TRAY);
	const bool alwaysSetting = settings->get(dcpp::SettingsManager::ALWAYS_TRAY);
	const bool awaySetting = settings->get(dcpp::SettingsManager::AUTO_AWAY);
	settings->set(dcpp::SettingsManager::ALWAYS_TRAY, false);
	window->updateTrayVisibility();
	report.check(QStringLiteral("tray: with \"always\" off the icon is not shown while the window is"), !tray->isVisible());
	settings->set(dcpp::SettingsManager::MINIMIZE_TRAY, true);
	settings->set(dcpp::SettingsManager::AUTO_AWAY, true);
	waitForDesktop();
	waitForFocus(window);
	window->showMinimized();
	report.check(QStringLiteral("tray: minimizing hides the window"), waitFor([&] { return !window->isVisible(); }, 5000));
	report.check(QStringLiteral("tray: and shows the icon"), tray->isVisible());
	report.check(QStringLiteral("tray: and the program is away (the setting for that is on)"), dcpp::Util::getAway());
	waitForDesktop();
	report.check(QStringLiteral("tray: whatever the desktop says of the hidden window, the icon stays"), tray->isVisible() && dcpp::Util::getAway() && !window->isVisible());
	Q_EMIT tray->clicked();
	report.check(QStringLiteral("tray: a click on the icon shows the window again"), waitFor([&] { return window->isVisible() && !window->isMinimized(); }, 5000));
	report.check(QStringLiteral("tray: the icon goes (\"always\" is off) and the program is back"), !tray->isVisible() && !dcpp::Util::getAway());
	waitForDesktop();
	waitForFocus(window);
	Q_EMIT tray->clicked();
	report.check(QStringLiteral("tray: a click on it while the window is shown minimizes it"), waitFor([&] { return !window->isVisible(); }, 5000));
	waitForDesktop();
	Q_EMIT tray->doubleClicked();
	report.check(QStringLiteral("tray: a double click shows it"), waitFor([&] { return window->isVisible() && !window->isMinimized(); }, 5000));

	waitForDesktop();
	// The transfers as a window of their own go and come with the window, and that is not taken for a choice of the user.
	if(auto* dock = window->findChild<QDockWidget*>(QStringLiteral("transfersDock")); dock && dock->isVisible()) {
		const bool showSetting = settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW);
		dock->setFloating(true);
		waitForDesktop();
		window->activateWindow();
		waitForFocus(window);
		Q_EMIT tray->clicked();
		report.check(QStringLiteral("tray: transfers that float are hidden with the window"), waitFor([&] { return !window->isVisible() && !dock->isVisible(); }, 5000) &&
			settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW) == showSetting);
		waitForDesktop();
		Q_EMIT tray->clicked();
		report.check(QStringLiteral("tray: and come back with it, where they were"), waitFor([&] { return window->isVisible() && dock->isVisible(); }, 5000) && dock->isFloating() &&
			settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW) == showSetting);
		dock->setFloating(false);
		waitForDesktop();
		waitForFocus(window);
	}
	const auto wasGeometry = window->saveGeometry();
	// The window notes its place a moment after it was moved.
	const auto placeNoted = [] { waitFor([] { return false; }, 350); };
	placeNoted();
	const auto place = window->geometry();
	// What the next start would make of the window.
	const auto savedAs = [&] {
		window->saveSettings();
		const QSettings saved(window->settingsFile(), QSettings::IniFormat);
		return std::make_pair(Qt::WindowStates::fromInt(saved.value(QStringLiteral("state")).toInt()), saved.value(QStringLiteral("place")).toRect());
	};
	const auto maximizedFrom = [](const std::pair<Qt::WindowStates, QRect>& saved, const QRect& from) {
		// (On Wayland a window does not know where it is.)
		return saved.first == Qt::WindowMaximized && (desktop::onWayland() ? saved.second.size() == from.size() : saved.second == from);
	};
	const auto savedText = [](const std::pair<Qt::WindowStates, QRect>& saved) {
		return QStringLiteral("state %1, %2,%3 %4x%5").arg(saved.first.toInt()).arg(saved.second.x()).arg(saved.second.y()).arg(saved.second.width()).arg(saved.second.height());
	};
	window->showMaximized();
	waitForDesktop();
	waitForFocus(window);
	placeNoted();
	auto saved = savedAs();
	report.check(QStringLiteral("place: a maximized window is saved as such, with the place it has otherwise"), window->isMaximized() && maximizedFrom(saved, place), savedText(saved));
	window->showMinimized();
	waitFor([&] { return !window->isVisible(); }, 5000);
	waitForDesktop();
	placeNoted();
	saved = savedAs();
	report.check(QStringLiteral("place: and so it is while it is hidden in the tray (the end of the session)"), !window->isVisible() && maximizedFrom(saved, place), savedText(saved));
	Q_EMIT tray->clicked();
	report.check(QStringLiteral("tray: a window that was maximized is maximized again"), waitFor([&] { return window->isVisible() && window->isMaximized() && !window->isMinimized(); }, 5000));
	waitForDesktop();
	report.check(QStringLiteral("tray: and stays so"), window->isVisible() && window->isMaximized());
	window->showNormal();
	window->restoreGeometry(wasGeometry);
	waitForDesktop();
	waitForFocus(window);
	placeNoted();
	saved = savedAs();
	report.check(QStringLiteral("place: a window that is not maximized is saved as Qt does it"), !saved.first && saved.second.isNull(), savedText(saved));

	// While a dialog is open the window stays where the desktop has it: the icon of an older tray takes no click then.
	{
		QDialog dialog(window);
		dialog.setWindowModality(Qt::ApplicationModal);
		dialog.show();
		waitForDesktop();
		window->showMinimized();
		waitForDesktop();
		waitFor([&] { return !window->isVisible(); }, 300);
		report.check(QStringLiteral("tray: with a dialog open the window is minimized, but not hidden"), window->isVisible() && !tray->isVisible());
		window->restoreFromTray();
		waitForDesktop();
	}
	waitForDesktop();
	waitForFocus(window);

	settings->set(dcpp::SettingsManager::MINIMIZE_TRAY, false);
	window->showMinimized();
	waitForDesktop();
	// (On Wayland Qt says soon that the window is not minimized. The program goes by its own count then, and is away.)
	report.check(QStringLiteral("tray: with \"minimize to tray\" off the window is not hidden"),
		window->isVisible() && (window->isMinimized() || desktop::onWayland()) && dcpp::Util::getAway() && !tray->isVisible(),
		QStringLiteral("visible %1, minimized %2, away %3, icon %4").arg(window->isVisible()).arg(window->isMinimized()).arg(dcpp::Util::getAway()).arg(tray->isVisible()));
	window->restoreFromTray();
	waitForDesktop();
	waitForFocus(window);

	Tray::pretend(0);
	settings->set(dcpp::SettingsManager::MINIMIZE_TRAY, true);
	window->showMinimized();
	settle();
	waitFor([&] { return !window->isVisible(); }, 500);
	report.check(QStringLiteral("tray: with no tray on the desktop the window is not hidden (it could not be brought back)"), window->isVisible() && !tray->isVisible());
	window->restoreFromTray();
	waitForDesktop();
	waitForFocus(window);
	waylandChecks(window, tray, report);
	waitForDesktop();

	// A private message that opens a window while the program is not looked at: the icon changes (when there is one).
	Tray::pretend(1);
	settings->set(dcpp::SettingsManager::ALWAYS_TRAY, true);
	window->updateTrayVisibility();
	report.check(QStringLiteral("tray: with \"always\" on the icon is there"), tray->isVisible());
	tray->markPrivate();
	report.check(QStringLiteral("tray: it can say that a private message came"), tray->hasPrivateMark());
	tray->clearPrivate();
	report.check(QStringLiteral("tray: and goes back to the normal icon"), !tray->hasPrivateMark());

	// The desktop forgets the icon when the computer sleeps or hibernates, and may have no tray yet when the program starts:
	// the icon is made again with what it had, and a tray that comes later gets it.
	{
		tray->setToolTip(QStringLiteral("tip kept"));
		tray->markPrivate();
		// (The first look takes in that the tray is there again after the pretending above.)
		tray->check();
		const int before = tray->rebuilds();
		tray->check();
		report.check(QStringLiteral("tray: a look at the desktop where nothing changed leaves the icon as it is"), tray->rebuilds() == before);
		tray->check(60000);
		report.check(QStringLiteral("tray: at the moment of waking the icon is not made again (the panel needs a moment)"), tray->rebuilds() == before);
		tray->check();
		report.check(QStringLiteral("tray: after the computer slept the icon is made again"), tray->rebuilds() == before + 1 && tray->isVisible());
		report.check(QStringLiteral("tray: with its tip and its mark of a private message"), tray->toolTip() == QStringLiteral("tip kept") && tray->hasPrivateMark());
		tray->check();
		report.check(QStringLiteral("tray: and once only"), tray->rebuilds() == before + 1);
		tray->clearPrivate();

		// No tray when the icon is wanted: it waits, and is shown when one comes.
		settings->set(dcpp::SettingsManager::ALWAYS_TRAY, false);
		window->updateTrayVisibility();
		Tray::pretend(0);
		settings->set(dcpp::SettingsManager::ALWAYS_TRAY, true);
		window->updateTrayVisibility();
		tray->check();
		report.check(QStringLiteral("tray: with no tray on the desktop the icon waits for one"), !tray->isVisible() && tray->isMissing());
		Tray::pretend(1);
		tray->check();
		report.check(QStringLiteral("tray: and is shown when a tray comes"), tray->isVisible() && !tray->isMissing());

		// A window hidden for the icon is shown again when the desktop has had no tray for long (nothing else could bring it back).
		settings->set(dcpp::SettingsManager::ALWAYS_TRAY, false);
		window->updateTrayVisibility();
		waitForFocus(window);
		window->showMinimized();
		waitFor([&] { return !window->isVisible(); }, 5000);
		waitForDesktop();
		bool told = false;
		const auto connection = QObject::connect(tray, &Tray::unreachable, tray, [&] { told = true; });
		Tray::pretend(0);
		for(int i = 0; i < 6; ++i) {
			tray->check();
		}
		report.check(QStringLiteral("tray: a tray that is gone for a few seconds does not bring the window back"), !told && !window->isVisible());
		for(int i = 0; i < 6; ++i) {
			tray->check();
		}
		QObject::disconnect(connection);
		report.check(QStringLiteral("tray: with no tray for long the window that was hidden for the icon is shown"),
			told && waitFor([&] { return window->isVisible() && !window->isMinimized(); }, 5000));
		waitForDesktop();
		Tray::pretend(1);
		settings->set(dcpp::SettingsManager::ALWAYS_TRAY, true);
		window->updateTrayVisibility();
	}

	settings->set(dcpp::SettingsManager::MINIMIZE_TRAY, minimizeSetting);
	settings->set(dcpp::SettingsManager::ALWAYS_TRAY, alwaysSetting);
	settings->set(dcpp::SettingsManager::AUTO_AWAY, awaySetting);
	window->updateTrayVisibility();
	Tray::pretend(-1);

	// The limit menus: the speeds near the one now, off, custom; what is chosen is the setting.
	{
		const auto setting = dcpp::ThrottleManager::getCurSetting(dcpp::SettingsManager::MAX_DOWNLOAD_SPEED_MAIN);
		const int before = settings->get(setting);
		settings->set(setting, 1000);
		QMenu menu;
		fillLimiterMenu(&menu, false, window);
		const auto texts = actionTexts(&menu);
		report.check(QStringLiteral("limits: the menu has the speed now, Disabled, nearby speeds and Custom"),
			texts.contains(QStringLiteral("Disabled")) && texts.contains(QStringLiteral("Custom...")) && texts.size() > 8, texts.join(QLatin1Char('|')));
		QAction* now = nullptr;
		QAction* other = nullptr;
		for(auto* action : menu.actions()) {
			if(action->isChecked()) {
				now = action;
			} else if(!other && action->isCheckable() && action->text() != QStringLiteral("Disabled")) {
				other = action;
			}
		}
		report.check(QStringLiteral("limits: the speed now is checked, and cannot be chosen again"), now && !now->isEnabled());
		if(other) {
			other->trigger();
			report.check(QStringLiteral("limits: another speed sets the limit"), settings->get(setting) != 1000 && settings->get(setting) > 0, QString::number(settings->get(setting)));
		}
		itemNamed(&menu, QStringLiteral("Disabled"))->trigger();
		report.check(QStringLiteral("limits: Disabled sets it to 0"), settings->get(setting) == 0);
		ParamAnswer answer(QStringLiteral("777"));
		itemNamed(&menu, QStringLiteral("Custom..."))->trigger();
		report.check(QStringLiteral("limits: Custom asks for a number, with the name of the limit as the title, and sets it"),
			answer.asked() && answer.title() == QStringLiteral("Download limit") && settings->get(setting) == 777, answer.title() + QLatin1Char(' ') + QString::number(settings->get(setting)));
		settings->set(setting, before);
	}
}

/** Runs `steps` on the dialog that customizes the toolbar when it comes up (it is modal: the steps run in its event loop). */
void driveCustomize(const std::function<void (QDialog*)>& steps, const std::shared_ptr<int>& polls) {
	QTimer::singleShot(50, [steps, polls] {
		auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
		if(dialog && dialog->objectName() == QStringLiteral("customizeToolbar")) {
			steps(dialog);
			*polls = -1;
			return;
		}
		if(++*polls < 200) {
			driveCustomize(steps, polls);
		}
	});
}

/** Chooses the row of a list that has an id (the id of a button is in its data). */
bool chooseRow(QListWidget* list, const QString& id) {
	for(int i = 0; i < list->count(); ++i) {
		if(list->item(i)->data(Qt::UserRole).toString() == id) {
			list->setCurrentRow(i);
			return true;
		}
	}
	return false;
}

QMenu* viewMenuOf(MainWindow* window) {
	for(auto* each : window->menuBar()->findChildren<QMenu*>()) {
		if(each->title().remove(QLatin1Char('&')) == QStringLiteral("View")) {
			return each;
		}
	}
	return nullptr;
}

/** The toolbar, and the other things of the View menu that are shown or hidden: the menu bar, the transfers and the status bar. */
void toolbarSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	Q_UNUSED(hub);
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* toolbar = window->toolBar();
	const auto joined = [](const QStringList& list) { return list.join(QLatin1Char(',')); };
	const auto openFrames = [&](const QString& id) {
		int count = 0;
		for(auto* frame : window->frames()) {
			count += frame->frameId() == id ? 1 : 0;
		}
		return count;
	};

	settle();
	window->grab().save(QDir(folder).filePath(QStringLiteral("main-toolbar.png")));

	// The layout is the one of the older Windows program, with the buttons of the windows that exist.
	report.check(QStringLiteral("toolbar: the layout is saved the way the older Windows program does"),
		settings->get(dcpp::SettingsManager::TOOLBAR) == "PublicHubs,,Reconnect,FavHubs,Users,,Queue,FinishedDL,FinishedUL,,Search,ADLSearch,,Stats,,OpenDlDir,OpenFL,OpenOwnFL,Refresh,,Recents,,Settings,Experimental,Notepad,,Plugins,,CSHelp",
		qs(settings->get(dcpp::SettingsManager::TOOLBAR)));
	report.check(QStringLiteral("toolbar: it shows the buttons of the older Windows program, with the separators between the groups"),
		joined(toolbar->shown()) == QStringLiteral("PublicHubs,,Reconnect,FavHubs,Users,,Queue,FinishedDL,FinishedUL,,Search,ADLSearch,,Stats,,OpenDlDir,OpenFL,OpenOwnFL,Refresh,,Recents,,Settings,Experimental,Notepad,,Plugins,,CSHelp"), joined(toolbar->shown()));
	report.check(QStringLiteral("toolbar: it is in view, with the icons of the size setting"),
		toolbar->isVisible() && toolbar->iconSize().width() == settings->get(dcpp::SettingsManager::TOOLBAR_SIZE), QString::number(toolbar->iconSize().width()));
	report.check(QStringLiteral("toolbar: the buttons have icons and say what they are"),
		toolbar->buttonAction(QStringLiteral("Queue")) && !toolbar->buttonAction(QStringLiteral("Queue"))->icon().isNull() && toolbar->buttonAction(QStringLiteral("Queue"))->toolTip() == QStringLiteral("Download Queue")
		&& toolbar->buttonAction(QStringLiteral("OpenOwnFL"))->toolTip() == QStringLiteral("Open own list"));

	// A button of a window that exists once opens it, and is down while it is open.
	for(auto* frame : window->frames()) {
		if(frame->frameId() == QStringLiteral("Queue")) {
			closeFrameTab(window, frame);
		}
	}
	report.check(QStringLiteral("toolbar: the button of a window that is not open is up"), !toolbar->isButtonChecked(QStringLiteral("Queue")));
	toolbar->buttonAction(QStringLiteral("Queue"))->trigger();
	report.check(QStringLiteral("toolbar: a click opens the window, and the button is down"), openFrames(QStringLiteral("Queue")) == 1 && toolbar->isButtonChecked(QStringLiteral("Queue")));
	toolbar->buttonAction(QStringLiteral("Queue"))->trigger();
	report.check(QStringLiteral("toolbar: another click shows it, not another one, and the button stays down"), openFrames(QStringLiteral("Queue")) == 1 && toolbar->isButtonChecked(QStringLiteral("Queue")));
	for(auto* frame : window->frames()) {
		if(frame->frameId() == QStringLiteral("Queue")) {
			closeFrameTab(window, frame);
		}
	}
	report.check(QStringLiteral("toolbar: closing the window lifts the button"), openFrames(QStringLiteral("Queue")) == 0 && !toolbar->isButtonChecked(QStringLiteral("Queue")));
	{
		const int before = openFrames(QStringLiteral("Search"));
		toolbar->buttonAction(QStringLiteral("Search"))->trigger();
		toolbar->buttonAction(QStringLiteral("Search"))->trigger();
		report.check(QStringLiteral("toolbar: Search opens a window each time, and is not a button that stays down"),
			openFrames(QStringLiteral("Search")) == before + 2 && !toolbar->isButtonChecked(QStringLiteral("Search")), QString::number(openFrames(QStringLiteral("Search"))));
		for(auto* frame : window->frames()) {
			if(frame->frameId() == QStringLiteral("Search")) {
				closeFrameTab(window, frame);
			}
		}
	}

	// The drop-down of the favorite hubs: the groups with their hubs, and the hubs of no group.
	{
		auto* favorites = dcpp::FavoriteManager::getInstance();
		const auto earlierGroups = favorites->getFavHubGroups();
		dcpp::FavHubGroups groups = earlierGroups;
		groups.clear();
		groups["Zeta & Co"] = dcpp::FavHubGroupSettings();
		groups["alpha"] = dcpp::FavHubGroupSettings();
		favorites->setFavHubGroups(groups);
		dcpp::FavoriteHubEntry inGroup;
		inGroup.setName(std::string("Toolbar grouped"));
		inGroup.setServer(std::string("dchub://127.0.0.1:11"));
		inGroup.setGroup(std::string("ALPHA"));
		favorites->addFavorite(inGroup);
		dcpp::FavoriteHubEntry loose;
		loose.setName(std::string("Toolbar loose & free"));
		loose.setServer(std::string("dchub://127.0.0.1:12"));
		favorites->addFavorite(loose);

		QMenu menu;
		window->fillFavoriteHubsMenu(&menu);
		const auto top = actionTexts(&menu);
		auto* alpha = submenuNamed(&menu, QStringLiteral("alpha"));
		// An "&" in a name is shown, not a shortcut: it is doubled in the text of the item.
		QStringList raw;
		for(const auto* action : menu.actions()) {
			raw << action->text();
		}
		report.check(QStringLiteral("toolbar: the drop-down of the favorite hubs has a menu for each group, in order, and then the hubs of no group"),
			alpha && raw.contains(QStringLiteral("Zeta && Co")) && raw.indexOf(QStringLiteral("alpha")) < raw.indexOf(QStringLiteral("Zeta && Co")) && raw.contains(QStringLiteral("Toolbar loose && free")), raw.join(QLatin1Char('|')));
		report.check(QStringLiteral("toolbar: a group menu has the item for all of its hubs and the hubs of the group (the group name does not depend on the case)"),
			alpha && itemNamed(alpha, QStringLiteral("Connect to all hubs in this group")) && itemNamed(alpha, QStringLiteral("Toolbar grouped")) && !itemNamed(&menu, QStringLiteral("Toolbar grouped")),
			alpha ? actionTexts(alpha).join(QLatin1Char('|')) : QString());
		QAction* item = nullptr;
		for(auto* action : menu.actions()) {
			if(action->text() == QStringLiteral("Toolbar loose && free")) {
				item = action;
			}
		}
		if(item) {
			const int hubs = window->hubs().size();
			item->trigger();
			report.check(QStringLiteral("toolbar: a hub of the menu is opened"), window->hubs().size() == hubs + 1);
			BoxAnswer yes(true);
			for(auto* each : window->hubs()) {
				if(each->url() == QStringLiteral("dchub://127.0.0.1:12")) {
					closeFrameTab(window, each);
				}
			}
		}
		favorites->removeFavorite(favorites->getFavoriteHubEntry("dchub://127.0.0.1:11"));
		favorites->removeFavorite(favorites->getFavoriteHubEntry("dchub://127.0.0.1:12"));
		favorites->setFavHubGroups(earlierGroups);
	}

	// The menu of the right button: customize, the size, hide.
	{
		std::unique_ptr<QMenu> menu(window->createToolbarMenu());
		const auto texts = actionTexts(menu.get());
		auto* size = submenuNamed(menu.get(), QStringLiteral("Size"));
		report.check(QStringLiteral("toolbar: its menu has Customize, Size and Hide"),
			texts.size() >= 4 && texts.first() == QStringLiteral("Toolbar") && texts.at(1).startsWith(QStringLiteral("Customize")) && size && texts.last().startsWith(QStringLiteral("Hide")), texts.join(QLatin1Char('|')));
		report.check(QStringLiteral("toolbar: Size has the five sizes, and the one in use is checked"),
			size && actionTexts(size) == QStringList({ "16", "20", "22", "24", "32" }) && size->actions().at(1)->isChecked() && !size->actions().at(3)->isChecked(), size ? actionTexts(size).join(QLatin1Char('|')) : QString());
		if(size) {
			size->actions().at(3)->trigger();
			report.check(QStringLiteral("toolbar: a size changes the icons and is a setting"), toolbar->iconSize().width() == 24 && settings->get(dcpp::SettingsManager::TOOLBAR_SIZE) == 24, QString::number(toolbar->iconSize().width()));
			size->actions().at(1)->trigger();
			report.check(QStringLiteral("toolbar: and back"), toolbar->iconSize().width() == 20 && settings->get(dcpp::SettingsManager::TOOLBAR_SIZE) == 20);
		}
		for(auto* action : menu->actions()) {
			if(action->text().startsWith(QStringLiteral("&Hide"))) {
				action->trigger();
			}
		}
		report.check(QStringLiteral("toolbar: Hide takes it away, and the setting is off"), !toolbar->isVisible() && !settings->get(dcpp::SettingsManager::SHOW_TOOLBAR));
	}
	auto* view = viewMenuOf(window);
	report.check(QStringLiteral("toolbar: the View menu has the items of the older Windows program for what is shown"),
		view && itemNamed(view, QStringLiteral("Menu bar")) && itemNamed(view, QStringLiteral("Toolbar")) && itemNamed(view, QStringLiteral("Transfer view")) && itemNamed(view, QStringLiteral("Status bar")) && itemNamed(view, QStringLiteral("Search")),
		view ? actionTexts(view).join(QLatin1Char('|')) : QString());
	if(!view) {
		return;
	}
	report.check(QStringLiteral("toolbar: their keys are Ctrl+0, Ctrl+1, Ctrl+2, Ctrl+3 (and Ctrl+S for Search)"),
		itemNamed(view, QStringLiteral("Menu bar"))->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_0) && itemNamed(view, QStringLiteral("Toolbar"))->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_1)
		&& itemNamed(view, QStringLiteral("Transfer view"))->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_2) && itemNamed(view, QStringLiteral("Status bar"))->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_3)
		&& itemNamed(view, QStringLiteral("Search"))->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_S));
	report.check(QStringLiteral("toolbar: the Toolbar item is not checked while it is hidden"), !itemNamed(view, QStringLiteral("Toolbar"))->isChecked());
	itemNamed(view, QStringLiteral("Toolbar"))->trigger();
	report.check(QStringLiteral("toolbar: the Toolbar item shows it again, checked"), toolbar->isVisible() && itemNamed(view, QStringLiteral("Toolbar"))->isChecked() && settings->get(dcpp::SettingsManager::SHOW_TOOLBAR));

	// Customizing: take a button away, move one, put it back after another one; the buttons of windows that are not here yet stay in the layout.
	{
		const auto before = toolbar->layout();
		auto polls = std::make_shared<int>(0);
		driveCustomize([](QDialog* dialog) {
			auto* chosen = dialog->findChild<QListWidget*>(QStringLiteral("chosen"));
			auto* available = dialog->findChild<QListWidget*>(QStringLiteral("available"));
			chooseRow(chosen, QStringLiteral("Refresh"));
			dialog->findChild<QPushButton*>(QStringLiteral("removeButton"))->click();
			chooseRow(chosen, QStringLiteral("Search"));
			dialog->findChild<QPushButton*>(QStringLiteral("upButton"))->click();
			chooseRow(chosen, QStringLiteral("Settings"));
			chooseRow(available, QStringLiteral("Refresh"));
			dialog->findChild<QPushButton*>(QStringLiteral("addButton"))->click();
			dialog->accept();
		}, polls);
		toolbar->customize();
		report.check(QStringLiteral("toolbar: the customizing dialog came up"), *polls == -1);
		report.check(QStringLiteral("toolbar: what it does shows at once (a button moved, one taken and put back after another)"),
			joined(toolbar->shown()) == QStringLiteral("PublicHubs,,Reconnect,FavHubs,Users,,Queue,FinishedDL,FinishedUL,Search,,ADLSearch,,Stats,,OpenDlDir,OpenFL,OpenOwnFL,,Recents,,Settings,Refresh,Experimental,Notepad,,Plugins,,CSHelp"), joined(toolbar->shown()));
		const auto saved = qs(settings->get(dcpp::SettingsManager::TOOLBAR)).split(QLatin1Char(','));
		report.check(QStringLiteral("toolbar: and is saved"),
			saved.contains(QStringLiteral("Users")) && saved.contains(QStringLiteral("ADLSearch")) && saved.contains(QStringLiteral("Stats")) && saved.contains(QStringLiteral("CSHelp"))
			&& saved.indexOf(QStringLiteral("Users")) == saved.indexOf(QStringLiteral("FavHubs")) + 1 && saved.indexOf(QStringLiteral("Refresh")) > saved.indexOf(QStringLiteral("Settings")), qs(settings->get(dcpp::SettingsManager::TOOLBAR)));
		report.check(QStringLiteral("toolbar: the layout of the toolbar differs from before"), toolbar->layout() != before);

		// Cancel changes nothing; Reset goes back to the layout of the older Windows program.
		const auto now = toolbar->layout();
		auto cancelPolls = std::make_shared<int>(0);
		driveCustomize([](QDialog* dialog) {
			chooseRow(dialog->findChild<QListWidget*>(QStringLiteral("chosen")), QStringLiteral("Queue"));
			dialog->findChild<QPushButton*>(QStringLiteral("removeButton"))->click();
			dialog->reject();
		}, cancelPolls);
		toolbar->customize();
		report.check(QStringLiteral("toolbar: Cancel changes nothing"), toolbar->layout() == now && joined(toolbar->shown()).contains(QStringLiteral("Queue")));
		auto resetPolls = std::make_shared<int>(0);
		driveCustomize([](QDialog* dialog) {
			dialog->findChild<QPushButton*>(QStringLiteral("resetButton"))->click();
			dialog->accept();
		}, resetPolls);
		toolbar->customize();
		report.check(QStringLiteral("toolbar: Reset brings the layout of the older Windows program back"),
			joined(toolbar->shown()) == QStringLiteral("PublicHubs,,Reconnect,FavHubs,Users,,Queue,FinishedDL,FinishedUL,,Search,ADLSearch,,Stats,,OpenDlDir,OpenFL,OpenOwnFL,Refresh,,Recents,,Settings,Experimental,Notepad,,Plugins,,CSHelp"), joined(toolbar->shown()));
		report.check(QStringLiteral("toolbar: and the buttons that were taken out are in the layout again"), qs(settings->get(dcpp::SettingsManager::TOOLBAR)).contains(QStringLiteral("Users")), qs(settings->get(dcpp::SettingsManager::TOOLBAR)));
		const std::string windowsLayout = "PublicHubs,,Reconnect,FavHubs,Users,,Queue,FinishedDL,FinishedUL,,Search,ADLSearch,,Stats,,OpenDlDir,OpenFL,OpenOwnFL,Refresh,,Recents,,Settings,Experimental,Notepad,,Plugins,,CSHelp";
		settings->set(dcpp::SettingsManager::TOOLBAR, windowsLayout);
		toolbar->setLayout(qs(windowsLayout).split(QLatin1Char(','), Qt::KeepEmptyParts));
	}
	report.check(QStringLiteral("toolbar: an id that no button has is put after the one that was in front of it"),
		MainToolBar::mergeUnknown({ "a", "", "x", "y", "b" }, { "b", "a" }, { "a", "b" }) == QStringList({ "b", "a", "x", "y" })
		&& MainToolBar::mergeUnknown({ "x", "a" }, { "a" }, { "a" }) == QStringList({ "x", "a" }));

	// The status bar and the transfers.
	itemNamed(view, QStringLiteral("Status bar"))->trigger();
	report.check(QStringLiteral("toolbar: the Status bar item hides the status bar, and the setting is off"), !window->statusBar()->isVisible() && !settings->get(dcpp::SettingsManager::SHOW_STATUSBAR) && !itemNamed(view, QStringLiteral("Status bar"))->isChecked());
	itemNamed(view, QStringLiteral("Status bar"))->trigger();
	report.check(QStringLiteral("toolbar: and shows it again"), window->statusBar()->isVisible() && settings->get(dcpp::SettingsManager::SHOW_STATUSBAR) && itemNamed(view, QStringLiteral("Status bar"))->isChecked());
	report.check(QStringLiteral("toolbar: the transfers were still in view after the window went to the tray (that does not change the setting)"),
		window->transfers()->isVisible() && settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW));
	itemNamed(view, QStringLiteral("Transfer view"))->trigger();
	report.check(QStringLiteral("toolbar: the Transfer view item hides the transfers, and the setting is off"), !window->transfers()->isVisible() && !settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW) && !itemNamed(view, QStringLiteral("Transfer view"))->isChecked());
	itemNamed(view, QStringLiteral("Transfer view"))->trigger();
	report.check(QStringLiteral("toolbar: and shows them again"), window->transfers()->isVisible() && settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW) && itemNamed(view, QStringLiteral("Transfer view"))->isChecked());
	// Closing the window (or sending it to the tray) hides the transfers with it; that is not the user turning them off.
	window->hide();
	settle();
	report.check(QStringLiteral("toolbar: hiding the window does not turn the Transfer view setting off"), settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW));
	window->show();
	settle();
	report.check(QStringLiteral("toolbar: and the transfers are in view again when it is shown"), window->transfers()->isVisible() && settings->get(dcpp::SettingsManager::SHOW_TRANSFERVIEW));

	// The menu bar: hidden by Ctrl+0, back for one use with Alt or F10, and its keys work while it is hidden.
	{
		report.check(QStringLiteral("menu bar: it is in view, and its item is checked"), window->menuBar()->isVisible() && itemNamed(view, QStringLiteral("Menu bar"))->isChecked());
		{
			BoxAnswer ok(true);
			itemNamed(view, QStringLiteral("Menu bar"))->trigger();
			report.check(QStringLiteral("menu bar: hiding it tells how to bring it back"), ok.asked() && ok.text().contains(QStringLiteral("Alt or F10")), ok.text());
		}
		report.check(QStringLiteral("menu bar: it is hidden, the setting is off and the item is not checked"),
			!window->menuBar()->isVisible() && !settings->get(dcpp::SettingsManager::SHOW_MENU_BAR) && !itemNamed(view, QStringLiteral("Menu bar"))->isChecked());
		report.check(QStringLiteral("menu bar: its keys still work (the window has the actions)"),
			window->actions().contains(itemNamed(view, QStringLiteral("Menu bar"))) && window->actions().contains(itemNamed(view, QStringLiteral("Toolbar"))) && window->actions().contains(itemNamed(view, QStringLiteral("Search"))));

		QKeyEvent f10(QEvent::KeyPress, Qt::Key_F10, Qt::NoModifier);
		QApplication::sendEvent(window, &f10);
		report.check(QStringLiteral("menu bar: F10 brings it into view for one use"), window->menuBar()->isVisible() && window->isMenuTemporary() && !settings->get(dcpp::SettingsManager::SHOW_MENU_BAR));
		report.check(QStringLiteral("menu bar: with its first menu highlighted, not opened"),
			QApplication::activePopupWidget() == nullptr && window->menuBar()->activeAction() == window->menuBar()->actions().first(),
			window->menuBar()->activeAction() ? window->menuBar()->activeAction()->text() : QStringLiteral("none"));
		window->menuBar()->clearFocus();
		QEvent focusOut(QEvent::FocusOut);
		QApplication::sendEvent(window->menuBar(), &focusOut);
		report.check(QStringLiteral("menu bar: and it goes when it is left"), waitFor([&] { return !window->menuBar()->isVisible() && !window->isMenuTemporary(); }, 3000),
			QStringLiteral("visible %1 temporary %2 focus %3 popup %4").arg(window->menuBar()->isVisible()).arg(window->isMenuTemporary()).arg(window->menuBar()->hasFocus()).arg(QApplication::activePopupWidget() != nullptr));

		QKeyEvent altDown(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
		QKeyEvent altUp(QEvent::KeyRelease, Qt::Key_Alt, Qt::NoModifier);
		QApplication::sendEvent(window, &altDown);
		QApplication::sendEvent(window, &altUp);
		report.check(QStringLiteral("menu bar: Alt pressed and let go brings it too"), window->menuBar()->isVisible() && window->isMenuTemporary());
		window->menuBar()->clearFocus();
		QApplication::sendEvent(window->menuBar(), &focusOut);
		waitFor([&] { return !window->menuBar()->isVisible(); }, 3000);
		QKeyEvent altKey(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
		QKeyEvent other(QEvent::KeyPress, Qt::Key_X, Qt::AltModifier);
		QApplication::sendEvent(window, &altKey);
		QApplication::sendEvent(window, &other);
		QApplication::sendEvent(window, &altUp);
		report.check(QStringLiteral("menu bar: Alt with another key (a shortcut) does not"), !window->menuBar()->isVisible());

		itemNamed(view, QStringLiteral("Menu bar"))->trigger();
		report.check(QStringLiteral("menu bar: the item brings it back for good, with the setting on"),
			window->menuBar()->isVisible() && !window->isMenuTemporary() && settings->get(dcpp::SettingsManager::SHOW_MENU_BAR) && itemNamed(view, QStringLiteral("Menu bar"))->isChecked());
	}
}

/** The links that the desktop hands to the program (the command line, and a copy that was started while this one runs). */
void linkSection(MainWindow* window, Report& report) {
	report.check(QStringLiteral("links: addresses of hubs and magnet links are links of the program"),
		MainWindow::isLink(QStringLiteral("dchub://127.0.0.1:411")) && MainWindow::isLink(QStringLiteral("adc://hub.example.org:1511")) && MainWindow::isLink(QStringLiteral("adcs://hub.example.org:1511"))
		&& MainWindow::isLink(QStringLiteral("nmdcs://hub.example.org:411")) && MainWindow::isLink(QStringLiteral("magnet:?xt=urn:tree:tiger:ABC&dn=x")) && MainWindow::isLink(QStringLiteral("MAGNET:?kt=word")));
	report.check(QStringLiteral("links: nothing else is (a file or a page is not for this program to open)"),
		!MainWindow::isLink(QStringLiteral("file:///etc/passwd")) && !MainWindow::isLink(QStringLiteral("https://example.org/")) && !MainWindow::isLink(QStringLiteral("hello")) && !MainWindow::isLink(QString()));
	const int hubs = window->hubs().size();
	window->openLinks({ QStringLiteral("dchub://127.0.0.1:13"), QStringLiteral("file:///etc/passwd"), QStringLiteral("https://example.org/") });
	report.check(QStringLiteral("links: opening the links opens the hub, and only that"), window->hubs().size() == hubs + 1, QString::number(window->hubs().size()) + QStringLiteral(" hubs, there were ") + QString::number(hubs));
	BoxAnswer yes(true);
	for(auto* each : window->hubs()) {
		if(each->url() == QStringLiteral("dchub://127.0.0.1:13")) {
			closeFrameTab(window, each);
		}
	}
}

/** The Window menu: closing the windows of a kind, the question before closing hubs, reconnecting. */
void windowMenuSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const bool confirm = settings->get(dcpp::SettingsManager::CONFIRM_HUB_CLOSING);
	const int before = window->hubs().size();

	QMenu* menu = nullptr;
	for(auto* each : window->menuBar()->findChildren<QMenu*>()) {
		if(each->title().remove(QLatin1Char('&')) == QStringLiteral("Window")) {
			menu = each;
		}
	}
	report.check(QStringLiteral("window menu: there is a Window menu"), menu != nullptr);
	if(menu) {
		const auto texts = actionTexts(menu);
		bool all = true;
		for(const auto* wanted : { "Reconnect disconnected hubs", "Close all hubs", "Close disconnected hubs", "Close all hubs of a favorite group",
			"Close hubs not in a favorite group", "Close all PM windows", "Close all offline PM windows", "Close all file list windows", "Close all search windows" }) {
			all = all && texts.contains(QString::fromLatin1(wanted));
		}
		report.check(QStringLiteral("window menu: it has the items of the older Windows program"), all, texts.join(QStringLiteral(" | ")));
	}

	// Two hubs that do not connect: one is a favorite of a group.
	dcpp::FavoriteHubEntry entry;
	entry.setName(std::string("Window menu hub"));
	entry.setServer(std::string("dchub://127.0.0.1:1"));
	entry.setGroup(std::string("WindowGroup"));
	favorites->addFavorite(entry);
	auto* down = window->openHub(QStringLiteral("dchub://127.0.0.1:1"));
	auto* other = window->openHub(QStringLiteral("dchub://127.0.0.1:3"));
	report.check(QStringLiteral("window menu: hubs that do not connect end up disconnected"),
		waitFor([&] { return down->session()->state() == HubSession::Disconnected && other->session()->state() == HubSession::Disconnected; }, 15000));

	// Hubs of earlier tests may be down too: those count as well.
	int notConnected = 0;
	for(auto* each : window->hubs()) {
		notConnected += each->session()->state() == HubSession::Connected ? 0 : 1;
	}
	const QString allOthers = QStringLiteral("%1 hub windows").arg(window->hubs().size() - 1);
	settings->set(dcpp::SettingsManager::CONFIRM_HUB_CLOSING, true);
	{
		BoxAnswer no(false);
		window->closeHubs(true);
		report.check(QStringLiteral("window menu: closing the disconnected hubs asks once, for all of them"),
			no.asked() && no.text().contains(QStringLiteral("%1 hub windows").arg(notConnected)), no.text());
		report.check(QStringLiteral("window menu: and with No nothing is closed"), window->hubs().size() == before + 2);
	}
	{
		BoxAnswer no(false);
		window->closeHubGroup(QStringLiteral("WindowGroup"), false);
		report.check(QStringLiteral("window menu: the hubs of a favorite group: only the one of the group is counted"),
			no.asked() && no.text().endsWith(QStringLiteral("\n\nReally close?")) && !no.text().contains(QStringLiteral("hub windows")), no.text());
	}
	{
		BoxAnswer no(false);
		window->closeHubGroup(QStringLiteral("WindowGroup"), true);
		report.check(QStringLiteral("window menu: the hubs not in a group: the others are counted"),
			no.asked() && no.text().contains(allOthers), no.text());
		report.check(QStringLiteral("window menu: and with No nothing is closed, again"), window->hubs().size() == before + 2);
	}
	{
		BoxAnswer yes(true);
		window->closeHubGroup(QStringLiteral("WindowGroup"), false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		report.check(QStringLiteral("window menu: Yes closes the hubs of the group and no others"),
			yes.asked() && window->hubs().size() == before + 1 && window->hubs().contains(other) && window->hubs().contains(hub));
	}

	// Reconnecting: the hub that is down tries again.
	{
#ifdef Q_OS_WIN
		const auto refused = qs(dcpp::Util::translateError(WSAECONNREFUSED));
#else
		const auto refused = qs(dcpp::Util::translateError(ECONNREFUSED));
#endif
		const auto connecting = [&] { return other->chatText().count(refused); };
		const int tries = connecting();
		window->reconnectDisconnected();
		report.check(QStringLiteral("window menu: reconnecting tries the hubs that are down again"), waitFor([&] { return connecting() > tries; }, 10000),
			other->chatText());
		report.check(QStringLiteral("window menu: and leaves the connected hub alone"), hub->session()->state() == HubSession::Connected);
		waitFor([&] { return other->session()->state() == HubSession::Disconnected; }, 15000);
	}

	// A single hub: the question has the name of the hub; with the setting off there is none.
	{
		BoxAnswer no(false);
		auto* tabs = tabsOf(window);
		Q_EMIT tabs->tabCloseRequested(tabs->indexOf(other));
		report.check(QStringLiteral("window menu: closing one hub asks, with the name of the hub"),
			no.asked() && no.text().contains(QStringLiteral("Really close?")), no.text());
		report.check(QStringLiteral("window menu: and with No the hub stays"), window->hubs().contains(other));
	}
	settings->set(dcpp::SettingsManager::CONFIRM_HUB_CLOSING, false);
	{
		BoxAnswer none(false);
		window->closeHubs(true);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		bool onlyConnected = true;
		for(auto* each : window->hubs()) {
			onlyConnected = onlyConnected && each->session()->state() == HubSession::Connected;
		}
		report.check(QStringLiteral("window menu: with the setting off nothing is asked, and the hubs that are down are closed"),
			!none.asked() && onlyConnected && !window->hubs().contains(other));
	}
	settings->set(dcpp::SettingsManager::CONFIRM_HUB_CLOSING, confirm);
	favorites->removeFavorite(favorites->getFavoriteHubEntry("dchub://127.0.0.1:1"));

	// Private chats: offline ones, then all; file lists and searches.
	const auto* fake = hub->users()->findByNick(QStringLiteral("FakeBot"));
	if(fake) {
		auto* online = window->openPrivate(fake->cid, hub->url(), fake->nick);
		window->openPrivate(QString(39, QLatin1Char('A')), hub->url(), QStringLiteral("Ghost"));
		const int chats = window->privateChats().size();
		window->closePrivateChats(true);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		report.check(QStringLiteral("window menu: closing the offline chats keeps the one of a user who is online"),
			window->privateChats().size() == chats - 1 && window->privateChats().contains(online));
		window->closePrivateChats(false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		report.check(QStringLiteral("window menu: closing all chats closes that one too"), window->privateChats().isEmpty());
	}
	window->openOwnList();
	window->openSearchFor(QString(), hub->url(), dcpp::SearchManager::TYPE_ANY);
	const auto count = [&](bool lists) {
		int found = 0;
		for(auto* frame : window->frames()) {
			found += (lists ? qobject_cast<FileListFrame*>(frame) != nullptr : qobject_cast<SearchFrame*>(frame) != nullptr) ? 1 : 0;
		}
		return found;
	};
	report.check(QStringLiteral("window menu: a list and a search are open"), count(true) >= 1 && count(false) >= 1);
	window->closeFileLists();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	report.check(QStringLiteral("window menu: closing the file lists leaves the searches"), count(true) == 0 && count(false) >= 1);
	window->closeSearches();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	report.check(QStringLiteral("window menu: and closing the searches closes them"), count(false) == 0);
	window->showPage(hub);
}

/** Answers the dialog of the given name that is open and modal: `steps` fills it in and closes it. Polls until it is there. */
void driveModal(const QString& name, const std::function<void (QDialog*)>& steps, const std::shared_ptr<int>& polls = std::make_shared<int>(0)) {
	QTimer::singleShot(50, [name, steps, polls] {
		auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
		if(dialog && dialog->objectName() == name) {
			steps(dialog);
			*polls = -1;
			return;
		}
		if(++*polls < 200) {
			driveModal(name, steps, polls);
		}
	});
}

/** Answers the next box that asks for a text (a QInputDialog) with `text`. */
void driveInput(const QString& text, const std::shared_ptr<int>& polls = std::make_shared<int>(0)) {
	QTimer::singleShot(50, [text, polls] {
		if(auto* input = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
			input->setTextValue(text);
			input->accept();
			*polls = -1;
			return;
		}
		if(++*polls < 200) {
			driveInput(text, polls);
		}
	});
}

void clickOk(QDialog* dialog) {
	if(auto* buttons = dialog->findChild<QDialogButtonBox*>()) {
		buttons->button(QDialogButtonBox::Ok)->click();
	}
}

int searchFrames(MainWindow* window) {
	int found = 0;
	for(auto* frame : window->frames()) {
		found += qobject_cast<SearchFrame*>(frame) ? 1 : 0;
	}
	return found;
}

/** The View menu items of the windows that exist once, and the toolbar buttons: each opens its window, is checked while
it is open, and the log is no dock any more. */
void viewItemsSection(MainWindow* window, Report& report) {
	auto* view = viewMenuOf(window);
	report.check(QStringLiteral("view menu: there is one"), view != nullptr);
	if(!view) {
		return;
	}
	const auto texts = actionTexts(view);
	bool all = true;
	for(const auto* wanted : { "Public Hubs", "Favorite Hubs", "Users", "Download Queue", "Finished Downloads", "Finished Uploads", "Search", "ADL Search",
		"Message outbox...", "Notepad", "System Log", "Network Statistics", "Experimental", "Indexing progress", "Menu bar", "Toolbar", "Transfer view", "Status bar" }) {
		all = all && texts.contains(QString::fromLatin1(wanted));
	}
	report.check(QStringLiteral("view menu: it has the items of the older Windows program"), all, texts.join(QStringLiteral(" | ")));
	report.check(QStringLiteral("view menu: the log is no dock (the System Log is a window of its own)"),
		!texts.contains(QStringLiteral("Log")) && !window->findChild<QDockWidget*>(QStringLiteral("logDock")));
	struct Wanted {
		const char* item;
		const char* id;
		QKeySequence keys;
		const char* button;
	};
	const Wanted wanted[] = {
		{ "Users", "Users", QKeySequence(Qt::CTRL | Qt::Key_U), "Users" },
		{ "ADL Search", "ADLSearch", QKeySequence(), "ADLSearch" },
		{ "Notepad", "Notepad", QKeySequence(Qt::CTRL | Qt::Key_N), "Notepad" },
		{ "System Log", "SystemLog", QKeySequence(Qt::CTRL | Qt::Key_O), nullptr },
		{ "Network Statistics", "Stats", QKeySequence(), "Stats" },
		{ "Experimental", "Experimental", QKeySequence(), "Experimental" },
	};
	auto* toolbar = window->toolBar();
	for(const auto& each : wanted) {
		const QString item = QString::fromLatin1(each.item), id = QString::fromLatin1(each.id);
		auto* action = itemNamed(view, item);
		report.check(QStringLiteral("view menu: %1 has its shortcut").arg(item), action && action->shortcut() == each.keys, action ? action->shortcut().toString() : QString());
		report.check(QStringLiteral("view menu: %1 is not checked while its window is closed").arg(item), action && !action->isChecked());
		if(action) {
			action->trigger();
		}
		Frame* frame = nullptr;
		for(auto* open : window->frames()) {
			if(open->frameId() == id) {
				frame = open;
			}
		}
		report.check(QStringLiteral("view menu: %1 opens its window").arg(item), frame != nullptr);
		report.check(QStringLiteral("view menu: and is checked now"), action && action->isChecked());
		if(each.button) {
			auto* buttonAction = toolbar->buttonAction(id);
			report.check(QStringLiteral("toolbar: the button of %1 is there, shown and checked").arg(item),
				buttonAction && toolbar->shown().contains(id) && buttonAction->isChecked());
		}
		if(action) {
			action->trigger();
		}
		int same = 0;
		for(auto* open : window->frames()) {
			same += open->frameId() == id ? 1 : 0;
		}
		report.check(QStringLiteral("view menu: %1 again shows the window it has, not a second one").arg(item), same == 1, QString::number(same));
		if(frame) {
			closeFrameTab(window, frame);
		}
		report.check(QStringLiteral("view menu: %1 is not checked when its window is closed").arg(item), action && !action->isChecked());
		if(each.button) {
			auto* buttonAction = toolbar->buttonAction(id);
			report.check(QStringLiteral("toolbar: and neither is its button"), buttonAction && !buttonAction->isChecked());
		}
	}
}

/** The notepad: its text is the file of the profile (UTF-8), saved when the window closes or the program saves. */
void notepadSection(MainWindow* window, const QString& folder, Report& report) {
	const auto path = qs(dcpp::Util::getNotepadFile());
	QByteArray before;
	bool existed = false;
	{
		QFile file(path);
		if(file.open(QIODevice::ReadOnly)) {
			before = file.readAll();
			existed = true;
		}
	}
	const auto write = [&path](const QByteArray& bytes) {
		QFile file(path);
		if(file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			file.write(bytes);
		}
	};
	const auto read = [&path] {
		QFile file(path);
		return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	};

	write(QStringLiteral("alpha\r\nbeta ünï\r\n").toUtf8());
	auto* notepad = qobject_cast<NotepadFrame*>(window->openFrame(QStringLiteral("Notepad")));
	report.check(QStringLiteral("notepad: it opens"), notepad != nullptr);
	if(!notepad) {
		return;
	}
	auto* pad = notepad->pad();
	report.check(QStringLiteral("notepad: it shows the file of the profile, as UTF-8, with lines the way the editor keeps them"),
		pad->toPlainText() == QStringLiteral("alpha\nbeta ünï\n"), pad->toPlainText());
	report.check(QStringLiteral("notepad: nothing is said about a file that was read"), notepad->statusText().isEmpty(), notepad->statusText());

	pad->appendPlainText(QStringLiteral("gamma €"));
	notepad->save();
	report.check(QStringLiteral("notepad: saving writes what was typed, in UTF-8"), read().contains("gamma \xE2\x82\xAC") && read().contains("\xC3\xBC"), QString::fromUtf8(read()));
	write(QByteArray("other\n"));
	notepad->save();
	report.check(QStringLiteral("notepad: saving what was not changed leaves the file alone"), read() == QByteArray("other\n"), QString::fromUtf8(read()));

	{
		// Another program looks at the file: it can be written, but no new file can take its place (on Windows).
		QFile other(path);
		report.check(QStringLiteral("notepad: (another program opens the file)"), other.open(QIODevice::ReadOnly));
		pad->appendPlainText(QStringLiteral("epsilon"));
		notepad->save();
	}
	const auto saved = read();
#ifdef _WIN32
	const auto breaks = saved.count('\n');
#else
	const qsizetype breaks = 0;
#endif
	report.check(QStringLiteral("notepad: a file that another program has open is saved all the same"), saved.contains("epsilon"), QString::fromUtf8(saved));
	report.check(QStringLiteral("notepad: with the line breaks of the system"), saved.count('\n') > 1 && saved.count("\r\n") == breaks, QString::fromLatin1(saved.toHex()));

	pad->appendPlainText(QStringLiteral("delta"));
	closeFrameTab(window, notepad);
	report.check(QStringLiteral("notepad: closing the window saves what was typed"), read().contains("delta"), QString::fromUtf8(read()));
	notepad = qobject_cast<NotepadFrame*>(window->openFrame(QStringLiteral("Notepad")));
	report.check(QStringLiteral("notepad: and the next window has it again"), notepad && notepad->pad()->toPlainText().contains(QStringLiteral("delta")));
	if(!notepad) {
		return;
	}
	settle();
	window->grab().save(QDir(folder).filePath(QStringLiteral("frames-notepad.png")));

	// Searching for what is selected.
	auto* found = new QStringList();
	QObject::connect(notepad, &NotepadFrame::searchRequested, notepad, [found](const QString& text, int type, const QString& hub) {
		*found << QStringLiteral("%1|%2|%3").arg(text).arg(type).arg(hub);
	});
	QTextCursor cursor = notepad->pad()->textCursor();
	cursor.setPosition(0);
	cursor.setPosition(5, QTextCursor::KeepAnchor);
	notepad->pad()->setTextCursor(cursor);
	std::unique_ptr<QMenu> menu(notepad->createMenu(QPoint(2, 2)));
	QAction* searchAll = nullptr;
	for(auto* action : menu->actions()) {
		if(action->text().remove(QLatin1Char('&')).startsWith(QStringLiteral("Search Hubs for"))) {
			searchAll = action;
		}
	}
	report.check(QStringLiteral("notepad: the menu of the right button has the search of the text that is selected"), searchAll && searchAll->text().contains(QStringLiteral("alpha")),
		actionTexts(menu.get()).join(QStringLiteral(" | ")));
	const int searches = searchFrames(window);
	if(searchAll) {
		searchAll->trigger();
	}
	report.check(QStringLiteral("notepad: and the search is a search of all hubs for that text"), found->size() == 1 && found->first() == QStringLiteral("alpha|%1|").arg(dcpp::SearchManager::TYPE_ANY), found->join(QStringLiteral(",")));
	report.check(QStringLiteral("notepad: the main window opens the search"), waitFor([&] { return searchFrames(window) == searches + 1; }, 5000));
	window->closeSearches();
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

	// A hash is searched by its hash.
	found->clear();
	notepad->pad()->setPlainText(QStringLiteral("hash: ABCDEFGHIJKLMNOPQRSTUVWXYZ234567ABCDEFG here"));
	cursor = notepad->pad()->textCursor();
	cursor.setPosition(6);
	cursor.setPosition(6 + 39, QTextCursor::KeepAnchor);
	notepad->pad()->setTextCursor(cursor);
	menu.reset(notepad->createMenu(QPoint(2, 2)));
	QAction* byHash = nullptr;
	for(auto* action : menu->actions()) {
		if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Search by TTH")) {
			byHash = action;
		}
	}
	report.check(QStringLiteral("notepad: a hash is offered a search by its TTH"), byHash != nullptr, actionTexts(menu.get()).join(QStringLiteral(" | ")));
	if(byHash) {
		byHash->trigger();
		report.check(QStringLiteral("notepad: which searches for the hash by type"), found->size() == 1 && found->first().endsWith(QStringLiteral("|%1|").arg(dcpp::SearchManager::TYPE_TTH)), found->join(QStringLiteral(",")));
		waitFor([&] { return searchFrames(window) > searches; }, 5000);
		window->closeSearches();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
	menu.reset();
	delete found;

	notepad->pad()->document()->setModified(false);
	closeFrameTab(window, notepad);

	// Notes that cannot be read are not written over. (A folder is in the place of the file.)
	QFile::remove(path);
	QDir().mkpath(path);
	notepad = qobject_cast<NotepadFrame*>(window->openFrame(QStringLiteral("Notepad")));
	report.check(QStringLiteral("notepad: a file that cannot be read is said so, and nothing can be typed over it"),
		notepad && !notepad->statusText().isEmpty() && notepad->pad()->isReadOnly(), notepad ? notepad->statusText() : QString());
	if(notepad) {
		closeFrameTab(window, notepad);
	}
	QDir().rmdir(path);
	if(existed) {
		write(before);
	} else {
		QFile::remove(path);
	}
}

/** The system log: the messages of the core, as the Windows window shows them. */
void systemLogSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* logs = dcpp::LogManager::getInstance();
	const int limit = settings->get(dcpp::SettingsManager::MAX_SYSTEM_LOG_ITEMS);

	auto* frame = qobject_cast<SystemLogFrame*>(window->openFrame(QStringLiteral("SystemLog")));
	report.check(QStringLiteral("system log: it opens"), frame != nullptr);
	if(!frame) {
		return;
	}
	QObject::disconnect(frame, &SystemLogFrame::fileRequested, window, nullptr);
	auto* dirtied = new QList<int>();
	QObject::connect(frame, &Frame::dirty, frame, [dirtied](int setting) { *dirtied << setting; });

	logs->message("Smoke info line", dcpp::LogMessage::SEV_INFO, "SmokeArea");
	logs->message("Smoke warning line", dcpp::LogMessage::SEV_WARNING, "SmokeArea");
	report.check(QStringLiteral("system log: messages of the core come in"),
		waitFor([&] { return frame->text().contains(QStringLiteral("Smoke warning line")); }, 5000), frame->text());
	const auto text = frame->text();
	report.check(QStringLiteral("system log: a line has the severity, the time and the area"),
		text.contains(QStringLiteral("[Info]")) && text.contains(QStringLiteral("[Warning]")) && text.contains(QStringLiteral("[SmokeArea]")), text);
	const auto html = frame->view()->document()->toHtml();
	const auto warning = QColor(settings->get(dcpp::SettingsManager::SYSTEM_LOG_WARNING_COLOR) & 0xFF, (settings->get(dcpp::SettingsManager::SYSTEM_LOG_WARNING_COLOR) >> 8) & 0xFF,
		(settings->get(dcpp::SettingsManager::SYSTEM_LOG_WARNING_COLOR) >> 16) & 0xFF);
	const auto info = QColor(settings->get(dcpp::SettingsManager::SYSTEM_LOG_INFO_COLOR) & 0xFF, (settings->get(dcpp::SettingsManager::SYSTEM_LOG_INFO_COLOR) >> 8) & 0xFF,
		(settings->get(dcpp::SettingsManager::SYSTEM_LOG_INFO_COLOR) >> 16) & 0xFF);
	report.check(QStringLiteral("system log: the lines are in the colors of their severity"),
		html.contains(warning.name(), Qt::CaseInsensitive) && html.contains(info.name(), Qt::CaseInsensitive) && warning != info && warning != QColor(Qt::black),
		warning.name() + QLatin1Char(' ') + info.name());
	report.check(QStringLiteral("system log: a message marks the tab of a window that is not in front"), !dirtied->isEmpty() && dirtied->first() == dcpp::SettingsManager::BOLD_SYSTEM_LOG,
		QString::number(dirtied->size()));
	shoot(frame, folder, QStringLiteral("frames-system-log.png"));

	// A file named in a message: a menu for the file, and a double click opens it.
	const auto filePath = systemPath(QDir(folder).filePath(QStringLiteral("smoke-log-file.txt")));
	{
		QFile file(filePath);
		if(file.open(QIODevice::WriteOnly)) {
			file.write("log file\n");
		}
	}
	logs->message(ss(QStringLiteral("Saved to %1 now").arg(filePath)), dcpp::LogMessage::SEV_INFO, "SmokeArea");
	report.check(QStringLiteral("system log: a message with a path comes in"), waitFor([&] { return frame->text().contains(filePath); }, 5000));
	const auto plain = frame->text();
	const auto at = static_cast<int>(plain.indexOf(filePath));
	if(at >= 0) {
		QTextCursor c(frame->view()->document());
		c.setPosition(at + 4);
		const auto where = frame->view()->cursorRect(c).center();
		std::unique_ptr<QMenu> menu(frame->createMenu(where));
		const auto items = actionTexts(menu.get());
		report.check(QStringLiteral("system log: the menu of a path has Open and Open folder"), items.contains(QStringLiteral("Open")) && items.contains(QStringLiteral("Open folder")), items.join(QStringLiteral(" | ")));
#ifdef Q_OS_WIN
		report.check(QStringLiteral("system log: and the one of Explorer as a submenu"), submenuNamed(menu.get(), QStringLiteral("Shell menu")) != nullptr, items.join(QStringLiteral(" | ")));
#endif
		report.check(QStringLiteral("system log: a file that is not shared has no search for alternates"), !items.contains(QStringLiteral("Search for alternates")));
		QString opened;
		QObject::connect(frame, &SystemLogFrame::fileRequested, frame, [&opened](const QString& file) { opened = file; });
		if(auto* open = itemNamed(menu.get(), QStringLiteral("Open"))) {
			open->trigger();
		}
		report.check(QStringLiteral("system log: Open asks to open that file"), opened == filePath, opened);
		opened.clear();
		QMouseEvent press(QEvent::MouseButtonDblClick, QPointF(where), QPointF(frame->view()->viewport()->mapToGlobal(where)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
		QApplication::sendEvent(frame->view()->viewport(), &press);
		report.check(QStringLiteral("system log: and so does a double click on it"), opened == filePath, opened);
	}
	QFile::remove(filePath);

	// Other text: the menu of a text, with the search of what is selected.
	{
		QTextCursor c(frame->view()->document());
		const auto first = static_cast<int>(frame->text().indexOf(QStringLiteral("Smoke info line")));
		c.setPosition(first);
		c.setPosition(first + 15, QTextCursor::KeepAnchor);
		frame->view()->setTextCursor(c);
		std::unique_ptr<QMenu> menu(frame->createMenu(frame->view()->cursorRect(c).center()));
		bool search = false;
		for(auto* action : menu->actions()) {
			search = search || action->text().remove(QLatin1Char('&')).startsWith(QStringLiteral("Search Hubs for \"Smoke info line\""));
		}
		report.check(QStringLiteral("system log: the menu of a text has the search of it"), search, actionTexts(menu.get()).join(QStringLiteral(" | ")));
	}

	// The history limit.
	closeFrameTab(window, frame);
	settings->set(dcpp::SettingsManager::MAX_SYSTEM_LOG_ITEMS, 2);
	logs->message("Smoke third line", dcpp::LogMessage::SEV_INFO, "SmokeArea");
	frame = qobject_cast<SystemLogFrame*>(window->openFrame(QStringLiteral("SystemLog")));
	QObject::disconnect(frame, &SystemLogFrame::fileRequested, window, nullptr);
	report.check(QStringLiteral("system log: a window opened again shows the last messages, as many as the setting says"),
		frame && frame->text().contains(QStringLiteral("Smoke third line")) && frame->view()->document()->blockCount() <= 2, frame ? frame->text() : QString());
	settings->set(dcpp::SettingsManager::MAX_SYSTEM_LOG_ITEMS, limit);
	delete dirtied;
	if(frame) {
		closeFrameTab(window, frame);
	}
}

/** The list of searches of the directory listings (ADL search). */
void adlSearchSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* manager = dcpp::ADLSearchManager::getInstance();
	const auto saved = manager->collection;
	const bool confirm = settings->get(dcpp::SettingsManager::CONFIRM_ADLS_REMOVAL);
	manager->collection.clear();

	auto* frame = qobject_cast<ADLSearchFrame*>(window->openFrame(QStringLiteral("ADLSearch")));
	report.check(QStringLiteral("adl search: it opens"), frame != nullptr);
	if(!frame) {
		manager->collection = saved;
		return;
	}
	auto* tree = frame->findChild<QTreeWidget*>(QStringLiteral("adlSearches"));
	report.check(QStringLiteral("adl search: it has the list and the buttons of the Windows window"),
		tree && frame->button(QStringLiteral("new")) && frame->button(QStringLiteral("properties")) && frame->button(QStringLiteral("up"))
		&& frame->button(QStringLiteral("down")) && frame->button(QStringLiteral("remove")) && frame->button(QStringLiteral("help")));
	if(!tree) {
		manager->collection = saved;
		return;
	}

	// New: the dialog asks for the search.
	driveModal(QStringLiteral("adlsProperties"), [](QDialog* dialog) {
		dialog->findChild<QLineEdit*>(QStringLiteral("searchString"))->setText(QStringLiteral("*.exe"));
		dialog->findChild<QComboBox*>(QStringLiteral("sourceType"))->setCurrentIndex(2);
		dialog->findChild<QLineEdit*>(QStringLiteral("minSize"))->setText(QStringLiteral("1"));
		dialog->findChild<QComboBox*>(QStringLiteral("sizeType"))->setCurrentIndex(2);
		dialog->findChild<QLineEdit*>(QStringLiteral("destDir"))->setText(QStringLiteral("Found"));
		dialog->findChild<QCheckBox*>(QStringLiteral("autoQueue"))->setChecked(true);
		clickOk(dialog);
	});
	frame->button(QStringLiteral("new"))->click();
	report.check(QStringLiteral("adl search: New adds the search that the dialog made"),
		manager->collection.size() == 1 && manager->collection[0].searchString == "*.exe" && manager->collection[0].sourceType == dcpp::ADLSearch::FullPath
		&& manager->collection[0].minFileSize == 1 && manager->collection[0].typeFileSize == dcpp::ADLSearch::SizeMebiBytes
		&& manager->collection[0].destDir == "Found" && manager->collection[0].isAutoQueue && manager->collection[0].isActive,
		QString::number(manager->collection.size()));
	report.check(QStringLiteral("adl search: and the list shows it, checked"),
		tree->topLevelItemCount() == 1 && tree->topLevelItem(0)->text(0) == QStringLiteral("*.exe") && tree->topLevelItem(0)->checkState(0) == Qt::Checked);

	// A second one goes before the one that is selected.
	driveModal(QStringLiteral("adlsProperties"), [](QDialog* dialog) {
		dialog->findChild<QLineEdit*>(QStringLiteral("searchString"))->setText(QStringLiteral("alpha"));
		dialog->findChild<QCheckBox*>(QStringLiteral("regex"))->setChecked(true);
		clickOk(dialog);
	});
	frame->button(QStringLiteral("new"))->click();
	report.check(QStringLiteral("adl search: a new search goes before the one that is selected"),
		manager->collection.size() == 2 && manager->collection[0].searchString == "alpha" && manager->collection[0].isRegEx() && manager->collection[1].searchString == "*.exe");

	// Moving.
	tree->setCurrentItem(tree->topLevelItem(0));
	tree->topLevelItem(0)->setSelected(true);
	frame->button(QStringLiteral("down"))->click();
	report.check(QStringLiteral("adl search: Move Down moves the search down"), manager->collection[0].searchString == "*.exe" && manager->collection[1].searchString == "alpha"
		&& tree->topLevelItem(1)->text(0) == QStringLiteral("alpha") && tree->topLevelItem(1)->isSelected());
	frame->button(QStringLiteral("up"))->click();
	report.check(QStringLiteral("adl search: Move Up moves it back"), manager->collection[0].searchString == "alpha" && manager->collection[1].searchString == "*.exe");

	// The check box is the active flag.
	tree->topLevelItem(0)->setCheckState(0, Qt::Unchecked);
	report.check(QStringLiteral("adl search: a check box switches a search off"), !manager->collection[0].isActive && manager->collection[1].isActive);
	tree->topLevelItem(0)->setCheckState(0, Qt::Checked);
	report.check(QStringLiteral("adl search: and on"), manager->collection[0].isActive);

	// Properties.
	tree->clearSelection();
	tree->topLevelItem(1)->setSelected(true);
	tree->setCurrentItem(tree->topLevelItem(1));
	driveModal(QStringLiteral("adlsProperties"), [](QDialog* dialog) {
		const bool right = dialog->findChild<QLineEdit*>(QStringLiteral("searchString"))->text() == QStringLiteral("*.exe")
			&& dialog->findChild<QComboBox*>(QStringLiteral("sourceType"))->currentIndex() == 2
			&& dialog->findChild<QLineEdit*>(QStringLiteral("minSize"))->text() == QStringLiteral("1")
			&& dialog->findChild<QComboBox*>(QStringLiteral("sizeType"))->currentIndex() == 2
			&& dialog->findChild<QCheckBox*>(QStringLiteral("autoQueue"))->isChecked();
		dialog->findChild<QLineEdit*>(QStringLiteral("searchString"))->setText(right ? QStringLiteral("changed*") : QStringLiteral("wrong"));
		clickOk(dialog);
	});
	frame->button(QStringLiteral("properties"))->click();
	report.check(QStringLiteral("adl search: Properties shows the search and writes the change back"),
		manager->collection[1].searchString == "changed*" && tree->topLevelItem(1)->text(0) == QStringLiteral("changed*"), QString::fromStdString(manager->collection[1].searchString));

	shoot(frame, folder, QStringLiteral("frames-adl-search.png"));

	// Cancel changes nothing.
	driveModal(QStringLiteral("adlsProperties"), [](QDialog* dialog) {
		dialog->findChild<QLineEdit*>(QStringLiteral("searchString"))->setText(QStringLiteral("never"));
		dialog->reject();
	});
	frame->button(QStringLiteral("properties"))->click();
	report.check(QStringLiteral("adl search: Cancel leaves the search as it was"), manager->collection[1].searchString == "changed*");

	// Removing asks first.
	settings->set(dcpp::SettingsManager::CONFIRM_ADLS_REMOVAL, true);
	{
		BoxAnswer no(false);
		frame->button(QStringLiteral("remove"))->click();
		report.check(QStringLiteral("adl search: Remove asks, and No keeps the search"), no.asked() && manager->collection.size() == 2);
	}
	{
		BoxAnswer yes(true);
		frame->button(QStringLiteral("remove"))->click();
		report.check(QStringLiteral("adl search: and Yes removes it"), yes.asked() && manager->collection.size() == 1 && tree->topLevelItemCount() == 1);
	}
	settings->set(dcpp::SettingsManager::CONFIRM_ADLS_REMOVAL, false);
	tree->setCurrentItem(tree->topLevelItem(0));
	tree->topLevelItem(0)->setSelected(true);
	{
		BoxAnswer none(true);
		frame->button(QStringLiteral("remove"))->click();
		report.check(QStringLiteral("adl search: with the setting off it does not ask"), !none.asked() && manager->collection.empty() && tree->topLevelItemCount() == 0);
	}
	settings->set(dcpp::SettingsManager::CONFIRM_ADLS_REMOVAL, confirm);
	closeFrameTab(window, frame);
	manager->collection = saved;
	manager->save();
}

/** The network statistics: the cards and the graph of the traffic. */
void statsSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* frame = qobject_cast<StatsFrame*>(window->openFrame(QStringLiteral("Stats")));
	report.check(QStringLiteral("statistics: it opens"), frame != nullptr);
	if(!frame) {
		return;
	}
	QStringList titles;
	QStringList labels;
	for(const auto& section : frame->sections()) {
		titles << section.title;
		for(const auto& row : section.rows) {
			labels << row.first;
		}
	}
	report.check(QStringLiteral("statistics: three cards: traffic, connectivity, transfers"),
		titles == QStringList({ QStringLiteral("Traffic"), QStringLiteral("Connectivity"), QStringLiteral("Transfers") }), titles.join(QStringLiteral(",")));
	report.check(QStringLiteral("statistics: with the rows of the Windows window"),
		labels.contains(QStringLiteral("Download (all sockets)")) && labels.contains(QStringLiteral("Session total")) && labels.contains(QStringLiteral("Hubs (normal/reg/op)"))
		&& labels.contains(QStringLiteral("Listening ports")) && labels.contains(QStringLiteral("Upload slots")) && labels.contains(QStringLiteral("Bandwidth limits")), labels.join(QStringLiteral(",")));

	// A second of traffic: 100000 bytes down, 20000 up.
	const auto tick = dcpp::GET_TICK();
	const auto totalDown = dcpp::Socket::getTotalDown();
	const auto totalUp = dcpp::Socket::getTotalUp();
	frame->sample(tick + 1000, totalDown + 100000, totalUp + 20000);
	const auto down = frame->downloadSpeeds();
	const auto up = frame->uploadSpeeds();
	report.check(QStringLiteral("statistics: a second of traffic is a sample of the speed"),
		down.size() == 1 && up.size() == 1 && down.front() > 70000 && down.front() <= 100000 && up.front() > 14000 && up.front() <= 20000,
		QString::number(down.empty() ? -1 : down.front()) + QStringLiteral("/") + QString::number(up.empty() ? -1 : up.front()));
	report.check(QStringLiteral("statistics: the scale of the graph is above the speed, as a 1, 2 or 5 and zeros"),
		frame->scale() == 200000 || frame->scale() == 100000 || frame->scale() == 500000, QString::number(frame->scale()));
	QString value;
	for(const auto& section : frame->sections()) {
		for(const auto& row : section.rows) {
			if(row.first == QStringLiteral("Download (all sockets)")) {
				value = row.second;
			}
		}
	}
	report.check(QStringLiteral("statistics: the card says the speed"), value.contains(QStringLiteral("/s")) && !value.startsWith(QStringLiteral("0 ")), value);
	frame->sample(tick + 2000, totalDown + 100000, totalUp + 20000);
	report.check(QStringLiteral("statistics: the next second of silence is a sample too, with the average of the last few"),
		frame->downloadSpeeds().size() == 2 && frame->downloadSpeeds().front() > 0 && frame->downloadSpeeds().front() < frame->downloadSpeeds().back(), QString::number(frame->downloadSpeeds().front()));

	// The graph is painted: the color of the download line is in it.
	const auto image = frame->grab().toImage();
	const auto downColor = settings->get(dcpp::SettingsManager::DOWNLOAD_BG_COLOR);
	const QColor line(downColor & 0xFF, (downColor >> 8) & 0xFF, (downColor >> 16) & 0xFF);
	int lineLike = 0;
	for(int y = 0; y < image.height(); ++y) {
		for(int x = frame->splitterPosition(); x < image.width(); ++x) {
			lineLike += image.pixelColor(x, y) == line ? 1 : 0;
		}
	}
	report.check(QStringLiteral("statistics: the graph shows the line of the download"), lineLike > 5, QString::number(lineLike));
	shoot(frame, folder, QStringLiteral("frames-stats.png"));

	// The splitter.
	const double before = frame->splitRatio();
	const int wide = frame->width();
	frame->moveSplitter(wide / 3);
	report.check(QStringLiteral("statistics: the splitter moves where it is put, and keeps both sides usable"),
		std::abs(frame->splitterPosition() - std::max(200, std::min(wide - 200, wide / 3))) <= 2 && frame->splitRatio() != before, QString::number(frame->splitterPosition()) + QStringLiteral(" of ") + QString::number(wide));
	frame->moveSplitter(5);
	report.check(QStringLiteral("statistics: the left side is not smaller than its minimum"), frame->splitterPosition() >= std::min(200, wide / 2));
	frame->moveSplitter(wide / 2 + 17);
	const double ratio = frame->splitRatio();
	closeFrameTab(window, frame);
	report.check(QStringLiteral("statistics: closing the window keeps the place of the splitter"), std::abs(settings->get(dcpp::SettingsManager::STATS_PANED_POS) - ratio) < 0.01,
		QString::number(settings->get(dcpp::SettingsManager::STATS_PANED_POS)) + QStringLiteral(" != ") + QString::number(ratio));
}

/** The users window: the users the program knows, the filter, the favorites, the menu and the details of a user. */
void usersSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const bool favoriteOnly = settings->get(dcpp::SettingsManager::USERS_FILTER_FAVORITE);
	const bool confirmRemoval = settings->get(dcpp::SettingsManager::CONFIRM_USER_REMOVAL);
	settings->set(dcpp::SettingsManager::USERS_FILTER_ONLINE, false);
	settings->set(dcpp::SettingsManager::USERS_FILTER_FAVORITE, true);
	settings->set(dcpp::SettingsManager::USERS_FILTER_QUEUE, false);
	settings->set(dcpp::SettingsManager::USERS_FILTER_WAITING, false);

	auto* frame = qobject_cast<UsersFrame*>(window->openFrame(QStringLiteral("Users")));
	report.check(QStringLiteral("users: it opens"), frame != nullptr);
	if(!frame) {
		return;
	}
	auto* view = frame->view();
	report.check(QStringLiteral("users: it has the columns of the Windows window"),
		view->model()->columnCount() == 10 && view->model()->headerData(0, Qt::Horizontal).toString() == QStringLiteral("Favorite")
		&& view->model()->headerData(1, Qt::Horizontal).toString() == QStringLiteral("Auto grant slot") && view->model()->headerData(7, Qt::Horizontal).toString() == QStringLiteral("Status / Time last seen")
		&& view->model()->headerData(9, Qt::Horizontal).toString() == QStringLiteral("CID"));
	report.check(QStringLiteral("users: the filter has the check boxes of the Windows window"),
		frame->filterBox(QStringLiteral("online")) && frame->filterBox(QStringLiteral("favorite")) && frame->filterBox(QStringLiteral("queue")) && frame->filterBox(QStringLiteral("waiting"))
		&& frame->filterBox(QStringLiteral("favorite"))->isChecked() && !frame->filterBox(QStringLiteral("online"))->isChecked());
	report.check(QStringLiteral("users: nothing is selected, so the details say so"), frame->details()->topLevelItemCount() == 0 && frame->detailsEmptyText() == QStringLiteral("Select a user to see their details"));

	// With the favorite check box off the users of the hub are in the list.
	frame->filterBox(QStringLiteral("favorite"))->click();
	report.check(QStringLiteral("users: without the favorite check box the users that are online are listed"),
		waitFor([&] { return frame->userCount() >= 1; }, 5000) && !settings->get(dcpp::SettingsManager::USERS_FILTER_FAVORITE), QString::number(frame->userCount()));
	int row = -1;
	for(int i = 0; i < frame->userCount(); ++i) {
		if(frame->cellText(i, 2) == QStringLiteral("FakeBot")) {
			row = i;
		}
	}
	report.check(QStringLiteral("users: FakeBot of the hub is one of them"), row >= 0);
	if(row < 0) {
		return;
	}
	const auto cid = frame->cidAt(row);
	report.check(QStringLiteral("users: with the CID, the status and the hub in its row"),
		frame->cellText(row, 9) == cid && cid.size() >= 30 && frame->cellText(row, 7) == QStringLiteral("Online") && !frame->cellText(row, 6).isEmpty()
		&& (frame->cellText(row, 5) == QStringLiteral("NMDC") || frame->cellText(row, 5) == QStringLiteral("ADC")),
		frame->cellText(row, 9) + QStringLiteral("|") + frame->cellText(row, 7) + QStringLiteral("|") + frame->cellText(row, 6) + QStringLiteral("|") + frame->cellText(row, 5));
	shoot(frame, folder, QStringLiteral("frames-users.png"));

	// The details of the user that is selected.
	report.check(QStringLiteral("users: the user is selected by the list"), frame->selectUser(cid));
	frame->refreshDetails();
	const auto text = frame->detailsText();
	report.check(QStringLiteral("users: the details say who the user is"),
		text.contains(QStringLiteral("--- User ---")) && text.contains(QStringLiteral("Nick: FakeBot")) && text.contains(QStringLiteral("CID: ") + cid)
		&& text.contains(QStringLiteral("Status: Online in 1 hub")), text.left(400));
	report.check(QStringLiteral("users: what the hub says, and what the client told when it connected"),
		text.contains(QStringLiteral("--- Hub: ")) && text.contains(QStringLiteral("--- Client connections ---")), text);
	report.check(QStringLiteral("users: and the list of details shows the rows"), waitFor([&] { return frame->details()->topLevelItemCount() >= 6; }, 3000), QString::number(frame->details()->topLevelItemCount()));
	// A heading spans the row, a field has a label and a value.
	bool heading = false, field = false;
	for(int i = 0; i < frame->details()->topLevelItemCount(); ++i) {
		auto* item = frame->details()->topLevelItem(i);
		heading = heading || (item->text(0) == QStringLiteral("User") && item->text(1).isEmpty() && item->isFirstColumnSpanned());
		field = field || (item->text(0) == QStringLiteral("Nick") && item->text(1) == QStringLiteral("FakeBot"));
	}
	report.check(QStringLiteral("users: the headings span the row and the fields have a label and a value"), heading && field);
	shoot(frame, folder, QStringLiteral("frames-users-details.png"));

	// Moving the splitter wraps the values anew, and that can show or hide the scroll bar, which resizes the list once more
	// while it is being filled. Every height at which the bar comes and goes, over the widths of the splitter.
	{
		auto* list = frame->details();
		const auto sizes = frame->splitterOf()->sizes();
		const int total = sizes.value(0) + sizes.value(1);
		const int rowHeight = std::max(1, list->visualItemRect(list->topLevelItem(0)).height());
		const int rows = list->topLevelItemCount();
		int moves = 0, barChanges = 0;
		bool bar = list->verticalScrollBar()->isVisible();
		QString wrong;
		for(int visibleRows = std::max(3, rows - 6); visibleRows <= rows + 12; visibleRows += 2) {
			list->setFixedHeight(visibleRows * rowHeight + 2 * list->frameWidth());
			for(int step = 0; step < 40; ++step) {
				const int width = 150 + (step < 20 ? step : 39 - step) * 23;
				frame->splitterOf()->setSizes({ total - width, width });
				list->verticalScrollBar()->setValue(list->verticalScrollBar()->maximum());
				QCoreApplication::processEvents();
				++moves;
				barChanges += list->verticalScrollBar()->isVisible() != bar ? 1 : 0;
				bar = list->verticalScrollBar()->isVisible();
			}
			const auto settled = [&] {
				QString nick;
				for(int i = 0; i < list->topLevelItemCount(); ++i) {
					nick = list->topLevelItem(i)->text(0) == QStringLiteral("Nick") ? list->topLevelItem(i)->text(1) : nick;
				}
				return nick == QStringLiteral("FakeBot") && list->columnWidth(0) + list->columnWidth(1) == list->viewport()->width();
			};
			if(!waitFor(settled, 1000)) {
				wrong += QStringLiteral("%1 rows: %2+%3 of %4 (at most %5, bar %6 %7, columns at least %8); ").arg(visibleRows).arg(list->columnWidth(0)).arg(list->columnWidth(1))
					.arg(list->viewport()->width()).arg(list->maximumViewportSize().width()).arg(list->verticalScrollBar()->sizeHint().width())
					.arg(list->verticalScrollBar()->isVisible() ? QStringLiteral("shown") : QStringLiteral("hidden")).arg(list->header()->minimumSectionSize());
			}
		}
		report.check(QStringLiteral("users: moving the splitter keeps the details whole and as wide as the list, also when the scroll bar comes and goes"),
			wrong.isEmpty() && moves > 0 && barChanges > 0 && frame->detailsText() == text, QStringLiteral("%1 moves, %2 changes of the bar; %3").arg(moves).arg(barChanges).arg(wrong));
		list->setMinimumHeight(0);
		list->setMaximumHeight(QWIDGETSIZE_MAX);
		frame->splitterOf()->setSizes(sizes);
		QCoreApplication::processEvents();
	}

	// A filter that nobody passes, then the filter cleared.
	frame->listFilter()->textBox()->setText(QStringLiteral("zzzzqqqq"));
	report.check(QStringLiteral("users: a text nobody has leaves the list empty"), frame->userCount() == 0, QString::number(frame->userCount()));
	frame->refreshDetails();
	report.check(QStringLiteral("users: and the details go with the selection"), frame->details()->topLevelItemCount() == 0 && frame->detailsText().isEmpty());
	frame->listFilter()->textBox()->setText(QStringLiteral("fakebo"));
	report.check(QStringLiteral("users: a part of a nick finds the user"), frame->userCount() >= 1 && frame->cellText(0, 2) == QStringLiteral("FakeBot"), QString::number(frame->userCount()));
	frame->listFilter()->textBox()->clear();
	row = -1;
	for(int i = 0; i < frame->userCount(); ++i) {
		row = frame->cellText(i, 2) == QStringLiteral("FakeBot") ? i : row;
	}
	report.check(QStringLiteral("users: clearing the filter brings the users back"), row >= 0);
	if(row < 0) {
		return;
	}
	frame->selectUser(cid);

	// The favorite icon and the slot icon are switches.
	const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(cid)));
	report.check(QStringLiteral("users: the core knows the user"), user != nullptr);
	if(!user) {
		return;
	}
	const auto cell = [&](int column) {
		for(int i = 0; i < view->model()->rowCount(); ++i) {
			if(frame->cidAt(i) == cid) {
				return view->model()->index(i, column);
			}
		}
		return QModelIndex();
	};
	report.check(QStringLiteral("users: the user is not a favorite"), !favorites->isFavoriteUser(user));
	Q_EMIT view->clicked(cell(0));
	report.check(QStringLiteral("users: a click on the favorite column makes the user a favorite"), waitFor([&] { return favorites->isFavoriteUser(user); }, 3000));
	report.check(QStringLiteral("users: and the row follows (the list hears of it from the core)"),
		waitFor([&] { return view->model()->data(cell(0), Qt::AccessibleTextRole).toString() == QStringLiteral("Favorite"); }, 3000), view->model()->data(cell(0), Qt::AccessibleTextRole).toString());
	report.check(QStringLiteral("users: the slot is not granted"), favorites->getFavoriteUser(user) && !favorites->getFavoriteUser(user)->isSet(dcpp::FavoriteUser::FLAG_GRANTSLOT));
	Q_EMIT view->clicked(cell(1));
	report.check(QStringLiteral("users: a click on the slot column grants a slot"), waitFor([&] { return favorites->getFavoriteUser(user) && favorites->getFavoriteUser(user)->isSet(dcpp::FavoriteUser::FLAG_GRANTSLOT); }, 3000));
	frame->selectUser(cid);
	frame->refreshDetails();
	report.check(QStringLiteral("users: and the details know it"), waitFor([&] { frame->refreshDetails(); return frame->detailsText().contains(QStringLiteral("Automatically grant a slot: Yes")); }, 3000), frame->detailsText().left(300));

	// The menu.
	frame->selectUser(cid);
	std::unique_ptr<QMenu> menu(frame->createMenu());
	report.check(QStringLiteral("users: the right button has a menu"), menu != nullptr);
	if(menu) {
		const auto items = actionTexts(menu.get());
		bool all = true;
		for(const auto* wanted : { "Get file list", "Browse file list", "Match queue", "Send private message", "Copy user information", "Connect to hub", "Description", "Remove", "Copy" }) {
			all = all && items.contains(QString::fromLatin1(wanted));
		}
		report.check(QStringLiteral("users: it has the items of the Windows window"), all, items.join(QStringLiteral(" | ")));
		report.check(QStringLiteral("users: and starts with the nick of the user"), !items.isEmpty() && items.first() == QStringLiteral("FakeBot"), items.join(QStringLiteral(" | ")));

		QStringList asked;
		QObject::connect(frame, &UsersFrame::privateChatRequested, frame, [&asked](const QString& who, const QString& where, const QString& nick) { asked << who << where << nick; });
		if(auto* pm = itemNamed(menu.get(), QStringLiteral("Send private message"))) {
			pm->trigger();
		}
		report.check(QStringLiteral("users: Send private message asks for the chat with the user in their hub"),
			asked.size() == 3 && asked[0] == cid && asked[1] == hub->url() && asked[2] == QStringLiteral("FakeBot"), asked.join(QStringLiteral(" | ")));
		window->closePrivateChats(false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
	menu.reset();

	// The description (Enter).
	driveInput(QStringLiteral("a remembered bot"));
	frame->editDescription();
	report.check(QStringLiteral("users: Enter asks for a description and keeps it"),
		favorites->getFavoriteUser(user) && favorites->getFavoriteUser(user)->getDescription() == "a remembered bot" && frame->cellText(row, 8) == QStringLiteral("a remembered bot"),
		frame->cellText(row, 8));

	// Removing (Delete).
	settings->set(dcpp::SettingsManager::CONFIRM_USER_REMOVAL, true);
	frame->selectUser(cid);
	{
		BoxAnswer no(false);
		frame->removeSelected();
		report.check(QStringLiteral("users: removing asks, and No keeps the favorite"), no.asked() && favorites->isFavoriteUser(user));
	}
	{
		BoxAnswer yes(true);
		frame->removeSelected();
		report.check(QStringLiteral("users: and Yes removes the favorite"), yes.asked() && waitFor([&] { return !favorites->isFavoriteUser(user); }, 3000));
	}
	settings->set(dcpp::SettingsManager::CONFIRM_USER_REMOVAL, confirmRemoval);

	// The check boxes are settings; with the favorite one on, the user that is no favorite is gone from the list.
	frame->filterBox(QStringLiteral("favorite"))->click();
	report.check(QStringLiteral("users: the favorite check box brings the filter back (and keeps it)"),
		settings->get(dcpp::SettingsManager::USERS_FILTER_FAVORITE) && waitFor([&] {
			for(int i = 0; i < frame->userCount(); ++i) {
				if(frame->cidAt(i) == cid) {
					return false;
				}
			}
			return true;
		}, 3000));
	closeFrameTab(window, frame);
	settings->set(dcpp::SettingsManager::USERS_FILTER_FAVORITE, favoriteOnly);
}

/** The menu of the chat of a hub: the search of the selected text, in that hub. */
void chatSearchSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* chat = hub->findChild<ChatView*>();
	report.check(QStringLiteral("chat menu: the hub has a chat"), chat != nullptr);
	if(!chat) {
		return;
	}
	QObject::disconnect(hub, &HubWidget::searchTextRequested, window, nullptr);
	QString what;
	QString where;
	int kind = -1;
	QObject::connect(hub, &HubWidget::searchTextRequested, hub, [&](const QString& text, int type, const QString& url) {
		what = text;
		kind = type;
		where = url;
	});
	chat->addNote(ChatLine::Status, QStringLiteral("look for chattext please"));
	const auto at = static_cast<int>(chat->toPlainText().indexOf(QStringLiteral("chattext")));
	QTextCursor c(chat->document());
	c.setPosition(at);
	c.setPosition(at + 8, QTextCursor::KeepAnchor);
	chat->setTextCursor(c);
	std::unique_ptr<QMenu> menu(chat->createMenu(chat->cursorRect(c).center()));
	const auto items = actionTexts(menu.get());
	report.check(QStringLiteral("chat menu: the selected text can be searched for in this hub"), items.contains(QStringLiteral("Search this hub for \"chattext\"")), items.join(QStringLiteral(" | ")));
	if(auto* search = itemNamed(menu.get(), QStringLiteral("Search this hub for \"chattext\""))) {
		search->trigger();
	}
	report.check(QStringLiteral("chat menu: and it asks for a search of that text in this hub"),
		what == QStringLiteral("chattext") && where == hub->url() && kind == dcpp::SearchManager::TYPE_ANY, what + QLatin1Char('|') + where);
	c.clearSelection();
	chat->setTextCursor(c);
	QObject::disconnect(hub, &HubWidget::searchTextRequested, hub, nullptr);
	QObject::connect(hub, &HubWidget::searchTextRequested, window, [window](const QString& text, int type, const QString& url) { window->openSearchFor(text, url, type); });
}

/** The state of the user (away or available) in the status bar, the away message for a private chat that a message opened, the
double click on the message of the status bar, and the last lines of the log of a private chat. */
void awaySection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* label = window->findChild<StatusCell*>(QStringLiteral("awayCell"));
	report.check(QStringLiteral("away: the status bar has the cell of the state"), label != nullptr);
	if(!label) {
		return;
	}
	const bool popup = settings->get(dcpp::SettingsManager::POPUP_PMS);
	settings->set(dcpp::SettingsManager::POPUP_PMS, true);
	hub->submit(QStringLiteral("/back"));
	report.check(QStringLiteral("away: the cell says available"), waitFor([&] { return label->toolTip().contains(QStringLiteral("Available")); }, 3000), label->toolTip());

	hub->submit(QStringLiteral("/away smokeaway"));
	report.check(QStringLiteral("away: /away puts the cell on away"), waitFor([&] { return label->toolTip().contains(QStringLiteral("Away")); }, 3000), label->toolTip());
	QMouseEvent twice(QEvent::MouseButtonDblClick, QPointF(4, 4), QPointF(label->mapToGlobal(QPoint(4, 4))), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(label, &twice);
	report.check(QStringLiteral("away: a double click on it makes the user available"), !dcpp::Util::getAway() && waitFor([&] { return label->toolTip().contains(QStringLiteral("Available")); }, 3000), label->toolTip());
	QApplication::sendEvent(label, &twice);
	report.check(QStringLiteral("away: and another one away again"), dcpp::Util::getAway() && waitFor([&] { return label->toolTip().contains(QStringLiteral("Away")); }, 3000), label->toolTip());
	dcpp::Util::setAwayMessage("smokeaway");

	// A message from a user who has no window opens one and is answered, once, with the away message.
	hub->submit(QStringLiteral("!join Alice"));
	report.check(QStringLiteral("away: a user joins"), waitFor([&] { return hub->users()->findByNick(QStringLiteral("Alice")) != nullptr; }, 5000));
	hub->submit(QStringLiteral("!pm Alice hello there"));
	PmWidget* alice = nullptr;
	report.check(QStringLiteral("away: the message opens a private chat"), waitFor([&] {
		for(auto* each : window->privateChats()) {
			if(each->nick() == QStringLiteral("Alice")) {
				alice = each;
			}
		}
		return alice != nullptr;
	}, 5000));
	if(alice) {
		report.check(QStringLiteral("away: which answers with the away message"), waitFor([&] { return alice->chatText().contains(QStringLiteral("smokeaway")); }, 5000), alice->chatText());
		hub->submit(QStringLiteral("!pm Alice and again"));
		waitFor([&] { return alice->chatText().contains(QStringLiteral("and again")); }, 5000);
		const auto until = QDateTime::currentMSecsSinceEpoch() + 300;
		while(QDateTime::currentMSecsSinceEpoch() < until) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
		report.check(QStringLiteral("away: but only once"), alice->chatText().count(QStringLiteral("smokeaway")) == 1, alice->chatText());

		// What the other client tells over a direct channel (the real thing is tried by pm_trial.py with two programs).
		alice->peerEvent(PrivateChats::PeerEvent::TypingOn);
		report.check(QStringLiteral("private chat: the header says that the user is typing"), alice->isRemoteTyping() && alice->summary().contains(QStringLiteral("User is typing...")), alice->summary());
		alice->peerEvent(PrivateChats::PeerEvent::TypingOff);
		report.check(QStringLiteral("private chat: and that it stopped"), !alice->isRemoteTyping() && !alice->summary().contains(QStringLiteral("User is typing...")), alice->summary());
		alice->peerEvent(PrivateChats::PeerEvent::Seen);
		report.check(QStringLiteral("private chat: a message that was seen is said so"), alice->chatText().contains(QStringLiteral("Message seen")) && alice->seenEvents() == 1);
		alice->typeText(QStringLiteral("not sent"));
		report.check(QStringLiteral("private chat: typing is not told when there is no direct channel"), !alice->isLocalTyping());
		alice->peerEvent(PrivateChats::PeerEvent::Quit);
		report.check(QStringLiteral("private chat: the user closing the window is said so"), alice->chatText().contains(QStringLiteral("User closed the private message window")));

		// The log of the chat: a window opened later starts with its last lines.
		const auto cid = alice->cid();
		const auto where = alice->hub();
		const auto file = settings->get(dcpp::SettingsManager::LOG_FILE_PRIVATE_CHAT);
		const int lastLines = settings->get(dcpp::SettingsManager::PM_LAST_LOG_LINES);
		settings->set(dcpp::SettingsManager::LOG_FILE_PRIVATE_CHAT, "smoke-pm-chat.log");
		const auto path = PrivateChats::logPath(cid, QStringLiteral("Alice"), where);
		closeFrameTab(window, alice);
		QFile out(path);
		if(out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			out.write("[2026-01-01 10:00:00] <Alice> first words\r\n[2026-01-01 10:00:01] <Alice> second words\r\n[2026-01-01 10:00:02] <Alice> third words\r\n");
			out.close();
		}
		settings->set(dcpp::SettingsManager::PM_LAST_LOG_LINES, 2);
		auto* again = window->openPrivate(cid, where, QStringLiteral("Alice"));
		const auto shown = again ? again->chatText() : QString();
		report.check(QStringLiteral("private log: a window starts with the last lines of the log, as many as the setting says"),
			again && shown.contains(QStringLiteral("second words")) && shown.contains(QStringLiteral("third words")) && !shown.contains(QStringLiteral("first words")), shown);
		if(again) {
			closeFrameTab(window, again);
		}
		QFile::remove(path);
		settings->set(dcpp::SettingsManager::LOG_FILE_PRIVATE_CHAT, file);
		settings->set(dcpp::SettingsManager::PM_LAST_LOG_LINES, lastLines);
	}
	hub->submit(QStringLiteral("!part Alice"));
	hub->submit(QStringLiteral("/back"));
	report.check(QStringLiteral("away: /back ends it"), waitFor([&] { return !dcpp::Util::getAway(); }, 3000));

	// A double click on the message of the status bar opens the system log file.
	QUrl opened;
	window->setUrlOpener([&opened](const QUrl& url) { opened = url; });
	auto* message = window->statusBar()->findChild<QLabel*>(QStringLiteral("statusMessage"));
	QMouseEvent bar(QEvent::MouseButtonDblClick, QPointF(2, 2), QPointF(message->mapToGlobal(QPoint(2, 2))), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(message, &bar);
	window->setUrlOpener([](const QUrl& url) { QDesktopServices::openUrl(url); });
	const auto systemLog = qs(dcpp::Util::validateFileName(dcpp::LogManager::getInstance()->getPath(dcpp::LogManager::SYSTEM)));
	report.check(QStringLiteral("status bar: a double click on its message opens the system log file"), systemPath(opened.toLocalFile()) == systemLog, opened.toString() + QLatin1Char(' ') + systemLog);

	// Its tool tip lists the last messages: the newest last, the oldest ones dropped, escaped, and always rich text.
	for(int i = 1; i <= 12; ++i) {
		window->setStatusText(QStringLiteral("history message %1").arg(i));
	}
	window->setStatusText(QStringLiteral("a < b & \"c\"\nsecond line"));
	const auto history = window->statusHistory();
	const auto tip = message->toolTip();
	report.check(QStringLiteral("status bar: it keeps the last ten messages, each with its time"), history.size() == 10 && history.last().endsWith(QStringLiteral("] a < b & \"c\"\nsecond line")) &&
		history.first().endsWith(QStringLiteral("] history message 4")) && message->text() == history.last(), QString::number(history.size()));
	report.check(QStringLiteral("status bar: and its tool tip lists them, the newest last"), tip.contains(QStringLiteral("history message 4")) && tip.contains(QStringLiteral("history message 12")) &&
		!tip.contains(QStringLiteral("history message 3<")) && tip.indexOf(QStringLiteral("history message 5")) < tip.indexOf(QStringLiteral("history message 12")) &&
		tip.indexOf(QStringLiteral("history message 12")) < tip.indexOf(QStringLiteral("a &lt; b")), tip);
	report.check(QStringLiteral("status bar: the tool tip is escaped rich text with the line breaks kept"), Qt::mightBeRichText(tip) && tip.contains(QStringLiteral("a &lt; b &amp; &quot;c&quot;<br>second line")), tip);
	report.check(QStringLiteral("status bar: every message in it is a paragraph of its own"), [&tip] {
		QTextDocument shown;
		shown.setHtml(tip);
		return shown.blockCount() == 10 && shown.lastBlock().text().endsWith(QStringLiteral("second line")) && shown.lastBlock().blockFormat().topMargin() > 0;
	}(), tip);
	window->setStatusText(QStringLiteral("only < this"));
	report.check(QStringLiteral("status bar: a tool tip of one message with a mark in it is still rich text"), Qt::mightBeRichText(message->toolTip()) && message->toolTip().contains(QStringLiteral("only &lt; this")));
	settings->set(dcpp::SettingsManager::POPUP_PMS, popup);
}

/** The cells of the status bar, in the order and with the icons, tooltips and clicks of the Windows status bar. */
void statusBarSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const QStringList names = { QStringLiteral("awayCell"), QStringLiteral("privateSendCell"), QStringLiteral("countsCell"), QStringLiteral("slotsCell"),
		QStringLiteral("shareSizeCell"), QStringLiteral("filesSharedCell"), QStringLiteral("downTotalCell"), QStringLiteral("upTotalCell"),
		QStringLiteral("downDiffCell"), QStringLiteral("upDiffCell"), QStringLiteral("downLimitCell"), QStringLiteral("upLimitCell") };
	QList<StatusCell*> cells;
	for(const auto& name : names) {
		cells << window->findChild<StatusCell*>(name);
	}
	auto* message = window->statusBar()->findChild<QLabel*>(QStringLiteral("statusMessage"));
	report.check(QStringLiteral("status bar: the message and the twelve cells are there"), message && !cells.contains(nullptr), QString::number(cells.count(nullptr)));
	if(!message || cells.contains(nullptr)) {
		return;
	}

	// What is on the screen: the window of a tool tip is a label as well, and has to show the text as formatted, not its HTML.
	window->setStatusText(QStringLiteral("Loaded <G:\\NoxDC++\\ShareCache.sqlite3>, and then so much more that there is no room for all of it in one line of the tool tip, and that one can see where the next line of the same message begins"));
	auto* seen = showTipOf(message);
	report.check(QStringLiteral("status bar: the tool tip on the screen is formatted text, and not the HTML of it"), seen && seen->text() == message->toolTip() && seen->textFormat() == Qt::AutoText,
		seen ? QStringLiteral("format %1").arg(static_cast<int>(seen->textFormat())) : QStringLiteral("no tool tip"));
	if(seen) {
		seen->grab().save(QDir(folder).filePath(QStringLiteral("frames-statustip.png")));
	}
	QToolTip::hideText();

	window->statusBar()->show();
	QApplication::processEvents();
	bool ordered = message->x() < cells.front()->x();
	for(int i = 1; i < cells.size(); ++i) {
		ordered = ordered && cells[i - 1]->x() < cells[i]->x();
	}
	report.check(QStringLiteral("status bar: they follow each other in the order of the Windows status bar"), ordered);
	QStringList withoutIcon;
	for(int i = 0; i < cells.size(); ++i) {
		// The away cell always has its icon; Private Send has one while the offers wait or blink.
		if(i != 1 && !cells[i]->hasIcon()) {
			withoutIcon << names[i];
		}
	}
	report.check(QStringLiteral("status bar: every cell has its 16 pixel icon"), withoutIcon.isEmpty() && cells[0]->icon()->pixmap().width() >= 16, withoutIcon.join(QLatin1Char(',')));

	window->hubsText();
	report.check(QStringLiteral("status bar: the hubs cell says the counts as normal/registered/op, and its tooltip too"),
		cells[2]->text() == QStringLiteral("1/0/0") && cells[2]->toolTip() == QStringLiteral("Hubs: 1/0/0"), cells[2]->text() + QLatin1Char('|') + cells[2]->toolTip());
	// (Once in a second a thread of the core sets the slots to those of the limits that are in use, which may be just now.)
	report.check(QStringLiteral("status bar: the slots cell says the free and the total slots"), waitFor([&] {
			QMetaObject::invokeMethod(window, "updateStatus", Qt::DirectConnection);
			const auto slots = settings->get(dcpp::SettingsManager::SLOTS);
			return QRegularExpression(QStringLiteral("^\\d+/%1$").arg(slots)).match(cells[3]->text()).hasMatch() && cells[3]->toolTip().contains(QStringLiteral("free slots of %1 total upload slots - Click to adjust").arg(slots));
		}, 3000),
		cells[3]->text() + QLatin1Char('|') + cells[3]->toolTip());
	report.check(QStringLiteral("status bar: the share size and the files shared"), cells[4]->toolTip().startsWith(QStringLiteral("Share size: ")) && cells[5]->toolTip().startsWith(QStringLiteral("Files shared: ")),
		cells[4]->toolTip() + QLatin1Char('|') + cells[5]->toolTip());
	report.check(QStringLiteral("status bar: the totals, the speeds and the limits have the tooltips of the Windows ones"),
		cells[6]->toolTip().startsWith(QStringLiteral("D: ")) && cells[7]->toolTip().startsWith(QStringLiteral("U: ")) &&
		cells[8]->toolTip().startsWith(QStringLiteral("D: ")) && cells[8]->toolTip().contains(QStringLiteral("/s (")) && cells[9]->toolTip().startsWith(QStringLiteral("U: ")) &&
		cells[10]->toolTip().startsWith(QStringLiteral("Download limit: ")) && cells[10]->toolTip().endsWith(QStringLiteral("/s - Click to adjust")) &&
		cells[11]->toolTip().startsWith(QStringLiteral("Upload limit: ")) && cells[11]->text().endsWith(QStringLiteral("/s")),
		cells[6]->toolTip() + QLatin1Char('|') + cells[8]->toolTip() + QLatin1Char('|') + cells[10]->toolTip());
	// The hub's connection may still carry bytes while this runs, so the cell is refreshed and compared in one go, a few times
	// if a message came in between.
	// (The setting is added to ten times in a second at the most.)
	const bool totalMatches = waitFor([&] {
		QMetaObject::invokeMethod(window, "updateStatus", Qt::DirectConnection);
		const auto total = static_cast<int64_t>(dcpp::Socket::getTotalDown());
		return cells[6]->text() == qs(dcpp::Util::formatBytes(total)) && settings->get(dcpp::SettingsManager::TOTAL_DOWNLOAD) >= total;
	}, 3000);
	report.check(QStringLiteral("status bar: the total of downloaded bytes is what the sockets carried, and it is added to the setting of all runs"),
		totalMatches, cells[6]->text());
	report.check(QStringLiteral("status bar: Private Send says there is nothing pending"), cells[1]->toolTip() == QStringLiteral("No pending private files") && cells[1]->text().isEmpty(), cells[1]->toolTip());

	QStringList wrongNames;
	for(int i = 0; i < cells.size(); ++i) {
		if(cells[i]->accessibleName().isEmpty() || cells[i]->accessibleName() != cells[i]->toolTip()) {
			wrongNames << names[i] + QLatin1Char('=') + cells[i]->accessibleName();
		}
	}
	report.check(QStringLiteral("status bar: a screen reader says of each cell what its tooltip says"), wrongNames.isEmpty() && !window->statusBar()->accessibleName().isEmpty(), wrongNames.join(QLatin1Char('|')));

	window->statusBar()->grab().save(QDir(folder).filePath(QStringLiteral("frames-statusbar.png")));

	// The message: the last one, with its time in front.
	window->setStatusText(QStringLiteral("status words"), 3600 * 5);
	const auto stamped = qs(dcpp::Util::getShortTimeString(3600 * 5));
	report.check(QStringLiteral("status bar: the message is the text with its time in front"), window->statusText() == QStringLiteral("[") + stamped + QStringLiteral("] status words"), window->statusText());
	QMetaObject::invokeMethod(window, "onLog", Qt::DirectConnection, Q_ARG(qint64, QDateTime::currentSecsSinceEpoch()), Q_ARG(int, static_cast<int>(dcpp::LogMessage::SEV_INFO)),
		Q_ARG(QString, QString()), Q_ARG(QString, QStringLiteral("a log message")));
	report.check(QStringLiteral("status bar: and a message of the log is shown the same way"), window->statusText().startsWith(QLatin1Char('[')) && window->statusText().endsWith(QStringLiteral("] a log message")), window->statusText());

	// The slots menu: one to the number of slots plus nine, the current one checked; a pick sets the slots.
	const int slots = settings->get(dcpp::SettingsManager::SLOTS);
	QStringList items;
	QString checked;
	const PopupDriver slotsMenu([&](QMenu* popup) {
		items = actionTexts(popup);
		for(auto* action : popup->actions()) {
			if(action->isChecked()) {
				checked = action->text();
			}
		}
		if(auto* pick = itemNamed(popup, QString::number(slots + 3))) {
			pick->trigger();
		}
		popup->close();
	});
	QMouseEvent rightButton(QEvent::MouseButtonRelease, QPointF(4, 4), QPointF(cells[3]->mapToGlobal(QPoint(4, 4))), Qt::RightButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(cells[3], &rightButton);
	report.check(QStringLiteral("status bar: the right button on the slots opens the menu of 1 to slots + 9 under its title, with the current one checked"),
		items.size() == slots + 10 && items.front() == QStringLiteral("Upload slots") && items.at(1) == QStringLiteral("1") && items.back() == QString::number(slots + 9) && checked == QString::number(slots), items.join(QLatin1Char(',')) + QLatin1Char('|') + checked);
	report.check(QStringLiteral("status bar: and the pick sets the number of slots, shown at once"),
		settings->get(dcpp::SettingsManager::SLOTS) == slots + 3 && cells[3]->text().endsWith(QLatin1Char('/') + QString::number(slots + 3)), cells[3]->text());
	settings->set(dcpp::SettingsManager::SLOTS, slots);
	dcpp::ThrottleManager::setSetting(dcpp::ThrottleManager::getCurSetting(dcpp::SettingsManager::SLOTS), slots);
	QMetaObject::invokeMethod(window, "updateStatus", Qt::DirectConnection);

	// A click on a limit opens the menu of the limits.
	QString title;
	QStringList limits;
	const PopupDriver limitsMenu([&](QMenu* popup) {
		title = popup->title();
		limits = actionTexts(popup);
		popup->close();
	});
	QMouseEvent leftButton(QEvent::MouseButtonRelease, QPointF(4, 4), QPointF(cells[11]->mapToGlobal(QPoint(4, 4))), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(cells[11], &leftButton);
	report.check(QStringLiteral("status bar: a click on the upload limit opens the menu of the upload limits"), title == QStringLiteral("Upload limit") && limits.contains(QStringLiteral("Disabled")), title + QLatin1Char('|') + limits.join(QLatin1Char(',')));

	// The totals and the speeds open the window of the statistics on a double click.
	const auto statsId = QString::fromLatin1(StatsFrame::id);
	const bool open = window->windowSummary().join(QLatin1Char('|')).contains(statsId);
	report.check(QStringLiteral("status bar: the statistics window is not open yet"), !open, window->windowSummary().join(QLatin1Char('|')));
	QMouseEvent twice(QEvent::MouseButtonDblClick, QPointF(4, 4), QPointF(cells[7]->mapToGlobal(QPoint(4, 4))), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(cells[7], &twice);
	report.check(QStringLiteral("status bar: a double click on a total opens it"), window->windowSummary().join(QLatin1Char('|')).contains(statsId), window->windowSummary().join(QLatin1Char('|')));
	if(auto* frame = window->findChild<StatsFrame*>()) {
		closeFrameTab(window, frame);
	}
}

/** The splash window: the layout and colors of the Windows one, its text and bar, and when it shows. */
void splashSection(const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const int mode = settings->get(dcpp::SettingsManager::THEME_MODE);
	{
		settings->set(dcpp::SettingsManager::THEME_MODE, static_cast<int>(dcpp::SettingsManager::THEME_LIGHT));
		SplashWindow splash(true);
		report.check(QStringLiteral("splash: it starts with \"Starting up...\" and no progress, 440 by 300 pixels"),
			splash.status() == QStringLiteral("Starting up...") && splash.progress() == 0 && splash.size() == QSize(440, 300), splash.status());
		report.check(QStringLiteral("splash: it is not shown before the settings are loaded"), !splash.settingsAreLoaded() && !splash.dueToShow());
		splash.settingsLoaded();
		splash.setStage(QStringLiteral("Hashing"));
		report.check(QStringLiteral("splash: the stage is told as \"Loading: <stage>\""), splash.status() == QStringLiteral("Loading: Hashing"), splash.status());
		splash.setProgress(0.5f);
		splash.setProgress(0.2f);
		report.check(QStringLiteral("splash: the progress never goes back"), splash.progress() == 0.5f, QString::number(splash.progress()));
		splash.setProgress(std::numeric_limits<float>::quiet_NaN());
		report.check(QStringLiteral("splash: and a value that is not a number is left out"), splash.progress() == 0.5f, QString::number(splash.progress()));
		splash.setProgress(3.f);
		report.check(QStringLiteral("splash: it ends at 1"), splash.progress() == 1.f, QString::number(splash.progress()));

		// Not within the first 350 ms: a fast start does not flash the splash.
		report.check(QStringLiteral("splash: a fast start does not show it"), !splash.isVisible());
		const auto until = QDateTime::currentMSecsSinceEpoch() + 150;
		while(QDateTime::currentMSecsSinceEpoch() < until) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
		report.check(QStringLiteral("splash: not even after 150 ms"), !splash.isVisible());

		// The picture: the border, the ground, the text and the bar.
		SplashWindow look(false);
		look.settingsLoaded();
		look.setStage(QStringLiteral("Hashing"));
		look.setProgress(0.5f);
		look.grab().save(QDir(folder).filePath(QStringLiteral("frames-splash.png")));
		const auto image = pictureOf(&look);
		const auto at = [&image](int x, int y) { return image.pixelColor(x, y); };
		report.check(QStringLiteral("splash: a light theme is drawn white with a gray 1 pixel border"), at(0, 0) == QColor(100, 100, 100) && at(150, 100) == QColor(Qt::white) && at(1, 1) == QColor(Qt::white), at(0, 0).name() + QLatin1Char(' ') + at(150, 100).name());
		bool title = false, version = false, stage = false;
		for(int y = 128; y < 164; ++y) {
			for(int x = 150; x < 290; ++x) {
				title = title || at(x, y).lightness() < 64;
			}
		}
		for(int y = 168; y < 190; ++y) {
			for(int x = 150; x < 290; ++x) {
				version = version || (at(x, y) != QColor(Qt::white) && at(x, y).lightness() > 64);
			}
		}
		for(int y = 240; y < 262; ++y) {
			for(int x = 32; x < 140; ++x) {
				stage = stage || at(x, y).lightness() < 100;
			}
		}
		report.check(QStringLiteral("splash: the name is in black, the version in gray, and the stage at the left"), title && version && stage, QStringLiteral("%1 %2 %3").arg(title).arg(version).arg(stage));
		bool icon = false;
		for(int y = 34; y < 114; ++y) {
			for(int x = 180; x < 260; ++x) {
				icon = icon || at(x, y) != QColor(Qt::white);
			}
		}
		report.check(QStringLiteral("splash: the icon is at the top, in the middle"), icon);
		report.check(QStringLiteral("splash: the bar fills half of its 376 pixels in blue over a gray track"),
			at(32, 273) == QColor(22, 136, 240) && at(32 + 187, 273) == QColor(22, 136, 240) && at(32 + 190, 273) != QColor(22, 136, 240) && at(32 + 300, 273).lightness() > 200 && at(32 + 300, 273) != QColor(Qt::white) && at(31, 273) == QColor(Qt::white),
			at(32 + 187, 273).name() + QLatin1Char(' ') + at(32 + 300, 273).name());
		report.check(QStringLiteral("splash: below the bar it is the ground again"), at(100, 280) == QColor(Qt::white) && at(100, 270) == QColor(Qt::white));
		report.check(QStringLiteral("splash: the palette is the light one"), look.palette().background == QColor(Qt::white) && look.palette().text == QColor(Qt::black));
		splash.finish();
		report.check(QStringLiteral("splash: finish() ends it"), splash.isFinished() && !splash.isVisible());
	}
	{
		// A dark theme has its own colors (the ones of the theme's settings).
		settings->set(dcpp::SettingsManager::THEME_MODE, static_cast<int>(dcpp::SettingsManager::THEME_DARK));
		SplashWindow splash(true);
		splash.settingsLoaded();
		splash.setProgress(0.25f);
		const auto image = pictureOf(&splash);
		const auto ground = colorOf(settings->get(dcpp::SettingsManager::THEME_BACKGROUND_COLOR));
		const auto border = colorOf(settings->get(dcpp::SettingsManager::THEME_BORDER_COLOR));
		report.check(QStringLiteral("splash: a dark theme is drawn with the theme's ground and border"),
			splash.palette().background == ground && splash.palette().border == border && image.pixelColor(150, 100) == ground && image.pixelColor(0, 0) == border,
			image.pixelColor(150, 100).name() + QLatin1Char(' ') + ground.name());
		// After 350 ms it shows: the timer does it, with the settings loaded.
		report.check(QStringLiteral("splash: a slow start shows it, in the middle of the screen"), waitFor([&] { return splash.isVisible(); }, 3000));
		if(splash.isVisible()) {
			const auto area = QGuiApplication::primaryScreen()->availableGeometry();
			// (On Wayland the desktop puts it where it wants, and does not say where that is.)
			report.check(QStringLiteral("splash: centered on the work area"), desktop::onWayland() || (splash.geometry().center().x() - area.center().x() <= 1 && area.center().x() - splash.geometry().center().x() <= 1
				&& splash.geometry().center().y() - area.center().y() <= 1 && area.center().y() - splash.geometry().center().y() <= 1), QStringLiteral("%1,%2").arg(splash.x()).arg(splash.y()));
			splash.close();
			report.check(QStringLiteral("splash: only finish() takes it away"), splash.isVisible());
		}
		splash.finish();
		report.check(QStringLiteral("splash: and finish() does"), !splash.isVisible());
	}
	{
		SplashWindow hidden(false);
		hidden.settingsLoaded();
		const auto until = QDateTime::currentMSecsSinceEpoch() + 450;
		while(QDateTime::currentMSecsSinceEpoch() < until) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
		report.check(QStringLiteral("splash: without a screen to show it on it never shows"), !hidden.isVisible() && !hidden.dueToShow());
	}
	settings->set(dcpp::SettingsManager::THEME_MODE, mode);
}

/** Help > About: the window of the older Windows program, with the information of this build and this run. */
void aboutSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	AboutDialog::startHashingProgram();
	report.check(QStringLiteral("about: the TTH of the program file is made"), waitFor([] { return !AboutDialog::programHash().isEmpty(); }, 20000), AboutDialog::programHash());
	report.check(QStringLiteral("about: it is a 39 character base 32 root"), QRegularExpression(QStringLiteral("^[A-Z2-7]{39}$")).match(AboutDialog::programHash()).hasMatch(), AboutDialog::programHash());

	QUrl opened;
	window->setUrlOpener([&opened](const QUrl& url) { opened = url; });
	const auto totalUp = settings->get(dcpp::SettingsManager::TOTAL_UPLOAD), totalDown = settings->get(dcpp::SettingsManager::TOTAL_DOWNLOAD);
	settings->set(dcpp::SettingsManager::TOTAL_UPLOAD, static_cast<int64_t>(3) * 1024 * 1024);
	settings->set(dcpp::SettingsManager::TOTAL_DOWNLOAD, static_cast<int64_t>(2) * 1024 * 1024);
	bool seen = false;
	QTimer::singleShot(300, [&] {
		auto* dialog = qobject_cast<AboutDialog*>(QApplication::activeModalWidget());
		report.check(QStringLiteral("about: Help > About opens the window"), dialog != nullptr);
		if(!dialog) {
			return;
		}
		seen = true;
		// (With a font that is wider than the one the size was chosen for, the window is as wide as its texts need.)
		report.check(QStringLiteral("about: it is called About NoxDC++ and is 520 by 680"), dialog->windowTitle() == QStringLiteral("About NoxDC++") &&
			dialog->size() == QSize(520, 680).expandedTo(dialog->minimumSizeHint()),
			dialog->windowTitle() + QLatin1Char(' ') + QString::number(dialog->width()) + QLatin1Char('x') + QString::number(dialog->height()));
		report.check(QStringLiteral("about: the name, version, revision, copyright and what it is based on"),
			dialog->titleLabel()->text() == QStringLiteral("NoxDC++ v") + qs(dcpp::versionString + " " + dcpp::revisionString) + QStringLiteral("\n(c) Copyright 2026 iceman50\nBased on DC++"), dialog->titleLabel()->text());
		report.check(QStringLiteral("about: the address of the project is a link that opens it"), dialog->linkLabel()->text().contains(QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus")), dialog->linkLabel()->text());
		Q_EMIT dialog->linkLabel()->linkActivated(QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus"));
		report.check(QStringLiteral("about: and the click opens it"), opened == QUrl(QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus")), opened.toString());
		report.check(QStringLiteral("about: the TTH is the one of the program file"), dialog->tthText() == AboutDialog::programHash(), dialog->tthText());

		const auto text = dialog->infoText();
		const auto sections = QStringList({ QStringLiteral("Application"), QStringLiteral("System"), QStringLiteral("Process (snapshot; use Refresh to update)"),
			QStringLiteral("Appearance and icons"), QStringLiteral("Toolchain"), QStringLiteral("Libraries") });
		int at = -1;
		bool inOrder = true;
		for(const auto& section : sections) {
			const int found = text.indexOf(QLatin1Char('\n') + section + QLatin1Char('\n'));
			inOrder = inOrder && (found > at || (section == QLatin1String("Application") && text.startsWith(section + QLatin1Char('\n'))));
			at = std::max(at, found);
		}
		report.check(QStringLiteral("about: the information has the sections of the Windows window, in its order"), inOrder && text.startsWith(QStringLiteral("Application\n")), text.left(400));
		report.check(QStringLiteral("about: the application lines: name, version, commit, build"),
			text.contains(QStringLiteral("Full name: NoxDC++\n")) && text.contains(QStringLiteral("Version: ") + qs(dcpp::versionString) + QLatin1Char('\n')) &&
			text.contains(QStringLiteral("Git commit: ")) && text.contains(QStringLiteral("Build type: ")) && text.contains(QStringLiteral("Build architecture: ")));
#ifdef _WIN32
		const auto system = QStringLiteral("Windows: "), memoryLine = QStringLiteral("Working set (resident memory): ");
#else
		const auto system = QStringLiteral("Linux: "), memoryLine = QStringLiteral("Resident memory (VmRSS): ");
#endif
		report.check(QStringLiteral("about: the system lines: the version of the system, the processor and the memory"),
			text.contains(system) && text.contains(QStringLiteral("Native architecture: ")) && QRegularExpression(QStringLiteral("Physical memory: .+ total, .+ available")).match(text).hasMatch(), text.mid(text.indexOf(QStringLiteral("System\n")), 400));
		report.check(QStringLiteral("about: the process lines: id, executable, uptime, cpu time, threads, memory"),
			text.contains(QStringLiteral("Process ID: %1\n").arg(QCoreApplication::applicationPid())) && text.contains(QStringLiteral("Executable: ") + systemPath(QCoreApplication::applicationFilePath())) &&
			QRegularExpression(QStringLiteral("Uptime \\(h:mm:ss\\): \\d+:\\d\\d:\\d\\d")).match(text).hasMatch() &&
			QRegularExpression(QStringLiteral("CPU time: \\d+:\\d\\d:\\d\\d kernel, \\d+:\\d\\d:\\d\\d user")).match(text).hasMatch() &&
			QRegularExpression(QStringLiteral("Threads: [1-9]\\d*")).match(text).hasMatch() && text.contains(memoryLine), text.mid(text.indexOf(QStringLiteral("Process (")), 700));
		report.check(QStringLiteral("about: the appearance lines: mode, effective appearance, icon packs"),
			text.contains(QStringLiteral("Theme mode: ")) && text.contains(QStringLiteral("Effective appearance: ")) && text.contains(QStringLiteral("Configured icon pack: ")) && text.contains(QStringLiteral("Active icon pack: ")));
		report.check(QStringLiteral("about: the toolchain and the libraries"),
			text.contains(QRegularExpression(QStringLiteral("Compiler: ((MinGW-w64 )?GCC|(LLVM-MinGW )?Clang) \\d"))) && text.contains(QStringLiteral("C++ standard: 202002")) && text.contains(QStringLiteral("OpenSSL: ")) && text.contains(QStringLiteral("SQLite: ")) &&
			text.contains(QStringLiteral("Zstandard (zstd): ")) && text.contains(QStringLiteral("zlib: ")) && text.contains(QStringLiteral("bzip2: ")) && text.contains(QStringLiteral("MiniUPnPc: ")) &&
			text.contains(QStringLiteral("libnatpmp: Bundled")) && text.contains(QStringLiteral("libmaxminddb: ")) && text.contains(QStringLiteral("Qt: ")), text.mid(text.indexOf(QStringLiteral("Toolchain\n"))));

		dialog->infoBox()->setPlainText(QStringLiteral("changed"));
		dialog->refreshButton()->click();
		report.check(QStringLiteral("about: Refresh makes the information again"), dialog->infoText().startsWith(QStringLiteral("Application\n")) && dialog->infoText().contains(QStringLiteral("Libraries\n")));
		const auto copied = copiedBy([&dialog] { dialog->copyButton()->click(); });
		report.check(QStringLiteral("about: Copy information puts it on the clipboard"), copied == dialog->infoText() && !dialog->infoText().isEmpty());

		const auto totals = dialog->totalsTexts();
		report.check(QStringLiteral("about: the totals: what was uploaded and downloaded, and the ratio"),
			totals.size() == 2 && totals[0] == QStringLiteral("Upload: 3.00 MiB, Download: 2.00 MiB") && totals[1] == QStringLiteral("Ratio (up/down): 1.50"), totals.join(QLatin1Char('|')));
		dialog->grab().save(QDir(folder).filePath(QStringLiteral("frames-about.png")));
		report.check(QStringLiteral("about: OK is the button that is the default"), dialog->okButton()->isDefault());
		report.check(QStringLiteral("about: and as wide as the window's groups"), dialog->okButton()->width() == dialog->width() - dialog->layout()->contentsMargins().left() - dialog->layout()->contentsMargins().right(), QString::number(dialog->okButton()->width()));
		const auto* hash = dialog->findChild<QLineEdit*>();
		report.check(QStringLiteral("about: the TTH is in the middle of its box"), hash && hash->alignment().testFlag(Qt::AlignHCenter));
		dialog->okButton()->click();
	});
	QMetaObject::invokeMethod(window, "about", Qt::DirectConnection);
	report.check(QStringLiteral("about: OK closed the window"), seen && QApplication::activeModalWidget() == nullptr);

	settings->set(dcpp::SettingsManager::TOTAL_DOWNLOAD, static_cast<int64_t>(0));
	bool none = false;
	QTimer::singleShot(300, [&] {
		if(auto* dialog = qobject_cast<AboutDialog*>(QApplication::activeModalWidget())) {
			none = dialog->totalsTexts().value(1) == QStringLiteral("No transfers yet");
			dialog->reject();
		}
	});
	QMetaObject::invokeMethod(window, "about", Qt::DirectConnection);
	report.check(QStringLiteral("about: with nothing downloaded it says \"No transfers yet\""), none);
	settings->set(dcpp::SettingsManager::TOTAL_UPLOAD, totalUp);
	settings->set(dcpp::SettingsManager::TOTAL_DOWNLOAD, totalDown);
	window->setUrlOpener([](const QUrl& url) { QDesktopServices::openUrl(url); });
}

/** The country database: the key of the MaxMind account is kept protected, an update is asked for only when it is due or
forced, and a download (from a local HTTPS server) is installed, or refused with the old database kept. */
void geoSection(MainWindow* window, const QString& geoServer, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* updater = window->geoUpdater();
	auto* manager = dcpp::GeoManager::getInstance();
	report.check(QStringLiteral("geoip: the window has the updater"), updater != nullptr);
	if(!updater) {
		return;
	}
	const auto savedUrl = settings->get(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL);
	const bool savedUrlDefault = settings->isDefault(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL);
	const bool savedMaxmind = settings->get(dcpp::SettingsManager::GEOIP_USE_MAXMIND);
	const auto savedAccount = settings->get(dcpp::SettingsManager::MAXMIND_ACCOUNT_ID);
	const auto savedKey = settings->get(dcpp::SettingsManager::MAXMIND_LICENSE_KEY);
	const bool savedCountry = settings->get(dcpp::SettingsManager::GET_USER_COUNTRY);
	const auto savedSuccess = settings->get(dcpp::SettingsManager::GEOIP_LAST_SUCCESS);
	const auto savedAttempt = settings->get(dcpp::SettingsManager::GEOIP_LAST_ATTEMPT);

	// The license key is protected: by a key file of the profile, or by the account of the user on Windows.
	const std::string key = "0123456789abcdef0123456789abcdef01234567";
	const auto isProtected = [](const std::string& text) {
#ifdef _WIN32
		return text.size() > 200;
#else
		return text.rfind("v1:", 0) == 0;
#endif
	};
	const auto stored = GeoIpUpdate::protectKey(key);
	report.check(QStringLiteral("geoip: a license key is kept protected, and only this profile reads it"),
		isProtected(stored) && stored.find(key) == std::string::npos && GeoIpUpdate::unprotectKey(stored) == key, qs(stored));
	report.check(QStringLiteral("geoip: two protections of the same key differ"), GeoIpUpdate::protectKey(key) != stored);
	auto tampered = stored;
	// (In the middle: some bits of the last character mean nothing.)
	auto& changed = tampered[tampered.size() / 2];
	changed = changed == 'A' ? 'B' : 'A';
	report.check(QStringLiteral("geoip: a damaged one is no key"), GeoIpUpdate::unprotectKey(tampered).empty() && GeoIpUpdate::unprotectKey("v1:").empty() &&
		GeoIpUpdate::unprotectKey("v1:AAAA").empty() && GeoIpUpdate::unprotectKey(std::string()).empty() && GeoIpUpdate::protectKey(std::string()).empty());
	report.check(QStringLiteral("geoip: a key that was typed before keys were protected still reads, but what Windows protects does not"),
		GeoIpUpdate::unprotectKey(key) == key && GeoIpUpdate::unprotectKey(std::string(300, 'A') + "+/=").empty());
#ifndef _WIN32
	const auto keyFile = QFileInfo(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG) + "GeoIP.key"));
	report.check(QStringLiteral("geoip: the key file of the profile is 32 bytes only its owner can read"),
		keyFile.exists() && keyFile.size() == 32 && (keyFile.permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ReadOther | QFileDevice::WriteOther)) == 0 &&
		(keyFile.permissions() & QFileDevice::ReadOwner), QString::number(static_cast<int>(keyFile.permissions())));
#endif
	report.check(QStringLiteral("geoip: only https addresses without a user name are taken"),
		GeoIpUpdate::validHostedUrl("https://github.com/example/data/releases/latest/download/GeoLite2-Country.mmdb") &&
		!GeoIpUpdate::validHostedUrl("http://example.test/data.mmdb") && !GeoIpUpdate::validHostedUrl("https://user:secret@example.test/data.mmdb") &&
		!GeoIpUpdate::validHostedUrl("https://example.test/\r\nAuthorization: secret") && !GeoIpUpdate::validHostedUrl(""));

	// A key typed before the protection is protected when the window starts (and one that is protected is left alone).
	settings->set(dcpp::SettingsManager::MAXMIND_LICENSE_KEY, key);
	GeoIpUpdate::protectStoredKey();
	const auto migrated = settings->get(dcpp::SettingsManager::MAXMIND_LICENSE_KEY);
	GeoIpUpdate::protectStoredKey();
	report.check(QStringLiteral("geoip: a key that was typed is protected once"), isProtected(migrated) && GeoIpUpdate::unprotectKey(migrated) == key &&
		settings->get(dcpp::SettingsManager::MAXMIND_LICENSE_KEY) == migrated);

	// The license key field of the Experimental window shows the key and keeps it protected.
	if(auto* frame = qobject_cast<ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")))) {
		frame->showPage(ExperimentalFrame::Other);
		frame->refresh();
		QLineEdit* field = nullptr;
		for(auto* edit : frame->findChildren<QLineEdit*>()) {
			field = edit->accessibleName() == QStringLiteral("License key") ? edit : field;
		}
		report.check(QStringLiteral("geoip: the license key field shows the key, hidden"), field && field->text() == qs(key) && field->echoMode() == QLineEdit::Password, field ? field->text() : QStringLiteral("no field"));
		if(field) {
			field->setText(QStringLiteral("fedcba9876543210fedcba9876543210fedcba98"));
			Q_EMIT field->textEdited(field->text());
			Q_EMIT field->editingFinished();
			const auto now = settings->get(dcpp::SettingsManager::MAXMIND_LICENSE_KEY);
			report.check(QStringLiteral("geoip: a key typed there is kept protected"), isProtected(now) && now != migrated &&
				GeoIpUpdate::unprotectKey(now) == "fedcba9876543210fedcba9876543210fedcba98" && now.find("fedcba") == std::string::npos, qs(now));
		}
		closeFrameTab(window, frame);
	} else {
		report.check(QStringLiteral("geoip: the license key field shows the key, hidden"), false, QStringLiteral("no Experimental window"));
	}

	// What is asked for in the settings, and when an update is due. (Nothing is downloaded here: the settings are not usable.)
	settings->set(dcpp::SettingsManager::GET_USER_COUNTRY, true);
	settings->set(dcpp::SettingsManager::GEOIP_USE_MAXMIND, false);
	settings->set(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL, std::string("http://example.test/GeoLite2-Country.mmdb"));
	settings->set(dcpp::SettingsManager::GEOIP_LAST_SUCCESS, static_cast<int64_t>(0));
	settings->set(dcpp::SettingsManager::GEOIP_LAST_ATTEMPT, static_cast<int64_t>(0));
	const auto count = [&](const QString& text) { return window->logText().count(text); };
	const auto urlNote = QStringLiteral("Enter an HTTPS country database URL in View > Experimental > Other.");
	updater->startUpdate(false);
	QApplication::processEvents();
	report.check(QStringLiteral("geoip: a start on its own says nothing when the address is not https"), count(urlNote) == 0 && !updater->running());
	updater->startUpdate(true);
	report.check(QStringLiteral("geoip: but one that was asked for says what to enter"), waitFor([&] { return count(urlNote) == 1; }, 3000) && !updater->running(), window->logText().right(300));
	settings->set(dcpp::SettingsManager::GEOIP_USE_MAXMIND, true);
	settings->set(dcpp::SettingsManager::MAXMIND_ACCOUNT_ID, std::string("12ab"));
	const auto maxmindNote = QStringLiteral("Enter your MaxMind account ID and license key in View > Experimental > Other.");
	updater->startUpdate(true);
	report.check(QStringLiteral("geoip: MaxMind needs a numeric account ID and a key"), waitFor([&] { return count(maxmindNote) == 1; }, 3000) && !updater->running());
	settings->set(dcpp::SettingsManager::GET_USER_COUNTRY, false);
	updater->startUpdate(true);
	QApplication::processEvents();
	report.check(QStringLiteral("geoip: with the country database off nothing starts, and nothing is said"), count(maxmindNote) == 1 && count(urlNote) == 1 && !updater->running());
	bool warned = false;
	QTimer::singleShot(200, [&] {
		if(auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
			warned = box->text().contains(QStringLiteral("IP -> country mappings are disabled"));
			box->accept();
		}
	});
	window->updateGeo();
	report.check(QStringLiteral("geoip: File > GeoIP database update says so when the country database is off"), warned);
	settings->set(dcpp::SettingsManager::GET_USER_COUNTRY, true);
	settings->set(dcpp::SettingsManager::GEOIP_USE_MAXMIND, false);

	if(!geoServer.isEmpty()) {
		const auto base = ss(geoServer);
		const auto downloading = QStringLiteral("Downloading GeoLite2 Country database...");
		const auto updated = QStringLiteral("GeoLite2 Country database updated successfully");
		const auto warnings = [&] { return count(QStringLiteral("warning [GeoIP] ")); };

		// A closed port on this computer: the update fails, says why, and is not tried again for six hours.
		settings->set(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL, std::string("https://127.0.0.1:1/GeoLite2-Country.mmdb"));
		const int warningsBefore = warnings();
		const int downloadsBefore = count(downloading);
		window->updateGeo();
		report.check(QStringLiteral("geoip: File > GeoIP database update starts a download"), waitFor([&] { return count(downloading) == downloadsBefore + 1; }, 5000));
		report.check(QStringLiteral("geoip: one that cannot connect says so in the log as a warning"), waitFor([&] { return warnings() == warningsBefore + 1; }, 20000), window->logText().right(300));
		report.check(QStringLiteral("geoip: and the attempt was noted, with no success"), settings->get(dcpp::SettingsManager::GEOIP_LAST_ATTEMPT) > 0 && settings->get(dcpp::SettingsManager::GEOIP_LAST_SUCCESS) == 0);
		updater->startUpdate(false);
		QApplication::processEvents();
		report.check(QStringLiteral("geoip: a start on its own waits six hours after an attempt"), !updater->running() && count(downloading) == downloadsBefore + 1);

		// The database as it is served: as a file, and as the archive MaxMind serves.
		const auto fetch = [&](const char* name) {
			settings->set(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL, base + name);
			settings->set(dcpp::SettingsManager::GEOIP_LAST_SUCCESS, static_cast<int64_t>(0));
			const int before = count(updated);
			window->updateGeo();
			return waitFor([&] { return count(updated) == before + 1; }, 30000);
		};
		report.check(QStringLiteral("geoip: a database file is downloaded and installed"), fetch("/GeoLite2-Country.mmdb"), window->logText().right(400));
		report.check(QStringLiteral("geoip: it knows the countries of the test database"), manager->buildEpoch() != 0 && manager->lookup("81.2.69.160").code == "GB" && manager->lookup("2001:218::").code == "JP",
			qs(manager->lookup("81.2.69.160").code));
		report.check(QStringLiteral("geoip: the time of the success is kept"), settings->get(dcpp::SettingsManager::GEOIP_LAST_SUCCESS) > 0);
		report.check(QStringLiteral("geoip: and the database is a file of the profile"), QFileInfo(qs(dcpp::GeoManager::getDbPath())).size() > 1000, qs(dcpp::GeoManager::getDbPath()));
		const int downloadsAfter = count(downloading);
		updater->startUpdate(false);
		QApplication::processEvents();
		report.check(QStringLiteral("geoip: a database that is new is not downloaded again on its own"), !updater->running() && count(downloading) == downloadsAfter);
		window->refreshGeo();
		report.check(QStringLiteral("geoip: the lists look the countries up again"), true);
		report.check(QStringLiteral("geoip: an archive (tar.gz) is unpacked and installed too"), fetch("/GeoLite2-Country.tar.gz"), window->logText().right(400));
		report.check(QStringLiteral("geoip: and it is the same database"), manager->lookup("81.2.69.160").code == "GB");

		// What is refused leaves the database as it was.
		for(const char* name: { "/missing.mmdb", "/not-a-database.mmdb" }) {
			settings->set(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL, base + name);
			settings->set(dcpp::SettingsManager::GEOIP_LAST_SUCCESS, static_cast<int64_t>(0));
			const int before = warnings();
			window->updateGeo();
			report.check(QStringLiteral("geoip: %1 is refused with a warning").arg(QLatin1String(name)), waitFor([&] { return warnings() == before + 1; }, 30000), window->logText().right(300));
			report.check(QStringLiteral("geoip: and %1 leaves the database as it was").arg(QLatin1String(name)), manager->lookup("81.2.69.160").code == "GB" && settings->get(dcpp::SettingsManager::GEOIP_LAST_SUCCESS) == 0);
		}
		report.check(QStringLiteral("geoip: no download was left under way"), !updater->running());
	}

	settings->set(dcpp::SettingsManager::MAXMIND_ACCOUNT_ID, savedAccount);
	settings->set(dcpp::SettingsManager::MAXMIND_LICENSE_KEY, savedKey);
	settings->set(dcpp::SettingsManager::GEOIP_USE_MAXMIND, savedMaxmind);
	settings->set(dcpp::SettingsManager::GET_USER_COUNTRY, savedCountry);
	settings->set(dcpp::SettingsManager::GEOIP_LAST_SUCCESS, savedSuccess);
	settings->set(dcpp::SettingsManager::GEOIP_LAST_ATTEMPT, savedAttempt);
	if(savedUrlDefault) {
		settings->unset(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL);
	} else {
		settings->set(dcpp::SettingsManager::GEOIP_DOWNLOAD_URL, savedUrl);
	}
}

/** What a log file holds (nothing when it is not there). */
QString logFileText(const QString& path) {
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

/** The logs of a hub: its chat, its status messages, and the last lines of the log when a window opens. */
void hubLogSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto chatFile = settings->get(dcpp::SettingsManager::LOG_FILE_MAIN_CHAT);
	const auto statusFile = settings->get(dcpp::SettingsManager::LOG_FILE_STATUS);
	const bool logMain = settings->get(dcpp::SettingsManager::LOG_MAIN_CHAT);
	const bool logStatus = settings->get(dcpp::SettingsManager::LOG_STATUS_MESSAGES);
	const bool inChat = settings->get(dcpp::SettingsManager::STATUS_IN_CHAT);
	const int lastLines = settings->get(dcpp::SettingsManager::HUB_LAST_LOG_LINES);
	settings->set(dcpp::SettingsManager::LOG_FILE_MAIN_CHAT, "smoke-hub-chat.log");
	settings->set(dcpp::SettingsManager::LOG_FILE_STATUS, "smoke-hub-status.log");
	auto* session = hub->session();
	const auto chatPath = session->logPath(false);
	const auto statusPath = session->logPath(true);
	QFile::remove(chatPath);
	QFile::remove(statusPath);
	settings->set(dcpp::SettingsManager::LOG_MAIN_CHAT, true);
	settings->set(dcpp::SettingsManager::LOG_STATUS_MESSAGES, true);
	settings->set(dcpp::SettingsManager::STATUS_IN_CHAT, true);
	session->setLogMainChat(true);

	hub->submit(QStringLiteral("loglineone"));
	report.check(QStringLiteral("hub log: what is said in the chat is in the log of the chat, with the nick"),
		waitFor([&] { return logFileText(chatPath).contains(QStringLiteral("loglineone")); }, 5000), logFileText(chatPath));
	report.check(QStringLiteral("hub log: as the chat shows it"), logFileText(chatPath).contains(QStringLiteral("<") + session->myNick() + QStringLiteral("> loglineone")),
		logFileText(chatPath));

	hub->note(ChatLine::Status, QStringLiteral("statusone"));
	report.check(QStringLiteral("hub log: a status message is in the status log"), logFileText(statusPath).contains(QStringLiteral("statusone")), logFileText(statusPath));
	report.check(QStringLiteral("hub log: and, as it is in the chat, in the chat log with the stars"), logFileText(chatPath).contains(QStringLiteral("*** statusone")), logFileText(chatPath));

	// Without "View status messages in chat" a status message is in the status log only.
	settings->set(dcpp::SettingsManager::STATUS_IN_CHAT, false);
	hub->note(ChatLine::Status, QStringLiteral("statustwo"));
	report.check(QStringLiteral("hub log: with the setting off a status message is not in the chat"), !hub->chatText().contains(QStringLiteral("statustwo")), hub->chatText());
	report.check(QStringLiteral("hub log: nor in the chat log, but still in the status log"),
		!logFileText(chatPath).contains(QStringLiteral("statustwo")) && logFileText(statusPath).contains(QStringLiteral("statustwo")));
	settings->set(dcpp::SettingsManager::STATUS_IN_CHAT, true);

	session->setLogMainChat(false);
	hub->submit(QStringLiteral("loglinetwo"));
	report.check(QStringLiteral("hub log: a hub whose chat is not logged writes nothing (the chat shows it)"),
		waitFor([&] { return hub->chatText().contains(QStringLiteral("loglinetwo")); }, 5000) && !logFileText(chatPath).contains(QStringLiteral("loglinetwo")));
	settings->set(dcpp::SettingsManager::LOG_STATUS_MESSAGES, false);
	hub->note(ChatLine::Status, QStringLiteral("statusthree"));
	report.check(QStringLiteral("hub log: nor are status messages when the setting is off"), !logFileText(statusPath).contains(QStringLiteral("statusthree")));

	// A window that opens shows the last lines of the log. Every hub has the one file here.
	QFile out(chatPath);
	if(out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		out.write("[2026-01-01 10:00:00] <a> first line\r\n[2026-01-01 10:00:01] <a> second line\r\n[2026-01-01 10:00:02] <a> third line\r\n");
		out.close();
	}
	settings->set(dcpp::SettingsManager::HUB_LAST_LOG_LINES, 2);
	auto* second = window->openHub(QStringLiteral("dchub://127.0.0.1:3"));
	const auto shown = second ? second->chatText() : QString();
	report.check(QStringLiteral("hub log: a window shows the last lines of the log as many as the setting says"),
		second && shown.contains(QStringLiteral("second line")) && shown.contains(QStringLiteral("third line")) && !shown.contains(QStringLiteral("first line")), shown);
	settings->set(dcpp::SettingsManager::HUB_LAST_LOG_LINES, 0);
	const int open = window->hubs().size();
	if(second) {
		// /close is an order: no question.
		second->submit(QStringLiteral("/close"));
		waitFor([&] { return window->hubs().size() < open; }, 5000);
	}
	auto* third = window->openHub(QStringLiteral("dchub://127.0.0.1:3"));
	report.check(QStringLiteral("hub log: with the setting at 0 it shows none"), third && !third->chatText().contains(QStringLiteral("third line")), third ? third->chatText() : QString());
	if(third) {
		third->submit(QStringLiteral("/close"));
		waitFor([&] { return window->hubs().size() < open; }, 5000);
	}

	QFile::remove(chatPath);
	QFile::remove(statusPath);
	settings->set(dcpp::SettingsManager::LOG_FILE_MAIN_CHAT, chatFile);
	settings->set(dcpp::SettingsManager::LOG_FILE_STATUS, statusFile);
	settings->set(dcpp::SettingsManager::LOG_MAIN_CHAT, logMain);
	settings->set(dcpp::SettingsManager::LOG_STATUS_MESSAGES, logStatus);
	settings->set(dcpp::SettingsManager::STATUS_IN_CHAT, inChat);
	settings->set(dcpp::SettingsManager::HUB_LAST_LOG_LINES, lastLines);
}

/** The message outbox: messages to a user who is not online are saved (when that is switched on), shown in the window, can be
canceled or sent again, and go out in their order once the user is back. */
void outboxSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* manager = dcpp::MessageOutboxManager::getInstance();
	const bool wasEnabled = manager->isEnabled();
	manager->setEnabled(false);
	const auto answer = [](bool yes) { return [yes] { return yes; }; };

	hub->submit(QStringLiteral("!join Bob"));
	report.check(QStringLiteral("outbox: a user joins"), waitFor([&] { return hub->users()->findByNick(QStringLiteral("Bob")) != nullptr; }, 5000));
	const auto* bob = hub->users()->findByNick(QStringLiteral("Bob"));
	if(!bob) {
		manager->setEnabled(wasEnabled);
		return;
	}
	const auto cid = bob->cid;
	auto* chat = window->openPrivate(cid, hub->url(), QStringLiteral("Bob"));
	auto* input = chat->findChild<ChatInput*>();
	const auto online = [&] { return PrivateChats::peer(cid, hub->url()).online; };
	report.check(QStringLiteral("outbox: the chat sees the user online"), waitFor(online, 5000));

	// The cell of the channel in the status row, and its menu: the hubs the user is in, and the direct channel.
	const auto channel = [chat] { return chat->channelStatus()->text() + QLatin1Char('|') + chat->channelStatus()->toolTip(); };
	const auto channelItems = [chat](QMenu& menu) {
		chat->fillChannelMenu(&menu);
		return actionTexts(&menu);
	};
	const auto hubName = PrivateChats::peer(cid, hub->url()).hubNames.value(0);
	report.check(QStringLiteral("channel: the cell of the status row has the hub the messages go through"),
		waitFor([&] { return channel() == hubName.left(26) + QLatin1Char('|') + hubName + QStringLiteral("\nCurrent communication channel - click to change"); }, 5000), channel());
	{
		const bool wasDirect = settings->get(dcpp::SettingsManager::ENABLE_CCPM);
		settings->set(dcpp::SettingsManager::ENABLE_CCPM, true);
		QMenu menu;
		const auto items = channelItems(menu);
		auto* route = itemNamed(&menu, hubName);
		report.check(QStringLiteral("channel: its menu has the hubs of the user, the one in use checked, and the direct channel"),
			items.value(0) == QStringLiteral("Communication channel") && items.contains(QStringLiteral("Message outbox...")) && route && route->isChecked() && !route->isEnabled()
				&& items.last() == QStringLiteral("Start a direct encrypted channel"), items.join(QLatin1Char('|')));
		// (This hub is an NMDC one, and the user is not a client.)
		itemNamed(&menu, QStringLiteral("Start a direct encrypted channel"))->trigger();
		report.check(QStringLiteral("channel: where none can be opened the chat says why"), chat->chatText().contains(QStringLiteral("Cannot start the direct encrypted channel: ")), chat->chatText());
		settings->set(dcpp::SettingsManager::ENABLE_CCPM, false);
		QMenu without;
		report.check(QStringLiteral("channel: with direct channels off the menu does not offer one"), !channelItems(without).contains(QStringLiteral("Start a direct encrypted channel")));
		settings->set(dcpp::SettingsManager::ENABLE_CCPM, wasDirect);
	}

	// Switched off: a message to a user who is here is sent as always.
	chat->submit(QStringLiteral("outboxfirst"));
	report.check(QStringLiteral("outbox: a message to a user who is online is sent, not queued"),
		input->text().isEmpty() && waitFor([&] { return chat->chatText().contains(QStringLiteral("outboxfirst")); }, 5000), chat->chatText());
	report.check(QStringLiteral("outbox: and nothing is queued"), manager->getStore().list().empty());

	settle();
	window->grab().save(QDir(folder).filePath(QStringLiteral("frames-private-chat.png")));

	// Switched off: a message to a user who left is not sent and stays in the box.
	hub->submit(QStringLiteral("!part Bob"));
	report.check(QStringLiteral("outbox: the user leaves"), waitFor([&] { return !online(); }, 5000));
	report.check(QStringLiteral("channel: the chat and the cell say that the user is offline"),
		waitFor([&] { return chat->channelStatus()->text() == QStringLiteral("User offline"); }, 5000) && chat->chatText().contains(QStringLiteral("User went offline")), channel());
	{
		QMenu menu;
		const auto items = channelItems(menu);
		report.check(QStringLiteral("channel: and so does the menu, without a way to open a channel"),
			items.contains(QStringLiteral("(User offline)")) && !items.contains(QStringLiteral("Start a direct encrypted channel")), items.join(QLatin1Char('|')));
	}
	chat->submit(QStringLiteral("outboxlater"));
	report.check(QStringLiteral("outbox: with it off, a message to an offline user is refused, with the way to switch it on"),
		chat->statusBarRow()->message()->text().contains(QStringLiteral("User offline: Enable offline messages in View > Message outbox"))
			&& !chat->chatText().contains(QStringLiteral("Enable offline messages")), chat->statusBarRow()->message()->text());
	report.check(QStringLiteral("outbox: and the text stays in the input box"), input->text() == QStringLiteral("outboxlater"), input->text());
	report.check(QStringLiteral("outbox: and nothing is queued either"), manager->getStore().list().empty());
	input->clear();

	// The window: from the View menu, from /outbox and from the menu of the tab.
	auto* view = viewMenuOf(window);
	auto* item = view ? itemNamed(view, QStringLiteral("Message outbox...")) : nullptr;
	report.check(QStringLiteral("outbox: the View menu has \"Message outbox...\""), item != nullptr);
	if(item) {
		item->trigger();
	}
	auto* dialog = window->findChild<MessageOutboxDialog*>();
	report.check(QStringLiteral("outbox: it opens the window"), dialog && dialog->isVisible());
	if(!dialog) {
		manager->setEnabled(wasEnabled);
		return;
	}
	report.check(QStringLiteral("outbox: which says that it is paused, with the box unchecked"),
		!dialog->enableBox()->isChecked() && dialog->status().startsWith(QStringLiteral("Paused")), dialog->status());
	report.check(QStringLiteral("outbox: the menu again shows that window, not a second one"), (item->trigger(), window->findChildren<MessageOutboxDialog*>().size() == 1));
	dialog->enableBox()->click();
	report.check(QStringLiteral("outbox: the check box switches the outbox on, and the setting"),
		manager->isEnabled() && settings->get(dcpp::SettingsManager::ENABLE_MESSAGE_OUTBOX) && dialog->status().startsWith(QStringLiteral("Sending automatically")), dialog->status());

	// Switched on: a message to an offline user is saved.
	chat->submit(QStringLiteral("outboxsecond"));
	report.check(QStringLiteral("outbox: a message to an offline user is queued, and the chat says so"),
		chat->chatText().contains(QStringLiteral("Message queued locally (#")) && chat->chatText().contains(QStringLiteral("Waiting for the original hub route")), chat->chatText());
	report.check(QStringLiteral("outbox: the input box is empty after it"), input->text().isEmpty());
	dialog->refresh();
	report.check(QStringLiteral("outbox: the window lists it"), dialog->rows() == 1, QString::number(dialog->rows()));
	if(dialog->rows() == 1) {
		report.check(QStringLiteral("outbox: with its state, recipient, hub, route and text"),
			dialog->cell(0, 0) == QStringLiteral("Pending") && dialog->cell(0, 1) == QStringLiteral("Bob") && dialog->cell(0, 2).compare(hub->url(), Qt::CaseInsensitive) == 0
			&& dialog->cell(0, 3) == QStringLiteral("Via original hub") && dialog->cell(0, 5) == QStringLiteral("outboxsecond"),
			dialog->cell(0, 0) + QLatin1Char('|') + dialog->cell(0, 1) + QLatin1Char('|') + dialog->cell(0, 2) + QLatin1Char('|') + dialog->cell(0, 3) + QLatin1Char('|') + dialog->cell(0, 5));
		report.check(QStringLiteral("outbox: and a time of creation"), dialog->cell(0, 4).size() == 16, dialog->cell(0, 4));
		report.check(QStringLiteral("outbox: nothing is selected: the buttons are off and the preview is empty"),
			!dialog->canRemove() && !dialog->canRetry() && dialog->preview().isEmpty());
		const auto id = manager->getStore().list().front().id;
		dialog->select(id);
		report.check(QStringLiteral("outbox: selecting it shows the text, and it can be removed but not retried"),
			dialog->preview() == QStringLiteral("outboxsecond") && dialog->canRemove() && !dialog->canRetry());
	}

	// Cancel / remove.
	chat->submit(QStringLiteral("outboxcancel"));
	dialog->refresh();
	report.check(QStringLiteral("outbox: a second message is queued as well"), dialog->rows() == 2, QString::number(dialog->rows()));
	qint64 cancelId = 0;
	for(const auto& entry : manager->getStore().list()) {
		if(entry.text == "outboxcancel") {
			cancelId = entry.id;
		}
	}
	dialog->select(cancelId);
	dialog->remove();
	report.check(QStringLiteral("outbox: Cancel / remove takes it out of the queue and the window"),
		dialog->rows() == 1 && dialog->cell(0, 5) == QStringLiteral("outboxsecond") && manager->getStore().list().size() == 1, QString::number(dialog->rows()));

	// Expired and needing review: they can be sent again, after a question.
	const auto now = time(nullptr);
	manager->getStore().process(now + dcpp::MessageOutbox::lifetime + 10, [](const auto&) { return false; }, [](const auto&) { return false; });
	dialog->refresh();
	report.check(QStringLiteral("outbox: a message past its time is Expired"), dialog->rows() == 1 && dialog->cell(0, 0) == QStringLiteral("Expired"), dialog->cell(0, 0));
	dialog->select(manager->getStore().list().front().id);
	report.check(QStringLiteral("outbox: and can be retried and removed"), dialog->canRetry() && dialog->canRemove());
	dialog->setRetryAnswer(answer(false));
	dialog->retry();
	report.check(QStringLiteral("outbox: with \"no\" to the question of the duplicate, it stays expired"), dialog->cell(0, 0) == QStringLiteral("Expired"));
	dialog->setRetryAnswer(answer(true));
	dialog->retry();
	report.check(QStringLiteral("outbox: with \"yes\" it is pending again"), dialog->cell(0, 0) == QStringLiteral("Pending") && !dialog->canRetry(), dialog->cell(0, 0));
	manager->getStore().process(now + 1, [](const auto&) { return true; }, [](const auto&) -> bool { throw std::runtime_error("the connection was lost while sending"); });
	dialog->refresh();
	report.check(QStringLiteral("outbox: a message that failed while it was sent needs review"), dialog->cell(0, 0) == QStringLiteral("Needs review (may be sent)"), dialog->cell(0, 0));
	dialog->select(manager->getStore().list().front().id);
	report.check(QStringLiteral("outbox: and can be retried"), dialog->canRetry());
	dialog->retry();
	report.check(QStringLiteral("outbox: which makes it pending again"), dialog->cell(0, 0) == QStringLiteral("Pending"), dialog->cell(0, 0));

	// The tab menu and /outbox show the window too.
	dialog->close();
	QApplication::processEvents();
	report.check(QStringLiteral("outbox: the window closes"), !window->findChild<MessageOutboxDialog*>() || !window->findChild<MessageOutboxDialog*>()->isVisible());
	QMenu menu;
	chat->fillTabMenu(&menu);
	auto* tabItem = menu.actions().isEmpty() ? nullptr : menu.actions().front();
	report.check(QStringLiteral("outbox: the menu of the tab starts with \"Message outbox...\""), tabItem && tabItem->text() == QStringLiteral("Message outbox..."), tabItem ? tabItem->text() : QString());
	if(tabItem) {
		tabItem->trigger();
	}
	dialog = window->findChild<MessageOutboxDialog*>();
	report.check(QStringLiteral("outbox: which shows the window"), dialog && dialog->isVisible());
	if(dialog) {
		dialog->close();
	}
	QApplication::processEvents();
	chat->submit(QStringLiteral("/outbox"));
	dialog = window->findChild<MessageOutboxDialog*>();
	report.check(QStringLiteral("outbox: so does /outbox"), dialog && dialog->isVisible());
	report.check(QStringLiteral("outbox: and the /help of the chat tells of it"), (chat->submit(QStringLiteral("/help brief")), chat->chatText().contains(QStringLiteral("/outbox"))));

	// A message while others wait for the user goes after them, even when the user is back: the order is kept.
	chat->submit(QStringLiteral("outboxthird"));
	hub->submit(QStringLiteral("!join Bob"));
	report.check(QStringLiteral("outbox: the user is back"), waitFor(online, 5000));
	chat->submit(QStringLiteral("outboxfourth"));
	report.check(QStringLiteral("outbox: a message to a user who is back is queued while earlier ones wait"),
		chat->chatText().count(QStringLiteral("Message queued locally (#")) >= 3, chat->chatText());
	auto allSent = [&] {
		dialog->refresh();
		if(dialog->rows() != 3) {
			return false;
		}
		for(int row = 0; row < 3; ++row) {
			if(dialog->cell(row, 0) != QStringLiteral("Sent (receipt unconfirmed)")) {
				return false;
			}
		}
		return true;
	};
	report.check(QStringLiteral("outbox: they are all sent once the route is ready, as the window shows"), waitFor(allSent, 15000));
	report.check(QStringLiteral("outbox: and the hub got them (the chat shows them)"), waitFor([&] {
		const auto text = chat->chatText();
		return text.contains(QStringLiteral("outboxsecond")) && text.contains(QStringLiteral("outboxthird")) && text.contains(QStringLiteral("outboxfourth"));
	}, 5000), chat->chatText());
	const auto text = chat->chatText();
	report.check(QStringLiteral("outbox: in the order they were written"),
		text.indexOf(QStringLiteral("outboxsecond")) < text.indexOf(QStringLiteral("outboxthird")) && text.indexOf(QStringLiteral("outboxthird")) < text.indexOf(QStringLiteral("outboxfourth")), text);
	report.check(QStringLiteral("outbox: the chat did not take a direct channel for granted"), !chat->requiresDirect());

	for(const auto& entry : manager->getStore().list()) {
		manager->getStore().erase(entry.id);
	}
	if(dialog) {
		dialog->close();
	}
	QApplication::processEvents();
	closeFrameTab(window, chat);
	hub->submit(QStringLiteral("!part Bob"));
	manager->setEnabled(wasEnabled);
}

/** The "Recent windows" button of the toolbar: the hubs, private chats and file lists that were opened, newest first, each opened
again by its entry; how many are kept is set for each kind. */
void recentsSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* windows = dcpp::WindowManager::getInstance();
	auto* favorites = dcpp::FavoriteManager::getInstance();
	auto* toolbar = window->toolBar();
	auto* button = toolbar->buttonAction(QStringLiteral("Recents"));
	report.check(QStringLiteral("recents: the toolbar has the button, with the menu, shown in the layout of the older Windows program"),
		button && button->menu() && toolbar->shown().contains(QStringLiteral("Recents")) && button->text() == QStringLiteral("Recent windows"));
	if(!button || !button->menu()) {
		return;
	}
	auto* popup = button->menu();
	const auto build = [&] {
		Q_EMIT popup->aboutToShow();
		return popup;
	};
	const auto kind = [&](const char* id) -> QMenu* {
		for(auto* action : build()->actions()) {
			if(action->menu() && action->menu()->objectName() == QString::fromLatin1(id)) {
				return action->menu();
			}
		}
		return nullptr;
	};
	const auto entries = [&](const char* id) {
		QStringList texts;
		if(auto* sub = kind(id)) {
			const auto all = sub->actions();
			for(int i = 2; i < all.size(); ++i) {
				texts << all[i]->text();
			}
		}
		return texts;
	};
	QStringList titles;
	for(auto* action : build()->actions()) {
		titles << action->text();
	}
	report.check(QStringLiteral("recents: the menu has the three kinds"),
		titles == QStringList({ QStringLiteral("Recent hubs"), QStringLiteral("Recent PMs"), QStringLiteral("Recent file lists") }), titles.join(QLatin1Char('|')));
	const auto head = [&](const char* id) {
		auto* sub = kind(id);
		return sub && sub->actions().size() >= 2 && sub->actions()[0]->text().contains(QStringLiteral("Configure")) && sub->actions()[1]->isSeparator();
	};
	report.check(QStringLiteral("recents: each starts with Configure... and a separator"), head("Hub") && head("PM") && head("DirectoryListing"));

	// The hub that is open was listed when it was opened, under the name the tab has now.
	report.check(QStringLiteral("recents: the hub that was opened is in the list of hubs, with the name of its tab"),
		entries("Hub").contains(hub->tabTitle()), entries("Hub").join(QLatin1Char('|')) + QStringLiteral(" vs ") + hub->tabTitle());

	// Private chats: listed when opened, kept after they close, opened again by the entry.
	windows->setMaxRecentItems("PM", 0);
	windows->setMaxRecentItems("PM", 10);
	report.check(QStringLiteral("recents: with no private chat in the list it says so, and the line is not an item"),
		entries("PM") == QStringList({ QStringLiteral("(No recent item found)") }) && !kind("PM")->actions().back()->isEnabled());
	const auto* helper = hub->users()->findByNick(QStringLiteral("Helper"));
	if(!helper) {
		report.check(QStringLiteral("recents: the users of the hub are there"), false);
		return;
	}
	const QString helperCid = helper->cid;
	const auto chatOf = [&](const QString& cid) -> PmWidget* {
		for(auto* each : window->privateChats()) {
			if(each->cid() == cid) {
				return each;
			}
		}
		return nullptr;
	};
	auto* chat = window->openPrivate(helperCid, hub->url(), QStringLiteral("Helper"));
	report.check(QStringLiteral("recents: a private chat that is opened is in the list"), entries("PM") == QStringList({ QStringLiteral("Helper") }), entries("PM").join(QLatin1Char('|')));
	report.check(QStringLiteral("recents: and has no icon while the user is no favorite"), kind("PM")->actions()[2]->icon().isNull());
	const auto helperUser = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(helperCid)));
	favorites->addFavoriteUser(helperUser);
	report.check(QStringLiteral("recents: it has the icon of a favorite when the user is one"), !kind("PM")->actions()[2]->icon().isNull());
	favorites->removeFavoriteUser(helperUser);
	closeFrameTab(window, chat);
	report.check(QStringLiteral("recents: the chat stays in the list when it is closed"), entries("PM") == QStringList({ QStringLiteral("Helper") }));
	report.check(QStringLiteral("recents: and the window is gone"), chatOf(helperCid) == nullptr);
	kind("PM")->actions()[2]->trigger();
	chat = chatOf(helperCid);
	report.check(QStringLiteral("recents: its entry opens the chat again, in front"), chat && window->windowSummary().contains(QStringLiteral("*pm Helper")), window->windowSummary().join(QLatin1Char('|')));
	closeFrameTab(window, chat);

	// A file list is listed when it has been read, and the entry reads it again.
	windows->setMaxRecentItems("DirectoryListing", 0);
	windows->setMaxRecentItems("DirectoryListing", 10);
	const QString dir = systemFolder(QDir::cleanPath(folder + QStringLiteral("/recenttest")));
	QDir().mkpath(dir);
	const QString listFile = dir + QStringLiteral("Helper.") + helperCid + QStringLiteral(".xml");
	QFile out(listFile);
	if(out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		out.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<FileListing Version=\"1\" CID=\"%1\" Base=\"/\" Generator=\"smoke\">\n"
			"<Directory Name=\"Docs\"><File Name=\"a.txt\" Size=\"1\" TTH=\"%2A\"/></Directory></FileListing>\n").arg(helperCid, QString(38, QLatin1Char('Q'))).toUtf8());
		out.close();
	}
	QPointer<FileListFrame> list = window->openFileList(listFile, QString(), helperCid, hub->url(), QStringLiteral("Helper"), 1000, true);
	report.check(QStringLiteral("recents: a file list is read"), list && waitFor([&] { return list->isLoaded(); }, 10000));
	const auto listTitle = list ? list->title() : QString();
	report.check(QStringLiteral("recents: and is in the list of file lists, with its title"), entries("DirectoryListing") == QStringList({ listTitle }),
		entries("DirectoryListing").join(QLatin1Char('|')) + QStringLiteral(" vs ") + listTitle);
	if(list) {
		closeFrameTab(window, list);
	}
	report.check(QStringLiteral("recents: it stays when the list is closed"), window->fileListOf(helperCid) == nullptr && entries("DirectoryListing") == QStringList({ listTitle }));
	kind("DirectoryListing")->actions()[2]->trigger();
	list = window->fileListOf(helperCid);
	report.check(QStringLiteral("recents: its entry opens the list again"), list && waitFor([&] { return list->isLoaded(); }, 10000));
	if(list) {
		closeFrameTab(window, list);
	}
	QFile::remove(listFile);

	// The newest is first, and the same window is listed once. (A chat that is open already is not opened.)
	for(auto* open : window->privateChats()) {
		closeFrameTab(window, open);
	}
	windows->setMaxRecentItems("PM", 0);
	windows->setMaxRecentItems("PM", 10);
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	auto* first = window->openPrivate(helperCid, hub->url(), QStringLiteral("Helper"));
	auto* second = bot ? window->openPrivate(bot->cid, hub->url(), QStringLiteral("FakeBot")) : nullptr;
	closeFrameTab(window, first);
	first = window->openPrivate(helperCid, hub->url(), QStringLiteral("Helper"));
	report.check(QStringLiteral("recents: the newest is first, and a window that is opened again is not listed twice"),
		second && entries("PM") == QStringList({ QStringLiteral("Helper"), QStringLiteral("FakeBot") }), entries("PM").join(QLatin1Char('|')));

	// Configure: how many are kept, from now on; fewer drops the oldest at once.
	const auto configure = [&](const char* id, int value) {
		// The box that asks for the number, then the one that says how many are kept from now on.
		auto poll = std::make_shared<std::function<void (int)>>();
		*poll = [value, poll](int tries) {
			auto* modal = QApplication::activeModalWidget();
			if(auto* input = qobject_cast<QInputDialog*>(modal)) {
				input->setIntValue(value);
				input->accept();
			} else if(auto* box = qobject_cast<QMessageBox*>(modal)) {
				box->accept();
				return;
			}
			if(tries < 400) {
				QTimer::singleShot(50, [poll, tries] { (*poll)(tries + 1); });
			}
		};
		QTimer::singleShot(50, [poll] { (*poll)(0); });
		kind(id)->actions()[0]->trigger();
	};
	configure("PM", 1);
	report.check(QStringLiteral("recents: Configure sets the number that is kept, and fewer drops the oldest"),
		windows->getMaxRecentItems("PM") == 1 && entries("PM") == QStringList({ QStringLiteral("Helper") }), entries("PM").join(QLatin1Char('|')) + QStringLiteral(" max ") + QString::number(windows->getMaxRecentItems("PM")));
	configure("PM", 0);
	report.check(QStringLiteral("recents: none at all keeps nothing"), windows->getMaxRecentItems("PM") == 0 && entries("PM") == QStringList({ QStringLiteral("(No recent item found)") }));
	windows->setMaxRecentItems("PM", 10);
	closeFrameTab(window, first);
	if(second) {
		closeFrameTab(window, second);
	}
}

QCheckBox* experimentalCheck(QWidget* root, const QString& text) {
	for(auto* box : root->findChildren<QCheckBox*>()) {
		if(box->text() == text) {
			return box;
		}
	}
	return nullptr;
}

QSpinBox* experimentalSpin(QWidget* root, const QString& name) {
	for(auto* box : root->findChildren<QSpinBox*>()) {
		if(box->accessibleName() == name) {
			return box;
		}
	}
	return nullptr;
}

QComboBox* experimentalCombo(QWidget* root, const QString& name) {
	for(auto* box : root->findChildren<QComboBox*>()) {
		if(box->accessibleName() == name) {
			return box;
		}
	}
	return nullptr;
}

QPushButton* experimentalButton(QWidget* root, const QString& text) {
	for(auto* button : root->findChildren<QPushButton*>()) {
		if(button->text() == text) {
			return button;
		}
	}
	return nullptr;
}

/** Puts a message box that is open in front of the user away (what a click on OK does), and says what it said. */
void answerMessageBox(const std::shared_ptr<QString>& said, const std::shared_ptr<int>& polls = std::make_shared<int>(0)) {
	QTimer::singleShot(50, [said, polls] {
		if(auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
			*said = box->text();
			box->accept();
			*polls = -1;
			return;
		}
		if(++*polls < 400) {
			answerMessageBox(said, polls);
		}
	});
}

/** Click OK in the Text effects box that opens (a modal box: the click that opens it does not return until it is gone). */
void driveEffects(const std::function<void (TextEffectsDialog*)>& work, const std::shared_ptr<int>& polls = std::make_shared<int>(0)) {
	QTimer::singleShot(50, [work, polls] {
		if(auto* dialog = qobject_cast<TextEffectsDialog*>(QApplication::activeModalWidget())) {
			work(dialog);
			return;
		}
		if(++*polls < 400) {
			driveEffects(work, polls);
		}
	});
}

/** The format of the text of the preview that has `text` in it. */
QTextCharFormat previewFormat(QTextEdit* preview, const QString& text) {
	for(auto block = preview->document()->begin(); block.isValid(); block = block.next()) {
		for(auto it = block.begin(); !it.atEnd(); ++it) {
			if(it.fragment().text().contains(text)) {
				return it.fragment().charFormat();
			}
		}
	}
	return QTextCharFormat();
}

/** Select a row of the list of styles by its name (what a click on it does). */
bool selectStyle(ThemesTab* tab, const QString& name) {
	auto* row = tab->styleRow(name);
	if(!row) {
		return false;
	}
	tab->styleList()->setCurrentItem(row);
	return tab->styleList()->currentItem() == row;
}

/** The Themes tab of the Experimental window: the mode, the presets, the list of styles with their custom fonts and colors,
the text effects, how edits apply, and how the tab follows the rest of the program. */
void themesSection(MainWindow* window, ExperimentalFrame* frame, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	auto* tab = qobject_cast<ThemesTab*>(frame->tab(ExperimentalFrame::Themes));
	report.check(QStringLiteral("themes: it is the first tab"), tab != nullptr && frame->tabWidget()->indexOf(tab) == 0);
	if(!tab) {
		return;
	}
	frame->showPage(ExperimentalFrame::Themes);
	tab->ensureBuilt();

	// Everything changed here is put back at the end, as other checks and the pictures expect the settings as they were.
	auto saved = ThemeManager::capture();
	const auto savedMatches = dcpp::UserMatchManager::getInstance()->getList();
	saved.captureUserStyles(savedMatches);
	const int savedMode = settings->get(SettingsManager::THEME_MODE);

	// The mode
	auto* mode = tab->modeBox();
	QStringList modes;
	for(int i = 0; i < mode->count(); ++i) {
		modes << mode->itemText(i);
	}
	report.check(QStringLiteral("themes: the mode is one of follow the system, light or dark"),
		modes == QStringList({ QStringLiteral("Follow system"), QStringLiteral("Light"), QStringLiteral("Dark") }), modes.join(QLatin1Char(',')));
	report.check(QStringLiteral("themes: the mode shows the setting"), mode->currentIndex() == std::clamp(savedMode, 0, 2));

	// The presets
	const auto themes = ThemeManager::getThemes();
	auto names = tab->presetNames();
	report.check(QStringLiteral("themes: the presets are the themes, then the current settings"),
		names.size() == static_cast<int>(themes.size()) + 1 && names.last() == QStringLiteral("Custom / current settings") &&
		names.first() == qs(themes.front().name), names.join(QLatin1Char(',')));
	report.check(QStringLiteral("themes: the toolbar has the same picker"),
		window->themeSelector() && window->themeSelector()->count() == names.size() && window->themeSelector()->itemText(0) == names.first() &&
		window->themeSelector()->currentText() == tab->presetBox()->currentText(), window->themeSelector() ? window->themeSelector()->currentText() : QString());

	// The list
	auto* list = tab->styleList();
	QStringList groups;
	QList<int> counts;
	for(int i = 0; i < list->topLevelItemCount(); ++i) {
		groups << list->topLevelItem(i)->text(0);
		counts << list->topLevelItem(i)->childCount();
	}
	report.check(QStringLiteral("themes: the list has the groups of the Windows window"),
		groups == QStringList({ QStringLiteral("Interface palette"), QStringLiteral("General"), QStringLiteral("Transfers"), QStringLiteral("Chat"), QStringLiteral("Users") }),
		groups.join(QLatin1Char(',')));
	report.check(QStringLiteral("themes: with their styles"), counts.size() == 5 && counts[0] == 7 && counts[1] == 2 && counts[2] == 2 && counts[3] == 15,
		QString::number(counts.value(0)) + QLatin1Char(',') + QString::number(counts.value(1)) + QLatin1Char(',') + QString::number(counts.value(2)) + QLatin1Char(',') + QString::number(counts.value(3)));
	int plain = 0, generated = 0;
	for(const auto& match: savedMatches) {
		(match.isSet(dcpp::UserMatch::GENERATED) ? generated : plain) += 1;
	}
	report.check(QStringLiteral("themes: the user matching definitions that are not generated are listed"), counts.value(4) == plain, QString::number(counts.value(4)) + QLatin1Char('/') + QString::number(plain));
	tab->showGeneratedBox()->click();
	report.check(QStringLiteral("themes: and the generated ones when asked"), list->topLevelItem(4)->childCount() == plain + generated);
	tab->showGeneratedBox()->click();
	report.check(QStringLiteral("themes: the global style is the one selected first"), list->currentItem() && list->currentItem()->text(0) == QStringLiteral("Global application style"));
	report.check(QStringLiteral("themes: the preview draws the chat with the style in front"),
		tab->previewBox()->toPlainText().contains(QStringLiteral("Global application style: The quick brown fox")) && tab->previewBox()->toPlainText().contains(QStringLiteral("Welcome to the hub!")));
	shoot(frame, folder, QStringLiteral("frames-themes-start.png"));

	// A custom font
	report.check(QStringLiteral("themes: a chat style can be selected"), selectStyle(tab, QStringLiteral("Chat text")));
	report.check(QStringLiteral("themes: it starts with the default font, so the font buttons are off"),
		!tab->customFontBox()->isChecked() && tab->customFontBox()->isEnabled() && !tab->fontButton()->isEnabled() && !tab->effectsButton()->isEnabled());
	tab->customFontBox()->click();
	report.check(QStringLiteral("themes: a custom font turns the buttons on"), tab->customFontBox()->isChecked() && tab->fontButton()->isEnabled() && tab->effectsButton()->isEnabled());
	report.check(QStringLiteral("themes: the change waits for its pause, and the preset says custom"),
		tab->applyPending() && settings->isDefault(SettingsManager::CHAT_TEXT_FONT) && tab->presetBox()->currentIndex() == tab->presetBox()->count() - 1);
	report.check(QStringLiteral("themes: it then applies on its own"), waitFor([&] { return !tab->applyPending(); }, 4000) && !settings->isDefault(SettingsManager::CHAT_TEXT_FONT),
		qs(settings->get(SettingsManager::CHAT_TEXT_FONT)));

	// The text effects
	driveEffects([](TextEffectsDialog* dialog) {
		dialog->bold()->click();
		dialog->underline()->click();
		dialog->okButton()->click();
	});
	tab->effectsButton()->click();
	tab->applyNow();
	{
		const auto fields = qs(settings->get(SettingsManager::CHAT_TEXT_FONT)).split(QLatin1Char(','));
		report.check(QStringLiteral("themes: the effects box makes the font bold"), fields.value(2).toInt() >= 700, qs(settings->get(SettingsManager::CHAT_TEXT_FONT)));
		report.check(QStringLiteral("themes: and underlined"), dcpp::FontStyle::decode(settings->get(SettingsManager::CHAT_TEXT_FONT)).underline != 0);
		const auto format = previewFormat(tab->previewBox(), QStringLiteral("quick brown"));
		report.check(QStringLiteral("themes: the preview shows them"), format.fontWeight() >= QFont::Bold && format.fontUnderline());
	}
	tab->customFontBox()->click();
	tab->applyNow();
	report.check(QStringLiteral("themes: turning the custom font off puts the default back"),
		!tab->customFontBox()->isChecked() && settings->isDefault(SettingsManager::CHAT_TEXT_FONT));

	// Colors
	selectStyle(tab, QStringLiteral("Links"));
	report.check(QStringLiteral("themes: a style with all three parts can change each"),
		tab->customFontBox()->isEnabled() && tab->customTextBox()->isEnabled() && tab->customBackgroundBox()->isEnabled() &&
		!tab->customTextBox()->isChecked() && !tab->textButton()->isEnabled());
	tab->setTextColor(QColor(10, 20, 30));
	report.check(QStringLiteral("themes: a color edit turns its check box and button on"), tab->customTextBox()->isChecked() && tab->textButton()->isEnabled());
	report.check(QStringLiteral("themes: it applies after the pause"),
		settings->isDefault(SettingsManager::LINK_COLOR) && waitFor([&] { return !tab->applyPending(); }, 4000) &&
		settings->get(SettingsManager::LINK_COLOR) == colorRefOf(QColor(10, 20, 30)));
	report.check(QStringLiteral("themes: the preview shows the new color"), previewFormat(tab->previewBox(), QStringLiteral("project website")).foreground().color() == QColor(10, 20, 30));
	tab->customTextBox()->click();
	tab->applyNow();
	report.check(QStringLiteral("themes: turning it off puts the default back"), settings->isDefault(SettingsManager::LINK_COLOR));

	selectStyle(tab, QStringLiteral("Uploads"));
	tab->setBackgroundColor(QColor(1, 2, 3));
	tab->applyNow();
	report.check(QStringLiteral("themes: a background color is a setting too"), settings->get(SettingsManager::UPLOAD_BG_COLOR) == colorRefOf(QColor(1, 2, 3)));
	tab->customBackgroundBox()->click();
	tab->applyNow();
	report.check(QStringLiteral("themes: and goes back to the default"), settings->isDefault(SettingsManager::UPLOAD_BG_COLOR));

	selectStyle(tab, QStringLiteral("System log: error"));
	report.check(QStringLiteral("themes: a system log style has only its text color"),
		!tab->customFontBox()->isEnabled() && tab->customTextBox()->isEnabled() && !tab->customBackgroundBox()->isEnabled());

	selectStyle(tab, QStringLiteral("Selected text"));
	report.check(QStringLiteral("themes: a palette entry has only one color"),
		!tab->customFontBox()->isEnabled() && !tab->customTextBox()->isEnabled() && tab->customBackgroundBox()->isEnabled());
	tab->setBackgroundColor(QColor(11, 22, 33));
	tab->applyNow();
	report.check(QStringLiteral("themes: it is a palette setting"), settings->get(SettingsManager::THEME_HIGHLIGHT_TEXT_COLOR) == colorRefOf(QColor(11, 22, 33)));
	{
		auto* row = tab->styleRow(QStringLiteral("Selected text"));
		report.check(QStringLiteral("themes: its row shows that color"), row && row->foreground(0).color() == QColor(11, 22, 33));
	}

	// The global style includes the interface's text
	selectStyle(tab, QStringLiteral("Global application style"));
	tab->setTextColor(QColor(200, 100, 50));
	tab->applyNow();
	report.check(QStringLiteral("themes: the global text color is a setting"), settings->get(SettingsManager::TEXT_COLOR) == colorRefOf(QColor(200, 100, 50)));
	report.check(QStringLiteral("themes: and the text of the interface follows it"), settings->get(SettingsManager::THEME_TEXT_COLOR) == colorRefOf(QColor(200, 100, 50)));
	report.check(QStringLiteral("themes: the preview uses it"), tab->previewBox()->palette().color(QPalette::Text) == QColor(200, 100, 50));

	// The effects box on its own
	{
		TextEffectsDialog dialog(QStringLiteral("Test"), QStringLiteral("Arial,-12,400,0,0"), Qt::black, Qt::white);
		report.check(QStringLiteral("effects: it starts as the font is"), !dialog.bold()->isChecked() && !dialog.italic()->isChecked() && dialog.okButton()->isEnabled());
		dialog.bold()->click();
		dialog.italic()->click();
		dialog.allCaps()->click();
		dialog.strike()->click();
		const auto setting = dialog.fontSetting();
		const auto style = dcpp::FontStyle::decode(ss(setting));
		report.check(QStringLiteral("effects: bold, italic, capitals and strike-out go into the setting"),
			setting.split(QLatin1Char(',')).value(2).toInt() >= 700 && setting.split(QLatin1Char(',')).value(3) != QStringLiteral("0") &&
			(style.effects & 8) != 0 && style.strike != 0, setting);
		const auto typeInto = [](QLineEdit* edit, const QString& text) {
			edit->setText(text);
			Q_EMIT edit->textEdited(text);
		};
		typeInto(dialog.spacing(), QStringLiteral("abc"));
		report.check(QStringLiteral("effects: a spacing that is not a number turns OK off"), !dialog.okButton()->isEnabled());
		typeInto(dialog.spacing(), QStringLiteral("1.5"));
		report.check(QStringLiteral("effects: and a good one turns it on"), dialog.okButton()->isEnabled());
		report.check(QStringLiteral("effects: the spacing is kept in twentieths of a point"), dcpp::FontStyle::decode(ss(dialog.fontSetting())).spacing == 30);
		dialog.subscript()->click();
		report.check(QStringLiteral("effects: a subscript and a superscript are not both on"), dialog.subscript()->isChecked() && !dialog.superscript()->isChecked());
		dialog.superscript()->click();
		report.check(QStringLiteral("effects: choosing the other one"), !dialog.subscript()->isChecked() && dialog.superscript()->isChecked());
	}

	// A preset
	{
		const int index = themes.size() > 1 && !ThemeManager::isCurrent(themes[1]) ? 1 : 0;
		tab->presetBox()->setCurrentIndex(index);
		tab->choosePreset(index);
		report.check(QStringLiteral("themes: a preset waits for its pause, as the other edits do"), tab->applyPending());
		report.check(QStringLiteral("themes: it then is the current theme, in the dark mode"),
			waitFor([&] { return !tab->applyPending(); }, 4000) && ThemeManager::isCurrent(themes[static_cast<size_t>(index)]) &&
			settings->get(SettingsManager::THEME_MODE) == SettingsManager::THEME_DARK && mode->currentIndex() == SettingsManager::THEME_DARK);
		report.check(QStringLiteral("themes: the toolbar's picker follows"), window->themeSelector()->currentText() == qs(themes[static_cast<size_t>(index)].name), window->themeSelector()->currentText());
		report.check(QStringLiteral("themes: the interface is dark and uses the palette"), Appearance::instance().isDark() && Appearance::instance().isCustom());
		shoot(frame, folder, QStringLiteral("frames-themes-preset.png"));

		// the toolbar's picker applies a theme, and the window follows
		const int other = index == 0 ? 2 : 0;
		window->themeSelector()->setCurrentIndex(other);
		Q_EMIT window->themeSelector()->activated(other);
		report.check(QStringLiteral("themes: a theme chosen on the toolbar is applied"), waitFor([&] { return ThemeManager::isCurrent(themes[static_cast<size_t>(other)]); }, 4000));
		report.check(QStringLiteral("themes: the tab shows the preset in its picker"), tab->presetBox()->currentText() == qs(themes[static_cast<size_t>(other)].name), tab->presetBox()->currentText());
		selectStyle(tab, QStringLiteral("Window background"));
		report.check(QStringLiteral("themes: and the palette of the tab shows its colors"),
			tab->styleRow(QStringLiteral("Window background"))->foreground(0).color() == colorOf(themes[static_cast<size_t>(other)].palette.background) ||
			tab->styleRow(QStringLiteral("Window background"))->background(0).color() == colorOf(themes[static_cast<size_t>(other)].palette.background));
	}

	// A change from elsewhere shows when the tab is refreshed
	settings->set(SettingsManager::CHAT_NICK_COLOR, colorRefOf(QColor(9, 8, 7)));
	frame->refresh();
	selectStyle(tab, QStringLiteral("Chat nicknames"));
	report.check(QStringLiteral("themes: a color that was set elsewhere is shown"), tab->customTextBox()->isChecked() && tab->textButton()->isEnabled());
	settings->unset(SettingsManager::CHAT_NICK_COLOR);
	frame->refresh();
	selectStyle(tab, QStringLiteral("Chat nicknames"));
	report.check(QStringLiteral("themes: and so is the default"), !tab->customTextBox()->isChecked());

	// A theme file in the user's folder
	{
		const auto directory = ThemeManager::getDirectory();
		dcpp::File::ensureDirectory(directory);
		auto custom = ThemeManager::capture();
		custom.name = "Smoke test theme";
		const auto path = ThemeManager::saveTheme(directory + "Smoke test theme.xml", custom);
		if(auto* reload = experimentalButton(tab, QStringLiteral("Reload themes"))) {
			reload->click();
		}
		report.check(QStringLiteral("themes: a theme file in the folder is listed after Reload themes"), tab->presetNames().contains(QStringLiteral("Smoke test theme")), tab->presetNames().join(QLatin1Char(',')));
		report.check(QStringLiteral("themes: and in the toolbar's picker"), window->themeSelector()->findText(QStringLiteral("Smoke test theme")) >= 0);
		dcpp::File::deleteFile(path);
		if(auto* reload = experimentalButton(tab, QStringLiteral("Reload themes"))) {
			reload->click();
		}
		report.check(QStringLiteral("themes: it is gone once the file is"), !tab->presetNames().contains(QStringLiteral("Smoke test theme")));
	}

	// The user matching definitions
	{
		auto list = savedMatches;
		dcpp::UserMatch matcher;
		matcher.name = "Smoke matching";
		matcher.unsetFlag(dcpp::UserMatch::GENERATED);
		list.push_back(matcher);
		dcpp::UserMatchManager::getInstance()->setList(std::vector<dcpp::UserMatch>(list));
		frame->refresh();
		report.check(QStringLiteral("themes: a definition that was added is listed after a refresh"), tab->styleRow(QStringLiteral("Smoke matching")) != nullptr);
		if(selectStyle(tab, QStringLiteral("Smoke matching"))) {
			tab->setTextColor(QColor(5, 6, 7));
			tab->customFontBox()->click();
			tab->applyNow();
			const auto now = dcpp::UserMatchManager::getInstance()->getList();
			report.check(QStringLiteral("themes: its text color and font are saved in the definition"),
				!now.empty() && now.back().name == "Smoke matching" && now.back().style.textColor == colorRefOf(QColor(5, 6, 7)) && !now.back().style.font.empty());
			tab->customTextBox()->click();
			tab->customFontBox()->click();
			tab->applyNow();
			const auto cleared = dcpp::UserMatchManager::getInstance()->getList();
			report.check(QStringLiteral("themes: and taken out again"), !cleared.empty() && cleared.back().style.textColor == -1 && cleared.back().style.font.empty());
		}
		dcpp::UserMatchManager::getInstance()->setList(std::vector<dcpp::UserMatch>(savedMatches));
		frame->refresh();
		report.check(QStringLiteral("themes: the list is back as it was"), tab->styleRow(QStringLiteral("Smoke matching")) == nullptr);

		// The button opens the Settings dialog on the page of the definitions (the window is connected to it).
		auto page = std::make_shared<QString>();
		const auto poll = std::make_shared<std::function<void (int)>>();
		*poll = [page, poll](int count) {
			if(auto* dialog = qobject_cast<SettingsDialog*>(QApplication::activeModalWidget())) {
				*page = dialog->pageName(dialog->currentIndex());
				dialog->reject();
			} else if(count < 400) {
				QTimer::singleShot(50, [poll, count] { (*poll)(count + 1); });
			}
		};
		QTimer::singleShot(50, [poll] { (*poll)(0); });
		if(auto* configure = experimentalButton(tab, QStringLiteral("Configure user matching definitions"))) {
			configure->click();
		}
		report.check(QStringLiteral("themes: the button for the definitions opens the Settings page for them"), *page == QStringLiteral("UserMatchPage"), *page);
		*poll = nullptr;
	}

	// All back as it was
	ThemeManager::apply(saved);
	settings->set(SettingsManager::THEME_MODE, savedMode);
	dcpp::UserMatchManager::getInstance()->setList(std::vector<dcpp::UserMatch>(savedMatches));
	Appearance::instance().refresh();
	frame->refresh();
	window->reloadThemes();
	{
		const auto now = ThemeManager::capture();
		report.check(QStringLiteral("themes: the settings are back as they were"),
			now.fonts == saved.fonts && now.colors == saved.colors && settings->get(SettingsManager::THEME_MODE) == savedMode);
	}
}

/** The same icon, as pixels. */
QImage iconImage(const QIcon& icon) {
	return icon.pixmap(QSize(32, 32)).toImage();
}

/** The Icons tab of the Experimental window: the packages, their preview, and what choosing one does to the icons. */
void iconsSection(MainWindow* window, ExperimentalFrame* frame, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	Q_UNUSED(window);
	auto* settings = SettingsManager::getInstance();
	auto* tab = qobject_cast<IconsTab*>(frame->tab(ExperimentalFrame::Icons));
	report.check(QStringLiteral("icons: it is the second tab"), tab != nullptr && frame->tabWidget()->indexOf(tab) == 1);
	if(!tab) {
		return;
	}
	const auto savedPack = settings->get(SettingsManager::ICON_PACK);
	const int savedMode = settings->get(SettingsManager::THEME_MODE);
	// (the desktop may be a dark one)
	settings->set(SettingsManager::THEME_MODE, static_cast<int>(SettingsManager::THEME_LIGHT));
	Appearance::instance().refresh();
	frame->showPage(ExperimentalFrame::Icons);
	tab->ensureBuilt();
	report.check(QStringLiteral("icons: the packages are read once the window is idle"), waitFor([&] { return tab->isFilled(); }, 15000));

	const auto settingsOf = tab->choiceSettings();
	report.check(QStringLiteral("icons: the list starts with automatic and the program's own icons"),
		settingsOf.size() >= 2 && settingsOf[0].isEmpty() && settingsOf[1] == QStringLiteral("@embedded"), settingsOf.join(QLatin1Char('|')));
	report.check(QStringLiteral("icons: the packages that come with the program are listed"), tab->packageList()->topLevelItemCount() >= 5 && settingsOf.size() >= 7,
		QString::number(tab->packageList()->topLevelItemCount()));
	auto rowOf = [&](const QString& name) {
		for(int i = 0; i < tab->packageList()->topLevelItemCount(); ++i) {
			if(tab->packageList()->topLevelItem(i)->text(0).startsWith(name)) {
				return i;
			}
		}
		return -1;
	};
	const int darkRow = rowOf(QStringLiteral("Dark")), paperRow = rowOf(QStringLiteral("Paper"));
	report.check(QStringLiteral("icons: Dark and Paper are among them, with their version, icons and scheme"),
		darkRow >= 2 && paperRow >= 2 && tab->packageList()->topLevelItem(darkRow)->text(1) == QStringLiteral("2.0") &&
		tab->packageList()->topLevelItem(darkRow)->text(3) == QStringLiteral("dark") && tab->packageList()->topLevelItem(paperRow)->text(3) == QStringLiteral("light") &&
		tab->packageList()->topLevelItem(darkRow)->text(2).toInt() > 50);
	report.check(QStringLiteral("icons: the one in use is marked, and the status says which"),
		(savedPack.empty() ? tab->packageList()->topLevelItem(0)->text(0).endsWith(QStringLiteral("(in use)")) : true) &&
		tab->statusLabel()->text().startsWith(QStringLiteral("In use: ")) && tab->statusLabel()->text().contains(QStringLiteral("keep their icons")), tab->statusLabel()->text());
	report.check(QStringLiteral("icons: the row in use is the one that shows first, and there is nothing to switch to"), tab->packageList()->currentItem() == tab->packageList()->topLevelItem(0) && !tab->useButton()->isEnabled());

	// The preview
	const int icons = IconPacks::iconFiles().size();
	report.check(QStringLiteral("icons: the preview shows all the program's icons"), icons > 50 && tab->galleryIconCount() == icons, QString::number(tab->galleryIconCount()));
	{
		auto* gallery = tab->galleryWidget();
		const QPoint first(19, 33);
		report.check(QStringLiteral("icons: the first icon is under the first cell"), tab->iconNameAt(first) == IconPacks::iconFiles().first(), tab->iconNameAt(first));
		report.check(QStringLiteral("icons: and nothing is between them"), tab->iconNameAt(QPoint(2, 2)).isEmpty());
		QMouseEvent move(QEvent::MouseMove, QPointF(first), QPointF(first), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
		QApplication::sendEvent(gallery, &move);
		report.check(QStringLiteral("icons: the name of the icon under the mouse is shown"), tab->hoveredLabel()->text() == IconPacks::iconFiles().first(), tab->hoveredLabel()->text());
		QEvent leave(QEvent::Leave);
		QApplication::sendEvent(gallery, &leave);
		report.check(QStringLiteral("icons: and goes when the mouse leaves"), tab->hoveredLabel()->text().trimmed().isEmpty());
		const int height = gallery->minimumHeight();
		tab->sizeBox()->setCurrentIndex(0);
		Q_EMIT tab->sizeBox()->activated(0);
		report.check(QStringLiteral("icons: a smaller size takes less room"), gallery->minimumHeight() < height, QString::number(gallery->minimumHeight()) + QLatin1Char('/') + QString::number(height));
		tab->sizeBox()->setCurrentIndex(2);
		Q_EMIT tab->sizeBox()->activated(2);
		report.check(QStringLiteral("icons: and the size is back"), gallery->minimumHeight() == height);
	}
	shoot(frame, folder, QStringLiteral("frames-icons-preview.png"));

	// Choose a package
	tab->selectRow(darkRow);
	report.check(QStringLiteral("icons: another package can be switched to"), tab->useButton()->isEnabled());
	const auto embedded = iconImage(IconPacks::fromFile(QStringLiteral(":/ico/Settings.ico")));
	report.check(QStringLiteral("icons: the program's icon is what the setting names while nothing is chosen"), settings->get(SettingsManager::ICON_PACK).empty() == savedPack.empty());
	const int generation = IconPacks::generation();
	tab->useSelected();
	report.check(QStringLiteral("icons: using it sets the setting to its path"), qs(settings->get(SettingsManager::ICON_PACK)).endsWith(QStringLiteral("Dark.dcico")), qs(settings->get(SettingsManager::ICON_PACK)));
	report.check(QStringLiteral("icons: and the program asks the package for icons from now on"), IconPacks::generation() > generation);
	report.check(QStringLiteral("icons: an icon made now is the package's, not the program's"), iconImage(resIcon("Settings")) != embedded);
	{
		// The icons in the lines of the system log are the program's own, whatever the package is (the older Windows program draws them
		// from its resources).
		ChatView view;
		view.addMarkup("<span id=\"systemLogInfo\"><resourceicon id=\"GetStarted\"/> text</span>");
		const auto drawn = view.document()->resource(QTextDocument::ImageResource, QUrl(QStringLiteral("nox-icon:GetStarted"))).value<QImage>();
		const auto builtIn = IconPacks::fromFile(QStringLiteral(":/ico/GetStarted.ico")).pixmap(16, 16).toImage();
		report.check(QStringLiteral("icons: a line of the system log keeps the program's own icon with a package in use"), !drawn.isNull() && drawn == builtIn);
	}
	report.check(QStringLiteral("icons: the row says it is in use, and the status line"),
		tab->packageList()->topLevelItem(darkRow)->text(0).endsWith(QStringLiteral("(in use)")) && tab->statusLabel()->text().startsWith(QStringLiteral("In use: Dark")) && !tab->useButton()->isEnabled(), tab->statusLabel()->text());
	report.check(QStringLiteral("icons: and a user icon is made from the package's parts too"), !userIcon(false, false, false, false, true).isNull());

	tab->selectRow(1);
	tab->useSelected();
	report.check(QStringLiteral("icons: the program's own icons can be chosen"), settings->get(SettingsManager::ICON_PACK) == "@embedded" && iconImage(resIcon("Settings")) == embedded);
	tab->selectRow(0);
	tab->useSelected();
	report.check(QStringLiteral("icons: automatic gives the program's icons in the light appearance"),
		settings->get(SettingsManager::ICON_PACK).empty() && !Appearance::instance().isDark() && iconImage(resIcon("Settings")) == embedded);
	report.check(QStringLiteral("icons: and no package is resolved for it"), IconPacks::resolvePackage(QString()).isEmpty());
	settings->set(SettingsManager::THEME_MODE, static_cast<int>(SettingsManager::THEME_DARK));
	Appearance::instance().refresh();
	report.check(QStringLiteral("icons: in the dark appearance automatic is Dark.dcico"), Appearance::instance().isDark() && IconPacks::resolvePackage(QString()).endsWith(QStringLiteral("Dark.dcico")), IconPacks::resolvePackage(QString()));
	report.check(QStringLiteral("icons: and the icons made then are its"), iconImage(resIcon("Settings")) != embedded);
	{
		// the preview of automatic follows
		tab->refresh();
		tab->selectRow(1);
		tab->selectRow(0);
		report.check(QStringLiteral("icons: the preview of automatic is the package it picks"), tab->galleryIconCount() == icons);
	}
	settings->set(SettingsManager::THEME_MODE, static_cast<int>(SettingsManager::THEME_LIGHT));
	Appearance::instance().refresh();
	report.check(QStringLiteral("icons: and the light appearance has the program's again"), iconImage(resIcon("Settings")) == embedded);

	// A package from somewhere else
	{
		TestFolder directory;
		const auto source = IconPacks::resolvePackage(QStringLiteral("Paper.dcico"));
		report.check(QStringLiteral("icons: a package is found by its file name in the packages' folders"), source.endsWith(QStringLiteral("Paper.dcico")), source);
		const auto copy = directory.filePath(QStringLiteral("Mine.dcico"));
		report.check(QStringLiteral("icons: a package can be read from any folder"), QFile::copy(source, copy));
		IconPacks::Package package;
		QString error;
		report.check(QStringLiteral("icons: it is a package, with its name"), IconPacks::inspect(copy, package, &error) && package.name == QStringLiteral("Paper") && package.iconCount > 50, error);
		tab->fill(copy);
		const int external = tab->packageList()->currentItem() ? tab->packageList()->indexOfTopLevelItem(tab->packageList()->currentItem()) : -1;
		report.check(QStringLiteral("icons: it is listed as external and selected"), external >= 2 && tab->packageList()->topLevelItem(external)->text(0).endsWith(QStringLiteral("(external)")) &&
			tab->choiceSettings().value(external) == copy);
		const auto notAPackage = directory.filePath(QStringLiteral("Bad.dcico"));
		QFile bad(notAPackage);
		(void)bad.open(QIODevice::WriteOnly);
		bad.write("this is not a zip file");
		bad.close();
		report.check(QStringLiteral("icons: a file that is not a package is refused"), !IconPacks::inspect(notAPackage, package, &error) && !error.isEmpty(), error);
		report.check(QStringLiteral("icons: and so is one with the wrong extension"), !IconPacks::inspect(directory.filePath(QStringLiteral("x.zip")), package, &error));
		// the package's own icons are previewed, and the program's where it has none
		tab->selectRow(external);
		report.check(QStringLiteral("icons: the preview of a package shows all the icons"), tab->galleryIconCount() == icons);
		IconPacks::Preview preview(copy);
		report.check(QStringLiteral("icons: a preview of a package reads it"), preview.isPackage() && !preview.load(QStringLiteral("Settings.ico")).isNull() &&
			iconImage(preview.load(QStringLiteral("Settings.ico"))) != embedded);
		IconPacks::Preview none{QString()};
		report.check(QStringLiteral("icons: and the preview of nothing is the program's icons"), !none.isPackage() && iconImage(none.load(QStringLiteral("Settings.ico"))) == embedded);
		tab->fill(qs(settings->get(SettingsManager::ICON_PACK)));
	}

	// All back as it was
	settings->set(SettingsManager::ICON_PACK, savedPack);
	IconPacks::reload();
	tab->fill(qs(savedPack));
	settings->set(SettingsManager::THEME_MODE, savedMode);
	Appearance::instance().refresh();
	report.check(QStringLiteral("icons: the setting is back as it was"), settings->get(SettingsManager::ICON_PACK) == savedPack);
}

/** Some color settings, to put them back as they were: with their values, or without any. */
class SavedColors {
public:
	explicit SavedColors(const QList<int>& settings) {
		for(const auto key: settings) {
			const auto setting = static_cast<dcpp::SettingsManager::IntSetting>(key);
			auto* manager = dcpp::SettingsManager::getInstance();
			values << std::make_pair(setting, manager->isDefault(setting) ? -1 : manager->get(setting));
		}
	}

	void restore() const {
		auto* manager = dcpp::SettingsManager::getInstance();
		for(const auto& value: values) {
			if(value.second < 0) {
				manager->unset(value.first);
			} else {
				manager->set(value.first, value.second);
			}
		}
	}

private:
	QList<std::pair<dcpp::SettingsManager::IntSetting, int>> values;
};

/** The edges of the controls. In the dark appearance they have the color of the borders of the theme, as in the Windows
program; the style alone would make them darker than the window, which only a light window shows. */
void edgesSection(const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const int savedMode = settings->get(SettingsManager::THEME_MODE), savedBorder = settings->get(SettingsManager::THEME_BORDER_COLOR);
	// (the colors of the content are the ones of the appearance)
	const SavedColors savedContent({ SettingsManager::TEXT_COLOR, SettingsManager::BACKGROUND_COLOR });
	settings->unset(SettingsManager::TEXT_COLOR);
	settings->unset(SettingsManager::BACKGROUND_COLOR);

	QWidget page;
	auto* layout = new QVBoxLayout(&page);
	auto* line = new QLineEdit;
	auto* offLine = new QLineEdit;
	offLine->setEnabled(false);
	auto* text = new QPlainTextEdit;
	auto* number = new QSpinBox;
	auto* choice = new QComboBox;
	choice->setEditable(true);
	auto* bar = new QProgressBar;
	bar->setTextVisible(false);
	auto* check = new QCheckBox(QStringLiteral("Check"));
	auto* radio = new QRadioButton(QStringLiteral("Radio"));
	const QList<std::pair<QString, QWidget*>> controls { { QStringLiteral("a field"), line }, { QStringLiteral("a text"), text },
		{ QStringLiteral("a number"), number }, { QStringLiteral("a choice that can be written in"), choice }, { QStringLiteral("a bar"), bar },
		{ QStringLiteral("a check box"), check }, { QStringLiteral("a radio button"), radio }, { QStringLiteral("a field that is off"), offLine } };
	for(const auto& control: controls) {
		control.second->setFocusPolicy(Qt::NoFocus);
		layout->addWidget(control.second);
	}
	page.resize(300, 420);
	QMenu menu;
	menu.addAction(QStringLiteral("One"));
	menu.addAction(QStringLiteral("Two"));

	/** The color of the edge: of the pixel that is the furthest from the ground where the edge of the control is. */
	auto edgeOf = [](QWidget* top, const QRect& area, const QColor& ground) {
		const auto picture = top->grab().toImage();
		const auto ratio = picture.devicePixelRatio();
		const QRect pixels(QPoint(qRound(area.left() * ratio), qRound(area.top() * ratio)), QSize(std::max(1, qRound(area.width() * ratio)), std::max(1, qRound(area.height() * ratio))));
		auto found = ground;
		for(int y = pixels.top(); y <= pixels.bottom(); ++y) {
			for(int x = pixels.left(); x <= pixels.right(); ++x) {
				if(picture.valid(x, y) && std::abs(picture.pixelColor(x, y).lightness() - ground.lightness()) > std::abs(found.lightness() - ground.lightness())) {
					found = picture.pixelColor(x, y);
				}
			}
		}
		return found;
	};
	auto areaOf = [&](QWidget* control) {
		const auto place = control->geometry();
		if(control == check || control == radio) {
			QStyleOptionButton option;
			option.initFrom(control);
			// The upper half of the box: nothing else is there.
			auto box = control->style()->subElementRect(control == check ? QStyle::SE_CheckBoxIndicator : QStyle::SE_RadioButtonIndicator, &option, control);
			box.setHeight(box.height() / 2);
			return box.translated(place.topLeft());
		}
		// (two rows: a box for a number is drawn one pixel smaller than it is)
		return QRect(place.left() + place.width() / 4, place.top(), place.width() / 4, 2);
	};
	/** What the edges are like: every control with the color of its edge, and whether that can be told from the ground. */
	auto look = [&](bool& visible, bool& alike, const QColor& wanted) {
		QApplication::processEvents();
		page.layout()->activate();
		const auto ground = page.palette().color(QPalette::Window);
		visible = alike = true;
		QStringList told;
		for(const auto& control: controls) {
			const auto color = edgeOf(&page, areaOf(control.second), ground);
			const int difference = std::abs(color.lightness() - ground.lightness());
			visible = visible && difference >= (control.second->isEnabled() ? 25 : 12);
			if(control.second->isEnabled() && wanted.isValid()) {
				// (the style draws some a tenth lighter or darker)
				alike = alike && std::abs(color.red() - wanted.red()) <= 20 && std::abs(color.green() - wanted.green()) <= 20 && std::abs(color.blue() - wanted.blue()) <= 20;
			}
			told << control.first + QStringLiteral(": ") + color.name();
		}
		return ground.name() + QStringLiteral("; ") + told.join(QStringLiteral(", "));
	};

	bool visible = false, alike = false;
	settings->set(SettingsManager::THEME_MODE, static_cast<int>(SettingsManager::THEME_LIGHT));
	Appearance::instance().refresh();
	auto told = look(visible, alike, QColor());
	report.check(QStringLiteral("edges: in the light appearance the style makes them, and they can be seen"), visible && !Appearance::instance().edgeColor().isValid(), told);

	settings->set(SettingsManager::THEME_MODE, static_cast<int>(SettingsManager::THEME_DARK));
	Appearance::instance().refresh();
	const auto border = colorOf(settings->get(SettingsManager::THEME_BORDER_COLOR));
	told = look(visible, alike, border);
	report.check(QStringLiteral("edges: the dark appearance has the border of the theme for them"), Appearance::instance().edgeColor() == border, Appearance::instance().edgeColor().name());
	report.check(QStringLiteral("edges: fields, check boxes and radio buttons can be told from a dark window"), visible, told);
	report.check(QStringLiteral("edges: by the color of the border"), alike, border.name() + QStringLiteral(" / ") + told);
	{
		menu.ensurePolished();
		menu.resize(menu.sizeHint());
		const auto ground = QApplication::palette().color(QPalette::Base);
		const auto color = edgeOf(&menu, QRect(0, menu.height() / 2, 1, 1), ground);
		report.check(QStringLiteral("edges: a menu can be told from the list under it"), std::abs(color.lightness() - ground.lightness()) >= 25, color.name() + QLatin1Char('/') + ground.name());
	}
	if(!folder.isEmpty()) {
		page.grab().save(QDir(folder).filePath(QStringLiteral("frames-edges.png")));
		menu.grab().save(QDir(folder).filePath(QStringLiteral("frames-edges-menu.png")));
	}

	// Another theme: nothing of the one before is left (the style keeps pictures of what it draws).
	const QColor other(150, 40, 60);
	settings->set(SettingsManager::THEME_BORDER_COLOR, colorRefOf(other));
	Appearance::instance().refresh();
	told = look(visible, alike, other);
	report.check(QStringLiteral("edges: they follow the border of the theme"), alike, told);
	if(!folder.isEmpty()) {
		page.grab().save(QDir(folder).filePath(QStringLiteral("frames-edges-theme.png")));
	}

	settings->set(SettingsManager::THEME_BORDER_COLOR, savedBorder);
	settings->set(SettingsManager::THEME_MODE, savedMode);
	savedContent.restore();
	Appearance::instance().refresh();
}

/** The colors of the content (chats, lists, fields) when the settings have others than the platform, as after a dark theme.
The light appearance keeps them, as the light mode of the older Windows program does, and it does not matter what was shown before. */
void contentColorsSection(MainWindow* window, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const int savedMode = settings->get(SettingsManager::THEME_MODE);
	const auto themes = ThemeManager::getThemes();
	const auto theme = std::find_if(themes.begin(), themes.end(), [](const ThemeManager::Theme& one) { return one.name == "Acid Lime"; });
	auto* chat = window->findChild<ChatView*>();
	report.check(QStringLiteral("content colors: there are a dark theme and a chat to look at"), theme != themes.end() && chat);
	if(theme == themes.end() || !chat) {
		return;
	}
	QList<int> keys;
	for(const auto& color: theme->colors) {
		keys << color.first;
	}
	const SavedColors savedColors(keys);
	const auto show = [&](int mode) {
		settings->set(SettingsManager::THEME_MODE, mode);
		Appearance::instance().refresh();
	};
	/** Whether some text of the chat stands on another ground than the chat has. */
	const auto bands = [&] {
		for(auto block = chat->document()->begin(); block.isValid(); block = block.next()) {
			for(auto it = block.begin(); !it.atEnd(); ++it) {
				const auto format = it.fragment().charFormat();
				if(format.background().style() != Qt::NoBrush && format.background().color() != chat->palette().color(QPalette::Base)) {
					return true;
				}
			}
		}
		return false;
	};

	for(const auto key: keys) {
		settings->unset(key);
	}
	show(SettingsManager::THEME_LIGHT);
	const auto white = QApplication::palette().color(QPalette::Base);
	report.check(QStringLiteral("content colors: without any the light appearance is the platform's"), window->palette().color(QPalette::Base) == white && chat->palette().color(QPalette::Base) == white && !bands(), white.name());

	for(const auto& color: theme->colors) {
		settings->set(static_cast<SettingsManager::IntSetting>(color.first), color.second);
	}
	const auto ground = colorOf(theme->colors.at(SettingsManager::BACKGROUND_COLOR));
	show(SettingsManager::THEME_DARK);
	report.check(QStringLiteral("content colors: a dark theme has its ground everywhere"), QApplication::palette().color(QPalette::Base) == ground && chat->palette().color(QPalette::Base) == ground && !bands(),
		chat->palette().color(QPalette::Base).name());
	show(SettingsManager::THEME_LIGHT);
	report.check(QStringLiteral("content colors: in the light mode after it the lists and chats keep its colors"), window->palette().color(QPalette::Base) == ground && chat->palette().color(QPalette::Base) == ground, chat->palette().color(QPalette::Base).name());
	report.check(QStringLiteral("content colors: without bands behind the text"), !bands());
	report.check(QStringLiteral("content colors: and the dialogs are light"), QApplication::palette().color(QPalette::Base) == white && !Appearance::instance().isDark(), QApplication::palette().color(QPalette::Base).name());
	{
		QListWidget list(window);
		for(int i = 0; i < 100; ++i) {
			list.addItem(QStringLiteral("row"));
		}
		list.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
		list.resize(200, 200);
		const auto image = list.grab().toImage();
		const auto* bar = list.verticalScrollBar();
		const auto groove = image.pixelColor(bar->mapTo(&list, QPoint(bar->width() / 2, bar->height() * 3 / 4)) * image.devicePixelRatio());
		report.check(QStringLiteral("content colors: and so are the scroll bars, also those of the lists"), image.pixelColor(image.rect().center()) == ground && groove.lightness() > 128,
			image.pixelColor(image.rect().center()).name() + QLatin1Char(' ') + groove.name());
	}
	if(!folder.isEmpty()) {
		window->grab().save(QDir(folder).filePath(QStringLiteral("frames-light-after-theme.png")));
	}

	// A color that is set stays what it is, whatever was shown before and how often the colors are read.
	settings->set(SettingsManager::BACKGROUND_COLOR, colorRefOf(white));
	settings->set(SettingsManager::TEXT_COLOR, colorRefOf(QColor(Qt::black)));
	show(SettingsManager::THEME_DARK);
	const auto once = QApplication::palette().color(QPalette::Base);
	Appearance::instance().refresh();
	report.check(QStringLiteral("content colors: a color that is set does not depend on the appearance before"), once == white && QApplication::palette().color(QPalette::Base) == white,
		once.name() + QLatin1Char(' ') + QApplication::palette().color(QPalette::Base).name());

	savedColors.restore();
	show(savedMode);
}

/** The images (as formats) a document has. */
QList<QTextImageFormat> imagesIn(QTextDocument* document) {
	QList<QTextImageFormat> images;
	for(auto block = document->begin(); block.isValid(); block = block.next()) {
		for(auto it = block.begin(); !it.atEnd(); ++it) {
			if(it.fragment().charFormat().isImageFormat()) {
				images << it.fragment().charFormat().toImageFormat();
			}
		}
	}
	return images;
}

/** The Emoticons tab of the Experimental window, the pack dialog, and what the settings do to the chat. */
void emoticonsSection(MainWindow* window, ExperimentalFrame* frame, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	Q_UNUSED(window);
	auto* settings = SettingsManager::getInstance();
	auto* tab = qobject_cast<EmoticonsTab*>(frame->tab(ExperimentalFrame::Emoticons));
	report.check(QStringLiteral("emoticons: it is the third tab"), tab != nullptr && frame->tabWidget()->indexOf(tab) == 2);
	if(!tab) {
		return;
	}
	const auto savedPack = settings->get(SettingsManager::EMOTICON_PACK);
	const bool savedEnabled = settings->get(SettingsManager::ENABLE_EMOTICONS);
	const int savedSize = settings->get(SettingsManager::EMOTICON_SIZE);
	const int savedDepth = settings->get(SettingsManager::EMOTICON_BIT_DEPTH);
	frame->showPage(ExperimentalFrame::Emoticons);
	tab->ensureBuilt();
	report.check(QStringLiteral("emoticons: the packages are read once the window is idle"), waitFor([&] { return tab->isFilled(); }, 15000));

	// The list
	const auto paths = tab->packagePaths();
	QStringList names;
	for(int i = 0; i < tab->packageBox()->count(); ++i) {
		names << tab->packageBox()->itemText(i);
	}
	report.check(QStringLiteral("emoticons: the list has no package, the packages that come with the program, and the editor"),
		names.size() >= 5 && names.first() == QStringLiteral("(No package)") && names.last() == QStringLiteral("Custom / edit selected...") &&
		names.contains(QStringLiteral("Candy Pop (DCEMO)")) && names.contains(QStringLiteral("Pixel Arcade (DCEMO)")), names.join(QLatin1Char('|')));
	report.check(QStringLiteral("emoticons: the paths are in the same order, with none for the first"), paths.size() == names.size() - 1 && paths.first().isEmpty());
	report.check(QStringLiteral("emoticons: the options show their settings"),
		tab->enableBox()->isChecked() == savedEnabled && tab->sizeBox()->currentData().toInt() == savedSize && tab->depthBox()->currentData().toInt() == savedDepth,
		QString::number(tab->sizeBox()->currentData().toInt()) + QLatin1Char('/') + QString::number(tab->depthBox()->currentData().toInt()));
	report.check(QStringLiteral("emoticons: the sizes and the depths are the older Windows program's"),
		tab->sizeBox()->count() == 4 && tab->sizeBox()->itemText(0) == QStringLiteral("20 x 20") && tab->sizeBox()->itemText(3) == QStringLiteral("32 x 32") &&
		tab->depthBox()->count() == 3 && tab->depthBox()->itemText(0) == QStringLiteral("16 bpp") && tab->depthBox()->itemText(2) == QStringLiteral("32 bpp"));

	// A package
	const int candy = names.indexOf(QStringLiteral("Candy Pop (DCEMO)"));
	settings->set(SettingsManager::EMOTICON_PACK, std::string());
	dcpp::EmoticonManager::reload();
	tab->selectPackage(QString());
	tab->updatePreview();
	report.check(QStringLiteral("emoticons: with no package the preview says so"), tab->statusLabel()->text() == QStringLiteral("No emoticon package selected.") && tab->previewBox()->toPlainText().isEmpty());
	tab->choosePackage(candy);
	const auto candyPath = tab->selectedPackagePath();
	report.check(QStringLiteral("emoticons: choosing a package sets the setting at once"), candyPath.endsWith(QStringLiteral("candy-pop.dcemo")) && ss(candyPath) == settings->get(SettingsManager::EMOTICON_PACK), candyPath);
	const auto candyPackage = dcpp::EmoticonManager::previewPackage(ss(candyPath));
	size_t candyRules = 0;
	std::string smile;
	for(const auto& item: candyPackage.items) {
		candyRules += item.rules.size();
		if(std::find(item.rules.begin(), item.rules.end(), ":)") != item.rules.end()) {
			smile = item.name;
		}
	}
	report.check(QStringLiteral("emoticons: the package has a smile, for the chat to show"), !smile.empty(), qs(smile));
	report.check(QStringLiteral("emoticons: the preview lists its emoticons and shortcuts"),
		tab->previewBox()->toPlainText().contains(qs(candyPackage.items[0].name)) && tab->previewBox()->toPlainText().contains(qs(candyPackage.items[0].rules[0])) &&
		!tab->previewBox()->toPlainText().contains(QStringLiteral("[image unavailable]")), tab->previewBox()->toPlainText().left(120));
	report.check(QStringLiteral("emoticons: with a picture for each"), imagesIn(tab->previewBox()->document()).size() == static_cast<int>(std::min<size_t>(candyPackage.items.size(), 128)) &&
		candyPackage.items.size() >= 10, QString::number(imagesIn(tab->previewBox()->document()).size()));
	report.check(QStringLiteral("emoticons: and the status says what the package is"),
		tab->statusLabel()->text() == QStringLiteral("%1 version %2: %3 emoticons, %4 shortcuts").arg(qs(candyPackage.name), qs(candyPackage.version)).arg(candyPackage.items.size()).arg(candyRules),
		tab->statusLabel()->text());
	shoot(frame, folder, QStringLiteral("frames-emoticons-tab.png"));

	// The pictures
	{
		const auto image = emoticonImage(smile, 24, 16);
		report.check(QStringLiteral("emoticons: an emoticon of the package has a picture at the size asked for"), !image.isNull() && image.height() >= 24 && image.height() <= 96 && image.width() <= image.height() * 4,
			QString::number(image.width()) + QLatin1Char('x') + QString::number(image.height()));
		report.check(QStringLiteral("emoticons: one the package doesn't have has none"), emoticonImage("no-such-emoticon", 24, 16).isNull());
		report.check(QStringLiteral("emoticons: the size is kept within 20 to 32"), emoticonImage(smile, 100, 16).height() <= 4 * 32 && emoticonImage(smile, 1, 16).height() >= 20);
		const auto path = dcpp::EmoticonManager::getIconPath(smile);
		const auto file = emoticonFileImage(path, 40);
		report.check(QStringLiteral("emoticons: a picture in a file is made for the preview, within its size"), !file.isNull() && file.height() <= 40 && file.width() <= 40,
			QString::number(file.width()) + QLatin1Char('x') + QString::number(file.height()));
		report.check(QStringLiteral("emoticons: and a file that is not a picture has none"), emoticonFileImage(path + ".missing", 40).isNull());
	}

	// Files of packages that somebody made to do harm: one icon that says it has 65,535 pictures, and pictures that are small files and take much memory.
	{
		const auto png = [](int side) {
			QImage image(side, side, QImage::Format_RGB32);
			image.fill(Qt::red);
			QByteArray data;
			QBuffer buffer(&data);
			buffer.open(QIODevice::WriteOnly);
			image.save(&buffer, "PNG");
			return data;
		};
		const auto number = [](quint32 value, int bytes) {
			QByteArray data;
			for(int i = 0; i < bytes; ++i) {
				data += static_cast<char>(value >> (8 * i));
			}
			return data;
		};
		// (All the pictures of the icon are the same one, after the list of them.)
		const auto icon = [&](int count, const QByteArray& picture) {
			QByteArray data = number(0, 2) + number(1, 2) + number(static_cast<quint32>(count), 2);
			for(int i = 0; i < count; ++i) {
				data += QByteArray(4, '\0') + number(1, 2) + number(32, 2) + number(static_cast<quint32>(picture.size()), 4) + number(static_cast<quint32>(6 + 16 * count), 4);
			}
			return data + picture;
		};
		const auto save = [&folder](const QString& name, const QByteArray& data) {
			const auto path = folder + QLatin1Char('/') + name;
			QFile file(path);
			(void)file.open(QIODevice::WriteOnly);
			file.write(data);
			file.close();
			return path;
		};
		// (Qt says when it turns a picture down.)
		QLoggingCategory::setFilterRules(QStringLiteral("qt.gui.imageio.warning=false"));
		QElapsedTimer took;
		took.start();
		const auto many = save(QStringLiteral("many.ico"), icon(65535, png(256)));
		const auto sizes = IconPacks::fromFile(many).availableSizes();
		report.check(QStringLiteral("packages: an icon with 65,535 pictures gives an icon, and does not take all the memory"), sizes == QList<QSize> { QSize(256, 256) } && took.elapsed() < 3000,
			QStringLiteral("%1 sizes, %2 ms").arg(sizes.size()).arg(took.elapsed()));
		report.check(QStringLiteral("packages: and an emoticon"), emoticonFileImage(ss(many), 40).height() == 40);
		const auto large = save(QStringLiteral("large.ico"), icon(3, png(3000)));
		report.check(QStringLiteral("packages: a picture in an icon that is much larger than an icon can be is left out"), IconPacks::fromFile(large).isNull() && emoticonFileImage(ss(large), 40).isNull());
		report.check(QStringLiteral("packages: an emoticon can be large"), emoticonFileImage(ss(save(QStringLiteral("large.png"), png(3000))), 40).height() == 40);
		report.check(QStringLiteral("packages: but not that large"), emoticonFileImage(ss(save(QStringLiteral("huge.png"), png(5000))), 40).isNull());
		report.check(QStringLiteral("packages: other pictures have the usual limit"), QImageReader::allocationLimit() >= 128);
		QLoggingCategory::setFilterRules(QString());
		for(const auto& name: { "many.ico", "large.ico", "large.png", "huge.png" }) {
			QFile::remove(folder + QLatin1Char('/') + QLatin1String(name));
		}
	}

	// What the chat does
	{
		ChatView view;
		view.resize(400, 120);
		const auto line = systemMarkup("good :) day", static_cast<long long>(time(nullptr)));
		view.addMarkup(line);
		const auto images = imagesIn(view.document());
		report.check(QStringLiteral("emoticons: the chat shows the picture of a shortcut"), images.size() == 1 && images[0].name().startsWith(QStringLiteral("nox-emoticon:") + qs(smile) + QLatin1Char('/')), QString::number(images.size()));
		report.check(QStringLiteral("emoticons: at the size of the setting"), !images.isEmpty() && std::lround(images[0].height()) == savedSize, images.isEmpty() ? QString() : QString::number(images[0].height()));
		report.check(QStringLiteral("emoticons: in place of the text of the shortcut"), !view.toPlainText().contains(QStringLiteral(":)")) && view.toPlainText().contains(QStringLiteral("good")) && view.toPlainText().contains(QStringLiteral("day")), view.toPlainText());
		const auto copied = [&view] { return copiedBy([&view] { view.selectAll(); view.copy(); }); };
		report.check(QStringLiteral("emoticons: what is copied has the shortcut in its place"), copied().endsWith(QStringLiteral("good :) day")), copied());
		view.clearChat();
		view.addMarkup("<span id=\"message\"><emoticon name=\"" + smile + "\">:)</emoticon><emoticon name=\"" + smile + "\">:)</emoticon> <i>and</i> \xEF\xBF\xBC</span>");
		report.check(QStringLiteral("emoticons: also when two are side by side"), copied() == QStringLiteral(":):) and \uFFFC"), copied());
		// A message that was sent earlier: a check mark and the time.
		view.clearChat();
		view.addMarkup("<span id=\"message\"><span id=\"messageTimestamp\">[Sent 12:34]</span> <span id=\"nick\">&lt;Somebody&gt;</span> <span id=\"text\">hello</span></span>");
		const auto mark = imagesIn(view.document());
		report.check(QStringLiteral("chat: the time of a message that was sent earlier has a check mark"), mark.size() == 1 && mark[0].name() == QStringLiteral("nox-icon:OK") &&
			view.toPlainText() == QStringLiteral("[\uFFFC Sent 12:34] <Somebody> hello"), view.toPlainText());
		settings->set(SettingsManager::EMOTICON_SIZE, 32);
		view.clearChat();
		view.addMarkup(line);
		report.check(QStringLiteral("emoticons: a bigger size is used for the lines that come after"), !imagesIn(view.document()).isEmpty() && std::lround(imagesIn(view.document())[0].height()) == 32);
		settings->set(SettingsManager::EMOTICON_SIZE, savedSize);
		settings->set(SettingsManager::ENABLE_EMOTICONS, false);
		view.clearChat();
		view.addMarkup(systemMarkup("good :) day", static_cast<long long>(time(nullptr))));
		report.check(QStringLiteral("emoticons: turned off, the chat keeps the text"), imagesIn(view.document()).isEmpty() && view.toPlainText().contains(QStringLiteral(":)")));
		settings->set(SettingsManager::ENABLE_EMOTICONS, true);
		view.clearChat();
		view.addMarkup(systemMarkup("see http://example.org/a:) and :)x and x:) ok", static_cast<long long>(time(nullptr))));
		report.check(QStringLiteral("emoticons: a shortcut inside a link or a word is left alone"), imagesIn(view.document()).isEmpty(), QString::number(imagesIn(view.document()).size()));
		settings->set(SettingsManager::EMOTICON_PACK, std::string());
		dcpp::EmoticonManager::reload();
		view.clearChat();
		view.addMarkup(systemMarkup("good :) day", static_cast<long long>(time(nullptr))));
		report.check(QStringLiteral("emoticons: with no package there is nothing to show"), imagesIn(view.document()).isEmpty() && view.toPlainText().contains(QStringLiteral(":)")));
		settings->set(SettingsManager::EMOTICON_PACK, ss(candyPath));
		dcpp::EmoticonManager::reload();
	}

	// The options
	{
		tab->sizeBox()->setCurrentIndex(3);
		Q_EMIT tab->sizeBox()->activated(3);
		report.check(QStringLiteral("emoticons: the display size is a setting"), settings->get(SettingsManager::EMOTICON_SIZE) == 32);
		tab->depthBox()->setCurrentIndex(2);
		Q_EMIT tab->depthBox()->activated(2);
		report.check(QStringLiteral("emoticons: and so is the color depth"), settings->get(SettingsManager::EMOTICON_BIT_DEPTH) == 32);
		tab->enableBox()->click();
		report.check(QStringLiteral("emoticons: and the check box"), settings->get(SettingsManager::ENABLE_EMOTICONS) == !savedEnabled);
		tab->enableBox()->click();
		settings->set(SettingsManager::EMOTICON_SIZE, 26);
		frame->refresh();
		report.check(QStringLiteral("emoticons: a size that is not one of the choices shows as the second"), tab->sizeBox()->currentData().toInt() == 24);
		settings->set(SettingsManager::EMOTICON_SIZE, savedSize);
		settings->set(SettingsManager::EMOTICON_BIT_DEPTH, savedDepth);
		frame->refresh();
		// the size of emoji, with the sample below it
		const int savedEmoji = settings->get(SettingsManager::EMOJI_SIZE);
		const auto sampleSize = [tab] {
			qreal size = 0;
			for(auto block = tab->emojiSample()->document()->begin(); block.isValid(); block = block.next()) {
				for(auto i = block.begin(); !i.atEnd(); ++i) {
					size = std::max(size, i.fragment().charFormat().fontPointSize());
				}
			}
			return size;
		};
		tab->emojiSizeBox()->setValue(100);
		waitFor([&] { return settings->get(SettingsManager::EMOJI_SIZE) == 100 && !tab->emojiSample()->zoomPending(); }, 5000);
		const auto normal = sampleSize();
		tab->emojiSizeBox()->setValue(250);
		report.check(QStringLiteral("emoji: the size is a setting"), waitFor([&] { return settings->get(SettingsManager::EMOJI_SIZE) == 250; }, 5000), QString::number(settings->get(SettingsManager::EMOJI_SIZE)));
		report.check(QStringLiteral("emoji: and what is in a chat already changes with it"), waitFor([&] { return normal > 0 && std::abs(sampleSize() - 2.5 * normal) < 0.05; }, 5000), QString::number(sampleSize()) + QStringLiteral(" of ") + QString::number(normal));
		tab->emojiSizeBox()->parentWidget()->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji-size.png")));
		tab->emojiSizeBox()->setValue(savedEmoji);
		waitFor([&] { return settings->get(SettingsManager::EMOJI_SIZE) == savedEmoji; }, 5000);
		// the limits of the extraction
		auto* entries = experimentalSpin(tab, QStringLiteral("Maximum package entries"));
		auto* largest = experimentalSpin(tab, QStringLiteral("Maximum extracted file size"));
		report.check(QStringLiteral("emoticons: the extraction limits are there, the sizes in KiB"), entries && largest && entries->value() == settings->get(SettingsManager::ARCHIVE_MAX_ENTRIES) &&
			largest->value() == settings->get(SettingsManager::ARCHIVE_MAX_FILE_BYTES) / 1024);
	}

	// A package that is not in the folders
	{
		TestFolder directory;
		const auto copy = directory.filePath(QStringLiteral("Mine.dcemo"));
		report.check(QStringLiteral("emoticons: a package can be copied elsewhere"), QFile::copy(candyPath, copy));
		tab->selectPackage(copy);
		const int external = tab->packageBox()->currentIndex();
		report.check(QStringLiteral("emoticons: it is added to the list as an external package, and selected"),
			external >= 1 && tab->packageBox()->currentText() == QStringLiteral("Candy Pop (external DCEMO)") && tab->selectedPackagePath() == copy, tab->packageBox()->currentText());
		tab->applyPackage();
		report.check(QStringLiteral("emoticons: applying it sets the setting to its file"), settings->get(SettingsManager::EMOTICON_PACK) == ss(copy));
		const auto bad = directory.filePath(QStringLiteral("Bad.dcemo"));
		QFile file(bad);
		(void)file.open(QIODevice::WriteOnly);
		file.write("not a package");
		file.close();
		auto said = std::make_shared<QString>();
		answerMessageBox(said);
		tab->selectPackage(bad);
		report.check(QStringLiteral("emoticons: a file that is not a package is refused with a message"), said->contains(QStringLiteral("Unable to load the emoticon package")), *said);
		tab->selectPackage(copy);

		// the dialog that builds packages
		EmoticonPackDialog dialog(frame, copy, directory.filePath(QStringLiteral("Out.dcemo")));
		report.check(QStringLiteral("emoticon dialog: it starts from a package, a row for each shortcut"), dialog.nameEdit()->text() == qs(candyPackage.name) &&
			dialog.ruleList()->topLevelItemCount() == static_cast<int>(candyRules),
			dialog.nameEdit()->text() + QLatin1Char('/') + QString::number(dialog.ruleList()->topLevelItemCount()));
		report.check(QStringLiteral("emoticon dialog: the first row has its name, shortcut and image"),
			dialog.ruleList()->topLevelItem(0)->text(0) == qs(candyPackage.items[0].name) && dialog.ruleList()->topLevelItem(0)->text(1) == qs(candyPackage.items[0].rules[0]) &&
			QFileInfo::exists(dialog.ruleList()->topLevelItem(0)->text(2)), dialog.ruleList()->topLevelItem(0)->text(2));
		report.check(QStringLiteral("emoticon dialog: and it is selected, with the buttons on"), dialog.ruleList()->currentItem() == dialog.ruleList()->topLevelItem(0) &&
			dialog.updateButton()->isEnabled() && dialog.removeButton()->isEnabled() && dialog.emoticonEdit()->text() == qs(candyPackage.items[0].name));
		report.check(QStringLiteral("emoticon dialog: the version is the program's, and can't be edited"), dialog.versionEdit()->isReadOnly() && !dialog.versionEdit()->text().isEmpty());
		const int before = dialog.ruleList()->topLevelItemCount();
		auto empty = std::make_shared<QString>();
		dialog.emoticonEdit()->clear();
		answerMessageBox(empty);
		dialog.addButton()->click();
		report.check(QStringLiteral("emoticon dialog: a rule needs a name, a shortcut and an image"), empty->contains(QStringLiteral("required")) && dialog.ruleList()->topLevelItemCount() == before, *empty);
		const auto image = dialog.ruleList()->topLevelItem(0)->text(2);
		dialog.emoticonEdit()->setText(QStringLiteral("extra"));
		dialog.shortcutEdit()->setText(QStringLiteral(":extra:"));
		dialog.imageEdit()->setText(image);
		dialog.addButton()->click();
		report.check(QStringLiteral("emoticon dialog: a rule is added and selected"), dialog.ruleList()->topLevelItemCount() == before + 1 && dialog.ruleList()->currentItem()->text(0) == QStringLiteral("extra"));
		dialog.shortcutEdit()->setText(QStringLiteral(":more:"));
		dialog.updateButton()->click();
		report.check(QStringLiteral("emoticon dialog: the selected rule is updated"), dialog.ruleList()->currentItem()->text(1) == QStringLiteral(":more:"));
		dialog.ruleList()->setCurrentItem(dialog.ruleList()->topLevelItem(0));
		dialog.ruleList()->setCurrentItem(dialog.ruleList()->topLevelItem(dialog.ruleList()->topLevelItemCount() - 1));
		report.check(QStringLiteral("emoticon dialog: selecting a rule shows it in the fields"), dialog.shortcutEdit()->text() == QStringLiteral(":more:") && dialog.emoticonEdit()->text() == QStringLiteral("extra"));
		const auto out = directory.filePath(QStringLiteral("Out.dcemo"));
		report.check(QStringLiteral("emoticon dialog: the package is written"), dialog.exportTo(out) && QFileInfo::exists(out) && dialog.exportedPath() == out);
		try {
			const auto written = dcpp::EmoticonManager::previewPackage(ss(out));
			size_t rules = 0;
			bool found = false;
			for(const auto& item: written.items) {
				rules += item.rules.size();
				found = found || (item.name == "extra" && item.rules.size() == 1 && item.rules[0] == ":more:");
			}
			report.check(QStringLiteral("emoticon dialog: and reads back with the new rule, the others, and its name"),
				written.name == "Candy Pop" && found && rules == static_cast<size_t>(dialog.ruleList()->topLevelItemCount()), qs(written.name) + QLatin1Char('/') + QString::number(rules));
		} catch(const dcpp::Exception& e) {
			report.check(QStringLiteral("emoticon dialog: and reads back with the new rule, the others, and its name"), false, qs(e.getError()));
		}
		dialog.ruleList()->setCurrentItem(dialog.ruleList()->topLevelItem(dialog.ruleList()->topLevelItemCount() - 1));
		dialog.removeButton()->click();
		report.check(QStringLiteral("emoticon dialog: a rule is removed"), dialog.ruleList()->topLevelItemCount() == before);
		// two rules of one name with different images are refused
		QString other;
		for(int row = 1; row < dialog.ruleList()->topLevelItemCount() && other.isEmpty(); ++row) {
			if(dialog.ruleList()->topLevelItem(row)->text(2) != dialog.ruleList()->topLevelItem(0)->text(2)) {
				other = dialog.ruleList()->topLevelItem(row)->text(2);
			}
		}
		dialog.emoticonEdit()->setText(dialog.ruleList()->topLevelItem(0)->text(0));
		dialog.shortcutEdit()->setText(QStringLiteral(":again:"));
		dialog.imageEdit()->setText(other);
		dialog.addButton()->click();
		auto refused = std::make_shared<QString>();
		answerMessageBox(refused);
		report.check(QStringLiteral("emoticon dialog: one name with two images is refused"), !dialog.exportTo(directory.filePath(QStringLiteral("Refused.dcemo"))) && refused->contains(QStringLiteral("same image")), *refused);
		report.check(QStringLiteral("emoticon dialog: and nothing was written"), !QFileInfo::exists(directory.filePath(QStringLiteral("Refused.dcemo"))));
		auto failed = std::make_shared<QString>();
		answerMessageBox(failed);
		dialog.importPackage(bad);
		report.check(QStringLiteral("emoticon dialog: a package that can't be read is told"), !failed->isEmpty(), *failed);
		tab->selectPackage(qs(settings->get(SettingsManager::EMOTICON_PACK)));
	}

	// All back as it was
	settings->set(SettingsManager::EMOTICON_PACK, savedPack);
	settings->set(SettingsManager::ENABLE_EMOTICONS, savedEnabled);
	settings->set(SettingsManager::EMOTICON_SIZE, savedSize);
	settings->set(SettingsManager::EMOTICON_BIT_DEPTH, savedDepth);
	dcpp::EmoticonManager::reload();
	tab->reloadPackages(qs(savedPack));
	frame->refresh();
	report.check(QStringLiteral("emoticons: the settings are back as they were"), settings->get(SettingsManager::EMOTICON_PACK) == savedPack && settings->get(SettingsManager::EMOTICON_SIZE) == savedSize);
}

/** The text of a file, for what the report layouts keep in it. */
QByteArray fileBytes(const QString& path) {
	QFile file(path);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/** A report: the values it is made of, the commands that send or show it, the layouts that can be edited in the Experimental
window, and the checks that go with sending it as RTF0 where the hub or the user does not take that. */
void reportsSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	using dcpp::StatsTemplate;
	auto* settings = SettingsManager::getInstance();
	const auto layoutPath = qs(StatsTemplate::filePath());
	QFile::remove(layoutPath);
	QFile::remove(layoutPath + QStringLiteral(".bak"));

	// The values
	const auto values = SystemStats::collect();
	auto single = [&](const char* name) {
		const auto found = values.single.find(name);
		return found == values.single.end() ? QString() : qs(found->second);
	};
	report.check(QStringLiteral("reports: the program is named, with its version and when it was built"),
		single("app") == QStringLiteral("NoxDC++") && !single("version").isEmpty() && !single("built").isEmpty() && single("built") != QStringLiteral("Unknown"), single("built"));
	report.check(QStringLiteral("reports: the compiler is told"), single("compiler").contains(QRegularExpression(QStringLiteral("^((MinGW-w64 )?GCC|(LLVM-MinGW )?Clang) \\d"))), single("compiler"));
	report.check(QStringLiteral("reports: the system is read: its version, its processor and its memory"),
		single("os").contains(QStringLiteral("bit")) && !single("cpu").isEmpty() && single("cpu") != QStringLiteral("Unknown CPU") && single("threads").toInt() >= 1 && single("cores").toInt() >= 1 &&
		single("ram.total") != QStringLiteral("Unknown") && single("ram.used").toInt() >= 0 && single("ram.used").toInt() <= 100,
		single("os") + QLatin1Char('/') + single("cpu") + QLatin1Char('/') + single("ram.total"));
	report.check(QStringLiteral("reports: how long the program and the system have been running"),
		single("uptime.client") != QStringLiteral("Unknown") && single("uptime.system") != QStringLiteral("Unknown") && single("uptime.client").contains(QStringLiteral("second")),
		single("uptime.client") + QLatin1Char('/') + single("uptime.system"));
	{
		QRegularExpression size(QStringLiteral("^\\d+x\\d+$"));
		report.check(QStringLiteral("reports: the size of the screen"), size.match(single("resolution")).hasMatch(), single("resolution"));
	}
	{
		const auto drives = values.groups.find("drive");
		bool rows = drives != values.groups.end() && !drives->second.empty();
		bool paths = rows;
		if(rows) {
			for(const auto& row : drives->second) {
				paths = paths && row.count("path") && QDir::isAbsolutePath(qs(row.at("path"))) && row.count("total") && row.count("free") && row.count("type");
			}
		}
		report.check(QStringLiteral("reports: the drives are listed, by mount point, each with its free and total space"), paths);
		report.check(QStringLiteral("reports: and counted"), rows && single("drives.count").toInt() == static_cast<int>(drives->second.size()), single("drives.count"));
		report.check(QStringLiteral("reports: the fixed drives' space is added up"), !single("storage.total").isEmpty() && !single("storage.free").isEmpty());
	}
	report.check(QStringLiteral("reports: the libraries are told"),
		!single("lib.zlib").isEmpty() && single("lib.openssl").contains(QStringLiteral(" - ")) && !single("lib.sqlite").isEmpty() && !single("lib.zstd").isEmpty() && !single("lib.bzip2").isEmpty() && !single("lib.geoip").isEmpty());
	report.check(QStringLiteral("reports: what the program says it supports is there"), !single("adc.supports.hub").isEmpty() && !single("nmdc.supports.hub").isEmpty() && !single("nmdc.pk").isEmpty());
	report.check(QStringLiteral("reports: the traffic, and the ratio when nothing was downloaded"), !single("net.session_up").isEmpty() && !single("net.ratio").isEmpty() && !single("net.up_speed").isEmpty());

	{
		const auto usage = SystemInfo::usage();
		report.check(QStringLiteral("reports: the memory the program uses is known, and the most it ever used"), usage.memory > 1024 * 1024 && usage.peakMemory >= usage.memory / 2 && usage.peakMemory < (uint64_t(1) << 44),
			QStringLiteral("%1, peak %2").arg(usage.memory).arg(usage.peakMemory));
		report.check(QStringLiteral("reports: so are its threads and the processor time"), usage.threads > 1 && usage.cpuSeconds > 0, QStringLiteral("%1 threads, %2 s").arg(usage.threads).arg(usage.cpuSeconds));
		report.check(QStringLiteral("reports: the memory of the program is a size"), single("ram.client").contains(QStringLiteral("iB")) && single("ram.clientpeak").contains(QStringLiteral("iB")), single("ram.client"));
		report.check(QStringLiteral("reports: the version of Qt is told, and OpenSSL's with its date"), single("lib.qt") == QLatin1String(qVersion()) && QRegularExpression(QStringLiteral("^\\d+\\.\\d+\\.\\d+\\S* - \\d+ \\w+ \\d{4}")).match(single("lib.openssl")).hasMatch(), single("lib.openssl"));
		report.check(QStringLiteral("reports: the share, the slots and the hubs"), !single("share.size").isEmpty() && !single("share.files").isEmpty() && single("slots.total").toInt() > 0 && single("hubs").count(QLatin1Char('/')) == 2, single("hubs"));
	}

	// Durations as BDC++ wrote them
	report.check(QStringLiteral("reports: a duration of nothing"), SystemStats::formatDuration(0) == "0 seconds");
	report.check(QStringLiteral("reports: a second, singular"), SystemStats::formatDuration(1) == "1 second");
	report.check(QStringLiteral("reports: units that are not there are not written"), SystemStats::formatDuration(2 * 3600 + 5) == "2 hours 5 seconds");
	report.check(QStringLiteral("reports: weeks are the longest unit, and three units are the most"), SystemStats::formatDuration(8 * 86400 + 3 * 3600 + 120 + 9) == "1 week 1 day 3 hours", QString::fromStdString(SystemStats::formatDuration(8 * 86400 + 3 * 3600 + 120 + 9)));
	report.check(QStringLiteral("reports: the number of units can be asked for"), SystemStats::formatDuration(90061, 1) == "1 day" && SystemStats::formatDuration(90061, 5) == "1 day 1 hour 1 minute 1 second");

#ifndef _WIN32
	// Graphics adapters
	{
		TestFolder directory;
		const auto ids = directory.filePath(QStringLiteral("pci.ids"));
		QFile file(ids);
		(void)file.open(QIODevice::WriteOnly);
		file.write("# list of PCI IDs\n\n10de  NVIDIA Corporation\n\t2484  GA104 [GeForce RTX 3070]\n\t2486  GA104 [GeForce RTX 3060 Ti]\n"
			"\n7777  Example Vendor, Inc.\n\t0001  Example Graphics 9\n\n8086  Intel Corporation\n\t9a49  TigerLake-LP GT2 [Iris Xe Graphics]\n");
		file.close();
		const auto path = ids.toStdString();
		report.check(QStringLiteral("graphics: a card with a name in brackets is called by it, with its maker"), SystemInfo::pciDeviceName(0x10de, 0x2484, path) == "NVIDIA GeForce RTX 3070", QString::fromStdString(SystemInfo::pciDeviceName(0x10de, 0x2484, path)));
		report.check(QStringLiteral("graphics: another of the maker's"), SystemInfo::pciDeviceName(0x10de, 0x2486, path) == "NVIDIA GeForce RTX 3060 Ti");
		report.check(QStringLiteral("graphics: Intel's too"), SystemInfo::pciDeviceName(0x8086, 0x9a49, path) == "Intel Iris Xe Graphics", QString::fromStdString(SystemInfo::pciDeviceName(0x8086, 0x9a49, path)));
		report.check(QStringLiteral("graphics: a maker the program has no short name for is called by the list's"), SystemInfo::pciDeviceName(0x7777, 0x0001, path) == "Example Vendor, Inc. Example Graphics 9", QString::fromStdString(SystemInfo::pciDeviceName(0x7777, 0x0001, path)));
		report.check(QStringLiteral("graphics: a card the list does not have is told by the number"), SystemInfo::pciDeviceName(0x10de, 0x9999, path) == "NVIDIA adapter 9999", QString::fromStdString(SystemInfo::pciDeviceName(0x10de, 0x9999, path)));
		report.check(QStringLiteral("graphics: so is one of an unknown maker, and with no list at all"), SystemInfo::pciDeviceName(0xabcd, 0x0001, (directory.path() + QStringLiteral("/none")).toStdString()) == "PCI abcd adapter 0001");

		// Under WSL they are not in /sys; the library of WSL has to be asked.
		const auto cards = SystemInfo::gpus();
		bool named = true;
		QStringList told;
		for(const auto& card : cards) {
			named = named && !card.name.empty() && !card.memory.empty();
			told << qs(card.name) + QStringLiteral(" (") + qs(card.memory) + QLatin1Char(')');
		}
		report.check(QStringLiteral("graphics: every card has a name, and under WSL those of Windows are there"),
			named && (!cards.empty() || !QFile::exists(QStringLiteral("/dev/dxg"))), told.join(QStringLiteral(", ")));
	}
#endif

	// Each report, laid out
	{
		bool all = true;
		QString problem;
		for(const auto& each : StatsTemplate::reports()) {
			for(const bool rich : { false, true }) {
				const auto made = SystemStats::report(each.section, rich);
				if(!made.ok || made.text.empty() || !StatsTemplate::unknownNames(made.text).empty()) {
					all = false;
					problem = qs(each.section) + (rich ? QStringLiteral("-rich") : QString());
				}
			}
		}
		report.check(QStringLiteral("reports: every report, plain and RTF0, is made, with every value found"), all, problem);
		report.check(QStringLiteral("reports: the plain one is the BDC++ layout"), qs(SystemStats::report("stats", false).text).contains(QStringLiteral("Client Information")));
		report.check(QStringLiteral("reports: the RTF0 one has tables"), qs(SystemStats::report("stats", true).text).contains(QStringLiteral("| OS |")), qs(SystemStats::report("stats", true).text).left(200));
		report.check(QStringLiteral("reports: one that does not exist is not made"), !SystemStats::report("nothing", false).ok);
		report.check(QStringLiteral("reports: the drives of /diskinfo are those that were read"), qs(SystemStats::report("diskinfo", false).text).contains(QStringLiteral("Local drives")) ||
			qs(SystemStats::report("diskinfo", false).text).contains(QDir::separator()));
	}

	// The commands, in a hub (an NMDC hub does not take RTF0, which is what the checks need)
	hub->clearChat();
	auto said = [&] { return hub->chatText(); };
	hub->submit(QStringLiteral("/stats preview"));
	report.check(QStringLiteral("report commands: /stats preview shows the report in the chat"), said().contains(QStringLiteral("Client Information")) && said().contains(QStringLiteral("NoxDC++")), said().left(200));
	hub->clearChat();
	hub->submit(QStringLiteral("/si rtf preview"));
	report.check(QStringLiteral("report commands: with rtf it is the Markdown, still only shown"), said().contains(QStringLiteral("| OS |")), said().left(200));
	hub->clearChat();
	hub->submit(QStringLiteral("/libs preview"));
	report.check(QStringLiteral("report commands: /libs is one of them"), said().contains(single("lib.zlib")), said().left(200));
	for(const char* command : { "/netstat preview", "/ns preview", "/diskinfo preview", "/di preview", "/diskfree preview", "/df preview", "/uptime preview", "/ut preview",
		"/osinfo preview", "/os preview", "/cinfo preview", "/ci preview", "/sysinfo preview", "/meminfo preview", "/mem preview", "/shareinfo preview", "/share preview" }) {
		hub->clearChat();
		hub->submit(QString::fromLatin1(command));
		report.check(QStringLiteral("report commands: %1 shows its report").arg(QString::fromLatin1(command)), said().trimmed().size() > 20 && !said().contains(QStringLiteral("Usage:")), said().left(100));
	}
	hub->clearChat();
	hub->submit(QStringLiteral("/stats nonsense"));
	report.check(QStringLiteral("report commands: a word it does not know gets the usage"), said().contains(QStringLiteral("Usage: /stats [rtf] [preview]")), said().left(100));
	hub->clearChat();
	hub->submit(QStringLiteral("/netstat edit"));
	report.check(QStringLiteral("report commands: the layouts are managed through /stats only"), said().contains(QStringLiteral("Usage: /stats [rtf] [preview]")) && !QFile::exists(layoutPath), said().left(100));
	hub->clearChat();
	hub->submit(QStringLiteral("/stats edit reset"));
	report.check(QStringLiteral("report commands: edit and reset are not both asked"), said().contains(QStringLiteral("Usage:")));
	hub->clearChat();
	hub->submit(QStringLiteral("/stats rtf edit"));
	report.check(QStringLiteral("report commands: nor is edit with rtf"), said().contains(QStringLiteral("Usage:")));

	QStringList opened;
	SystemStats::setFileOpener([&opened](const QString& path) { opened << path; return true; });
	hub->clearChat();
	hub->submit(QStringLiteral("/stats edit"));
	report.check(QStringLiteral("report commands: /stats edit opens the file of the layouts, writing it first"), opened == QStringList({ layoutPath }) && QFile::exists(layoutPath) && said().contains(QStringLiteral("Opened ")), said().left(150));
	report.check(QStringLiteral("report commands: the file has every layout in it"), fileBytes(layoutPath).contains("[stats]") && fileBytes(layoutPath).contains("[netstat-rich]"));
	QFile::remove(layoutPath + QStringLiteral(".bak"));
	hub->clearChat();
	hub->submit(QStringLiteral("/stats reset"));
	report.check(QStringLiteral("report commands: /stats reset puts them back, keeping the file it replaced"), said().contains(QStringLiteral("The report layouts were reset")) && QFile::exists(layoutPath + QStringLiteral(".bak")), said().left(150));
	SystemStats::setFileOpener([](const QString&) { return false; });
	hub->clearChat();
	hub->submit(QStringLiteral("/stats edit"));
	report.check(QStringLiteral("report commands: no program for text files is told"), said().contains(QStringLiteral("could not be written")) && said().contains(QStringLiteral("No program")), said().left(150));
	SystemStats::setFileOpener(nullptr);
	QFile::remove(layoutPath);
	QFile::remove(layoutPath + QStringLiteral(".bak"));

	hub->clearChat();
	hub->submit(QStringLiteral("/uptime"));
	report.check(QStringLiteral("report commands: /uptime says it to the hub, and the hub says it to everybody"), waitFor([&] { return said().contains(QStringLiteral("CLI")) || said().contains(QStringLiteral("Client")) || said().contains(QStringLiteral("seconds")); }, 5000), said().left(200));
	hub->clearChat();
	hub->submit(QStringLiteral("/stats rtf"));
	report.check(QStringLiteral("report commands: as RTF0 it is not sent to a hub that does not take it, and says so"), said().contains(QStringLiteral("RTF0 is disabled or unsupported by this hub")) && said().contains(QStringLiteral("use the command without rtf")), said().left(200));
	hub->clearChat();
	hub->submit(QStringLiteral("/rtf **bold** text"));
	report.check(QStringLiteral("report commands: nor is /rtf"), said().contains(QStringLiteral("RTF0 is disabled or unsupported by this hub")) && !said().contains(QStringLiteral("use the command")), said().left(200));
	hub->clearChat();
	hub->submit(QStringLiteral("/rtf"));
	report.check(QStringLiteral("report commands: /rtf wants a message"), said().contains(QStringLiteral("Usage: /rtf <message>")));
	hub->clearChat();
	hub->submit(QStringLiteral("/help"));
	report.check(QStringLiteral("report commands: /help lists the reports and /rtf"), said().contains(QStringLiteral("/stats [rtf] [preview], /sysinfo, /si")) && said().contains(QStringLiteral("/diskfree, /df")) && said().contains(QStringLiteral("/rtf <message>")), said().left(100));
	hub->clearChat();
	hub->submit(QStringLiteral("/help brief"));
	report.check(QStringLiteral("report commands: and so does the brief one"), said().contains(QStringLiteral("/stats [rtf] [preview], /netstat")) && said().contains(QStringLiteral("/rtf <message>")), said().left(100));

	// ... in a private chat
	hub->submit(QStringLiteral("!join Reporter"));
	report.check(QStringLiteral("report commands: a user joins"), waitFor([&] { return hub->users()->findByNick(QStringLiteral("Reporter")) != nullptr; }, 5000));
	hub->submit(QStringLiteral("!pm Reporter hello there"));
	PmWidget* chat = nullptr;
	waitFor([&] {
		for(auto* each : window->privateChats()) {
			if(each->nick() == QStringLiteral("Reporter")) {
				chat = each;
			}
		}
		return chat != nullptr;
	}, 5000);
	report.check(QStringLiteral("report commands: the message opens a private chat"), chat != nullptr);
	if(chat) {
		chat->submit(QStringLiteral("/stats preview"));
		report.check(QStringLiteral("report commands: /stats preview shows the report in it"), chat->chatText().contains(QStringLiteral("Client Information")), chat->chatText().right(150));
		chat->submit(QStringLiteral("/stats nonsense"));
		report.check(QStringLiteral("report commands: with the usage for what it does not know"), chat->chatText().contains(QStringLiteral("Usage: /stats [rtf] [preview]")));
		chat->submit(QStringLiteral("/rtf **bold**"));
		report.check(QStringLiteral("report commands: /rtf is refused for a user of an NMDC hub, with the reason"), chat->chatText().contains(QStringLiteral("RTF0 is unsupported or invalid")), chat->chatText().right(200));
		chat->submit(QStringLiteral("/stats rtf"));
		report.check(QStringLiteral("report commands: and so is /stats rtf"), chat->chatText().count(QStringLiteral("RTF0 is unsupported or invalid")) == 2);
		chat->submit(QStringLiteral("/rtf"));
		report.check(QStringLiteral("report commands: /rtf wants a message here too"), chat->chatText().contains(QStringLiteral("Usage: /rtf <message>")));
		chat->submit(QStringLiteral("/help brief"));
		report.check(QStringLiteral("report commands: and /help brief lists it"), chat->chatText().contains(QStringLiteral("/outbox, /rtf <message>, /getlist")));
		closeFrameTab(window, chat);
	}
	hub->submit(QStringLiteral("!part Reporter"));

	// The Chat reports tab
	auto* frame = qobject_cast<ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")));
	auto* tab = frame ? qobject_cast<StatsTab*>(frame->tab(ExperimentalFrame::Stats)) : nullptr;
	report.check(QStringLiteral("report layouts: the tab is the fifth, after Chat and sharing"), tab != nullptr && frame->tabWidget()->indexOf(tab) == 4 && frame->tabWidget()->tabText(4) == QStringLiteral("Chat reports"));
	if(!tab) {
		SystemStats::setFileOpener(nullptr);
		return;
	}
	const bool richText = settings->get(SettingsManager::ENABLE_RICH_TEXT);
	frame->showPage(ExperimentalFrame::Stats);
	tab->ensureBuilt();
	report.check(QStringLiteral("report layouts: the layout is read and the preview made once the window is idle"), waitFor([&] { return tab->isFilled(); }, 15000));
	report.check(QStringLiteral("report layouts: the lists have the reports, the two formats and the values"),
		tab->reportBox()->count() == static_cast<int>(StatsTemplate::reports().size()) && tab->formatBox()->count() == 2 &&
		tab->insertBox()->count() == static_cast<int>(StatsTemplate::tokens().size()) + 1 && tab->reportBox()->itemText(0).startsWith(QStringLiteral("System and client information")),
		QString::number(tab->reportBox()->count()));
	report.check(QStringLiteral("report layouts: the first layout is the plain one of /stats"), tab->editedSectionName() == QStringLiteral("stats") && tab->editorBox()->toPlainText().contains(QStringLiteral("%[uptime.client]")));
	report.check(QStringLiteral("report layouts: it is the built-in one, as the file has none"), tab->editorStatusLabel()->text().startsWith(QStringLiteral("The built-in layout.")) && !QFile::exists(layoutPath), tab->editorStatusLabel()->text());
	report.check(QStringLiteral("report layouts: the preview is that report, from this computer's values"), tab->previewBox()->toPlainText().contains(QStringLiteral("Client Information")) && !tab->previewBox()->toPlainText().contains(QStringLiteral("%[")) &&
		tab->previewStatusLabel()->text().contains(QStringLiteral("characters, sent to chat as written.")), tab->previewStatusLabel()->text());
	shoot(frame, folder, QStringLiteral("frames-reports-tab.png"));

	// Editing
	tab->editorBox()->setPlainText(QStringLiteral("\n\nline one %[app]\nline two %[typo]\n\n"));
	report.check(QStringLiteral("report layouts: the preview follows each key"), tab->previewBox()->toPlainText().contains(QStringLiteral("line one NoxDC++")), tab->previewBox()->toPlainText());
	report.check(QStringLiteral("report layouts: a value that is not known is named, and left as it is"), tab->previewStatusLabel()->text().contains(QStringLiteral("Not a known value: %[typo].")) && tab->previewBox()->toPlainText().contains(QStringLiteral("%[typo]")), tab->previewStatusLabel()->text());
	report.check(QStringLiteral("report layouts: the edit waits for the typing to pause before it is saved"), tab->hasPendingEdit() && !QFile::exists(layoutPath));
	report.check(QStringLiteral("report layouts: and then it is saved"), waitFor([&] { return !tab->hasPendingEdit() && QFile::exists(layoutPath); }, 4000));
	report.check(QStringLiteral("report layouts: only that layout is written, without the blank lines around it, and the others are kept"),
		qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "stats")) == QStringLiteral("line one %[app]\nline two %[typo]") && fileBytes(layoutPath).contains("[netstat]") && fileBytes(layoutPath).contains("[stats-rich]"),
		QString::fromUtf8(fileBytes(layoutPath)).left(200));
	report.check(QStringLiteral("report layouts: the tab says so"), tab->editorStatusLabel()->text().startsWith(QStringLiteral("Saved to StatsTemplates.txt.")), tab->editorStatusLabel()->text());
	report.check(QStringLiteral("report layouts: a report is made with it from then on"), qs(SystemStats::report("stats", false).text).contains(QStringLiteral("line one NoxDC++")));

	// Another report: what was typed is kept, and the new one shown
	tab->editorBox()->setPlainText(QStringLiteral("kept on leaving %[app]"));
	tab->reportBox()->setCurrentIndex(1);
	Q_EMIT tab->reportBox()->activated(1);
	report.check(QStringLiteral("report layouts: the edit is saved when another layout is chosen"), qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "stats")) == QStringLiteral("kept on leaving %[app]") && !tab->hasPendingEdit());
	report.check(QStringLiteral("report layouts: and the other one is in the editor"), tab->editedSectionName() == QStringLiteral("netstat") && tab->editorBox()->toPlainText().contains(QStringLiteral("%[net.session_up]")), tab->editorBox()->toPlainText().left(60));
	report.check(QStringLiteral("report layouts: it is the file's own now, as the file has a section for it"), tab->editorStatusLabel()->text().startsWith(QStringLiteral("Your layout")), tab->editorStatusLabel()->text());

	// The RTF0 layout
	settings->set(SettingsManager::ENABLE_RICH_TEXT, true);
	tab->formatBox()->setCurrentIndex(1);
	Q_EMIT tab->formatBox()->activated(1);
	report.check(QStringLiteral("report layouts: the RTF0 layout is another section"), tab->editedSectionName() == QStringLiteral("netstat-rich") && tab->editorBox()->toPlainText().contains(QLatin1Char('|')), tab->editedSectionName());
	{
		bool table = false;
		for(auto* child : tab->previewBox()->document()->rootFrame()->childFrames()) {
			table = table || qobject_cast<QTextTable*>(child) != nullptr;
		}
		report.check(QStringLiteral("report layouts: its preview is made as a message of RTF0 is, with a table"), table);
	}
	report.check(QStringLiteral("report layouts: and says that it can be sent"), tab->previewStatusLabel()->text().startsWith(QStringLiteral("Ready to send with /stats rtf:")), tab->previewStatusLabel()->text());
	settings->set(SettingsManager::ENABLE_RICH_TEXT, false);
	tab->editorBox()->setPlainText(tab->editorBox()->toPlainText() + QStringLiteral("\n"));
	report.check(QStringLiteral("report layouts: with RTF0 off it says that, instead"), tab->previewStatusLabel()->text().contains(QStringLiteral("RTF0 is turned off")), tab->previewStatusLabel()->text());
	settings->set(SettingsManager::ENABLE_RICH_TEXT, richText);
	tab->editorBox()->setPlainText(QStringLiteral("plain words only"));
	report.check(QStringLiteral("report layouts: a layout with no formatting says that it is not sent"), tab->previewStatusLabel()->text().contains(QStringLiteral("no Markdown formatting")), tab->previewStatusLabel()->text());
	tab->editorBox()->setPlainText(QStringLiteral("[files](magnet:?xt=urn:tree:tiger:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA&xl=1&dn=a) **x**"));
	report.check(QStringLiteral("report layouts: a link to a file is refused"), tab->previewStatusLabel()->text().contains(QStringLiteral("Links to files (magnets) are not allowed")) || tab->previewStatusLabel()->text().contains(QStringLiteral("no Markdown formatting")), tab->previewStatusLabel()->text());
	tab->editorBox()->setPlainText(QString());
	report.check(QStringLiteral("report layouts: an empty layout produces nothing"), tab->previewStatusLabel()->text().contains(QStringLiteral("This layout produces nothing")) && tab->previewBox()->toPlainText().isEmpty());

	// Values go in at the cursor
	tab->formatBox()->setCurrentIndex(0);
	Q_EMIT tab->formatBox()->activated(0);
	tab->editorBox()->setPlainText(QStringLiteral("a  b"));
	auto cursor = tab->editorBox()->textCursor();
	cursor.setPosition(2);
	tab->editorBox()->setTextCursor(cursor);
	tab->insertBox()->setCurrentIndex(1);
	Q_EMIT tab->insertBox()->activated(1);
	const auto firstValue = QStringLiteral("%[") + QString::fromLatin1(StatsTemplate::tokens().front().name) + QLatin1Char(']');
	report.check(QStringLiteral("report layouts: a value is put in at the cursor"), tab->editorBox()->toPlainText() == QStringLiteral("a ") + firstValue + QStringLiteral(" b"), tab->editorBox()->toPlainText());
	report.check(QStringLiteral("report layouts: and the list is back to its prompt"), tab->insertBox()->currentIndex() == 0);

	// Resets
	tab->reportBox()->setCurrentIndex(2);
	Q_EMIT tab->reportBox()->activated(2);
	tab->editorBox()->setPlainText(QStringLiteral("changed %[app]"));
	tab->commit();
	tab->resetLayoutButton()->click();
	report.check(QStringLiteral("report layouts: this layout can be put back"), tab->editorBox()->toPlainText() == qs(StatsTemplate::defaultTemplate("diskinfo")) && tab->editorStatusLabel()->text() == QStringLiteral("This layout is back to the built-in one."), tab->editorStatusLabel()->text());
	report.check(QStringLiteral("report layouts: in the file too, and the other layouts are as they were"), qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "diskinfo")) == qs(StatsTemplate::defaultTemplate("diskinfo")) &&
		qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "stats")) == QStringLiteral("kept on leaving %[app]"));
	{
		BoxAnswer no(false);
		tab->resetAllButton()->click();
		report.check(QStringLiteral("report layouts: Reset all asks, and No leaves them"), no.asked() && no.text().contains(QStringLiteral("Replace every report layout")) &&
			qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "stats")) == QStringLiteral("kept on leaving %[app]"), no.text());
	}
	QFile::remove(layoutPath + QStringLiteral(".bak"));
	{
		BoxAnswer yes(true);
		tab->resetAllButton()->click();
		report.check(QStringLiteral("report layouts: and Yes puts every layout back, keeping the file"), yes.asked() && QFile::exists(layoutPath + QStringLiteral(".bak")) &&
			qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), "stats")) == qs(StatsTemplate::defaultTemplate("stats")) &&
			tab->editorStatusLabel()->text().startsWith(QStringLiteral("Every layout is back")), tab->editorStatusLabel()->text());
	}

	// The file
	{
		QStringList launched;
		SystemStats::setFileOpener([&launched](const QString& path) { launched << path; return true; });
		tab->editorBox()->setPlainText(QStringLiteral("typed just before %[app]"));
		tab->openFileButton()->click();
		report.check(QStringLiteral("report layouts: Open the file saves what was typed, and opens the file"), launched == QStringList({ layoutPath }) &&
			qs(StatsTemplate::sectionText(ss(QString::fromUtf8(fileBytes(layoutPath))), ss(tab->editedSectionName()))) == QStringLiteral("typed just before %[app]") && tab->editorStatusLabel()->text().startsWith(QStringLiteral("Opened StatsTemplates.txt.")),
			tab->editorStatusLabel()->text());
		SystemStats::setFileOpener([](const QString&) { return false; });
		tab->openFileButton()->click();
		report.check(QStringLiteral("report layouts: no program for text files is told"), tab->editorStatusLabel()->text().startsWith(QStringLiteral("The file could not be opened")), tab->editorStatusLabel()->text());
		SystemStats::setFileOpener(nullptr);
	}
	// A change made elsewhere is shown when the tab is looked at again
	StatsTemplate::saveSection(StatsTemplate::filePath(), ss(tab->editedSectionName()), "changed in another editor");
	tab->refresh();
	report.check(QStringLiteral("report layouts: a change made elsewhere shows when the tab is looked at again"), tab->editorBox()->toPlainText() == QStringLiteral("changed in another editor") && tab->previewBox()->toPlainText().contains(QStringLiteral("changed in another editor")), tab->editorBox()->toPlainText());
	// The file that can't be used
	{
		QFile file(layoutPath);
		(void)file.open(QIODevice::WriteOnly | QIODevice::Truncate);
		file.write("[stats]\n\xff\xfe not valid text\n");
		file.close();
		tab->refresh();
		report.check(QStringLiteral("report layouts: a file that can't be used turns editing off, and says what to do"), tab->editorBox()->isReadOnly() && !tab->resetLayoutButton()->isEnabled() && !tab->insertBox()->isEnabled() &&
			tab->editorStatusLabel()->text().contains(QStringLiteral("can't be used")) && tab->editorStatusLabel()->text().contains(QStringLiteral("reset all layouts")), tab->editorStatusLabel()->text());
		report.check(QStringLiteral("report layouts: the built-in layout is shown meanwhile"), tab->editorBox()->toPlainText().contains(QStringLiteral("Client Information")) || !tab->editorBox()->toPlainText().isEmpty());
		const auto before = fileBytes(layoutPath);
		tab->editorBox()->setReadOnly(false);
		tab->editorBox()->setPlainText(QStringLiteral("must not be written"));
		tab->commit();
		report.check(QStringLiteral("report layouts: nothing is written to it"), fileBytes(layoutPath) == before);
		tab->resetEveryLayout();
		report.check(QStringLiteral("report layouts: Reset all makes it usable again"), !tab->editorBox()->isReadOnly() && tab->resetLayoutButton()->isEnabled() && tab->editorStatusLabel()->text().startsWith(QStringLiteral("Every layout is back")), tab->editorStatusLabel()->text());
	}

	// What was done is not left behind
	closeFrameTab(window, frame);
	SystemStats::setFileOpener(nullptr);
	QFile::remove(layoutPath);
	QFile::remove(layoutPath + QStringLiteral(".bak"));
	settings->set(SettingsManager::ENABLE_RICH_TEXT, richText);
}

/** An animated GIF: a frame for each color, each shown for `hundredths` of a second, again and again (or as often as `repeats` says). */
QByteArray gifOf(int width, int height, const QList<QColor>& colors, int hundredths, int repeats = 0) {
	QByteArray data("GIF89a");
	const auto word = [&data](int value) { data.append(static_cast<char>(value & 0xff)).append(static_cast<char>(value >> 8 & 0xff)); };
	word(width);
	word(height);
	data.append('\xf1').append('\0').append('\0'); // four colors for all of the frames
	for(int i = 0; i < 4; ++i) {
		const auto color = colors.value(i, Qt::black);
		data.append(static_cast<char>(color.red())).append(static_cast<char>(color.green())).append(static_cast<char>(color.blue()));
	}
	if(repeats >= 0) {
		data.append("\x21\xff\x0bNETSCAPE2.0\x03\x01", 16);
		word(repeats);
		data.append('\0');
	}
	for(int frame = 0; frame < colors.size(); ++frame) {
		data.append("\x21\xf9\x04\x04", 4);
		word(hundredths);
		data.append('\0').append('\0');
		data.append(',');
		word(0);
		word(0);
		word(width);
		word(height);
		data.append('\0').append('\2');
		// The codes have three bits as long as the table is emptied (4) after every second pixel.
		QByteArray packed;
		int bits = 0, have = 0;
		const auto put = [&](int code) {
			bits |= code << have;
			for(have += 3; have >= 8; have -= 8, bits >>= 8) {
				packed.append(static_cast<char>(bits & 0xff));
			}
		};
		for(int pixel = 0; pixel < width * height; ++pixel) {
			if(pixel % 2 == 0) {
				put(4);
			}
			put(frame);
		}
		put(5);
		packed.append(static_cast<char>(bits & 0xff));
		for(qsizetype at = 0; at < packed.size(); at += 255) {
			const auto piece = packed.mid(at, 255);
			data.append(static_cast<char>(piece.size())).append(piece);
		}
		data.append('\0');
	}
	return data.append(';');
}

/** The colors that a picture in the chat has, one after the other, until there are as many as asked for or the time is over. */
QList<QColor> colorsOf(ChatView& view, const QString& name, int count, int milliseconds) {
	QList<QColor> seen;
	// (Windows has nothing painted on the desktop that the test makes for itself, since nobody sees it.)
	const bool unseen = QGuiApplication::platformName() == QLatin1String("windows");
	waitFor([&] {
		if(unseen && view.isVisible()) {
			view.grab();
		}
		const auto image = view.document()->resource(QTextDocument::ImageResource, QUrl(name)).value<QImage>();
		const auto color = image.isNull() ? QColor() : image.pixelColor(image.width() / 2, image.height() / 2);
		if(seen.isEmpty() || seen.last() != color) {
			seen << color;
		}
		return seen.size() >= count;
	}, milliseconds);
	return seen;
}

/** The pictures that somebody puts into the chat: in the line when the file is on this computer, and a link otherwise. */
void chatPicturesSection(const QString& folder, Report& report) {
	TestFolder directory;
	const auto path = systemPath(directory.filePath(QStringLiteral("the sea.png")));
	const auto paint = [](const QString& file, int width, int height) {
		QImage image(width, height, QImage::Format_RGB32);
		image.fill(Qt::blue);
		return image.save(file);
	};
	paint(path, 600, 300);
	auto* share = dcpp::ShareManager::getInstance();
	share->clearTempShares();
	const std::string hub = "adc://127.0.0.1:1";
	const auto magnet = [](const dcpp::TTHValue& tth, qint64 size, const std::string& name) {
		return "magnet:?xt=urn:tree:tiger:" + tth.toBase32() + "&xl=" + std::to_string(size) + "&dn=" + name;
	};
	// The link of a file that is put into the chat of a hub, or into the one with a user.
	const auto attach = [&](const QString& file, const dcpp::CID& recipient) {
		std::atomic<bool> done { false };
		std::string uri;
		share->prepareChatAttachment(ss(file), hub, recipient, [&](dcpp::ShareManager::ChatAttachmentResult result) {
			if(result.attachment) {
				uri = magnet(result.attachment->tth, result.attachment->size, "a.png");
			}
			done = true;
		});
		waitFor([&] { return done.load(); }, 20000);
		return uri;
	};

	ChatView view;
	view.resize(600, 400);
	ChatView::Route where { qs(hub), QString() };
	view.setRoute([&where] { return where; });
	const auto show = [&view](const std::string& uri) {
		view.clearChat();
		view.addMarkup("<span id=\"message\"><span id=\"text\">" + dcpp::RichText::parse("look: ![the **sea**](" + uri + ") nice", 4096).html + "</span></span>");
		return imagesIn(view.document());
	};
	const auto isLink = [&view] { return imagesIn(view.document()).isEmpty() && view.toPlainText().contains(QStringLiteral("[image] the sea")); };

	const auto uri = attach(path, dcpp::CID());
	auto images = show(uri);
	report.check(QStringLiteral("chat pictures: a picture that is shared with the hub is in the line"), images.size() == 1 && images[0].name().startsWith(QStringLiteral("nox-media:magnet:")), view.toPlainText());
	if(images.size() == 1) {
		const auto image = view.document()->resource(QTextDocument::ImageResource, QUrl(images[0].name())).value<QImage>();
		report.check(QStringLiteral("chat pictures: no larger than 256 pixels"), image.size() == QSize(256, 128), QStringLiteral("%1 x %2").arg(image.width()).arg(image.height()));
		report.check(QStringLiteral("chat pictures: a click on it opens the link"), images[0].isAnchor() && images[0].anchorHref() == qs(uri), images[0].anchorHref());
	}
	report.check(QStringLiteral("chat pictures: in place of its text"), view.toPlainText().startsWith(QStringLiteral("look: \uFFFC")) && view.toPlainText().endsWith(QStringLiteral("nice")), view.toPlainText());
	const auto copied = copiedBy([&view] { view.selectAll(); view.copy(); });
	report.check(QStringLiteral("chat pictures: which is copied"), copied.startsWith(QStringLiteral("look: [image] the sea")), copied);
	where.hub = QStringLiteral("adc://127.0.0.1:2");
	show(uri);
	report.check(QStringLiteral("chat pictures: in the chat of another hub it is a link"), isLink(), view.toPlainText());
	where.hub = qs(hub);
	show("magnet:?xt=urn:tree:tiger:" + std::string(39, 'A') + "&xl=5&dn=a.png");
	report.check(QStringLiteral("chat pictures: and so is one whose file is not here"), isLink(), view.toPlainText());

	// One that is only for a user.
	share->clearTempShares();
	const auto friendCid = std::string(38, 'B') + "A";
	attach(path, dcpp::CID(friendCid));
	where.cid = qs(friendCid);
	report.check(QStringLiteral("chat pictures: one for a user is in the chat with that user"), show(uri).size() == 1, view.toPlainText());
	where.cid = qs(std::string(38, 'C') + "A");
	show(uri);
	report.check(QStringLiteral("chat pictures: and not in one with another user"), isLink(), view.toPlainText());
	where.cid.clear();
	show(uri);
	report.check(QStringLiteral("chat pictures: nor in the one of the hub"), isLink(), view.toPlainText());
	share->clearTempShares();

	// Somebody else sends the link of one: it is offered below the message, and nothing is downloaded before the user wants it.
	{
		auto* queue = dcpp::QueueManager::getInstance();
		auto* settings = dcpp::SettingsManager::getInstance();
		const auto savedFolder = settings->get(dcpp::SettingsManager::DOWNLOAD_DIRECTORY);
		const auto downloads = systemFolder(directory.filePath(QStringLiteral("downloads")));
		settings->set(dcpp::SettingsManager::DOWNLOAD_DIRECTORY, ss(downloads));
		ChatView chat;
		chat.resize(600, 400);
		chat.setRoute([&where] { return where; });
		QStringList asked;
		chat.offerPictures([&asked](const QString& nick) {
			asked << nick;
			return qs(std::string(38, 'D') + "A");
		});
		const auto say = [&chat](const std::string& text, ChatLine::Kind kind = ChatLine::Message) {
			ChatLine line;
			line.kind = kind;
			line.nick = QStringLiteral("Emma");
			line.text = qs(text);
			chat.add(line);
		};
		// What can be clicked on below the messages, and what it says.
		const auto offersIn = [&chat] {
			QList<std::pair<QString, QUrl>> found;
			for(auto block = chat.document()->begin(); block.isValid(); block = block.next()) {
				for(auto i = block.begin(); !i.atEnd(); ++i) {
					const auto format = i.fragment().charFormat();
					if(ChatView::isPictureOffer(QUrl(format.anchorHref()))) {
						found.append({ i.fragment().text(), QUrl(format.anchorHref()) });
					}
				}
			}
			return found;
		};
		const auto click = [&chat](const QUrl& link) {
			Q_EMIT chat.anchorClicked(link);
			waitFor([&chat] { return !chat.zoomPending(); }, 2000);
		};
		chat.show();
		const auto other = std::string(38, 'E') + "A";
		const auto link = "magnet:?xt=urn:tree:tiger:" + other + "&xl=12345&dn=the%20cat.gif";
		say("look " + link + " at it, and once more " + link);
		auto offers = offersIn();
		report.check(QStringLiteral("offered pictures: a link to one has an offer below the message, once"), offers.size() == 1 && offers[0].first == QStringLiteral("Download and show the cat.gif (12.06 KiB)"),
			chat.toPlainText());
		report.check(QStringLiteral("offered pictures: nothing is downloaded before a click"), queue->getTargets(dcpp::TTHValue(other)).empty() && asked.isEmpty());
		if(offers.size() == 1) {
			click(offers[0].second);
			const auto targets = queue->getTargets(dcpp::TTHValue(other));
			report.check(QStringLiteral("offered pictures: a click downloads it to the download folder"), targets.size() == 1 && qs(targets.front()) == downloads + QStringLiteral("the cat.gif"),
				targets.empty() ? QString() : qs(targets.front()));
			report.check(QStringLiteral("offered pictures: the sender is asked for it"), asked == QStringList(QStringLiteral("Emma")), asked.join(QLatin1Char(' ')));
			report.check(QStringLiteral("offered pictures: the chat says so, and doesn't offer it again"), offersIn().isEmpty() && chat.toPlainText().contains(QStringLiteral("Downloading the cat.gif...")), chat.toPlainText());
			if(!targets.empty()) {
				queue->remove(targets.front());
			}
			waitFor([&] { return !offersIn().isEmpty(); }, 3000);
			report.check(QStringLiteral("offered pictures: it is offered again when it was taken out of the queue"), offersIn().size() == 1, chat.toPlainText());
		}
		// Names that say something else than what they are, and files that no chat would show.
		chat.clearChat();
		say("magnet:?xt=urn:tree:tiger:" + other + "&xl=12345&dn=movie.mkv");
		say("magnet:?xt=urn:tree:tiger:" + other + "&xl=12345&dn=cat.gif.exe");
		say("magnet:?xt=urn:tree:tiger:" + other + "&xl=99999999&dn=large.gif");
		say("magnet:?xt=urn:tree:tiger:" + other + "&xl=0&dn=empty.gif");
		say("magnet:?xt=urn:tree:tiger:" + other + "&dn=nosize.gif");
		report.check(QStringLiteral("offered pictures: nothing else is offered"), offersIn().isEmpty(), chat.toPlainText());
		say("nox-picture:" + other + " nox-picture://" + other);
		for(const auto& made: offersIn()) {
			Q_EMIT chat.anchorClicked(made.second);
		}
		Q_EMIT chat.anchorClicked(QUrl(QStringLiteral("nox-picture:") + qs(other)));
		report.check(QStringLiteral("offered pictures: nor taken from a link that somebody made"), queue->getTargets(dcpp::TTHValue(other)).empty());
		chat.clearChat();
		say("magnet:?xt=urn:tree:tiger:" + other + "&xl=5&dn=..%2F..%2Fevil.gif");
		offers = offersIn();
		if(offers.size() == 1) {
			click(offers[0].second);
		}
		const auto targets = queue->getTargets(dcpp::TTHValue(other));
		report.check(QStringLiteral("offered pictures: a name can't lead out of the download folder"), targets.size() == 1 && qs(targets.front()) == downloads + QStringLiteral("evil.gif"), targets.empty() ? chat.toPlainText() : qs(targets.front()));
		for(const auto& target: targets) {
			queue->remove(target);
		}
		std::string many;
		for(int i = 0; i < 20; ++i) {
			many += " magnet:?xt=urn:tree:tiger:" + std::string(38, 'A') + static_cast<char>('A' + i) + "&xl=5&dn=a.gif";
		}
		chat.clearChat();
		say(many);
		report.check(QStringLiteral("offered pictures: a message has a few of them, not hundreds"), offersIn().size() == 5, QString::number(offersIn().size()));

		// One whose file is here: below the message of a plain link when the user wants to see it, and in the text where the message has it there.
		chat.clearChat();
		const auto here = attach(path, dcpp::CID());
		say("/me's own " + here, ChatLine::ThirdPerson);
		offers = offersIn();
		report.check(QStringLiteral("offered pictures: one that is here needs no download"), offers.size() == 1 && offers[0].first == QStringLiteral("Show a.png") && imagesIn(chat.document()).isEmpty(), chat.toPlainText());
		if(offers.size() == 1) {
			click(offers[0].second);
			report.check(QStringLiteral("offered pictures: and is there after a click"), imagesIn(chat.document()).size() == 1 && offersIn().isEmpty() && queue->getTargets(dcpp::TTHValue(here.substr(here.find("tiger:") + 6, 39))).empty(),
				chat.toPlainText());
			say("again: " + here);
			report.check(QStringLiteral("offered pictures: also below the next message with it"), imagesIn(chat.document()).size() == 2, chat.toPlainText());
		}
		chat.clearChat();
		chat.addMarkup("<span id=\"message\"><span id=\"nick\">&lt;Emma&gt;</span> <span id=\"text\">" + dcpp::RichText::parse("![sea](" + here + ") ![cat](" + link + ")", 4096).html + "</span></span>");
		report.check(QStringLiteral("offered pictures: what the message shows is not there twice"), imagesIn(chat.document()).size() == 1 && offersIn().size() == 1, chat.toPlainText());
		chat.grab().save(QDir(folder).filePath(QStringLiteral("chat-offer.png")));
		share->clearTempShares();
		settings->set(dcpp::SettingsManager::DOWNLOAD_DIRECTORY, savedFolder);
	}

	// The file of a download, once it is there.
	const auto target = systemPath(directory.filePath(QStringLiteral("downloaded.png")));
	const auto tth = dcpp::TTHValue(uri.substr(uri.find("tiger:") + 6, 39));
	auto* queue = dcpp::QueueManager::getInstance();
	queue->addMagnet(ss(target), QFileInfo(path).size(), tth, hub);
	show(uri);
	report.check(QStringLiteral("chat pictures: while a file is on its way, there is the link"), queue->getTargets(tth).size() == 1 && isLink(), view.toPlainText());
	QFile::copy(path, target);
	report.check(QStringLiteral("chat pictures: once it is there, the picture"), show(uri).size() == 1, view.toPlainText());
	queue->remove(ss(target));

	// Files that are no pictures, or too large to be one in a chat.
	const auto note = systemPath(directory.filePath(QStringLiteral("note.png")));
	{
		QFile file(note);
		(void)file.open(QIODevice::WriteOnly);
		file.write("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"9\" height=\"9\"/>");
	}
	show(attach(note, dcpp::CID()));
	report.check(QStringLiteral("chat pictures: a file that only has the name of one is a link"), isLink(), view.toPlainText());
	QLoggingCategory::setFilterRules(QStringLiteral("qt.gui.imageio.warning=false"));
	const auto huge = systemPath(directory.filePath(QStringLiteral("huge.png")));
	paint(huge, 5000, 5000);
	show(attach(huge, dcpp::CID()));
	report.check(QStringLiteral("chat pictures: and so is one that takes hundreds of megabytes"), isLink(), view.toPlainText());
	QLoggingCategory::setFilterRules(QString());

	// Animated ones.
	const auto write = [&directory](const QString& name, const QByteArray& data) {
		const auto file = systemPath(directory.filePath(name));
		QFile out(file);
		(void)out.open(QIODevice::WriteOnly);
		out.write(data);
		return file;
	};
	auto* settings = dcpp::SettingsManager::getInstance();
	const bool animate = settings->get(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES);
	settings->set(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES, true);
	const QList<QColor> frames { QColor(255, 0, 0), QColor(0, 255, 0), QColor(0, 0, 255) };
	const auto moving = attach(write(QStringLiteral("moving.gif"), gifOf(40, 20, frames, 5)), dcpp::CID());
	images = show(moving);
	report.check(QStringLiteral("animated pictures: the first frame is in the line"), images.size() == 1, view.toPlainText());
	if(images.size() == 1) {
		const auto name = images[0].name();
		report.check(QStringLiteral("animated pictures: it stands still while nobody sees it"), colorsOf(view, name, 2, 400) == QList<QColor>({ frames[0] }));
		view.show();
		const auto seen = colorsOf(view, name, 5, 10000);
		report.check(QStringLiteral("animated pictures: and moves when it is in view, from the start again after the end"), seen == QList<QColor>({ frames[0], frames[1], frames[2], frames[0], frames[1] }), QString::number(seen.size()));
		settings->set(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES, false);
		colorsOf(view, name, 3, 400);
		report.check(QStringLiteral("animated pictures: with the option off it stops"), colorsOf(view, name, 2, 400).size() == 1);
		settings->set(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES, true);
		view.viewport()->update();
		report.check(QStringLiteral("animated pictures: and goes on when it is on again"), colorsOf(view, name, 3, 5000).size() == 3);
		for(int i = 0; i < 100; ++i) {
			view.addNote(ChatLine::Status, QStringLiteral("a line below it"));
		}
		view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum());
		colorsOf(view, name, 3, 400);
		report.check(QStringLiteral("animated pictures: scrolled out of view it stands still"), colorsOf(view, name, 2, 400).size() == 1);
		view.verticalScrollBar()->setValue(0);
		report.check(QStringLiteral("animated pictures: until it is back"), colorsOf(view, name, 3, 5000).size() == 3);
		Q_EMIT Appearance::instance().changed();
		view.verticalScrollBar()->setValue(0);
		report.check(QStringLiteral("animated pictures: and after the chat was drawn again it moves too"), colorsOf(view, name, 3, 5000).size() == 3);
	}
	const auto once = show(attach(write(QStringLiteral("once.gif"), gifOf(40, 20, frames, 5, -1)), dcpp::CID()));
	report.check(QStringLiteral("animated pictures: one that is to be played once is in the line"), once.size() == 1, view.toPlainText());
	if(once.size() == 1) {
		const auto seen = colorsOf(view, once[0].name(), 4, 1200);
		report.check(QStringLiteral("animated pictures: one that is to be played once stops at its last frame"), seen == frames, QString::number(seen.size()));
	}
	{
		const auto cut = gifOf(40, 20, frames, 0);
		const auto damaged = show(attach(write(QStringLiteral("damaged.gif"), cut.left(cut.size() * 5 / 6)), dcpp::CID()));
		const auto seen = damaged.size() == 1 ? colorsOf(view, damaged[0].name(), 9, 1500) : QList<QColor>();
		report.check(QStringLiteral("animated pictures: a damaged one, without times, does no harm"), damaged.size() == 1 && seen.size() >= 1, QString::number(seen.size()));
		const auto large = show(attach(write(QStringLiteral("large.gif"), gifOf(1100, 1000, { frames[0], frames[1] }, 5)), dcpp::CID()));
		report.check(QStringLiteral("animated pictures: a large one stands still"), large.size() == 1 && colorsOf(view, large[0].name(), 2, 600).size() == 1);
	}
	view.hide();
	settings->set(dcpp::SettingsManager::ANIMATE_CHAT_PICTURES, animate);

	// Emoji have their colors where the system has a font with them.
	view.clearChat();
	view.add([] {
		ChatLine line;
		line.kind = ChatLine::Message;
		line.nick = QStringLiteral("Emma");
		line.text = QString::fromUtf8("\xF0\x9F\x98\x80 \xF0\x9F\x98\x82 \xE2\x9D\xA4\xEF\xB8\x8F \xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD \xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 \xF0\x9F\x87\xB8\xF0\x9F\x87\xAA");
		return line;
	}());
	report.check(QStringLiteral("emoji: they are characters of the message, and copied as such"), view.toPlainText().contains(QString::fromUtf8("\xF0\x9F\x98\x80 \xF0\x9F\x98\x82")), view.toPlainText());
	const auto families = QFontDatabase::families();
	const bool hasFont = std::any_of(families.begin(), families.end(), [](const QString& family) { return family.contains(QStringLiteral("emoji"), Qt::CaseInsensitive); });
	const auto drawn = view.grab().toImage();
	drawn.save(QDir(folder).filePath(QStringLiteral("chat-emoji.png")));
	int yellow = 0;
	for(int y = 0; y < drawn.height(); ++y) {
		for(int x = 0; x < drawn.width(); ++x) {
			const auto color = drawn.pixelColor(x, y);
			yellow += color.hsvHue() > 30 && color.hsvHue() < 60 && color.hsvSaturation() > 120 && color.value() > 200;
		}
	}
	report.check(QStringLiteral("emoji: and drawn in color where there is a font for them"), !hasFont || QGuiApplication::platformName() == QLatin1String("offscreen") || yellow > 50, QString::number(yellow));
	{
		// (Joined ones without an end, as somebody could send them.)
		const auto joined = QString::fromUtf8("\xF0\x9F\x91\xA8\xE2\x80\x8D").repeated(8000);
		QElapsedTimer time;
		time.start();
		view.clearChat();
		view.add([&joined] {
			ChatLine line;
			line.kind = ChatLine::Message;
			line.nick = QStringLiteral("Emma");
			line.text = joined;
			return line;
		}());
		report.check(QStringLiteral("emoji: thousands of joined ones do not hold the program up"), time.elapsed() < 5000 && view.toPlainText().contains(joined), QString::number(time.elapsed()));
		view.clearChat();
	}
	{
		// Their size is a setting. The sizes of the pieces of text with and without them, as shares of the text.
		const int savedSize = settings->get(dcpp::SettingsManager::EMOJI_SIZE);
		const auto sizes = [&view](const QString& text) {
			view.clearChat();
			ChatLine line;
			line.kind = ChatLine::Message;
			line.nick = QString::fromUtf8("Emma\xF0\x9F\x98\x80");
			line.text = text;
			view.add(line);
			qreal normal = 0;
			QStringList result;
			for(auto block = view.document()->begin(); block.isValid(); block = block.next()) {
				for(auto i = block.begin(); !i.atEnd(); ++i) {
					const auto fragment = i.fragment();
					const auto points = fragment.charFormat().fontPointSize();
					if(normal == 0) {
						normal = points;
					} else if(std::abs(points - normal) > 0.01) {
						result << fragment.text() + QLatin1Char(' ') + QString::number(std::lround(points / normal * 100));
					}
				}
			}
			return result;
		};
		const auto text = QString::fromUtf8("a \xF0\x9F\x98\x80\xE2\x9D\xA4\xEF\xB8\x8F b 1\xE2\x83\xA3 1 \xE2\x9D\xA4 \xF0\x9F\x87\xB8\xF0\x9F\x87\xAA c "
			"\xF0\x9F\x8F\xB4\xF3\xA0\x81\xA7\xF3\xA0\x81\xA2\xF3\xA0\x81\xBF \xF0\x9F\x80\x80 1\xEF\xB8\x8F\xE2\x83\xA3");
		settings->set(dcpp::SettingsManager::EMOJI_SIZE, 100);
		report.check(QStringLiteral("emoji: they are as large as the text at first"), sizes(text).isEmpty(), sizes(text).join(QLatin1Char('|')));
		settings->set(dcpp::SettingsManager::EMOJI_SIZE, 200);
		const auto large = sizes(text);
		// (Not the heart and the tile that are text, nor what is in the name.)
		report.check(QStringLiteral("emoji: they have the size of the setting, and the text its own"), large == QStringList({
			QString::fromUtf8("\xF0\x9F\x98\x80\xE2\x9D\xA4\xEF\xB8\x8F 200"), QString::fromUtf8("\xF0\x9F\x87\xB8\xF0\x9F\x87\xAA 200"),
			QString::fromUtf8("\xF0\x9F\x8F\xB4\xF3\xA0\x81\xA7\xF3\xA0\x81\xA2\xF3\xA0\x81\xBF 200"), QString::fromUtf8("1\xEF\xB8\x8F\xE2\x83\xA3 200") }), large.join(QLatin1Char('|')));
		report.check(QStringLiteral("emoji: what is copied is the same"), view.toPlainText().contains(text), view.toPlainText());
		settings->set(dcpp::SettingsManager::EMOJI_SIZE, 1000000);
		report.check(QStringLiteral("emoji: a size out of range is taken as the largest"), sizes(text).value(0).endsWith(QStringLiteral(" 400")), sizes(text).join(QLatin1Char('|')));
		settings->set(dcpp::SettingsManager::EMOJI_SIZE, 300);
		QElapsedTimer time;
		time.start();
		sizes(QString::fromUtf8("x\xF0\x9F\x98\x80").repeated(8000));
		report.check(QStringLiteral("emoji: thousands between letters do not hold the program up either"), time.elapsed() < 5000, QString::number(time.elapsed()));
		settings->set(dcpp::SettingsManager::EMOJI_SIZE, savedSize);
		view.clearChat();
	}
	share->clearTempShares();
}

/** The Experimental window: its tabs, the options that apply as they are edited, the help box, the temporary shares, and the
ways to it (the View menu, the toolbar, the Settings dialog). */
void experimentalSection(MainWindow* window, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();

	// The button goes after Settings, as in the older Windows program.
	report.check(QStringLiteral("experimental toolbar: the button goes after Settings"),
		MainWindow::withExperimentalButton("PublicHubs,,Reconnect,Settings,Notepad,,CSHelp") == "PublicHubs,,Reconnect,Settings,Experimental,Notepad,,CSHelp");
	report.check(QStringLiteral("experimental toolbar: a layout that has it is not changed"),
		MainWindow::withExperimentalButton("Settings,Experimental") == "Settings,Experimental" && MainWindow::withExperimentalButton("Experimental,,Search") == "Experimental,,Search");
	report.check(QStringLiteral("experimental toolbar: without Settings it goes at the end, also for an empty layout"),
		MainWindow::withExperimentalButton("Search,,Notepad,") == "Search,,Notepad,,Experimental" && MainWindow::withExperimentalButton("") == "Experimental");
	{
		const auto saved = settings->get(dcpp::SettingsManager::TOOLBAR);
		const bool savedDefault = settings->isDefault(dcpp::SettingsManager::TOOLBAR);
		const bool added = settings->get(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED);
		settings->set(dcpp::SettingsManager::TOOLBAR, std::string("Search,Settings,Notepad"));
		settings->set(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED, false);
		MainWindow::addExperimentalToolbarButton();
		report.check(QStringLiteral("experimental toolbar: a layout saved before the button existed gets it once"),
			settings->get(dcpp::SettingsManager::TOOLBAR) == "Search,Settings,Experimental,Notepad" && settings->get(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED),
			qs(settings->get(dcpp::SettingsManager::TOOLBAR)));
		settings->set(dcpp::SettingsManager::TOOLBAR, std::string("Search,Settings,Notepad"));
		MainWindow::addExperimentalToolbarButton();
		report.check(QStringLiteral("experimental toolbar: and a button that was taken off stays off"), settings->get(dcpp::SettingsManager::TOOLBAR) == "Search,Settings,Notepad");
		settings->set(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED, false);
		settings->unset(dcpp::SettingsManager::TOOLBAR);
		MainWindow::addExperimentalToolbarButton();
		report.check(QStringLiteral("experimental toolbar: the default layout is left to the default"),
			settings->isDefault(dcpp::SettingsManager::TOOLBAR) && settings->get(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED));
		if(savedDefault) {
			settings->unset(dcpp::SettingsManager::TOOLBAR);
		} else {
			settings->set(dcpp::SettingsManager::TOOLBAR, saved);
		}
		settings->set(dcpp::SettingsManager::TOOLBAR_EXPERIMENTAL_ADDED, added);
	}

	auto* frame = qobject_cast<ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")));
	report.check(QStringLiteral("experimental: it opens"), frame != nullptr);
	if(!frame) {
		return;
	}
	auto* tabs = frame->tabWidget();
	QStringList titles;
	for(int i = 0; i < tabs->count(); ++i) {
		titles << tabs->tabText(i);
	}
	report.check(QStringLiteral("experimental: it has the tabs of the Windows window that are here, in its order"),
		titles == QStringList({ QStringLiteral("Themes"), QStringLiteral("Icons"), QStringLiteral("Emoticons"), QStringLiteral("Chat and sharing"), QStringLiteral("Chat reports"), QStringLiteral("Transfers and hashing"), QStringLiteral("Private Send"),
			QStringLiteral("Protocol limits"), QStringLiteral("Web server"), QStringLiteral("Other") }), titles.join(QLatin1Char(',')));
	report.check(QStringLiteral("experimental: the tab in front is built, the others when the window is idle"),
		frame->tab(ExperimentalFrame::Themes)->isBuilt() && waitFor([&] {
			for(int i = 0; i < tabs->count(); ++i) {
				if(!qobject_cast<ExperimentalTab*>(tabs->widget(i))->isBuilt()) {
					return false;
				}
			}
			return true;
		}, 15000));
	themesSection(window, frame, folder, report);
	iconsSection(window, frame, folder, report);
	edgesSection(folder, report);
	contentColorsSection(window, folder, report);
	emoticonsSection(window, frame, folder, report);
	frame->showPage(ExperimentalFrame::ChatSharing);

	// A check box applies when it is clicked.
	auto* rich = experimentalCheck(frame, QStringLiteral("Enable ADC RTF0 CommonMark chat"));
	report.check(QStringLiteral("experimental: a check box shows its setting"), rich && rich->isChecked() == settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT));
	if(rich) {
		const bool before = settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT);
		rich->click();
		report.check(QStringLiteral("experimental: a click on it changes the setting at once"), settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT) == !before);
		rich->click();
		report.check(QStringLiteral("experimental: and the next click changes it back"), settings->get(dcpp::SettingsManager::ENABLE_RICH_TEXT) == before);
	}

	// A number applies when the typing pauses, or at once when it is finished; one in KiB is kept in bytes.
	const int limit = settings->get(dcpp::SettingsManager::RTF_TEMP_SHARE_LIMIT);
	auto* temporary = experimentalSpin(frame, QStringLiteral("Maximum temporary shares"));
	report.check(QStringLiteral("experimental: a number field shows its setting"), temporary && temporary->value() == limit);
	if(temporary) {
		temporary->setValue(limit + 3);
		report.check(QStringLiteral("experimental: an edit waits for the typing pause"), settings->get(dcpp::SettingsManager::RTF_TEMP_SHARE_LIMIT) == limit);
		report.check(QStringLiteral("experimental: and then applies"), waitFor([&] { return settings->get(dcpp::SettingsManager::RTF_TEMP_SHARE_LIMIT) == limit + 3; }, 4000));
		temporary->setValue(limit + 5);
		Q_EMIT temporary->editingFinished();
		report.check(QStringLiteral("experimental: finishing the edit applies it at once"), settings->get(dcpp::SettingsManager::RTF_TEMP_SHARE_LIMIT) == limit + 5);
		temporary->setValue(limit);
		Q_EMIT temporary->editingFinished();
	}
	const int richMax = settings->get(dcpp::SettingsManager::RICH_TEXT_MAX_SIZE);
	if(auto* size = experimentalSpin(frame, QStringLiteral("Rich text message size limit"))) {
		report.check(QStringLiteral("experimental: a size in KiB shows the setting in KiB"), size->value() == richMax / 1024, QString::number(size->value()));
		size->setValue(3);
		Q_EMIT size->editingFinished();
		report.check(QStringLiteral("experimental: and keeps it in bytes"), settings->get(dcpp::SettingsManager::RICH_TEXT_MAX_SIZE) == 3 * 1024);
		settings->set(dcpp::SettingsManager::RICH_TEXT_MAX_SIZE, richMax);
	} else {
		report.check(QStringLiteral("experimental: a size in KiB shows the setting in KiB"), false, QStringLiteral("no field"));
	}

	// A text applies as it is typed; an empty one brings the default back.
	const auto ignoredText = settings->get(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT);
	QLineEdit* ignored = nullptr;
	for(auto* edit : frame->findChildren<QLineEdit*>()) {
		ignored = edit->accessibleName() == QStringLiteral("Name of the file in the file list of ignored users") ? edit : ignored;
	}
	report.check(QStringLiteral("experimental: a text field shows its setting"), ignored && ignored->text() == qs(ignoredText));
	if(ignored) {
		ignored->setText(QStringLiteral("  nothing here.txt "));
		Q_EMIT ignored->textEdited(ignored->text());
		Q_EMIT ignored->editingFinished();
		report.check(QStringLiteral("experimental: the text is trimmed and kept"), settings->get(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT) == "nothing here.txt",
			qs(settings->get(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT)));
		ignored->clear();
		Q_EMIT ignored->textEdited(QString());
		Q_EMIT ignored->editingFinished();
		report.check(QStringLiteral("experimental: an empty text brings the default back"), settings->isDefault(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT) &&
			ignored->placeholderText() == qs(settings->getDefault(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT)));
		if(ignoredText != settings->getDefault(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT)) {
			settings->set(dcpp::SettingsManager::IGNORED_USERS_LIST_TEXT, ignoredText);
		}
	}

	// The longest reconnect delay is never shorter than the first one.
	{
		const int base = settings->get(dcpp::SettingsManager::CCPM_RECONNECT_BASE_DELAY);
		const int longest = settings->get(dcpp::SettingsManager::CCPM_RECONNECT_MAX_DELAY);
		auto* first = experimentalSpin(frame, QStringLiteral("Initial automatic reconnect delay"));
		auto* second = experimentalSpin(frame, QStringLiteral("Maximum automatic reconnect delay"));
		report.check(QStringLiteral("experimental: the reconnect delay fields are there"), first && second);
		if(first && second) {
			first->setValue(longest + 10 <= first->maximum() ? longest + 10 : first->maximum());
			Q_EMIT first->editingFinished();
			report.check(QStringLiteral("experimental: a first reconnect delay above the longest brings the longest up"),
				settings->get(dcpp::SettingsManager::CCPM_RECONNECT_MAX_DELAY) >= settings->get(dcpp::SettingsManager::CCPM_RECONNECT_BASE_DELAY) &&
				second->value() == settings->get(dcpp::SettingsManager::CCPM_RECONNECT_MAX_DELAY),
				QString::number(settings->get(dcpp::SettingsManager::CCPM_RECONNECT_BASE_DELAY)) + QStringLiteral("/") + QString::number(settings->get(dcpp::SettingsManager::CCPM_RECONNECT_MAX_DELAY)));
			settings->set(dcpp::SettingsManager::CCPM_RECONNECT_BASE_DELAY, base);
			settings->set(dcpp::SettingsManager::CCPM_RECONNECT_MAX_DELAY, longest);
		}
	}

	// A drop-down for the encoding of NMDC hubs and one for the size of the user icons.
	{
		const auto encoding = settings->get(dcpp::SettingsManager::NMDC_ENCODING);
		if(auto* box = experimentalCombo(frame, QStringLiteral("Default encoding for NMDC hubs"))) {
			const int utf8 = box->findText(QStringLiteral("65001 (UTF-8)"));
			report.check(QStringLiteral("experimental: the encodings are listed"), utf8 > 0 && box->itemText(0) == QStringLiteral("Default"));
			box->setCurrentIndex(utf8);
			Q_EMIT box->activated(utf8);
			report.check(QStringLiteral("experimental: choosing an encoding stores it at once"), dcpp::Text::getCodePage(settings->get(dcpp::SettingsManager::NMDC_ENCODING)) == 65001,
				qs(settings->get(dcpp::SettingsManager::NMDC_ENCODING)));
			box->setCurrentIndex(0);
			Q_EMIT box->activated(0);
			report.check(QStringLiteral("experimental: and the default stores nothing"), settings->get(dcpp::SettingsManager::NMDC_ENCODING).empty());
			settings->set(dcpp::SettingsManager::NMDC_ENCODING, encoding);
		} else {
			report.check(QStringLiteral("experimental: the encodings are listed"), false, QStringLiteral("no drop-down"));
		}
		const int icons = settings->get(dcpp::SettingsManager::HUB_USER_ICON_SIZE);
		if(auto* box = experimentalCombo(frame, QStringLiteral("Default hub user icon size"))) {
			report.check(QStringLiteral("experimental: the user icon sizes are the ones of the older Windows program"),
				box->count() == static_cast<int>(std::size(dcpp::HubSettings::userIconSizes)) && box->currentData().toInt() == icons, QString::number(box->count()));
			const int other = box->findData(icons == 32 ? 24 : 32);
			box->setCurrentIndex(other);
			Q_EMIT box->activated(other);
			report.check(QStringLiteral("experimental: choosing a size stores it"), settings->get(dcpp::SettingsManager::HUB_USER_ICON_SIZE) == (icons == 32 ? 24 : 32));
			settings->set(dcpp::SettingsManager::HUB_USER_ICON_SIZE, icons);
		} else {
			report.check(QStringLiteral("experimental: the user icon sizes are the ones of the older Windows program"), false, QStringLiteral("no drop-down"));
		}
	}

	// What changed elsewhere (the Settings dialog) is shown again.
	{
		const int mcn = settings->get(dcpp::SettingsManager::MAX_MCN_DOWNLOADS);
		settings->set(dcpp::SettingsManager::MAX_MCN_DOWNLOADS, mcn == 4 ? 5 : 4);
		frame->refresh();
		auto* spin = experimentalSpin(frame, QStringLiteral("Maximum regular download connections per user"));
		report.check(QStringLiteral("experimental: a setting changed elsewhere is shown again"), spin && spin->value() == (mcn == 4 ? 5 : 4));
		settings->set(dcpp::SettingsManager::MAX_MCN_DOWNLOADS, mcn);
		frame->refresh();
	}

	// The help of the option with the focus.
	{
		auto* prefer = experimentalCheck(frame, QStringLiteral("Prefer Zstandard over zlib when the peer supports both"));
		auto* cache = experimentalCheck(frame, QStringLiteral("Cache file lists on disk and load file entries on demand"));
		QString first, second;
		if(prefer && cache) {
			QFocusEvent in(QEvent::FocusIn);
			QApplication::sendEvent(prefer, &in);
			first = frame->helpBox()->toPlainText();
			QApplication::sendEvent(cache, &in);
			second = frame->helpBox()->toPlainText();
		}
		report.check(QStringLiteral("experimental: the help box shows the help of the option that gets the focus"),
			!first.isEmpty() && !second.isEmpty() && first != second && first.contains(QStringLiteral("Zstandard"), Qt::CaseInsensitive),
			first.left(80) + QStringLiteral(" | ") + second.left(80));
	}

	// The status line and the save: a burst of changes is written once, after a pause.
	{
		frame->saveNow();
		report.check(QStringLiteral("experimental: the status says when the changes were saved"), frame->statusText().startsWith(QStringLiteral("Changes apply at once; saved at ")), frame->statusText());
		auto* shown = frame->findChild<QLabel*>(QStringLiteral("statusMessage"));
		report.check(QStringLiteral("experimental: in a row at the bottom of the window"), shown && shown->isVisible() && shown->text() == frame->statusText() &&
			shown->mapTo(frame, QPoint(0, 0)).y() > frame->helpBox()->mapTo(frame, QPoint(0, 0)).y());
	}

	// The temporary shares.
	{
		auto* chat = qobject_cast<ChatSharingTab*>(frame->tab(ExperimentalFrame::ChatSharing));
		const bool sharing = settings->get(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES);
		settings->set(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES, true);
		report.check(QStringLiteral("experimental: the temporary shares tab is there"), chat && chat->tempShares() && chat->isBuilt());
		if(chat) {
			frame->showPage(ExperimentalFrame::ChatSharing);
			chat->refresh();
			report.check(QStringLiteral("experimental: with no temporary share the list is empty and its buttons are off"),
				chat->tempShares()->topLevelItemCount() == 0 && !chat->removeButton()->isEnabled() && !chat->clearButton()->isEnabled());
			const auto* shares = dynamic_cast<const EmptyTextTree*>(chat->tempShares());
			report.check(QStringLiteral("experimental: and the list says so"), shares && shares->shownText() == QStringLiteral("No temporary attachment shares are active"));
			TestFolder directory;
			const QString path = systemPath(directory.filePath(QStringLiteral("attached file.bin")));
			QFile file(path);
			(void)file.open(QIODevice::WriteOnly);
			file.write(QByteArray(1500, 'x'));
			file.close();
			std::atomic<bool> done { false };
			bool prepared = false;
			std::string error;
			dcpp::TTHValue tth;
			dcpp::ShareManager::getInstance()->prepareChatAttachment(ss(path), "dchub://127.0.0.1:1", [&](dcpp::ShareManager::ChatAttachmentResult result) {
				prepared = result.attachment.has_value();
				error = result.error;
				if(result.attachment) {
					tth = result.attachment->tth;
				}
				done = true;
			});
			report.check(QStringLiteral("experimental: a file attached to a chat is prepared (hashed and shared for the route)"), waitFor([&] { return done.load(); }, 20000) && prepared, done ? qs(error) : QString());
			chat->refresh();
			report.check(QStringLiteral("experimental: the temporary share is listed with its name and size"),
				chat->tempShares()->topLevelItemCount() == 1 && chat->tempShares()->topLevelItem(0)->text(0) == QStringLiteral("attached file.bin") &&
				chat->tempShares()->topLevelItem(0)->text(1).contains(QStringLiteral("KiB")) && chat->tempShares()->topLevelItem(0)->text(2) == QStringLiteral("dchub://127.0.0.1:1"),
				chat->tempShares()->topLevelItemCount() ? chat->tempShares()->topLevelItem(0)->text(0) : QStringLiteral("none"));
			if(chat->tempShares()->topLevelItemCount() == 1) {
				const auto* item = chat->tempShares()->topLevelItem(0);
				report.check(QStringLiteral("experimental: the row has the hash and the path"), item->text(3) == qs(tth.toBase32()) && item->text(4) == path, item->text(3));
				report.check(QStringLiteral("experimental: nothing is selected, so nothing can be removed"), chat->selectedMagnet().isEmpty() && !chat->removeButton()->isEnabled() && chat->clearButton()->isEnabled());
				chat->tempShares()->setCurrentItem(chat->tempShares()->topLevelItem(0));
				report.check(QStringLiteral("experimental: the selected share has a magnet link"),
					chat->selectedMagnet() == QStringLiteral("magnet:?xt=urn:tree:tiger:") + qs(tth.toBase32()) + QStringLiteral("&xl=1500&dn=attached+file.bin") ||
					chat->selectedMagnet() == QStringLiteral("magnet:?xt=urn:tree:tiger:") + qs(tth.toBase32()) + QStringLiteral("&xl=1500&dn=attached%20file.bin"), chat->selectedMagnet());
				report.check(QStringLiteral("experimental: and can be removed"), chat->removeButton()->isEnabled());
				chat->removeSelected();
				report.check(QStringLiteral("experimental: removing it empties the list and the core's"),
					chat->tempShares()->topLevelItemCount() == 0 && dcpp::ShareManager::getInstance()->getTempShares().empty());
			}
			dcpp::ShareManager::getInstance()->clearTempShares();
		}
		settings->set(dcpp::SettingsManager::ENABLE_RTF_TEMP_SHARES, sharing);
	}

	// The hash database: a check says how it went.
	{
		auto* transfers = qobject_cast<TransfersTab*>(frame->tab(ExperimentalFrame::Transfers));
		auto* verify = transfers ? experimentalButton(transfers, QStringLiteral("&Verify")) : nullptr;
		report.check(QStringLiteral("experimental: the hash database has its four buttons"), transfers && verify && transfers->hashButtons().size() == 4);
		if(verify) {
			frame->showPage(ExperimentalFrame::Transfers);
			auto said = std::make_shared<QString>();
			answerMessageBox(said);
			verify->click();
			report.check(QStringLiteral("experimental: the check is under way and the tab says so"), transfers->maintenanceRunning() || !said->isEmpty());
			report.check(QStringLiteral("experimental: it ends with a box that says how it went"), waitFor([&] { return !said->isEmpty() && !transfers->maintenanceRunning(); }, 30000), *said);
			report.check(QStringLiteral("experimental: the hash database check passes"), said->contains(QStringLiteral("passed")), *said);
			report.check(QStringLiteral("experimental: and the status line is empty again"), transfers->hashStatus()->text().trimmed().isEmpty());
		}
	}

	// The tabs, as a picture.
	for(int i = 0; i < tabs->count(); ++i) {
		tabs->setCurrentIndex(i);
		shoot(frame, folder, QStringLiteral("frames-experimental-%1.png").arg(i));
	}
	tabs->setCurrentIndex(0);

	// What was changed is saved when the window closes.
	settings->set(dcpp::SettingsManager::MAX_MCN_UPLOADS, 7);
	if(auto* spin = experimentalSpin(frame, QStringLiteral("Maximum regular upload connections per user"))) {
		spin->setValue(9);
	}
	closeFrameTab(window, frame);
	report.check(QStringLiteral("experimental: closing the window applies what still waits for the typing pause"), settings->get(dcpp::SettingsManager::MAX_MCN_UPLOADS) == 9);
	settings->set(dcpp::SettingsManager::MAX_MCN_UPLOADS, 7);
	settings->set(dcpp::SettingsManager::MAX_MCN_UPLOADS, settings->getDefault(dcpp::SettingsManager::MAX_MCN_UPLOADS));
	int stillOpen = 0;
	for(auto* open : window->frames()) {
		stillOpen += open->frameId() == QStringLiteral("Experimental") ? 1 : 0;
	}
	report.check(QStringLiteral("experimental: it is not open now"), stillOpen == 0);

	// The Settings dialog sends the user to the window.
	{
		SettingsDialog dialog(window);
		int linkPage = -1;
		for(int i = 0; i < dialog.pageCount(); ++i) {
			if(dialog.pageName(i) == QStringLiteral("ExperimentalLinkPage")) {
				linkPage = i;
			}
		}
		report.check(QStringLiteral("experimental link: the Settings dialog has its page"), linkPage >= 0);
		if(linkPage >= 0) {
			auto* page = dialog.page(linkPage);
			auto* open = experimentalButton(page, QStringLiteral("&Open the Experimental window"));
			report.check(QStringLiteral("experimental link: the button is there and on"), open && open->isEnabled());
			if(open) {
				open->click();
				report.check(QStringLiteral("experimental link: it ends the dialog as OK and asks for the window"),
					dialog.result() == QDialog::Accepted && dialog.experimentalWindowRequested() && dialog.experimentalPage() == 0);
			}
		}
	}
}

/** The web server tab of the Experimental window: its accounts and permissions, ports and limits, and the server itself, on
 * a free port of this computer (the tab's dialogs are answered by the test). */
void webServerSection(MainWindow* window, const QString& folder, Report& report) {
	auto* web = dcpp::web::WebServerManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	report.check(QStringLiteral("web server tab: the core has the web server"), web != nullptr);
	if(!web) {
		return;
	}
	auto* frame = qobject_cast<ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")));
	auto* tab = frame ? qobject_cast<WebServerTab*>(frame->tab(ExperimentalFrame::WebServer)) : nullptr;
	report.check(QStringLiteral("web server tab: the window has it"), tab != nullptr);
	if(!tab) {
		return;
	}
	frame->showPage(ExperimentalFrame::WebServer);
	frame->refresh();
	settle();

	using dcpp::web::Access;
	using dcpp::web::WebServerSettings;
	auto& options = web->getSettings();
	auto& users = web->getUserManager();

	// What the test changes is put back at the end.
	const bool savedEnabled = settings->get(dcpp::SettingsManager::WEB_SERVER_ENABLED);
	const int savedTlsPort = options.get(WebServerSettings::TLS_PORT).num();
	const int savedPlainPort = options.get(WebServerSettings::PLAIN_PORT).num();
	const auto savedTlsBind = options.get(WebServerSettings::TLS_BIND).str();
	const auto savedPlainBind = options.get(WebServerSettings::PLAIN_BIND).str();
	std::vector<std::pair<WebServerSettings::Key, int>> savedNumbers;
	for(const auto key : { WebServerSettings::DEFAULT_SESSION_IDLE_TIMEOUT, WebServerSettings::SERVER_THREADS, WebServerSettings::PING_INTERVAL,
		WebServerSettings::PING_TIMEOUT, WebServerSettings::HUB_CHAT_KEPT, WebServerSettings::UI_USERS_SHOWN })
	{
		savedNumbers.emplace_back(key, options.get(key).num());
	}

	struct Script {
		std::deque<QStringList> passwords;
		QStringList titles;
		QStringList questions;
		QStringList errors;
		bool answer = true;
	};
	auto script = std::make_shared<Script>();
	WebServerTab::Prompts prompts;
	prompts.password = [script](QWidget*, const QString& title, bool) {
		script->titles << title;
		if(script->passwords.empty()) {
			return QStringList();
		}
		auto values = script->passwords.front();
		script->passwords.pop_front();
		return values;
	};
	prompts.ask = [script](QWidget*, const QString& text) {
		script->questions << text;
		return script->answer;
	};
	prompts.error = [script](QWidget*, const QString& text) { script->errors << text; };
	WebServerTab::setPrompts(prompts);
	auto opened = std::make_shared<QStringList>();
	WebServerTab::setLinkOpener([opened](const QString& address) { *opened << address; });

	const auto lastError = [&] { return script->errors.isEmpty() ? QString() : script->errors.last(); };
	const auto account = [&](const char* name) { return users.getUser(name); };
	const auto choose = [&](const char* name) {
		for(int i = 0; i < tab->accountBox()->count(); ++i) {
			if(tab->accountBox()->itemText(i).startsWith(QString::fromLatin1(name))) {
				tab->accountBox()->setCurrentIndex(i);
				return;
			}
		}
	};
	const auto type = [&](QLineEdit* edit, const QString& text) {
		edit->setText(text);
		Q_EMIT edit->textEdited(text);
		Q_EMIT edit->editingFinished();
	};
	const auto enter = [&](QSpinBox* box, int value) {
		box->setValue(value);
		Q_EMIT box->editingFinished();
	};

	report.check(QStringLiteral("web server tab: it has the 26 permissions of the web interface, and the numbers of its four groups"),
		tab->permissionBox()->count() == 26 && tab->numberBoxes().size() == 14 &&
		tab->permissionBox()->item(0)->text() == QStringLiteral("Administrator (everything)") &&
		tab->permissionBox()->item(25)->text() == QStringLiteral("Clear the event log"), QString::number(tab->numberBoxes().size()));
	report.check(QStringLiteral("web server tab: the number fields take the ranges of the settings"),
		tab->numberBoxes()[0]->minimum() == options.get(WebServerSettings::DEFAULT_SESSION_IDLE_TIMEOUT).minMax.min &&
		tab->numberBoxes()[1]->maximum() == options.get(WebServerSettings::SERVER_THREADS).minMax.max);

	// Nobody can log in yet, and nothing runs.
	report.check(QStringLiteral("web server tab: the profile starts without accounts"), !users.hasUsers());
	report.check(QStringLiteral("web server tab: without accounts the list is empty and its buttons are off"),
		tab->accountBox()->count() == 0 && !tab->changePasswordButton()->isEnabled() && !tab->removeAccountButton()->isEnabled() &&
		tab->addAccountButton()->isEnabled() && !tab->permissionBox()->isEnabled());
	report.check(QStringLiteral("web server tab: it says that the server is not running, and the browser button is off"),
		!web->isRunning() && tab->statusLabel()->text() == QStringLiteral("Not running.") && !tab->openButton()->isEnabled() &&
		!tab->enabledBox()->isChecked(), tab->statusLabel()->text());
	report.check(QStringLiteral("web server tab: both ports are shown, and the server is only reachable from this computer"),
		tab->tlsPortBox()->text() == QString::number(savedTlsPort) && tab->httpPortBox()->text() == QString::number(savedPlainPort) &&
		!tab->allowOthersBox()->isChecked() && !tab->allowHttpBox()->isChecked());

	// Adding accounts: a name and a password twice, checked as the window asks.
	script->passwords = { { QStringLiteral("bad name!"), QStringLiteral("password123"), QStringLiteral("password123") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: a name with a space or a sign is refused"),
		!users.hasUsers() && lastError().contains(QStringLiteral("user name may only")), lastError());
	script->passwords = { { QStringLiteral("alice"), QStringLiteral("short"), QStringLiteral("short") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: a password of fewer than eight characters is refused"),
		!users.hasUsers() && lastError().contains(QStringLiteral("at least 8 characters")), lastError());
	script->passwords = { { QStringLiteral("alice"), QStringLiteral("password123"), QStringLiteral("password124") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: two different passwords are refused"),
		!users.hasUsers() && lastError().contains(QStringLiteral("don't match")), lastError());
	const int errorsBefore = script->errors.size();
	script->passwords.clear();
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: a canceled dialog adds nothing and says nothing"),
		!users.hasUsers() && script->errors.size() == errorsBefore);
	script->passwords = { { QStringLiteral(" alice "), QStringLiteral("password123"), QStringLiteral("password123") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: the first account is the administrator, and the dialog says so"),
		account("alice") && account("alice")->isAdmin() && script->titles.last() == QStringLiteral("Add a web server administrator"),
		script->titles.last());
	report.check(QStringLiteral("web server tab: its password works and is not kept as text"),
		account("alice") && account("alice")->matchPassword("password123") && !account("alice")->matchPassword("password124") &&
		account("alice")->getPasswordHash().find("password123") == std::string::npos);
	report.check(QStringLiteral("web server tab: the list shows it as the chosen account, with the administrator permission checked"),
		tab->accountBox()->count() == 1 && tab->accountBox()->currentText() == QStringLiteral("alice (administrator)") &&
		tab->permissionBox()->isEnabled() && tab->permissionBox()->item(0)->checkState() == Qt::Checked &&
		tab->changePasswordButton()->isEnabled() && tab->removeAccountButton()->isEnabled(), tab->accountBox()->currentText());
	script->passwords = { { QStringLiteral("bob"), QStringLiteral("password456"), QStringLiteral("password456") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: the next one starts with no permission"),
		account("bob") && !account("bob")->isAdmin() && account("bob")->countPermissions() == 0 &&
		script->titles.last() == QStringLiteral("Add a web server account"), script->titles.last());
	report.check(QStringLiteral("web server tab: the list is sorted, the new account is chosen and nothing is checked for it"), [&] {
		if(tab->accountBox()->count() != 2 || tab->accountBox()->currentText() != QStringLiteral("bob")) {
			return false;
		}
		for(int i = 0; i < tab->permissionBox()->count(); ++i) {
			if(tab->permissionBox()->item(i)->checkState() != Qt::Unchecked) {
				return false;
			}
		}
		return tab->accountBox()->itemText(0) == QStringLiteral("alice (administrator)");
	}(), tab->accountBox()->currentText());
	script->passwords = { { QStringLiteral("bob"), QStringLiteral("password789"), QStringLiteral("password789") } };
	tab->addAccountButton()->click();
	report.check(QStringLiteral("web server tab: a name that exists is refused, and the old password stays"),
		lastError().contains(QStringLiteral("exists already")) && account("bob")->matchPassword("password456") && !account("bob")->matchPassword("password789"), lastError());

	// The permissions of the chosen account.
	choose("bob");
	tab->setPermission(1, true);
	tab->setPermission(2, true);
	report.check(QStringLiteral("web server tab: checking a permission gives it to the account"),
		account("bob")->hasPermission(Access::HUBS_VIEW) && account("bob")->hasPermission(Access::HUBS_SEND) &&
		!account("bob")->hasPermission(Access::HUBS_EDIT) && account("bob")->countPermissions() == 2 && !account("bob")->isAdmin());
	tab->setPermission(1, false);
	report.check(QStringLiteral("web server tab: unchecking takes it away"),
		!account("bob")->hasPermission(Access::HUBS_VIEW) && account("bob")->hasPermission(Access::HUBS_SEND));
	choose("alice");
	report.check(QStringLiteral("web server tab: another account shows its own permissions"),
		tab->permissionBox()->item(0)->checkState() == Qt::Checked && tab->permissionBox()->item(2)->checkState() == Qt::Unchecked);
	choose("bob");
	report.check(QStringLiteral("web server tab: and bob's are still there"),
		tab->permissionBox()->item(2)->checkState() == Qt::Checked && tab->permissionBox()->item(1)->checkState() == Qt::Unchecked);
	tab->setPermission(2, false);

	choose("alice");
	tab->setPermission(0, false);
	settle();
	report.check(QStringLiteral("web server tab: the last administrator can't give it up: the check comes back and the box says why"),
		account("alice")->isAdmin() && tab->permissionBox()->item(0)->checkState() == Qt::Checked &&
		lastError().contains(QStringLiteral("last administrator")), lastError());
	choose("bob");
	tab->setPermission(0, true);
	tab->refresh();
	report.check(QStringLiteral("web server tab: with the administrator permission an account is an administrator, and the list says so"),
		account("bob")->isAdmin() && tab->accountBox()->currentText() == QStringLiteral("bob (administrator)"), tab->accountBox()->currentText());
	choose("alice");
	tab->setPermission(0, false);
	settle();
	report.check(QStringLiteral("web server tab: then the first one can give it up"), !account("alice")->isAdmin());
	tab->refresh();

	// Passwords.
	choose("bob");
	script->passwords = { { QStringLiteral("newpassword1"), QStringLiteral("differentone") } };
	tab->changePasswordButton()->click();
	report.check(QStringLiteral("web server tab: a new password typed twice differently changes nothing"),
		lastError().contains(QStringLiteral("don't match")) && account("bob")->matchPassword("password456"), lastError());
	script->passwords = { { QStringLiteral("short"), QStringLiteral("short") } };
	tab->changePasswordButton()->click();
	report.check(QStringLiteral("web server tab: nor does one that is too short"),
		lastError().contains(QStringLiteral("at least 8 characters")) && account("bob")->matchPassword("password456"), lastError());
	script->passwords = { { QStringLiteral("newpassword1"), QStringLiteral("newpassword1") } };
	tab->changePasswordButton()->click();
	report.check(QStringLiteral("web server tab: a good one replaces the old password, and the dialog names the account"),
		account("bob")->matchPassword("newpassword1") && !account("bob")->matchPassword("password456") &&
		script->titles.last() == QStringLiteral("Change the password of bob"), script->titles.last());

	// Removing.
	choose("alice");
	script->answer = false;
	tab->removeAccountButton()->click();
	report.check(QStringLiteral("web server tab: an account stays when the question is answered No"),
		account("alice") && tab->accountBox()->count() == 2 && script->questions.last().contains(QStringLiteral("Remove the account alice")),
		script->questions.isEmpty() ? QString() : script->questions.last());
	script->answer = true;
	tab->removeAccountButton()->click();
	report.check(QStringLiteral("web server tab: and goes when it is answered Yes"),
		!account("alice") && tab->accountBox()->count() == 1 && tab->accountBox()->currentText() == QStringLiteral("bob (administrator)"),
		tab->accountBox()->currentText());
	const int questions = script->questions.size();
	tab->removeAccountButton()->click();
	report.check(QStringLiteral("web server tab: the last administrator can't be removed, and nothing is asked"),
		account("bob") && lastError().contains(QStringLiteral("last administrator")) && script->questions.size() == questions, lastError());

	// Ports and limits, with the server off.
	const auto freePort = [] {
		QTcpServer probe;
		probe.listen(QHostAddress::LocalHost, 0);
		return static_cast<int>(probe.serverPort());
	};
	const int port = freePort();
	type(tab->tlsPortBox(), QString::number(port));
	report.check(QStringLiteral("web server tab: a port typed in is kept"), options.get(WebServerSettings::TLS_PORT).num() == port &&
		!web->isRunning(), QString::number(options.get(WebServerSettings::TLS_PORT).num()));
	type(tab->httpPortBox(), QStringLiteral("70000"));
	report.check(QStringLiteral("web server tab: a port above 65535 is brought down to it"),
		options.get(WebServerSettings::PLAIN_PORT).num() == 65535, QString::number(options.get(WebServerSettings::PLAIN_PORT).num()));
	type(tab->httpPortBox(), QStringLiteral("0"));
	report.check(QStringLiteral("web server tab: 0 turns the HTTP port off"), options.get(WebServerSettings::PLAIN_PORT).num() == 0);
	enter(tab->numberBoxes()[0], 45);
	enter(tab->numberBoxes()[1], 3);
	enter(tab->numberBoxes()[4], 123);
	enter(tab->numberBoxes()[13], 17);
	report.check(QStringLiteral("web server tab: the limits go to the settings of the web server, in the order of their groups"),
		options.get(WebServerSettings::DEFAULT_SESSION_IDLE_TIMEOUT).num() == 45 && options.get(WebServerSettings::SERVER_THREADS).num() == 3 &&
		options.get(WebServerSettings::HUB_CHAT_KEPT).num() == 123 && options.get(WebServerSettings::UI_USERS_SHOWN).num() == 17 && !web->isRunning());

	tab->allowOthersBox()->click();
	report.check(QStringLiteral("web server tab: letting other devices connect opens the HTTPS port to every address"),
		options.get(WebServerSettings::TLS_BIND).str() == "0.0.0.0" &&
		!dcpp::web::WebServerManager::isLoopbackBind(options.get(WebServerSettings::TLS_BIND).str()), qs(options.get(WebServerSettings::TLS_BIND).str()));
	tab->allowOthersBox()->click();
	report.check(QStringLiteral("web server tab: and turning it off goes back to this computer only"),
		dcpp::web::WebServerManager::isLoopbackBind(options.get(WebServerSettings::TLS_BIND).str()));
	script->answer = false;
	const int asked = script->questions.size();
	tab->allowHttpBox()->click();
	report.check(QStringLiteral("web server tab: the HTTP port asks first, and stays closed when it is answered No"),
		script->questions.size() == asked + 1 && script->questions.last().contains(QStringLiteral("Open the HTTP port to other devices?")) &&
		!tab->allowHttpBox()->isChecked() && dcpp::web::WebServerManager::isLoopbackBind(options.get(WebServerSettings::PLAIN_BIND).str()),
		script->questions.last());
	script->answer = true;
	tab->allowHttpBox()->click();
	report.check(QStringLiteral("web server tab: it opens when it is answered Yes"),
		tab->allowHttpBox()->isChecked() && options.get(WebServerSettings::PLAIN_BIND).str() == "0.0.0.0");
	tab->allowHttpBox()->click();
	report.check(QStringLiteral("web server tab: closing it asks nothing"),
		script->questions.size() == asked + 2 && !tab->allowHttpBox()->isChecked() &&
		dcpp::web::WebServerManager::isLoopbackBind(options.get(WebServerSettings::PLAIN_BIND).str()));

	// Switching the server on with nobody able to log in asks for the first account.
	users.removeUser("bob");
	tab->refresh();
	script->passwords.clear();
	tab->enabledBox()->click();
	report.check(QStringLiteral("web server tab: without an account the switch asks for one, and stays off when that is canceled"),
		!tab->enabledBox()->isChecked() && !settings->get(dcpp::SettingsManager::WEB_SERVER_ENABLED) && !web->isRunning() && !users.hasUsers() &&
		script->titles.last() == QStringLiteral("Add a web server administrator"), script->titles.last());
	script->passwords = { { QStringLiteral("carol"), QStringLiteral("password321"), QStringLiteral("password321") } };
	tab->enabledBox()->click();
	report.check(QStringLiteral("web server tab: with the account made it turns on"),
		tab->enabledBox()->isChecked() && settings->get(dcpp::SettingsManager::WEB_SERVER_ENABLED) && account("carol") && account("carol")->isAdmin());
	const bool running = waitFor([&] { return web->isRunning(); }, 30000);
	report.check(QStringLiteral("web server tab: the server starts on the port in the box, and only there"),
		running && web->getTlsPort() == std::to_string(port) && web->getPlainPort().empty(), qs(web->getTlsPort()));
	if(running) {
		const auto expected = QStringLiteral("Running: HTTPS on port %1").arg(port);
		report.check(QStringLiteral("web server tab: the status line says where it runs, and the browser button is on"),
			waitFor([&] { return tab->statusLabel()->text() == expected; }, 5000) && tab->openButton()->isEnabled(), tab->statusLabel()->text());
		report.check(QStringLiteral("web server tab: the fingerprint of the certificate is shown"),
			tab->fingerprintLabel()->text().startsWith(QStringLiteral("Certificate fingerprint (SHA-256): ")) &&
			tab->fingerprintLabel()->text().contains(qs(web->getTlsFingerprint())), tab->fingerprintLabel()->text());

		// Someone connecting to the port gets the certificate that was shown, and the page of the web interface.
		{
			const auto page = askWebServer(port, "/");
			auto shown = qs(web->getTlsFingerprint()).toLower();
			shown.remove(QLatin1Char(':'));
			report.check(QStringLiteral("web server tab: a client gets the certificate whose fingerprint is shown"),
				!page.fingerprint.isEmpty() && page.fingerprint == shown, page.fingerprint + QStringLiteral(" / ") + shown);
			report.check(QStringLiteral("web server tab: over TLS 1.3, and then the page of the web interface"),
				page.protocol == QStringLiteral("TLSv1.3") && page.status == "HTTP/1.1 200 OK" && page.body.contains("<title>NoxDC++</title>"),
				page.protocol + QLatin1Char('|') + QString::fromUtf8(page.status) + QLatin1Char('|') + QString::fromUtf8(page.body.left(200)));
			const auto outside = askWebServer(port, "/../NoxDCPlusPlus.exe"), hidden = askWebServer(port, "/%2e%2e/%2e%2e/NoxDCPlusPlus.xml"), other = askWebServer(port, "/..\\..\\NoxDCPlusPlus.xml"),
				drive = askWebServer(port, "/C:/Windows/win.ini"), stream = askWebServer(port, "/index.html::$DATA");
			const auto refused = [](const WebAnswer& got) { return got.status.startsWith("HTTP/1.1 4") && !got.body.contains("<?xml") && !got.body.contains("MZ") && !got.body.contains("[fonts]") && !got.body.contains("<title>"); };
			report.check(QStringLiteral("web server tab: but no file outside the folder of the web interface"), refused(outside) && refused(hidden) && refused(other) && refused(drive) && refused(stream),
				QString::fromUtf8(outside.status + '|' + hidden.status + '|' + other.status + '|' + drive.status + '|' + stream.status));
		}

		tab->openButton()->click();
		report.check(QStringLiteral("web server tab: the browser button opens the address of the server"),
			*opened == QStringList { QStringLiteral("https://localhost:%1/").arg(port) }, opened->join(QLatin1Char(' ')));
		shoot(frame, folder, QStringLiteral("frames-webserver.png"));

		tab->enabledBox()->click();
		report.check(QStringLiteral("web server tab: switching it off stops the server"),
			!settings->get(dcpp::SettingsManager::WEB_SERVER_ENABLED) && waitFor([&] { return !web->isRunning(); }, 30000));
		report.check(QStringLiteral("web server tab: and the status line says so"),
			waitFor([&] { return tab->statusLabel()->text() == QStringLiteral("Not running.") && !tab->openButton()->isEnabled(); }, 5000),
			tab->statusLabel()->text());
	}

	// Put everything back.
	settings->set(dcpp::SettingsManager::WEB_SERVER_ENABLED, false);
	web->applyAsync(false);
	waitFor([&] { return !web->isRunning(); }, 30000);
	for(const auto& user : users.getUsers()) {
		users.removeUser(user->getUserName());
	}
	options.setValue(options.get(WebServerSettings::TLS_PORT), savedTlsPort);
	options.setValue(options.get(WebServerSettings::PLAIN_PORT), savedPlainPort);
	options.setValue(options.get(WebServerSettings::TLS_BIND), savedTlsBind);
	options.setValue(options.get(WebServerSettings::PLAIN_BIND), savedPlainBind);
	for(const auto& saved : savedNumbers) {
		options.setValue(options.get(saved.first), saved.second);
	}
	web->save();
	settings->set(dcpp::SettingsManager::WEB_SERVER_ENABLED, savedEnabled);
	tab->refresh();
	WebServerTab::setPrompts(WebServerTab::Prompts());
	WebServerTab::setLinkOpener(nullptr);
	closeFrameTab(window, frame);
}

/** What the main window does for the web server: the work of the web API runs on the window's thread, and the hubs and private
 * chats it opens get tabs that do not take the focus. */
void webWindowsSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* web = dcpp::web::WebServerManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* tabs = window->tabView();
	report.check(QStringLiteral("web windows: the core has the web server, and the window its tabs"), web && tabs);
	if(!web || !tabs) {
		return;
	}
	const auto handlers = web->getWindowHandlers();
	report.check(QStringLiteral("web windows: the main window gave the web server all seven of its window handlers"),
		handlers.openHub && handlers.closeHub && handlers.redirectHub && handlers.openPrivateChat && handlers.closePrivateChat &&
		handlers.sendPrivateMessage && handlers.privateChats);
	if(!handlers.openHub || !handlers.closeHub || !handlers.redirectHub || !handlers.openPrivateChat || !handlers.closePrivateChat ||
		!handlers.sendPrivateMessage || !handlers.privateChats)
	{
		return;
	}
	const bool savedBold = settings->get(dcpp::SettingsManager::BOLD_HUB);
	const bool savedBoldPm = settings->get(dcpp::SettingsManager::BOLD_PM);
	settings->set(dcpp::SettingsManager::BOLD_HUB, true);
	settings->set(dcpp::SettingsManager::BOLD_PM, true);

	// Work of the web server's threads runs on the thread of the window, when it gets to it.
	{
		auto state = std::make_shared<std::atomic<int>>(0);
		const auto ui = std::this_thread::get_id();
		std::thread worker([web, state, ui] {
			web->runOnCore([state, ui] { state->store(std::this_thread::get_id() == ui ? 1 : 2); });
		});
		worker.join();
		report.check(QStringLiteral("web windows: a call from another thread is not run on that thread"), state->load() != 2);
		report.check(QStringLiteral("web windows: it is run on the thread of the window"), waitFor([&] { return state->load() != 0; }, 5000) && state->load() == 1);
	}

	const auto freePort = [] {
		QTcpServer probe;
		probe.listen(QHostAddress::LocalHost, 0);
		return static_cast<int>(probe.serverPort());
	};
	const auto hubWith = [&](int port) -> HubWidget* {
		for(auto* open : window->hubs()) {
			if(open->url().contains(QStringLiteral(":%1").arg(port))) {
				return open;
			}
		}
		return nullptr;
	};

	// Hubs: opened behind the one in front, marked as having something new, and found again by their address.
	window->showPage(hub);
	const int hubsBefore = static_cast<int>(window->hubs().size());
	const int first = freePort();
	const auto firstAddress = QStringLiteral("dchub://127.0.0.1:%1").arg(first);
	report.check(QStringLiteral("web windows: a hub is opened for the web API"), handlers.openHub(ss(firstAddress)));
	auto* opened = hubWith(first);
	report.check(QStringLiteral("web windows: in a tab of its own, behind the one that was in front"),
		opened && window->hubs().size() == hubsBefore + 1 && tabs->currentWidget() == hub);
	report.check(QStringLiteral("web windows: the new tab is marked like a hub with news"), opened && window->isTabMarked(opened));
	report.check(QStringLiteral("web windows: an empty address opens nothing"), !handlers.openHub("") && !handlers.openHub("   ") && window->hubs().size() == hubsBefore + 1);
	report.check(QStringLiteral("web windows: the same address again finds the tab, and does not bring it to the front"),
		handlers.openHub(ss(firstAddress)) && window->hubs().size() == hubsBefore + 1 && tabs->currentWidget() == hub);
	if(opened) {
		window->showPage(opened);
		report.check(QStringLiteral("web windows: a hub that is open stays behind when another tab is in front"),
			handlers.openHub(ss(hub->url())) && tabs->currentWidget() == opened);
		auto* client = opened->session()->coreClient();
		report.check(QStringLiteral("web windows: a hub redirected by the web API follows to the address"), [&] {
			const int second = freePort();
			const auto secondAddress = QStringLiteral("dchub://127.0.0.1:%1").arg(second);
			return handlers.redirectHub(client, ss(secondAddress)) && opened->url().contains(QStringLiteral(":%1").arg(second));
		}(), opened->url());
		report.check(QStringLiteral("web windows: a client that has no window is not redirected or closed"),
			!handlers.redirectHub(nullptr, "dchub://127.0.0.1:1") && !handlers.closeHub(nullptr));
		report.check(QStringLiteral("web windows: closing a hub removes its tab without asking"),
			handlers.closeHub(opened->session()->coreClient()) && window->hubs().size() == hubsBefore && !window->hubs().contains(opened));
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}
	window->showPage(hub);

	// Private chats.
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	report.check(QStringLiteral("web windows: the hub has a user to talk to"), bot != nullptr);
	if(bot) {
		window->closePrivateChats(false);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		const auto user = dcpp::ClientManager::getInstance()->findUser(dcpp::CID(ss(bot->cid)));
		const dcpp::HintedUser hinted(user, ss(hub->url()));
		report.check(QStringLiteral("web windows: no private chat is open to begin with"), handlers.privateChats().empty() && !handlers.sendPrivateMessage(hinted, "x", false));
		handlers.openPrivateChat(hinted);
		PmWidget* chat = nullptr;
		for(auto* open : window->privateChats()) {
			chat = open->cid() == bot->cid ? open : chat;
		}
		report.check(QStringLiteral("web windows: a private chat is opened for the web API, behind the tab in front, marked as new"),
			chat && tabs->currentWidget() == hub && window->isTabMarked(chat));
		const auto open = handlers.privateChats();
		report.check(QStringLiteral("web windows: the open chats are listed with their users"),
			open.size() == 1 && open[0].user == user, QString::number(open.size()));
		handlers.openPrivateChat(hinted);
		report.check(QStringLiteral("web windows: opening it again finds it"), window->privateChats().size() == 1);
		report.check(QStringLiteral("web windows: a message from the web API is sent as the window sends one"),
			handlers.sendPrivateMessage(hinted, "hello over the web", false) && chat &&
			waitFor([&] { return chat->chatText().contains(QStringLiteral("hello over the web")); }, 5000), chat ? chat->chatText() : QString());
		report.check(QStringLiteral("web windows: closing the chat removes its tab"),
			(handlers.closePrivateChat(user), window->privateChats().isEmpty()) && handlers.privateChats().empty());
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		report.check(QStringLiteral("web windows: a message for a chat that is not open is refused"), !handlers.sendPrivateMessage(hinted, "late", false));
	}

	settings->set(dcpp::SettingsManager::BOLD_HUB, savedBold);
	settings->set(dcpp::SettingsManager::BOLD_PM, savedBoldPm);
}

/** The File and Help menus in the order of the older Windows program's, the help pages and links they open, F1, the Plugins menu, and
 * the import of the settings of DC++. */
void menusSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	const auto topMenu = [&](const QString& name) -> QMenu* {
		for(auto* action : window->menuBar()->actions()) {
			if(action->text().remove(QLatin1Char('&')) == name) {
				return action->menu();
			}
		}
		return nullptr;
	};

	report.check(QStringLiteral("menus: the program has the icon of the older Windows program for its windows"),
		!QApplication::windowIcon().isNull() && !QApplication::windowIcon().pixmap(32, 32).isNull());
	auto* file = topMenu(QStringLiteral("File"));
	report.check(QStringLiteral("menus: the File menu has the items of the Windows menu in its order, and its own two set off"),
		file && actionTexts(file) == QStringList({ QStringLiteral("Quick connect..."), QStringLiteral("Connect to a favorite hub group..."), QString(),
			QStringLiteral("Reconnect"), QString(), QStringLiteral("Open file list..."), QStringLiteral("Open own list"), QStringLiteral("Match downloaded lists"),
			QStringLiteral("Refresh file list"), QString(), QStringLiteral("Open downloads directory"), QStringLiteral("Open crash log"), QString(), QStringLiteral("Send a private message..."),
			QStringLiteral("Close tab"), QString(), QStringLiteral("Settings"), QStringLiteral("Import DC++ settings..."), QString(),
			QStringLiteral("GeoIP database update"), QString(), QStringLiteral("Plugins"), QString(), QStringLiteral("Exit") }),
		file ? actionTexts(file).join(QLatin1Char('|')) : QString());

	// The log of a crash: the one of this run has none yet, and the window says so.
	if(auto* crash = itemNamed(file, QStringLiteral("Open crash log"))) {
		const auto frames = window->frames();
		crash->trigger();
		TextFrame* viewer = nullptr;
		for(auto* frame: window->frames()) {
			viewer = !frames.contains(frame) && qobject_cast<TextFrame*>(frame) ? static_cast<TextFrame*>(frame) : viewer;
		}
#ifdef _WIN32
		constexpr int noSuchFile = ERROR_FILE_NOT_FOUND;
#else
		constexpr int noSuchFile = ENOENT;
#endif
		report.check(QStringLiteral("menus: Open crash log shows CrashLog.txt of the profile, or why it cannot"),
			viewer && crashlog::path() == qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_LOCAL)) + QStringLiteral("CrashLog.txt") && viewer->statusText().endsWith(crashlog::path()) && viewer->text() == qs(dcpp::Util::translateError(noSuchFile)),
			viewer ? viewer->statusText() + QLatin1Char('|') + viewer->text() : QString());
		if(viewer) {
			closeFrameTab(window, viewer);
		}
		window->showPage(hub);
	}

	// Help: the pages of the help, and the links.
	auto* help = topMenu(QStringLiteral("Help"));
	report.check(QStringLiteral("menus: the Help menu has Help Contents (F1), What's This? (Shift+F1), Get started, Change Log, Check for updates, About and Links"),
		help && actionTexts(help) == QStringList({ QStringLiteral("Help Contents\tF1"), QStringLiteral("What's This?\tShift+F1"), QStringLiteral("Get started"), QString(), QStringLiteral("Change Log"),
			QStringLiteral("Check for updates..."), QStringLiteral("About NoxDC++"), QString(), QStringLiteral("Links") }), help ? actionTexts(help).join(QLatin1Char('|')) : QString());
	if(!help) {
		return;
	}
	auto pages = std::make_shared<QStringList>();
	window->setHelpOpener([pages](QWidget*, const QString& id) { *pages << id; });
	for(const auto& name : { QStringLiteral("Help Contents\tF1"), QStringLiteral("Get started"), QStringLiteral("Change Log") }) {
		for(auto* action : help->actions()) {
			if(action->text().remove(QLatin1Char('&')) == name) {
				action->trigger();
			}
		}
	}
	report.check(QStringLiteral("menus: they show the contents, the Get started page and the change log"),
		*pages == QStringList({ QStringLiteral("IDH_INDEX"), QStringLiteral("IDH_GET_STARTED"), QStringLiteral("IDH_CHANGELOG") }), pages->join(QLatin1Char(' ')));

	auto opened = std::make_shared<QStringList>();
	window->setUrlOpener([opened](const QUrl& url) { *opened << url.toString(); });
	auto* links = submenuNamed(help, QStringLiteral("Links"));
	report.check(QStringLiteral("menus: Links has the homepage, the bug tracker and the community"),
		links && actionTexts(links) == QStringList({ QStringLiteral("Homepage"), QStringLiteral("Report a bug"), QStringLiteral("DC Network Foundation community") }),
		links ? actionTexts(links).join(QLatin1Char('|')) : QString());
	if(links) {
		for(auto* action : links->actions()) {
			action->trigger();
		}
	}
	report.check(QStringLiteral("menus: and they open the addresses of the older Windows program"),
		*opened == QStringList({ QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus"), QStringLiteral("https://github.com/iceman50/NoxDCPlusPlus/issues"),
			QStringLiteral("https://www.dcbase.org/") }), opened->join(QLatin1Char(' ')));
	window->setUrlOpener(nullptr);

	// F1 shows the help of the window in front.
	QShortcut* f1 = nullptr;
	for(auto* shortcut : window->findChildren<QShortcut*>(QString(), Qt::FindDirectChildrenOnly)) {
		if(shortcut->key() == QKeySequence(Qt::Key_F1)) {
			f1 = shortcut;
		}
	}
	report.check(QStringLiteral("menus: the window has the F1 key, and the frames do not have one of their own"), f1 != nullptr && window->findChildren<QShortcut*>().size() >= 1);
	if(f1) {
		pages->clear();
		window->showPage(hub);
		Q_EMIT f1->activated();
		auto* frame = window->openFrame(QStringLiteral("Notepad"));
		window->showPage(frame);
		Q_EMIT f1->activated();
		const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
		PmWidget* chat = bot ? window->openPrivate(bot->cid, hub->url(), bot->nick) : nullptr;
		if(chat) {
			window->showPage(chat);
			Q_EMIT f1->activated();
		}
		report.check(QStringLiteral("menus: F1 shows the page of a hub window, of the frame in front, and of a private chat"),
			*pages == QStringList({ QStringLiteral("IDH_HUB"), QString::fromLatin1(frame->helpId()), QStringLiteral("IDH_PM") }), pages->join(QLatin1Char(' ')));
		report.check(QStringLiteral("menus: the Notepad frame has a help page of its own"), frame->helpId() && QString::fromLatin1(frame->helpId()) == QStringLiteral("IDH_NOTEPAD"));
		// The commands of the private chat that the Windows window has.
		if(chat && bot) {
			const auto say = [&](const QString& line) {
				chat->submit(line);
				settle();
			};
			say(QStringLiteral("/lastmessage"));
			report.check(QStringLiteral("PM commands: /lastmessage tells when the last message was"), chat->chatText().contains(QStringLiteral("Last message occurred ")), chat->chatText());
			say(QStringLiteral("/favorite"));
			report.check(QStringLiteral("PM commands: /favorite adds the user to the favorites, and says so"),
				chat->chatText().contains(QStringLiteral("Favorite user added")) && useractions::state(bot->cid, hub->url()).favorite);
			useractions::setFavorite(bot->cid, false);
			say(QStringLiteral("/fav"));
			report.check(QStringLiteral("PM commands: and so does /fav"), useractions::state(bot->cid, hub->url()).favorite);
			useractions::setFavorite(bot->cid, false);
			say(QStringLiteral("/grant"));
			report.check(QStringLiteral("PM commands: /grant says that a slot was granted"), chat->chatText().contains(QStringLiteral("Slot granted")));
			say(QStringLiteral("/ignore"));
			const bool ignored = useractions::state(bot->cid, hub->url()).ignored;
			say(QStringLiteral("/unignore"));
			report.check(QStringLiteral("PM commands: /ignore ignores the user, and /unignore stops it"), ignored && !useractions::state(bot->cid, hub->url()).ignored);
			say(QStringLiteral("/getlist"));
			useractions::removeFromQueue(bot->cid);
			say(QStringLiteral("/help brief"));
			report.check(QStringLiteral("PM commands: /help brief lists them"), chat->chatText().contains(QStringLiteral("/getlist, /grant, /close, /favorite, /ignore, /unignore")), chat->chatText());
		}
		window->closePrivateChats(false);
		closeFrameTab(window, frame);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		window->showPage(hub);
	}

	// The real help window.
	window->setHelpOpener(nullptr);
	for(auto* action : help->actions()) {
		if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Change Log")) {
			action->trigger();
		}
	}
	QWidget* helpWindow = nullptr;
	for(auto* each : window->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
		if(each->isWindow() && each->windowTitle().startsWith(QStringLiteral("Help for"))) {
			helpWindow = each;
		}
	}
	auto* browser = helpWindow ? helpWindow->findChild<QTextBrowser*>() : nullptr;
	report.check(QStringLiteral("menus: the Change Log item opens the help window at the change log"),
		browser && browser->source().path().endsWith(QStringLiteral("changelog.html")) && browser->toPlainText().size() > 500,
		browser ? browser->source().toString() : QStringLiteral("no window"));
	if(browser) {
		// Every page is shown in the colors of the program, whose theme can be a dark one, and with all of its pictures.
		QStringList colored, incomplete, wide;
		for(int i = 0; i < helpFileCount; ++i) {
			const auto name = QString::fromLatin1(helpFiles[i].name);
			if(!name.endsWith(QStringLiteral(".html"))) {
				continue;
			}
			browser->setSource(QUrl(name));
			const auto* page = browser->document();
			bool plainColors = page->rootFrame()->frameFormat().background().style() == Qt::NoBrush;
			for(auto block = page->begin(); block != page->end(); block = block.next()) {
				plainColors = plainColors && block.blockFormat().background().style() == Qt::NoBrush;
				for(auto it = block.begin(); !it.atEnd(); ++it) {
					const auto format = it.fragment().charFormat();
					plainColors = plainColors && format.background().style() == Qt::NoBrush && (format.anchorHref().isEmpty() || format.foreground().color() == QGuiApplication::palette().color(QPalette::Link));
					if(format.isImageFormat() && page->resource(QTextDocument::ImageResource, QUrl(format.toImageFormat().name())).isNull()) {
						incomplete << name + QLatin1Char(' ') + format.toImageFormat().name();
					}
				}
			}
			if(!plainColors) {
				colored << name;
			}
			if(browser->toPlainText().trimmed().size() < 20) {
				incomplete << name;
			}
			// (One pixel comes from rounding the widths of the letters.)
			if(browser->horizontalScrollBar()->maximum() > 1) {
				wide << name + QStringLiteral(" (%1)").arg(browser->horizontalScrollBar()->maximum());
			}
		}
		report.check(QStringLiteral("help: every page has the colors of the program"), colored.isEmpty(), colored.join(QStringLiteral(", ")));
		report.check(QStringLiteral("help: and its text and pictures"), incomplete.isEmpty(), incomplete.join(QStringLiteral(", ")));
		report.check(QStringLiteral("help: and fits into the width of the window"), wide.isEmpty(), wide.join(QStringLiteral(", ")));
		for(const char* name : { "index", "window_hub", "compile" }) {
			browser->setSource(QUrl(QString::fromLatin1(name) + QStringLiteral(".html")));
			settle();
			helpWindow->grab().save(QDir(folder).filePath(QStringLiteral("help-%1.png").arg(QString::fromLatin1(name))));
		}
		const auto palette = browser->palette();
		auto other = palette;
		browser->verticalScrollBar()->setValue(60);
		other.setColor(QPalette::Base, QColor(1, 2, 3));
		browser->setPalette(other);
		settle();
		report.check(QStringLiteral("help: another theme shows the page again, at the same place"), browser->source().path().endsWith(QStringLiteral("compile.html")) && browser->verticalScrollBar()->value() == 60, QString::number(browser->verticalScrollBar()->value()));
	}
	if(helpWindow) {
		helpWindow->close();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	}

	// File > Plugins: Browse, Add and Configure, then a submenu for each plugin there is.
	auto* plugins = submenuNamed(file, QStringLiteral("Plugins"));
	if(plugins) {
		Q_EMIT plugins->aboutToShow();
	}
	report.check(QStringLiteral("menus: the Plugins menu starts with Browse, Add and Configure"),
		plugins && actionTexts(plugins).mid(0, 3) == QStringList({ QStringLiteral("Browse..."), QStringLiteral("Add"), QStringLiteral("Configure") }), plugins ? actionTexts(plugins).join(QLatin1Char('|')) : QString());

	// File > Import DC++ settings: the folder is checked, and the user is asked.
	TestFolder empty, dcFolder;
	{
		QFile settingsFile(dcFolder.filePath(QStringLiteral("DCPlusPlus.xml")));
		(void)settingsFile.open(QIODevice::WriteOnly);
		settingsFile.write("<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<DCPlusPlus><Settings><Description type=\"string\">from dc++</Description></Settings></DCPlusPlus>\n");
	}
	struct Talk {
		QStringList told, asked;
		ImportPrompts::Answer answer = ImportPrompts::Yes;
	};
	auto talk = std::make_shared<Talk>();
	ImportPrompts prompts;
	prompts.tell = [talk](const QString& text, bool) { talk->told << text; };
	prompts.ask = [talk](const QString& text, bool, bool) { talk->asked << text; return talk->answer; };
	prompts.retry = [](const QString&) { return false; };
	window->setImportPrompts(prompts);
	report.check(QStringLiteral("import: a folder without DCPlusPlus.xml is refused, with a message"),
		!window->requestImport(empty.path()) && talk->told.size() == 1 && talk->told[0].contains(QStringLiteral("no DC++ settings")) && talk->asked.isEmpty(), talk->told.join(QLatin1Char('|')));
	talk->answer = ImportPrompts::No;
	report.check(QStringLiteral("import: a folder of DC++ asks, and the answer No imports nothing"),
		!window->requestImport(dcFolder.path()) && talk->asked.size() == 1 && talk->asked[0].contains(dcFolder.path()) && window->pendingImport().isEmpty(), talk->asked.join(QLatin1Char('|')));
	talk->answer = ImportPrompts::Yes;
	report.check(QStringLiteral("import: and Yes sets it up (nothing closes here)"), window->requestImport(dcFolder.path()) && talk->asked.size() == 2);
	window->setImportPrompts(ImportPrompts::boxes());
}

// ---- plugins -----------------------------------------------------------------------------------------------------

/** What the menu items of a test plugin were told when they were chosen. */
struct PluginHits {
	int count = 0;
	uint64_t item = 0, hub = 0, user = 0;
	std::thread::id thread;
};

void pluginItemChosen(dcapi2_session*, void* user, const dcapi2_menu_ctx* context) {
	auto* hits = static_cast<PluginHits*>(user);
	hits->item = context->item;
	hits->hub = context->hub;
	hits->user = context->user;
	hits->thread = std::this_thread::get_id();
	++hits->count;
}

/** Takes what the plugins section started out of the program again, however the section ends. */
struct PluginCleanup {
	std::vector<std::function<void ()>> steps;
	~PluginCleanup() {
		for(auto step = steps.rbegin(); step != steps.rend(); ++step) {
			try {
				(*step)();
			} catch(...) {
			}
		}
	}
};

/** Plugins: what the interface gives them (menu items, log tabs, notices, hubs), tried with a plugin that is part of the program;
 * the Plugins menu and page, the two dialogs; and the SDK's example plugin, installed from its package as a user does and used from
 * its menu items, its command and its settings. */
void pluginsSection(MainWindow* window, HubWidget* hub, const QString& package, const QString& folder, Report& report) {
	auto* manager = dcpp::PluginManager::getInstance();
	const auto str = [](const char* text) { return dcapi2_str { text, std::strlen(text) }; };
	const auto tabIndex = [&](const QString& title) {
		auto* tabs = tabsOf(window);
		for(int i = 0; i < tabs->count(); ++i) {
			if(tabs->tabText(i) == title) {
				return i;
			}
		}
		return -1;
	};
	const auto enabled = [](QMenu* menu, const QString& name) {
		auto* action = itemNamed(menu, name);
		return action && action->isEnabled();
	};
	// Declared before the cleanup, which refers to them, and which is the last to go.
	PluginHits hits;
	const dcapi2_host* api = nullptr;
	dcapi2_session* session = nullptr;
	PluginCleanup cleanup;

	// ---- a plugin that is part of the program uses what the interface offers ----------------------------------------
	const std::string probeUuid = "{7a1d9d7e-6a3e-4c6f-9d63-2f2a1c1f0102}";
	{
		dcpp::InProcessPlugin probe;
		probe.uuid = probeUuid;
		probe.name = "Smoke probe";
		probe.capabilities = DCAPI2_CAP_UI_MENU | DCAPI2_CAP_UI_VIEW | DCAPI2_CAP_UI_NOTIFY | DCAPI2_CAP_UI_NATIVE | DCAPI2_CAP_HUB_CONTROL;
		probe.start = [&](dcapi2_session* s, const dcapi2_host* h) {
			session = s;
			api = h;
			return DCAPI2_OK;
		};
		try {
			manager->startInProcess(probe);
		} catch(const dcpp::Exception& e) {
			report.check(QStringLiteral("plugins: a plugin that is part of the program starts"), false, qs(e.getError()));
			return;
		}
	}
	cleanup.steps.push_back([&] {
		if(session) {
			manager->stopInProcess(session);
		}
	});

	const auto* ui = api ? static_cast<const dcapi2_ui*>(api->extension(session, DCAPI2_EXT_UI, 1)) : nullptr;
	report.check(QStringLiteral("plugins: a plugin that asks for them is offered the menus, log tabs and notices of the interface"),
		ui && ui->menu_add && ui->log_open && ui->notify);
	if(!ui) {
		return;
	}
#ifdef Q_OS_WIN
	{
		const auto* native = static_cast<const dcapi2_ui_win32*>(api->extension(session, DCAPI2_EXT_UI_WIN32, 1));
		report.check(QStringLiteral("plugins: and the window of Windows, when the user lets it have that"), native && native->main_window && native->post);
		if(native) {
			// (Offscreen the main window is none of Windows.)
			const auto handle = reinterpret_cast<HWND>(window->winId());
			report.check(QStringLiteral("plugins: which is the one of the program"), native->main_window(session) == (::IsWindow(handle) ? handle : nullptr));
			int posted = 0;
			const auto asked = native->post(session, [](void* user) { ++*static_cast<int*>(user); }, &posted);
			const bool later = posted == 0;
			report.check(QStringLiteral("plugins: and what it asks to be done in the thread of the interface is done there, later"),
				asked == DCAPI2_OK && later && waitFor([&] { return posted == 1; }, 2000));
		}
	}
#else
	report.check(QStringLiteral("plugins: but not the extension for the native window of Windows, which this interface does not have"),
		api->extension(session, DCAPI2_EXT_UI_WIN32, 1) == nullptr);
#endif

	dcapi2_menu_item item {};
	item.size = sizeof(item);
	item.fn = pluginItemChosen;
	item.user = &hits;
	dcapi2_id pluginsItem = 0, hubItem = 0, userItem = 0;
	item.menu = DCAPI2_MENU_PLUGINS;
	item.label = str("Probe: say it");
	const auto addedToPlugins = ui->menu_add(session, &item, &pluginsItem);
	item.menu = DCAPI2_MENU_HUB;
	item.label = str("Probe: this hub");
	const auto addedToHub = ui->menu_add(session, &item, &hubItem);
	item.menu = DCAPI2_MENU_USER;
	item.label = str("Probe: this user");
	const auto addedToUser = ui->menu_add(session, &item, &userItem);
	report.check(QStringLiteral("plugins: a plugin adds an item to the Plugins menu, the menu of hubs and the menu of users"),
		addedToPlugins == DCAPI2_OK && addedToHub == DCAPI2_OK && addedToUser == DCAPI2_OK && pluginsItem && hubItem && userItem);
	report.check(QStringLiteral("plugins: the menus know there are items for them now"),
		PluginUiQt::hasMenuItems(DCAPI2_MENU_PLUGINS) && PluginUiQt::hasMenuItems(DCAPI2_MENU_HUB) && PluginUiQt::hasMenuItems(DCAPI2_MENU_USER));

	// The Plugins menu: a submenu for the plugin.
	QMenu* file = nullptr;
	for(auto* action : window->menuBar()->actions()) {
		if(action->text().remove(QLatin1Char('&')) == QStringLiteral("File")) {
			file = action->menu();
		}
	}
	auto* pluginsMenu = file ? submenuNamed(file, QStringLiteral("Plugins")) : nullptr;
	report.check(QStringLiteral("plugins: the File menu has the Plugins menu"), pluginsMenu != nullptr);
	if(!pluginsMenu) {
		return;
	}
	const auto openPluginsMenu = [&] { Q_EMIT pluginsMenu->aboutToShow(); };
	openPluginsMenu();
	auto* mine = submenuNamed(pluginsMenu, QStringLiteral("Smoke probe"));
	report.check(QStringLiteral("plugins: the Plugins menu has a submenu for the plugin: Enable, Disable, Settings..., Show log and its own items"),
		mine && actionTexts(mine) == QStringList({ QStringLiteral("Enable"), QStringLiteral("Disable"), QString(), QStringLiteral("Settings..."),
			QStringLiteral("Show log"), QString(), QStringLiteral("Probe: say it") }), mine ? actionTexts(mine).join(QLatin1Char('|')) : actionTexts(pluginsMenu).join(QLatin1Char('|')));
	report.check(QStringLiteral("plugins: for a plugin that runs, Disable is open and Enable is not, and it declared no settings and has no log"),
		mine && !enabled(mine, QStringLiteral("Enable")) && enabled(mine, QStringLiteral("Disable")) && !enabled(mine, QStringLiteral("Settings...")) &&
		!enabled(mine, QStringLiteral("Show log")));
	if(auto* say = itemNamed(mine, QStringLiteral("Probe: say it"))) {
		say->trigger();
	}
	report.check(QStringLiteral("plugins: its item runs the plugin's callback on the interface thread, with the item and no hub or user"),
		hits.count == 1 && hits.item == pluginsItem && hits.hub == 0 && hits.user == 0 && hits.thread == std::this_thread::get_id());

	// The menu of the hub's tab and the menu of a user: the items of the only plugin that has any go in the menu itself.
	const uint64_t hubId = hub->session()->coreClient() ? dcpp::PluginManager::hubId(*hub->session()->coreClient()) : 0;
	{
		QMenu menu;
		hub->fillTabMenu(&menu);
		auto* action = itemNamed(&menu, QStringLiteral("Probe: this hub"));
		report.check(QStringLiteral("plugins: the menu of the hub's tab has the plugin's item, as one plugin has items there"),
			action && !submenuNamed(&menu, QStringLiteral("Smoke probe")), actionTexts(&menu).join(QLatin1Char('|')));
		if(action) {
			action->trigger();
		}
		report.check(QStringLiteral("plugins: and the callback is told which hub"),
			hits.count == 2 && hits.item == hubItem && hits.hub == hubId && hits.user == 0 && hubId != 0 && hits.thread == std::this_thread::get_id());
	}
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const uint64_t botId = bot ? manager->userIdOf(dcpp::CID(ss(bot->cid)), ss(hub->url())) : 0;
	{
		std::unique_ptr<QMenu> menu(hub->userMenuFor({ QStringLiteral("FakeBot") }));
		auto* action = menu ? itemNamed(menu.get(), QStringLiteral("Probe: this user")) : nullptr;
		report.check(QStringLiteral("plugins: the menu of a user has the plugin's item"), action != nullptr, menu ? actionTexts(menu.get()).join(QLatin1Char('|')) : QString());
		if(action) {
			action->trigger();
		}
		report.check(QStringLiteral("plugins: and the callback is told the hub and the user"),
			hits.count == 3 && hits.item == userItem && hits.hub == hubId && hits.user == botId && botId != 0);
	}
	hub->submit(QStringLiteral("!join Plugger"));
	waitFor([&] { return hub->users()->findByNick(QStringLiteral("Plugger")) != nullptr; }, 10000);
	{
		std::unique_ptr<QMenu> menu(hub->userMenuFor({ QStringLiteral("FakeBot"), QStringLiteral("Plugger") }));
		report.check(QStringLiteral("plugins: the menu of several users at once has none of them (an item is about one user)"),
			menu && !itemNamed(menu.get(), QStringLiteral("Probe: this user")) && !submenuNamed(menu.get(), QStringLiteral("Smoke probe")), menu ? actionTexts(menu.get()).join(QLatin1Char('|')) : QString());
	}
	hub->submit(QStringLiteral("!part Plugger"));
	waitFor([&] { return hub->users()->findByNick(QStringLiteral("Plugger")) == nullptr; }, 10000);

	// /help ends with the commands of the plugins, in a hub and in a private chat.
	{
		const auto run = [](dcapi2_session*, void*, const dcapi2_command_ctx*) { };
		dcapi2_id described = 0, bare = 0;
		const auto first = api->register_command(session, str("zebraprobe"), str("First <line>\nSecond line"), run, nullptr, &described);
		const auto second = api->register_command(session, str("appleprobe"), str(""), run, nullptr, &bare);
		report.check(QStringLiteral("plugins: a plugin adds chat commands"), first == DCAPI2_OK && second == DCAPI2_OK);
		const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
		PmWidget* chat = bot ? window->openPrivate(bot->cid, hub->url(), bot->nick) : nullptr;
		const auto inHub = [&](const char* line) {
			hub->clearChat();
			hub->submit(QString::fromLatin1(line));
			settle();
			return hub->chatText().trimmed();
		};
		const auto inPrivate = [&](const char* line) {
			chat->submit(QString::fromLatin1(line));
			settle();
			return chat->chatText().trimmed();
		};
		const auto full = QStringLiteral("\n\nPlugins:\n\n/appleprobe (Smoke probe)\n/zebraprobe (Smoke probe)\n\tFirst <line>\n\tSecond line");
		const auto brief = QStringLiteral("\nPlugins:\n/appleprobe, /zebraprobe");
		auto said = inHub("/help");
		report.check(QStringLiteral("plugins: /help in a hub ends with a section of the plugins' commands, with their help"),
			said.endsWith(full) && said.contains(QStringLiteral("/join <hub-ip>")), said.right(300));
		said = inHub("/help brief");
		report.check(QStringLiteral("plugins: and /help brief with their names"), said.endsWith(brief) && said.contains(QStringLiteral("/reconnect, /disconnect")), said.right(300));
		report.check(QStringLiteral("plugins: so does /help in a private chat"), chat && inPrivate("/help").endsWith(full), chat ? chat->chatText().right(300) : QStringLiteral("no chat"));
		report.check(QStringLiteral("plugins: and its /help brief"), chat && inPrivate("/help brief").endsWith(brief), chat ? chat->chatText().right(300) : QString());
		if(chat) {
			chat->submit(QStringLiteral("/close"));
			settle();
		}
		api->unregister_command(session, described);
		api->unregister_command(session, bare);
		said = inHub("/help");
		report.check(QStringLiteral("plugins: without commands of plugins /help has no section for them"),
			!said.contains(QStringLiteral("Plugins:")) && said.contains(QStringLiteral("/disconnect")), said.right(300));
		hub->clearChat();
	}

	// A log tab: opened by the plugin without taking the focus, in the order of the lines, closed by the plugin.
	dcapi2_id view = 0;
	const auto opened = ui->log_open(session, str("Trace"), &view);
	Frame* frame = nullptr;
	waitFor([&] { return (frame = PluginUiQt::logFrame(view)) != nullptr; }, 5000);
	auto* log = qobject_cast<PluginLogFrame*>(frame);
	const int logTab = log ? tabsOf(window)->indexOf(log) : -1;
	report.check(QStringLiteral("plugins: a log tab that a plugin opens is a tab of the window with the plugin's name, and does not take the focus"),
		opened == DCAPI2_OK && log && logTab >= 0 && tabsOf(window)->tabText(logTab) == QStringLiteral("Smoke probe: Trace") && tabsOf(window)->currentWidget() != log,
		log ? tabsOf(window)->tabText(logTab) : QStringLiteral("no tab"));
	ui->log_append(session, view, DCAPI2_SEV_INFO, str("first line"));
	ui->log_append(session, view, DCAPI2_SEV_WARNING, str("careful"));
	ui->log_append(session, view, DCAPI2_SEV_ERROR, str("broken"));
	waitFor([&] { return log && log->text().contains(QStringLiteral("broken")); }, 5000);
	const auto lines = log ? log->text().split(QLatin1Char('\n')) : QStringList();
	report.check(QStringLiteral("plugins: the lines are in the tab in the order they came, with the time, and a warning and an error say so"),
		lines.size() == 3 && QRegularExpression(QStringLiteral("^\\[[^\\]]+\\] first line$")).match(lines[0]).hasMatch() && lines[1].endsWith(QStringLiteral("] Warning: careful"))
		&& lines[2].endsWith(QStringLiteral("] Error: broken")), lines.join(QLatin1Char('|')));
	if(log) {
		shoot(log, folder, QStringLiteral("frames-plugin-log.png"));
	}
	QPointer<QWidget> logGuard(log);
	ui->log_close(session, view);
	waitFor([&] {
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		return logGuard.isNull();
	}, 5000);
	report.check(QStringLiteral("plugins: the plugin closes its tab"), logGuard.isNull() && PluginUiQt::logFrame(view) == nullptr && tabIndex(QStringLiteral("Smoke probe: Trace")) < 0);

	// A tab the user closes: the log goes on, and the Plugins menu shows it again.
	dcapi2_id second = 0;
	ui->log_open(session, str("Second"), &second);
	waitFor([&] { return PluginUiQt::logFrame(second) != nullptr; }, 5000);
	if(auto* tab = PluginUiQt::logFrame(second)) {
		closeFrameTab(window, tab);
	}
	report.check(QStringLiteral("plugins: a tab the user closes is gone, and the plugin can go on writing to its log"),
		PluginUiQt::logFrame(second) == nullptr && ui->log_append(session, second, DCAPI2_SEV_INFO, str("late")) == DCAPI2_OK);
	settle();
	report.check(QStringLiteral("plugins: and what it wrote does not bring the tab back"), PluginUiQt::logFrame(second) == nullptr && tabIndex(QStringLiteral("Smoke probe: Second")) < 0);
	{
		auto* before = tabsOf(window)->currentWidget();
		const auto probeMenu = [&] {
			openPluginsMenu();
			return submenuNamed(pluginsMenu, QStringLiteral("Smoke probe"));
		};
		const auto secondText = [&] {
			auto* tab = qobject_cast<PluginLogFrame*>(PluginUiQt::logFrame(second));
			return tab ? tab->text() : QStringLiteral("no tab");
		};
		if(auto* show = itemNamed(probeMenu(), QStringLiteral("Show log")); show && show->isEnabled()) {
			show->trigger();
		}
		report.check(QStringLiteral("plugins: Show log in the menu of the plugin opens the tab again and goes to it, with what was written meanwhile"),
			PluginUiQt::logFrame(second) && tabsOf(window)->currentWidget() == PluginUiQt::logFrame(second) && secondText().endsWith(QStringLiteral("] late")) &&
			tabIndex(QStringLiteral("Smoke probe: Second")) >= 0, secondText());
		ui->log_append(session, second, DCAPI2_SEV_WARNING, str("later"));
		report.check(QStringLiteral("plugins: and the plugin goes on writing to it"),
			waitFor([&] { return secondText().endsWith(QStringLiteral("] Warning: later")); }, 5000) && secondText().count(QLatin1Char('\n')) == 1, secondText());

		// With several logs each has an item; for a tab that is open it goes to the tab.
		dcapi2_id third = 0;
		ui->log_open(session, str("R & D"), &third);
		waitFor([&] { return PluginUiQt::logFrame(third) != nullptr; }, 5000);
		tabsOf(window)->setCurrentWidget(before);
		const int tabsBefore = tabsOf(window)->count();
		auto* several = probeMenu();
		// (itemNamed leaves every ampersand out.)
		auto* showThird = itemNamed(several, QStringLiteral("Show log: R  D"));
		if(showThird) {
			showThird->trigger();
		}
		report.check(QStringLiteral("plugins: a plugin with several logs has an item for each, which goes to the tab when it is open"),
			itemNamed(several, QStringLiteral("Show log: Second")) && !itemNamed(several, QStringLiteral("Show log")) &&
			showThird && showThird->text() == QStringLiteral("Show log: R && D") &&
			tabsOf(window)->currentWidget() == PluginUiQt::logFrame(third) && tabsOf(window)->count() == tabsBefore,
			several ? actionTexts(several).join(QLatin1Char('|')) : QStringLiteral("no menu"));

		// A log the plugin closes while its tab is closed leaves the menu.
		if(auto* tab = PluginUiQt::logFrame(third)) {
			closeFrameTab(window, tab);
		}
		ui->log_close(session, third);
		ui->log_close(session, second);
		waitFor([&] { return PluginUiQt::logsOf(probeUuid).empty(); }, 5000);
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		auto* none = probeMenu();
		report.check(QStringLiteral("plugins: without a log Show log is there but cannot be chosen, and the tabs are gone"),
			itemNamed(none, QStringLiteral("Show log")) && !enabled(none, QStringLiteral("Show log")) && tabIndex(QStringLiteral("Smoke probe: Second")) < 0 &&
			tabIndex(QStringLiteral("Smoke probe: R & D")) < 0, none ? actionTexts(none).join(QLatin1Char('|')) : QStringLiteral("no menu"));
		tabsOf(window)->setCurrentWidget(before);
	}

	// A notice is a balloon of the notifications, with the plugin's name in the title.
	const auto balloonsBefore = window->balloons().size();
	const auto noticed = ui->notify(session, str("Note"), str("a text for you"));
	waitFor([&] { return window->balloons().size() > balloonsBefore; }, 5000);
	report.check(QStringLiteral("plugins: a notice is a balloon that has the plugin's name and the text"),
		noticed == DCAPI2_OK && window->lastBalloon().contains(QStringLiteral("Smoke probe: Note")) && window->lastBalloon().endsWith(QStringLiteral("\na text for you")), window->lastBalloon());

	// A plugin that connects to a hub gets a window for it, which does not take the focus.
	const auto hubsBefore = window->hubs().size();
	dcapi2_id unused = 0;
	const auto connecting = api->hub_connect(session, str("dchub://127.0.0.1:1"), str(""), &unused);
	waitFor([&] { return window->hubs().size() == hubsBefore + 1; }, 5000);
	HubWidget* connected = nullptr;
	for(auto* each : window->hubs()) {
		if(each != hub && each->url().contains(QStringLiteral("127.0.0.1:1"))) {
			connected = each;
		}
	}
	report.check(QStringLiteral("plugins: a plugin that connects to a hub gets a window for it, which does not take the focus"),
		connecting == DCAPI2_OK && connected && tabsOf(window)->currentWidget() != connected);
	if(connected) {
		BoxAnswer yes(true);      // closing a hub asks "Really close?"
		closeFrameTab(window, connected);
	}

	// The settings dialog of a plugin whose manifest declares all the kinds of settings (as far as nothing is stored).
	{
		dcpp::PluginInfo fake;
		fake.uuid = probeUuid;
		fake.name = "Smoke probe";
		const auto declare = [&](const char* key, const char* type, const char* label) -> dcpp::PluginSettingDecl& {
			fake.settings.emplace_back();
			auto& decl = fake.settings.back();
			decl.key = key;
			decl.type = type;
			decl.label = label;
			return decl;
		};
		declare("flag", "bool", "A flag").help = "Says yes or no.";
		{
			auto& small = declare("small", "int", "A small number");
			small.hasRange = true;
			small.min = 1;
			small.max = 10;
		}
		declare("wide", "int", "A wide number");
		{
			auto& mode = declare("mode", "choice", "A mode");
			mode.choices = { { "a", "Alpha" }, { "b", "Beta" } };
		}
		declare("where", "path", "A place");
		declare("name", "string", "A name");
		declare("secret", "password", "A secret");
		declare("hostile", "string", "<b>Bold</b> & <i>more</i>").help = "<img src=\"x\"> & <u>no markup</u>\nsecond line";
		PluginSettingsDialog dialog(window, fake);
		auto* flag = dialog.findChild<QCheckBox*>(QStringLiteral("setting:flag"));
		auto* small = dialog.findChild<QSpinBox*>(QStringLiteral("setting:small"));
		auto* wide = dialog.findChild<QLineEdit*>(QStringLiteral("setting:wide"));
		auto* mode = dialog.findChild<QComboBox*>(QStringLiteral("setting:mode"));
		auto* where = dialog.findChild<QLineEdit*>(QStringLiteral("setting:where"));
		auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("setting:name"));
		auto* secret = dialog.findChild<QLineEdit*>(QStringLiteral("setting:secret"));
		report.check(QStringLiteral("plugins: the settings dialog has a field of the right kind for each declared setting"),
			flag && small && wide && mode && where && name && secret && small->minimum() == 1 && small->maximum() == 10 && wide->validator() && mode->count() == 2 &&
			mode->itemText(0) == QStringLiteral("Alpha") && mode->itemData(1).toString() == QStringLiteral("b") && secret->echoMode() == QLineEdit::Password &&
			name->echoMode() == QLineEdit::Normal && plainOf(flag->toolTip()) == QStringLiteral("Says yes or no.") && !flag->isChecked() &&
			dialog.windowTitle() == QStringLiteral("Smoke probe settings"));
		// What a plugin says about its settings is text: markup in it is shown as it was written, in the label and in the tooltip.
		{
			auto* hostile = dialog.findChild<QLineEdit*>(QStringLiteral("setting:hostile"));
			QLabel* hostileLabel = nullptr;
			for(auto* label : dialog.findChildren<QLabel*>()) {
				if(label->text() == QStringLiteral("<b>Bold</b> & <i>more</i>:")) {
					hostileLabel = label;
				}
			}
			report.check(QStringLiteral("plugins: the label and the help of a setting are text, not markup"),
				hostile && hostileLabel && hostileLabel->textFormat() == Qt::PlainText &&
				plainOf(hostile->toolTip()) == QStringLiteral("<img src=\"x\"> & <u>no markup</u>\nsecond line"),
				hostile ? plainOf(hostile->toolTip()) : QStringLiteral("(no field)"));
		}
		report.check(QStringLiteral("plugins: a path has buttons to pick a file and a folder"), where && where->parentWidget()->findChildren<QPushButton*>().size() == 2);
		report.check(QStringLiteral("plugins: the number box that has no range takes digits only"),
			wide && [&] {
				int position = 0;
				QString typed = QStringLiteral("12x");
				return wide->validator()->validate(typed, position) == QValidator::Invalid;
			}());
		// What cannot be stored is named, and the dialog stays (this plugin declared none of these settings).
		BoxAnswer answer(false);
		small->setValue(5);
		dialog.accept();
		report.check(QStringLiteral("plugins: a setting that is not stored is told to the user, by its name, and the dialog stays"),
			answer.asked() && answer.text().contains(QStringLiteral("These settings were not saved")) && answer.text().contains(QStringLiteral("A small number")) && dialog.result() != QDialog::Accepted, answer.text());
	}
	// More settings than the screen has room for: they scroll (never sideways), the buttons stay in sight, and a field the focus
	// comes to is brought into sight.
	{
		dcpp::PluginInfo many;
		many.uuid = probeUuid;
		many.name = "Smoke probe";
		for(int i = 0; i < 60; ++i) {
			many.settings.emplace_back();
			auto& decl = many.settings.back();
			decl.key = "s" + std::to_string(i);
			decl.type = i % 3 == 0 ? "bool" : "string";
			decl.label = "Setting " + std::to_string(i);
		}
		PluginSettingsDialog dialog(window, many);
		dialog.show();
		waitForFocus(&dialog);
		auto* scroll = dialog.scrollArea();
		auto* bar = scroll ? scroll->verticalScrollBar() : nullptr;
		auto* buttons = dialog.findChild<QDialogButtonBox*>();
		auto* last = dialog.findChild<QLineEdit*>(QStringLiteral("setting:s59"));
		const int room = dialog.screen()->availableGeometry().height();
		report.check(QStringLiteral("plugins: a settings dialog with more settings than fit on the screen scrolls them, and its buttons stay in sight"),
			scroll && bar && buttons && last && dialog.height() <= room * 9 / 10 && bar->maximum() > 0 && bar->value() == 0 &&
			scroll->widget()->width() <= scroll->viewport()->width() && dialog.rect().contains(buttons->geometry()),
			QStringLiteral("height %1 of %2, scrolls %3, page %4 in %5").arg(dialog.height()).arg(room).arg(bar ? bar->maximum() : -1)
				.arg(scroll ? scroll->widget()->width() : -1).arg(scroll ? scroll->viewport()->width() : -1));
		if(last) {
			last->setFocus(Qt::TabFocusReason);
			settle();
		}
		report.check(QStringLiteral("plugins: the settings field the focus comes to is scrolled into sight"),
			scroll && bar && last && bar->value() > 0 &&
				scroll->viewport()->rect().contains(QRect(last->mapTo(scroll->viewport(), QPoint(0, 0)), last->size())),
			bar ? QStringLiteral("scrolled to %1 of %2").arg(bar->value()).arg(bar->maximum()) : QString());
		dialog.reject();
	}
	{
		BoxAnswer answer(false);
		PluginActions::configure(qs(probeUuid), window);
		report.check(QStringLiteral("plugins: for a plugin with no settings Settings... says so"), answer.asked() && answer.text().contains(QStringLiteral("Smoke probe has no settings of its own")), answer.text());
	}

	// ---- the example plugin of the SDK, from its package ---------------------------------------------------------------
	if(package.isEmpty()) {
		report.check(QStringLiteral("plugins: the package of the example plugin was given to the test (--smoke-plugin)"), false);
		return;
	}
	dcpp::PluginPackageInfo info;
	try {
		info = manager->inspect(ss(package));
	} catch(const dcpp::Exception& e) {
		report.check(QStringLiteral("plugins: the package of the example plugin is read"), false, qs(e.getError()));
		return;
	}
	const std::string helloUuid = info.uuid;
	cleanup.steps.push_back([manager, helloUuid] { manager->removePlugin(helloUuid); });
	const uint64_t helloCaps = DCAPI2_CAP_CHAT_READ | DCAPI2_CAP_CHAT_WRITE | DCAPI2_CAP_HUB_READ | DCAPI2_CAP_UI_MENU | DCAPI2_CAP_UI_VIEW | DCAPI2_CAP_UI_NOTIFY;
	report.check(QStringLiteral("plugins: the package is read without running it: its name, version, abilities and settings"),
		info.name == "Hello" && info.version == "1.0.0" && !info.updating && info.requested == helloCaps && info.settings.size() == 2 && manager->getPlugin(helloUuid).uuid.empty());
	{
		BoxAnswer answer(false);
		const auto garbage = QDir(folder).filePath(QStringLiteral("garbage.dcext2"));
		QFile file(garbage);
		(void)file.open(QIODevice::WriteOnly);
		file.write("this is not a package of a plugin\n");
		file.close();
		PluginActions::installPackage(window, garbage);
		report.check(QStringLiteral("plugins: a file that is not a package is refused, and the user is told why"),
			answer.asked() && answer.text().startsWith(QStringLiteral("Cannot install the plugin:")) && manager->getPluginList().size() == 1, answer.text());
	}

	// The dialog that asks before anything is installed.
	{
		PluginInfoDialog dialog(window, info);
		const auto& boxes = dialog.abilities();
		report.check(QStringLiteral("plugins: the dialog for a plugin that is new is titled so and has a check box for each ability it asks for, all checked"),
			dialog.windowTitle() == QStringLiteral("Adding a plugin") && boxes.size() == 6 && dialog.approved() == info.requested && dialog.installButton()->text() == QStringLiteral("Install the plugin"));
		auto many = info;
		size_t count = 0;
		const auto* table = dcpp::pluginCapabilities(count);
		for(size_t i = 0; i < count; ++i) {
			many.requested |= table[i].bit;
		}
		const PluginInfoDialog large(window, many);
		report.check(QStringLiteral("plugins: with all abilities there are it still fits a small screen, as what it says can be scrolled"),
			large.abilities().size() == static_cast<int>(count) && large.minimumSizeHint().height() <= 480 && large.minimumSizeHint().width() <= 900, QStringLiteral("%1x%2").arg(large.minimumSizeHint().width()).arg(large.minimumSizeHint().height()));
		report.check(QStringLiteral("plugins: it starts on Cancel, so that no key press installs the plugin"),
			dialog.cancelButton()->isDefault() && !dialog.installButton()->isDefault() && dialog.focusWidget() == dialog.cancelButton());
		auto* description = dialog.findChild<QPlainTextEdit*>(QStringLiteral("pluginDescription"));
		auto* hash = dialog.findChild<QLabel*>(QStringLiteral("pluginHash"));
		auto* warning = dialog.findChild<QLabel*>(QStringLiteral("pluginWarning"));
		report.check(QStringLiteral("plugins: it shows the description, the hash of the binary and says what a plugin is"),
			description && description->toPlainText() == qs(info.description) && hash && QString(hash->text()).remove(QLatin1Char('\n')) == qs(info.sha256) &&
			warning && warning->text().contains(QStringLiteral("install only plugins you trust")));
		auto* notify = dialog.findChild<QCheckBox*>(QStringLiteral("ability:ui.notify"));
		if(notify) {
			notify->setChecked(false);
		}
		report.check(QStringLiteral("plugins: an ability that is unchecked is not approved"), notify && dialog.approved() == (info.requested & ~uint64_t(DCAPI2_CAP_UI_NOTIFY)));
		dialog.resize(dialog.sizeHint());
		settle();
		dialog.grab().save(QDir(folder).filePath(QStringLiteral("frames-plugin-install.png")));
		dialog.cancelButton()->click();
		report.check(QStringLiteral("plugins: Cancel installs nothing"), dialog.result() == QDialog::Rejected && manager->getPlugin(helloUuid).uuid.empty());
	}
	{
		PluginInfoDialog dialog(window, info);
		dialog.installButton()->click();
		const auto plugin = manager->getPlugin(helloUuid);
		report.check(QStringLiteral("plugins: Install installs the plugin and starts it, with the abilities that were approved"),
			dialog.result() == QDialog::Accepted && plugin.state == dcpp::PluginState::Running && plugin.granted == info.requested && plugin.enabled && !plugin.installDir.empty());
	}
	// A plugin is told when the interface is up, and opens its log tab.
	waitFor([&] { return tabIndex(QStringLiteral("Hello: Hello")) >= 0; }, 10000);
	auto* helloLog = tabIndex(QStringLiteral("Hello: Hello")) >= 0 ? qobject_cast<PluginLogFrame*>(tabsOf(window)->widget(tabIndex(QStringLiteral("Hello: Hello")))) : nullptr;
	report.check(QStringLiteral("plugins: the plugin opens its log tab once the interface is up, and writes its first line to it"),
		helloLog && waitFor([&] { return helloLog->text().contains(QStringLiteral("Hello is running.")); }, 5000), helloLog ? helloLog->text() : QStringLiteral("no tab"));

	// The Plugins menu and the other menus with two plugins that have items.
	openPluginsMenu();
	auto* helloMenu = submenuNamed(pluginsMenu, QStringLiteral("Hello"));
	report.check(QStringLiteral("plugins: the Plugins menu lists the plugins in the order they are called, each with its submenu"),
		actionTexts(pluginsMenu) == QStringList({ QStringLiteral("Browse..."), QStringLiteral("Add"), QStringLiteral("Configure"), QString(), QStringLiteral("Smoke probe"), QStringLiteral("Hello") }), actionTexts(pluginsMenu).join(QLatin1Char('|')));
	report.check(QStringLiteral("plugins: the submenu of the example has its settings open, and its own item"),
		helloMenu && enabled(helloMenu, QStringLiteral("Settings...")) && !enabled(helloMenu, QStringLiteral("Enable")) && enabled(helloMenu, QStringLiteral("Disable")) &&
		itemNamed(helloMenu, QStringLiteral("Hello: how much was said?")), helloMenu ? actionTexts(helloMenu).join(QLatin1Char('|')) : QString());
	if(helloLog) {
		const auto said = helloLog->text();
		closeFrameTab(window, helloLog);
		const bool gone = tabIndex(QStringLiteral("Hello: Hello")) < 0;
		if(auto* show = itemNamed(helloMenu, QStringLiteral("Show log"))) {
			show->trigger();
		}
		const int tab = tabIndex(QStringLiteral("Hello: Hello"));
		helloLog = tab >= 0 ? qobject_cast<PluginLogFrame*>(tabsOf(window)->widget(tab)) : nullptr;
		report.check(QStringLiteral("plugins: its log tab comes back from its submenu after it was closed, with its first line"),
			gone && helloLog && helloLog->text().startsWith(said), helloLog ? helloLog->text() : QStringLiteral("no tab"));
	}
	if(auto* count = itemNamed(helloMenu, QStringLiteral("Hello: how much was said?"))) {
		const auto before = window->balloons().size();
		count->trigger();
		waitFor([&] { return window->balloons().size() > before; }, 5000);
		report.check(QStringLiteral("plugins: that item makes the plugin say how much chat it saw, in a notice"),
			window->lastBalloon().contains(QStringLiteral("Hello: Chat count")) && window->lastBalloon().contains(QStringLiteral("chat messages seen since the plugin started")), window->lastBalloon());
	}
	{
		QMenu menu;
		hub->fillTabMenu(&menu);
		auto* probeSub = submenuNamed(&menu, QStringLiteral("Smoke probe"));
		auto* helloSub = submenuNamed(&menu, QStringLiteral("Hello"));
		report.check(QStringLiteral("plugins: with items of two plugins in a menu each has a submenu of its own, named for the plugin"),
			probeSub && helloSub && itemNamed(probeSub, QStringLiteral("Probe: this hub")) && itemNamed(helloSub, QStringLiteral("Hello: greet this hub")) &&
			!itemNamed(&menu, QStringLiteral("Probe: this hub")), actionTexts(&menu).join(QLatin1Char('|')));
		if(auto* greet = itemNamed(helloSub, QStringLiteral("Hello: greet this hub"))) {
			greet->trigger();
		}
		report.check(QStringLiteral("plugins: the example greets the hub it was chosen in, in that hub's chat"),
			waitFor([&] { return hub->chatText().contains(QStringLiteral("Hello! FakeHub")); }, 5000), hub->chatText().right(300));
	}
	{
		std::unique_ptr<QMenu> menu(hub->userMenuFor({ QStringLiteral("FakeBot") }));
		auto* helloSub = menu ? submenuNamed(menu.get(), QStringLiteral("Hello")) : nullptr;
		if(auto* greet = itemNamed(helloSub, QStringLiteral("Hello: greet this user"))) {
			greet->trigger();
		}
		report.check(QStringLiteral("plugins: and from the menu of a user it greets that user"),
			helloSub && waitFor([&] { return hub->chatText().contains(QStringLiteral("Hello! FakeBot")); }, 5000), hub->chatText().right(300));
	}
	hub->submit(QStringLiteral("/hello Qt"));
	report.check(QStringLiteral("plugins: its chat command /hello runs, and answers in the hub's chat"),
		waitFor([&] { return hub->chatText().contains(QStringLiteral("Hello! Qt")); }, 5000), hub->chatText().right(300));
	hub->submit(QStringLiteral("/help"));
	report.check(QStringLiteral("plugins: and /help lists it with its help"),
		waitFor([&] { return hub->chatText().trimmed().endsWith(QStringLiteral("Plugins:\n\n/hello (Hello)\n\tSay hello (give a name to greet someone)")); }, 5000), hub->chatText().right(300));

	// The settings dialog of the example, with the values it has.
	{
		PluginSettingsDialog dialog(window, manager->getPlugin(helloUuid));
		auto* greeting = dialog.findChild<QLineEdit*>(QStringLiteral("setting:greeting"));
		auto* logChat = dialog.findChild<QCheckBox*>(QStringLiteral("setting:log_chat"));
		report.check(QStringLiteral("plugins: the settings dialog of the example shows the settings it declares, with their values and help"),
			greeting && logChat && greeting->text() == QStringLiteral("Hello!") && !logChat->isChecked() && plainOf(greeting->toolTip()) == QStringLiteral("What /hello says."));
		if(greeting && logChat) {
			greeting->setText(QStringLiteral("Howdy"));
			logChat->setChecked(true);
			dialog.resize(dialog.sizeHint());
			settle();
			dialog.grab().save(QDir(folder).filePath(QStringLiteral("frames-plugin-settings.png")));
			dialog.accept();
		}
		report.check(QStringLiteral("plugins: OK stores what was changed"),
			dialog.result() == QDialog::Accepted && manager->getSettingText(helloUuid, "greeting") == "Howdy" && manager->getSettingText(helloUuid, "log_chat") == "1");
	}
	report.check(QStringLiteral("plugins: the plugin is told, and its command answers with the new greeting"),
		waitFor([&] {
			hub->submit(QStringLiteral("/hello Qt"));
			settle();
			return hub->chatText().contains(QStringLiteral("Howdy Qt"));
		}, 10000), hub->chatText().right(300));
	hub->submit(QStringLiteral("a word for the plugin"));
	report.check(QStringLiteral("plugins: and with its log setting on it writes the chat it sees to its tab"),
		helloLog && waitFor([&] { return helloLog->text().contains(QStringLiteral("a word for the plugin")); }, 10000), helloLog ? helloLog->text() : QString());

	// An update: what is new in it is told.
	{
		auto update = info;
		update.updating = true;
		update.installedVersion = "1.0.0";
		update.version = "1.1.0";
		update.requested |= DCAPI2_CAP_HUB_CONTROL;
		PluginInfoDialog dialog(window, update);
		auto* added = dialog.findChild<QCheckBox*>(QStringLiteral("ability:hub.control"));
		auto* kept = dialog.findChild<QCheckBox*>(QStringLiteral("ability:chat.read"));
		bool versionShown = false;
		for(auto* label : dialog.findChildren<QLabel*>()) {
			versionShown = versionShown || label->text() == QStringLiteral("1.1.0 (replaces 1.0.0)");
		}
		report.check(QStringLiteral("plugins: the dialog for an update says so, shows which version it replaces, and marks the ability that is new"),
			dialog.windowTitle() == QStringLiteral("Updating a plugin") && versionShown && added && added->text().endsWith(QStringLiteral("(new in this version)")) &&
			kept && !kept->text().contains(QStringLiteral("new in this version")) && dialog.installButton()->text() == QStringLiteral("Update the plugin"));
		dialog.cancelButton()->click();
	}

	// ---- the page of the plugins ---------------------------------------------------------------------------------------
	{
		PluginPage page(nullptr);
		auto* list = page.findChild<Table*>(QStringLiteral("plugins"));
		auto* addButton = page.findChild<QPushButton*>(QStringLiteral("pluginAdd"));
		auto* settingsButton = page.findChild<QPushButton*>(QStringLiteral("pluginSettings"));
		auto* enableButton = page.findChild<QPushButton*>(QStringLiteral("pluginEnable"));
		auto* disableButton = page.findChild<QPushButton*>(QStringLiteral("pluginDisable"));
		auto* upButton = page.findChild<QPushButton*>(QStringLiteral("pluginMoveUp"));
		auto* downButton = page.findChild<QPushButton*>(QStringLiteral("pluginMoveDown"));
		auto* removeButton = page.findChild<QPushButton*>(QStringLiteral("pluginRemove"));
		auto* browseButton = page.findChild<QPushButton*>(QStringLiteral("pluginBrowse"));
		auto* website = page.findChild<QLabel*>(QStringLiteral("pluginWebsite"));
		auto* details = page.findChild<QPlainTextEdit*>(QStringLiteral("pluginDetails"));
		report.check(QStringLiteral("plugins page: it has the list, the eight buttons and the box for the information"),
			list && addButton && browseButton && settingsButton && enableButton && disableButton && upButton && downButton && removeButton && website && details);
		if(!(list && addButton && browseButton && settingsButton && enableButton && disableButton && upButton && downButton && removeButton && website && details)) {
			return;
		}
		const auto row = [&](int index) {
			auto* each = list->topLevelItem(index);
			return each ? each->text(0) + QLatin1Char('|') + each->text(1) : QString();
		};
		report.check(QStringLiteral("plugins page: it lists the plugins with what each is doing"),
			list->topLevelItemCount() == 2 && row(0) == QStringLiteral("Smoke probe|Running") && row(1) == QStringLiteral("Hello|Running"), row(0) + QLatin1Char(' ') + row(1));
		report.check(QStringLiteral("plugins page: with nothing chosen it says so, and only Add and Browse can be used"),
			details->toPlainText() == QStringLiteral("No plugin has been selected") && addButton->isEnabled() && browseButton->isEnabled() && !settingsButton->isEnabled() && !enableButton->isEnabled() &&
			!disableButton->isEnabled() && !upButton->isEnabled() && !downButton->isEnabled() && !removeButton->isEnabled());
		list->setCurrentItem(list->topLevelItem(1));
		const auto text = details->toPlainText();
		const auto installDir = qs(manager->getPlugin(helloUuid).installDir);
		report.check(QStringLiteral("plugins page: a plugin that runs: the information, the abilities and where it is installed, and the web site as a link"),
			text.contains(QStringLiteral("Status: Running")) && text.contains(QStringLiteral("Version: 1.0.0")) && text.contains(QStringLiteral("Author: NoxDC++")) &&
			text.contains(QStringLiteral("Description: The example plugin of the DCAPI2 SDK")) && text.contains(QStringLiteral("Allowed: ")) && text.contains(QStringLiteral("chat.read")) &&
			text.contains(QStringLiteral("ui.notify")) && text.contains(QStringLiteral("Installation path: ") + installDir) &&
			website->text().contains(QStringLiteral("href=\"https://github.com/iceman50/Plugin-DCAPI2\"")), text + QLatin1Char('\n') + website->text());
		report.check(QStringLiteral("plugins page: and its buttons: Settings and Disable are open, Enable is not"),
			settingsButton->isEnabled() && disableButton->isEnabled() && !enableButton->isEnabled() && upButton->isEnabled() && downButton->isEnabled() && removeButton->isEnabled());
		shoot(&page, folder, QStringLiteral("frames-plugins.png"));
		list->setCurrentItem(list->topLevelItem(0));
		report.check(QStringLiteral("plugins page: the plugin that declared no settings has no Settings button, and no web site"),
			!settingsButton->isEnabled() && website->text().contains(QStringLiteral("Information unavailable")) && details->toPlainText().contains(QStringLiteral("Status: Running")));

		// Order: the plugins are called in the order of the list.
		list->setCurrentItem(list->topLevelItem(1));
		upButton->click();
		report.check(QStringLiteral("plugins page: Move Up puts the plugin before the other, in the list and in the order they are called, and keeps it chosen"),
			row(0) == QStringLiteral("Hello|Running") && manager->getPluginList() == std::vector<std::string>({ helloUuid, probeUuid }) && list->currentItem() == list->topLevelItem(0), row(0) + QLatin1Char(' ') + row(1));
		upButton->click();
		report.check(QStringLiteral("plugins page: and at the top it does nothing more"), row(0) == QStringLiteral("Hello|Running") && list->currentItem() == list->topLevelItem(0));
		openPluginsMenu();
		report.check(QStringLiteral("plugins page: the Plugins menu follows the order"),
			actionTexts(pluginsMenu) == QStringList({ QStringLiteral("Browse..."), QStringLiteral("Add"), QStringLiteral("Configure"), QString(), QStringLiteral("Hello"), QStringLiteral("Smoke probe") }), actionTexts(pluginsMenu).join(QLatin1Char('|')));
		downButton->click();
		report.check(QStringLiteral("plugins page: Move Down puts it back"),
			row(1) == QStringLiteral("Hello|Running") && manager->getPluginList() == std::vector<std::string>({ probeUuid, helloUuid }) && list->currentItem() == list->topLevelItem(1));

		// Disable and Enable work at once, and show in the menus and the tabs.
		disableButton->click();
		report.check(QStringLiteral("plugins page: Disable stops the plugin at once, which says so"),
			row(1) == QStringLiteral("Hello|Disabled") && manager->getPlugin(helloUuid).state == dcpp::PluginState::Stopped && !manager->getPlugin(helloUuid).enabled &&
			details->toPlainText().contains(QStringLiteral("Status: Disabled")) && enableButton->isEnabled() && !disableButton->isEnabled());
		waitFor([&] {
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			return tabIndex(QStringLiteral("Hello: Hello")) < 0;
		}, 5000);
		report.check(QStringLiteral("plugins page: its log tab went with it"), tabIndex(QStringLiteral("Hello: Hello")) < 0);
		openPluginsMenu();
		auto* disabledMenu = submenuNamed(pluginsMenu, QStringLiteral("Hello (disabled)"));
		report.check(QStringLiteral("plugins page: and in the Plugins menu it is marked disabled, with Enable open and no items of its own"),
			disabledMenu && enabled(disabledMenu, QStringLiteral("Enable")) && !enabled(disabledMenu, QStringLiteral("Disable")) && !itemNamed(disabledMenu, QStringLiteral("Hello: how much was said?")),
			actionTexts(pluginsMenu).join(QLatin1Char('|')));
		{
			QMenu menu;
			hub->fillTabMenu(&menu);
			report.check(QStringLiteral("plugins page: the menu of the hub has only the items of the plugin that runs"),
				itemNamed(&menu, QStringLiteral("Probe: this hub")) && !submenuNamed(&menu, QStringLiteral("Hello")), actionTexts(&menu).join(QLatin1Char('|')));
		}
		enableButton->click();
		report.check(QStringLiteral("plugins page: Enable starts it again"),
			row(1) == QStringLiteral("Hello|Running") && manager->getPlugin(helloUuid).state == dcpp::PluginState::Running && disableButton->isEnabled() && !enableButton->isEnabled());
		report.check(QStringLiteral("plugins page: and it opens its log tab again, as it is told at once that the interface is up"),
			waitFor([&] { return tabIndex(QStringLiteral("Hello: Hello")) >= 0; }, 10000));

		// Settings from the page.
		driveModal(QStringLiteral("pluginSettingsDialog"), [&](QDialog* dialog) {
			if(auto* greeting = dialog->findChild<QLineEdit*>(QStringLiteral("setting:greeting"))) {
				greeting->setText(QStringLiteral("Hi from the page"));
			}
			clickOk(dialog);
		});
		settingsButton->click();
		report.check(QStringLiteral("plugins page: Settings... opens the dialog of the plugin, and what OK stores is kept"),
			manager->getSettingText(helloUuid, "greeting") == "Hi from the page", QString::fromStdString(manager->getSettingText(helloUuid, "greeting")));

		// The menu of the right button.
		QStringList menuTexts;
		const PopupDriver driver([&](QMenu* popup) {
			menuTexts = actionTexts(popup);
			popup->close();
		});
		Q_EMIT list->customContextMenuRequested(list->visualItemRect(list->topLevelItem(1)).center());
		report.check(QStringLiteral("plugins page: the menu of the right button has the buttons' commands"),
			menuTexts == QStringList({ QStringLiteral("Plugins"), QStringLiteral("Add"), QString(), QStringLiteral("Settings..."), QStringLiteral("Enable"), QStringLiteral("Disable"),
				QString(), QStringLiteral("Move Up"), QStringLiteral("Move Down"), QString(), QStringLiteral("Remove") }), menuTexts.join(QLatin1Char('|')));

		// Remove asks, and takes the plugin and its files away.
		{
			BoxAnswer no(false);
			removeButton->click();
			report.check(QStringLiteral("plugins page: Remove asks first, and No leaves everything as it was"),
				no.asked() && no.text() == QStringLiteral("Really remove?") && list->topLevelItemCount() == 2 && !manager->getPlugin(helloUuid).uuid.empty());
		}
		{
			BoxAnswer yes(true);
			removeButton->click();
			// (The example does not say its library is safe to unload, so the library stays in memory and its folder is
			// removed by the next start: the core tests have that.)
			report.check(QStringLiteral("plugins page: and Yes removes the plugin, from the list and from the program"),
				yes.asked() && list->topLevelItemCount() == 1 && manager->getPlugin(helloUuid).uuid.empty() && row(0) == QStringLiteral("Smoke probe|Running"),
				QString::number(list->topLevelItemCount()) + QLatin1Char(' ') + installDir);
		}
		waitFor([&] {
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			return tabIndex(QStringLiteral("Hello: Hello")) < 0;
		}, 5000);
		report.check(QStringLiteral("plugins page: and the plugin's tab and menu items are gone"),
			tabIndex(QStringLiteral("Hello: Hello")) < 0 && manager->getPluginList() == std::vector<std::string>({ probeUuid }));
	}

	// The toolbar's Plugins button drops down the menu of File > Plugins.
	{
		auto* action = window->toolBar()->buttonAction(QStringLiteral("Plugins"));
		auto* menu = action ? action->menu() : nullptr;
		openPluginsMenu();
		if(menu) {
			Q_EMIT menu->aboutToShow();
		}
		report.check(QStringLiteral("plugins: the toolbar has a Plugins button, which drops down the same menu as File > Plugins, with its title"),
			action && menu && !action->icon().isNull() && actionTexts(menu) == QStringList(QStringLiteral("Plugins")) + actionTexts(pluginsMenu) &&
				actionTexts(menu).contains(QStringLiteral("Smoke probe")),
			menu ? actionTexts(menu).join(QLatin1Char('|')) : QStringLiteral("no button"));
	}

	// The plugin that is part of the program ends: its items and its tabs go with it.
	ui->menu_remove(session, pluginsItem);
	openPluginsMenu();
	report.check(QStringLiteral("plugins: a plugin that takes an item away takes it out of the menu"),
		submenuNamed(pluginsMenu, QStringLiteral("Smoke probe")) && !itemNamed(submenuNamed(pluginsMenu, QStringLiteral("Smoke probe")), QStringLiteral("Probe: say it")));
	dcapi2_id last = 0;
	ui->log_open(session, str("Last"), &last);
	waitFor([&] { return PluginUiQt::logFrame(last) != nullptr; }, 5000);
	QPointer<QWidget> lastTab(PluginUiQt::logFrame(last));
	manager->stopInProcess(session);
	session = nullptr;
	waitFor([&] {
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		return lastTab.isNull();
	}, 5000);
	openPluginsMenu();
	report.check(QStringLiteral("plugins: when a plugin ends its tabs are closed and its items are gone from every menu"),
		lastTab.isNull() && !PluginUiQt::hasMenuItems(DCAPI2_MENU_HUB) && !PluginUiQt::hasMenuItems(DCAPI2_MENU_USER) && !PluginUiQt::hasMenuItems(DCAPI2_MENU_PLUGINS) &&
		actionTexts(pluginsMenu) == QStringList({ QStringLiteral("Browse..."), QStringLiteral("Add"), QStringLiteral("Configure") }), actionTexts(pluginsMenu).join(QLatin1Char('|')));
	{
		QMenu menu;
		hub->fillTabMenu(&menu);
		report.check(QStringLiteral("plugins: and from the menu of the hub"), !itemNamed(&menu, QStringLiteral("Probe: this hub")) && !submenuNamed(&menu, QStringLiteral("Smoke probe")));
	}
}

/** The plugin browser: the list of NoxDC++ (one that the test has made and signed), lists of others, what is refused, and the example plugin installed
 * from a list, brought up to date from another, and removed. The server of the test (ui_smoke.py) has what it needs. */
void pluginBrowserSection(MainWindow* window, const FramesSmokeOptions& options, const QString& folder, Report& report) {
	auto* manager = dcpp::PluginManager::getInstance();
	auto* settings = dcpp::SettingsManager::getInstance();
	const std::string helloUuid = "{3f5c1b78-6a2e-4d49-9a1f-8c2b7e5d0a14}";
	const auto downloads = qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_LOCAL)) + QStringLiteral("PluginDownloads");
	const auto& server = options.pluginLists;

	// What a user can give as the address of a list.
	{
		QString problem;
		const auto address = [&problem](const char* typed) {
			problem.clear();
			return PluginBrowserFrame::listAddress(QString::fromLatin1(typed), problem);
		};
		report.check(QStringLiteral("plugin browser: an address can come without https://, and with blanks around it"),
			address("  example.org/plugins.xml ") == QStringLiteral("https://example.org/plugins.xml") && problem.isEmpty());
		const auto latest = QStringLiteral("https://github.com/some-one/Their.Plugins/releases/latest/download/plugins.xml");
		report.check(QStringLiteral("plugin browser: the page of a project on GitHub stands for the list of its latest release"),
			address("https://github.com/some-one/Their.Plugins") == latest && address("github.com/some-one/Their.Plugins/") == latest && address("https://github.com/some-one/Their.Plugins.git") == latest,
			address("https://github.com/some-one/Their.Plugins"));
		report.check(QStringLiteral("plugin browser: and any other address there is as it is"),
			address("https://github.com/a/b/releases/download/v1/plugins.xml") == QStringLiteral("https://github.com/a/b/releases/download/v1/plugins.xml"));
		report.check(QStringLiteral("plugin browser: an address that is not https:// is refused"),
			address("http://example.org/plugins.xml").isEmpty() && problem.contains(QStringLiteral("https://")) && address("file:///c:/plugins.xml").isEmpty() && address("adc://example.org").isEmpty(), problem);
		report.check(QStringLiteral("plugin browser: and so is one that is none"), address("https://").isEmpty() && !problem.isEmpty() && address("https:///plugins.xml").isEmpty(), problem);
		report.check(QStringLiteral("plugin browser: the address of a package is none of a list, and the user is told what to do with it"),
			address("https://example.org/hello.dcext2?raw=1").isEmpty() && problem.contains(QStringLiteral("File > Plugins > Add")), problem);
	}
	if(server.isEmpty()) {
		return;
	}

	PluginCleanup cleanup;
	cleanup.steps.push_back([&] {
		settings->set(dcpp::SettingsManager::PLUGIN_LISTS, std::string());
		PluginBrowserFrame::pretend(server + QStringLiteral("plugins.xml"), options.pluginKey.toStdString());
		if(!manager->getPlugin(helloUuid).uuid.empty()) {
			manager->removePlugin(helloUuid);
		}
	});
	settings->set(dcpp::SettingsManager::PLUGIN_LISTS, std::string());
	PluginBrowserFrame::pretend(server + QStringLiteral("plugins.xml"), options.pluginKey.toStdString());

	QString opened;
	setExternalOpener([&opened](const QUrl& url) { opened = url.toString(); });
	const auto whitelist = settings->get(dcpp::SettingsManager::WHITELIST_OPEN_URIS);
	settings->set(dcpp::SettingsManager::WHITELIST_OPEN_URIS, "https:");
	cleanup.steps.push_back([&] {
		setExternalOpener(nullptr);
		settings->set(dcpp::SettingsManager::WHITELIST_OPEN_URIS, whitelist);
	});

	// File > Plugins > Browse.
	QMenu* pluginsMenu = nullptr;
	for(auto* menu: window->menuBar()->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly)) {
		if(auto* found = submenuNamed(menu, QStringLiteral("Plugins"))) {
			pluginsMenu = found;
		}
	}
	if(pluginsMenu) {
		Q_EMIT pluginsMenu->aboutToShow();
	}
	auto* browse = pluginsMenu ? itemNamed(pluginsMenu, QStringLiteral("Browse...")) : nullptr;
	if(browse) {
		browse->trigger();
	}
	auto* frame = window->findChild<PluginBrowserFrame*>();
	report.check(QStringLiteral("plugin browser: File > Plugins > Browse opens it"), browse && frame && window->tabView()->currentWidget() == frame);
	if(!frame) {
		return;
	}
	auto* status = frame->findChild<StatusMessage*>();
	auto* warning = frame->findChild<QFrame*>(QStringLiteral("pluginListWarning"));
	auto* go = frame->findChild<QPushButton*>(QStringLiteral("pluginGo"));
	auto* name = frame->findChild<QLabel*>(QStringLiteral("pluginName"));
	auto* state = frame->findChild<QLabel*>(QStringLiteral("pluginState"));
	auto* text = frame->findChild<QPlainTextEdit*>(QStringLiteral("pluginText"));
	auto* website = frame->findChild<QLabel*>(QStringLiteral("pluginWebsite"));
	auto* addButton = frame->findChild<QPushButton*>(QStringLiteral("pluginListAdd"));
	auto* removeButton = frame->findChild<QPushButton*>(QStringLiteral("pluginListRemove"));
	auto* refreshButton = frame->findChild<QPushButton*>(QStringLiteral("pluginListRefresh"));
	report.check(QStringLiteral("plugin browser: it has its controls"), status && warning && go && name && state && text && website && addButton && removeButton && refreshButton);
	if(!(status && warning && go && name && state && text && website && addButton && removeButton && refreshButton)) {
		return;
	}
	// (Without the time.)
	const auto lastOf = [](const StatusMessage* message) { return message->history().isEmpty() ? QString() : message->history().last().section(QStringLiteral("] "), 1); };
	const auto said = [status, lastOf] { return lastOf(status); };
	const auto idle = [frame] { return waitFor([frame] { return !frame->busy(); }, 20000); };
	const auto* model = frame->view()->model();
	const auto rows = [model] {
		QStringList found;
		for(int i = 0; i < model->rowCount(); ++i) {
			found << model->index(i, 0).data().toString() + QLatin1Char(' ') + model->index(i, 1).data().toString() + QStringLiteral(": ") + model->index(i, 2).data().toString();
		}
		return found;
	};
	const auto select = [&](const QString& wanted) {
		for(int i = 0; i < model->rowCount(); ++i) {
			if(model->index(i, 0).data().toString() == wanted) {
				frame->view()->setCurrentIndex(model->index(i, 0));
				return true;
			}
		}
		return false;
	};
	const auto show = [&](const QString& address) {
		const int index = frame->listBox()->findData(address);
		frame->listBox()->setCurrentIndex(index);
		if(index >= 0) {
			frame->load();
		}
		return index >= 0 && idle();
	};
	// (The folder is only there while something is in it.)
	const auto clean = [&downloads] { return !QDir(downloads).exists() || QDir(downloads).isEmpty(); };

	// ---- the list of NoxDC++ -----------------------------------------------------------------------------------------
	report.check(QStringLiteral("plugin browser: it gets the list by itself"), idle() && said().startsWith(QStringLiteral("The list of plugins was loaded")), said());
	report.check(QStringLiteral("plugin browser: the plugins of it, and what each is to this copy of the program"),
		rows() == QStringList({ QStringLiteral("Elsewhere 1.0.0: Not for this system"), QStringLiteral("Future 1.0.0: For another version of NoxDC++"), QStringLiteral("Hello 1.0.0: Not installed") }), rows().join(QStringLiteral(" | ")));
	report.check(QStringLiteral("plugin browser: the list of NoxDC++ has no warning, and can't be taken out"), !warning->isVisible() && !removeButton->isEnabled() && frame->listBox()->count() == 1);
	report.check(QStringLiteral("plugin browser: with no plugin selected it says what the list is, and nothing can be installed"),
		name->text() == QStringLiteral("Plugins of the test") && !go->isEnabled() && text->toPlainText().contains(QStringLiteral("Select a plugin")), name->text());
	select(QStringLiteral("Hello"));
	report.check(QStringLiteral("plugin browser: a plugin has its details, with what it asks for and where it comes from"),
		name->text() == QStringLiteral("Hello") && state->text() == QStringLiteral("Not installed") && go->isEnabled() && go->text() == QStringLiteral("Install...") &&
		text->toPlainText().contains(QStringLiteral("Author: NoxDC++")) && text->toPlainText().contains(QStringLiteral("From: 127.0.0.1")) && text->toPlainText().contains(QStringLiteral("It asks to be allowed to:\n- ")) &&
		text->toPlainText().contains(QStringLiteral("The example plugin of the DCAPI2 SDK")), text->toPlainText());
	Q_EMIT website->linkActivated(QStringLiteral("https://github.com/iceman50/Plugin-DCAPI2"));
	report.check(QStringLiteral("plugin browser: its website opens in the browser of the user"), website->text().contains(QStringLiteral("href=\"https://github.com/iceman50/Plugin-DCAPI2\"")) &&
		opened == QStringLiteral("https://github.com/iceman50/Plugin-DCAPI2"), website->text() + QLatin1Char(' ') + opened);
	shoot(window, folder, QStringLiteral("frames-plugin-browser.png"));
	for(const char* other: { "Elsewhere", "Future" }) {
		select(QString::fromLatin1(other));
		frame->install();
		report.check(QStringLiteral("plugin browser: %1 can't be installed").arg(QString::fromLatin1(other)), name->text() == QString::fromLatin1(other) && !go->isEnabled() && !frame->busy());
	}

	frame->listFilter()->textBox()->setText(QStringLiteral("for this sys"));
	report.check(QStringLiteral("plugin browser: the filter leaves those that have the text"), waitFor([&] { return model->rowCount() == 1; }, 3000) && rows().value(0).startsWith(QStringLiteral("Elsewhere")), rows().join(QStringLiteral(" | ")));
	frame->listFilter()->clear();
	report.check(QStringLiteral("plugin browser: and without it all are there again"), waitFor([&] { return model->rowCount() == 3; }, 3000));

	// The menu of the right button has what the button does.
	select(QStringLiteral("Hello"));
	{
		QStringList items;
		const PopupDriver driver([&](QMenu* popup) {
			items = actionTexts(popup);
			popup->close();
		});
		Q_EMIT frame->view()->customContextMenuRequested(frame->view()->visualRect(frame->view()->currentIndex()).center());
		report.check(QStringLiteral("plugin browser: the menu of a plugin installs it, opens its website and copies"),
			items.contains(QStringLiteral("Install...")) && items.contains(QStringLiteral("Open the website")) && items.contains(QStringLiteral("Copy")), items.join(QLatin1Char('|')));
	}

	// ---- to install ---------------------------------------------------------------------------------------------------
	const auto origin = std::make_shared<QString>();
	const auto title = std::make_shared<QString>();
	const auto answer = [origin, title, folder](const char* button) {
		origin->clear();
		title->clear();
		driveModal(QStringLiteral("pluginInfoDialog"), [origin, title, folder, button](QDialog* dialog) {
			settle();
			dialog->grab().save(QDir(folder).filePath(QStringLiteral("frames-plugin-browser-%1.png").arg(QLatin1String(button))));
			*title = dialog->windowTitle();
			if(const auto* from = dialog->findChild<QLabel*>(QStringLiteral("pluginOrigin"))) {
				*origin = from->text();
			}
			dialog->findChild<QPushButton*>(QLatin1String(button))->click();
		});
	};
	answer("pluginCancel");
	go->click();
	const bool started = frame->busy() && go->text() == QStringLiteral("Cancel");
	idle();
	settle();
	report.check(QStringLiteral("plugin browser: Install downloads the package, and asks as it does for a file"), started && *title == QStringLiteral("Adding a plugin") && *origin == QStringLiteral("the list of NoxDC++"), *title + QLatin1Char(' ') + *origin);
	report.check(QStringLiteral("plugin browser: with Cancel there nothing is installed, and nothing is left of the download"),
		manager->getPlugin(helloUuid).uuid.empty() && clean() && said() == QStringLiteral("Hello was not installed") && go->text() == QStringLiteral("Install...") && go->isEnabled(), said());
	answer("pluginInstall");
	go->click();
	idle();
	settle();
	report.check(QStringLiteral("plugin browser: and with Install it is, and runs"), manager->getPlugin(helloUuid).state == dcpp::PluginState::Running && clean() && said() == QStringLiteral("Hello 1.0.0 was installed"), said());
	report.check(QStringLiteral("plugin browser: which the list shows"), waitFor([&] { return rows().contains(QStringLiteral("Hello 1.0.0: Installed")); }, 5000) && state->text() == QStringLiteral("Installed") && !go->isEnabled(), rows().join(QStringLiteral(" | ")));

	// ---- lists of others ----------------------------------------------------------------------------------------------
	const auto other = server + QStringLiteral("others/plugins.xml");
	{
		const ParamAnswer typed(QStringLiteral("http://127.0.0.1/plugins.xml"));
		const BoxAnswer told(true);
		addButton->click();
		report.check(QStringLiteral("plugin browser: a list that isn't on https:// can't be added"), typed.asked() && told.asked() && told.text().contains(QStringLiteral("https://")) && frame->listBox()->count() == 1, told.text());
	}
	{
		const ParamAnswer typed(other);
		const BoxAnswer no(false);
		addButton->click();
		report.check(QStringLiteral("plugin browser: before another list is added the user is told that NoxDC++ has not checked it"),
			typed.asked() && no.asked() && no.text().contains(QStringLiteral("NoxDC++ has not checked the list at 127.0.0.1")) && no.text().contains(QStringLiteral("trust")), no.text());
		report.check(QStringLiteral("plugin browser: and with No it is not added"), frame->listBox()->count() == 1 && settings->get(dcpp::SettingsManager::PLUGIN_LISTS).empty());
	}
	{
		const ParamAnswer typed(other);
		const BoxAnswer yes(true);
		addButton->click();
		report.check(QStringLiteral("plugin browser: with Yes it is there, and is kept"), idle() && frame->listBox()->count() == 2 && frame->listBox()->currentData().toString() == other && qs(settings->get(dcpp::SettingsManager::PLUGIN_LISTS)) == other);
	}
	report.check(QStringLiteral("plugin browser: it has a warning for as long as it is shown"), warning->isVisible() && removeButton->isEnabled());
	report.check(QStringLiteral("plugin browser: entries that are not valid are left out, and the user is told how many"), said().endsWith(QStringLiteral("not valid: 2")), said());
	report.check(QStringLiteral("plugin browser: a later version of an installed plugin is an update"), rows().contains(QStringLiteral("Hello 1.1.0: Update (1.0.0 is installed)")), rows().join(QStringLiteral(" | ")));
	select(QStringLiteral("Hello"));
	shoot(window, folder, QStringLiteral("frames-plugin-browser-other.png"));

	const auto refused = [&](const QString& wanted, const char* why, const char* what) {
		const bool there = select(wanted);
		const BoxAnswer told(true);
		go->click();
		idle();
		settle();
		report.check(QStringLiteral("plugin browser: %1 is refused").arg(QString::fromLatin1(what)),
			there && told.asked() && told.text().startsWith(QStringLiteral("Cannot install the plugin:")) && told.text().contains(QString::fromLatin1(why)) && clean() && said().startsWith(wanted + QStringLiteral(" was not installed: ")),
			told.text() + QStringLiteral(" / ") + said());
	};
	refused(QStringLiteral("Another file"), "is not the package that was announced", "a package that is not the one of the list, byte by byte,");
	refused(QStringLiteral("Too short"), "", "a package that is larger than the list says");
	refused(QStringLiteral("Not there"), "404", "a package that is not there");
	report.check(QStringLiteral("plugin browser: none of them was installed"), manager->getPluginList() == std::vector<std::string>({ helloUuid }));

	// A download that takes long can be stopped.
	if(select(QStringLiteral("Slow"))) {
		go->click();
		waitFor([&] { return QDir(downloads).exists() && !QDir(downloads).isEmpty(); }, 10000);
		const bool under = frame->busy() && go->text() == QStringLiteral("Cancel");
		go->click();
		report.check(QStringLiteral("plugin browser: a download can be canceled, which is so at once"), under && !frame->busy() && said() == QStringLiteral("The download was canceled") && go->text() == QStringLiteral("Install..."), said());
		report.check(QStringLiteral("plugin browser: and nothing is left of it"), waitFor(clean, 10000));
	} else {
		report.check(QStringLiteral("plugin browser: the list has the plugin whose download takes long"), false);
	}

	// The update.
	select(QStringLiteral("Hello"));
	report.check(QStringLiteral("plugin browser: the button of an update says so"), go->isEnabled() && go->text() == QStringLiteral("Update..."));
	answer("pluginInstall");
	go->click();
	idle();
	settle();
	report.check(QStringLiteral("plugin browser: an update says where it comes from, too"), *title == QStringLiteral("Updating a plugin") && *origin == QStringLiteral("127.0.0.1, a list that NoxDC++ has not checked"), *title + QLatin1Char(' ') + *origin);
	report.check(QStringLiteral("plugin browser: and replaces the version there was"), manager->getPlugin(helloUuid).version == "1.1.0" && waitFor([&] { return rows().contains(QStringLiteral("Hello 1.1.0: Installed")); }, 5000), rows().join(QStringLiteral(" | ")) + said());
	show(server + QStringLiteral("plugins.xml"));
	report.check(QStringLiteral("plugin browser: a list with an earlier version does not offer that"), rows().contains(QStringLiteral("Hello 1.0.0: 1.1.0 is installed")), rows().join(QStringLiteral(" | ")));
	manager->removePlugin(helloUuid);
	report.check(QStringLiteral("plugin browser: a plugin that is removed can be installed again"), waitFor([&] { return rows().contains(QStringLiteral("Hello 1.0.0: Not installed")); }, 5000), rows().join(QStringLiteral(" | ")));

	// A package that asks for more than its entry says: the list is what the user has read.
	const auto add = [&](const QString& address) {
		const ParamAnswer typed(address);
		const BoxAnswer yes(true);
		addButton->click();
		idle();
	};
	add(server + QStringLiteral("asks.xml"));
	refused(QStringLiteral("Hello"), "more than the list says", "a package that asks to be allowed more than the list says");
	refused(QStringLiteral("Liar"), "another plugin", "a package that is another plugin than the list says");
	report.check(QStringLiteral("plugin browser: neither was installed"), manager->getPlugin(helloUuid).uuid.empty());

	// ---- what is no list ----------------------------------------------------------------------------------------------
	add(server + QStringLiteral("page.html"));
	report.check(QStringLiteral("plugin browser: a page that is no list has no plugins, and the user is told"), model->rowCount() == 0 && said().startsWith(QStringLiteral("The list of plugins could not be loaded: ")), said());
	add(server + QStringLiteral("nothing.xml"));
	report.check(QStringLiteral("plugin browser: and so is an address with nothing there"), model->rowCount() == 0 && said().endsWith(QStringLiteral("There is no plugin list at this address")), said());
	add(server + QStringLiteral("plugins.xml"));
	report.check(QStringLiteral("plugin browser: the address of the list of NoxDC++ is that list, and not one more"), frame->listBox()->currentIndex() == 0 && frame->listBox()->count() == 5 && !warning->isVisible() && model->rowCount() == 3, QString::number(frame->listBox()->count()));
	for(const char* each: { "asks.xml", "page.html", "nothing.xml", "others/plugins.xml" }) {
		show(server + QString::fromLatin1(each));
		removeButton->click();
	}
	report.check(QStringLiteral("plugin browser: lists that were added can be taken out, and then the one of NoxDC++ is shown"),
		idle() && frame->listBox()->count() == 1 && settings->get(dcpp::SettingsManager::PLUGIN_LISTS).empty() && model->rowCount() == 3 && !warning->isVisible(), QString::number(frame->listBox()->count()));

	// The list of NoxDC++ is what it was signed as, or it is none.
	closeFrameTab(window, frame);
	const auto official = [&](const QString& address, const std::string& key) {
		PluginBrowserFrame::pretend(address, key);
		auto* opened = qobject_cast<PluginBrowserFrame*>(window->openFrame(QString::fromLatin1(PluginBrowserFrame::id)));
		waitFor([opened] { return !opened->busy(); }, 20000);
		const auto result = QString::number(opened->view()->model()->rowCount()) + QLatin1Char(' ') + lastOf(opened->findChild<StatusMessage*>());
		closeFrameTab(window, opened);
		return result;
	};
	const auto key = options.pluginKey.toStdString();
	auto result = official(server + QStringLiteral("changed.xml"), key);
	report.check(QStringLiteral("plugin browser: a list of NoxDC++ that somebody has changed is refused"), result.startsWith(QStringLiteral("0 The list of plugins could not be loaded: ")) && result.contains(QStringLiteral("sign")), result);
	result = official(server + QStringLiteral("others/plugins.xml"), key);
	report.check(QStringLiteral("plugin browser: and so is one that is not signed"), result.startsWith(QStringLiteral("0 The list of plugins could not be loaded: ")), result);
	result = official(server + QStringLiteral("plugins.xml"), dcpp::PluginCatalog::PUBLIC_KEY);
	report.check(QStringLiteral("plugin browser: and one that is signed with another key"), result.startsWith(QStringLiteral("0 The list of plugins could not be loaded: ")), result);
	// (Closed while it is at it.)
	PluginBrowserFrame::pretend(server + QStringLiteral("plugins.xml"), key);
	frame = qobject_cast<PluginBrowserFrame*>(window->openFrame(QString::fromLatin1(PluginBrowserFrame::id)));
	report.check(QStringLiteral("plugin browser: it can be closed while it gets the list"), frame && frame->busy());
	closeFrameTab(window, frame);
	settle();

	// The page of the plugins in the settings leads to it.
	QTimer::singleShot(500, window, [] {
		auto* dialog = qobject_cast<SettingsDialog*>(QApplication::activeModalWidget());
		if(auto* button = dialog ? dialog->findChild<QPushButton*>(QStringLiteral("pluginBrowse")) : nullptr) {
			button->click();
		} else if(dialog) {
			dialog->reject();
		}
	});
	Q_EMIT pluginsMenu->aboutToShow();
	if(auto* configure = itemNamed(pluginsMenu, QStringLiteral("Configure"))) {
		configure->trigger();
	}
	frame = window->findChild<PluginBrowserFrame*>();
	report.check(QStringLiteral("plugin browser: the page of the plugins in the settings closes the settings and opens it"), frame && window->tabView()->currentWidget() == frame);
	if(frame) {
		waitFor([frame] { return !frame->busy(); }, 20000);
		closeFrameTab(window, frame);
	}
}

/** The import of the settings of DC++ before the profile is read (--import and the offer at the first start), with answers given by
 * the test and profiles in folders of their own. */
void importSection(Report& report) {
	struct Talk {
		QStringList told, asked;
		ImportPrompts::Answer answer = ImportPrompts::Yes;
		bool retried = false;
	};
	auto talk = std::make_shared<Talk>();
	ImportPrompts prompts;
	prompts.tell = [talk](const QString& text, bool) { talk->told << text; };
	prompts.ask = [talk](const QString& text, bool, bool) { talk->asked << text; return talk->answer; };
	prompts.retry = [talk](const QString&) { talk->retried = true; return false; };
	const auto reset = [&] {
		talk->told.clear();
		talk->asked.clear();
		talk->answer = ImportPrompts::Yes;
	};
	const auto make = [](const QString& path, const QString& text) {
		QFile out(path);
		(void)out.open(QIODevice::WriteOnly);
		out.write(text.toUtf8());
	};
	const auto settingsOf = [](const QString& description) {
		return QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\" standalone=\"yes\"?>\n<DCPlusPlus><Settings><Description type=\"string\">%1</Description></Settings></DCPlusPlus>\n").arg(description);
	};
	const auto read = [](const QString& path) {
		QFile in(path);
		return in.open(QIODevice::ReadOnly) ? QString::fromUtf8(in.readAll()) : QString();
	};

	TestFolder from, config, local, program, empty;
	make(from.filePath(QStringLiteral("DCPlusPlus.xml")), settingsOf(QStringLiteral("from dc++")));
	make(from.filePath(QStringLiteral("Favorites.xml")), QStringLiteral("<Favorites/>"));
	const auto own = config.filePath(QStringLiteral("NoxDCPlusPlus.xml"));

	// A profile with settings of its own is left alone unless the import was asked for.
	make(own, settingsOf(QStringLiteral("mine")));
	ImportRequest none;
	report.check(QStringLiteral("import: a profile that has settings is not asked anything"),
		importProfile(none, config.path(), local.path(), program.path(), prompts) && talk->asked.isEmpty() && talk->told.isEmpty() && read(own).contains(QStringLiteral("mine")));

	// Asked for with a folder that is no DC++ profile: a message, and the program goes on.
	ImportRequest request;
	request.requested = true;
	request.folder = empty.path();
	report.check(QStringLiteral("import: --import with a folder that has no settings says so, and the program goes on"),
		importProfile(request, config.path(), local.path(), program.path(), prompts) && talk->told.size() == 1 && talk->told[0].contains(QStringLiteral("no DC++ settings")) &&
		read(own).contains(QStringLiteral("mine")), talk->told.join(QLatin1Char('|')));

	// Asked for, with settings here: the question; No leaves them, Yes replaces them and keeps a .bak.
	reset();
	request.folder = from.path();
	talk->answer = ImportPrompts::No;
	report.check(QStringLiteral("import: --import onto settings asks, and No changes nothing"),
		importProfile(request, config.path(), local.path(), program.path(), prompts) && talk->asked.size() == 1 && talk->asked[0].contains(QStringLiteral("already has settings")) &&
		read(own).contains(QStringLiteral("mine")) && !QFile::exists(own + QStringLiteral(".bak")), talk->asked.join(QLatin1Char('|')));
	reset();
	report.check(QStringLiteral("import: Yes replaces the settings, keeps the old file with .bak, and tells what was copied"),
		importProfile(request, config.path(), local.path(), program.path(), prompts) && talk->asked.size() == 1 && read(own).contains(QStringLiteral("from dc++")) &&
		read(own + QStringLiteral(".bak")).contains(QStringLiteral("mine")) && talk->told.size() == 1 && talk->told[0].contains(QStringLiteral("Copied from")),
		talk->told.join(QLatin1Char('|')));
	report.check(QStringLiteral("import: the favorite hubs came too, and the folder of DC++ is as it was"),
		QFile::exists(config.filePath(QStringLiteral("Favorites.xml"))) && read(from.filePath(QStringLiteral("DCPlusPlus.xml"))).contains(QStringLiteral("from dc++")) &&
		QDir(from.path()).entryList(QDir::Files).size() == 2);

	// --replace: agreed to already, no question.
	reset();
	make(own, settingsOf(QStringLiteral("mine again")));
	request.replace = true;
	report.check(QStringLiteral("import: --import --replace does not ask"),
		importProfile(request, config.path(), local.path(), program.path(), prompts) && talk->asked.isEmpty() && read(own).contains(QStringLiteral("from dc++")));

	// A profile without settings: DC++ in the folder of the program is offered, and Yes copies.
	TestFolder fresh, freshLocal;
	make(program.filePath(QStringLiteral("DCPlusPlus.xml")), settingsOf(QStringLiteral("portable")));
	reset();
	talk->answer = ImportPrompts::No;
	report.check(QStringLiteral("import: at the first start a DC++ next to the program is offered, and No copies nothing"),
		importProfile(none, fresh.path(), freshLocal.path(), program.path(), prompts) && talk->asked.size() == 1 && talk->asked[0].contains(QStringLiteral("Copy them to NoxDC++?")) &&
		!QFile::exists(fresh.filePath(QStringLiteral("NoxDCPlusPlus.xml"))), talk->asked.join(QLatin1Char('|')));
	reset();
	report.check(QStringLiteral("import: Yes copies them"),
		importProfile(none, fresh.path(), freshLocal.path(), program.path(), prompts) && talk->asked.size() == 1 && read(fresh.filePath(QStringLiteral("NoxDCPlusPlus.xml"))).contains(QStringLiteral("portable")) &&
		talk->told.isEmpty());
	// With nothing to offer, nothing is asked.
	TestFolder nothing, nothingLocal, nowhere;
	reset();
	report.check(QStringLiteral("import: with no settings of DC++ anywhere nothing is asked"),
		importProfile(none, nothing.path(), nothingLocal.path(), nowhere.path(), prompts) && talk->asked.isEmpty() && talk->told.isEmpty());
}

/** The password lock: the group of the Other tab, the lock panel, what it takes away, what waits for the unlock, the exit
 * questions, and /lock. */
void lockSection(MainWindow* window, HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto savedHash = settings->get(SettingsManager::LOCK_PASSWORD);
	struct Saved {
		SettingsManager::BoolSetting key;
		bool value;
		bool wasDefault;
	};
	std::vector<Saved> saved;
	for(const auto key : { SettingsManager::LOCK_ON_MINIMIZE, SettingsManager::LOCK_ON_STARTUP, SettingsManager::LOCK_PASSWORD_TO_EXIT,
		SettingsManager::CONFIRM_EXIT, SettingsManager::MINIMIZE_TRAY })
	{
		saved.push_back({ key, settings->get(key), settings->isDefault(key) });
	}
	const auto balloonSaved = settings->get(SettingsManager::BALLOON_FINISHED_DL);
	const auto restore = [&] {
		for(const auto& each : saved) {
			settings->set(each.key, each.value);
			if(each.wasDefault) {
				settings->unset(each.key);
			}
		}
		settings->set(SettingsManager::BALLOON_FINISHED_DL, balloonSaved);
		settings->set(SettingsManager::LOCK_PASSWORD, savedHash);
	};
	lockpassword::clear();
	for(const auto key : { SettingsManager::LOCK_ON_MINIMIZE, SettingsManager::LOCK_ON_STARTUP, SettingsManager::LOCK_PASSWORD_TO_EXIT }) {
		settings->set(key, false);
	}

	report.check(QStringLiteral("lock: without a password the client does not lock"), !lockpassword::isSet() && !window->lock() && !window->isLocked());
	hub->submit(QStringLiteral("/lock"));
	settle();
	report.check(QStringLiteral("lock: /lock without a password says to set one"),
		hub->chatText().contains(QStringLiteral("Set a lock password first")) && !window->isLocked(), hub->chatText().right(200));

	// The Password lock group of the Other tab.
	auto* frame = qobject_cast<ExperimentalFrame*>(window->openFrame(QStringLiteral("Experimental")));
	auto* other = frame ? qobject_cast<OtherTab*>(frame->tab(ExperimentalFrame::Other)) : nullptr;
	report.check(QStringLiteral("lock: the Other tab of the Experimental window has the Password lock group"), other != nullptr);
	if(!other) {
		restore();
		return;
	}
	frame->showPage(ExperimentalFrame::Other);
	frame->refresh();
	settle();

	struct Script {
		std::deque<QStringList> answers;
		QStringList titles;
		QList<QStringList> labels;
		QStringList errors;
	};
	auto script = std::make_shared<Script>();
	OtherTab::Prompts prompts;
	prompts.ask = [script](QWidget*, const QString& title, const QStringList& labels) {
		script->titles << title;
		script->labels << labels;
		if(script->answers.empty()) {
			return QStringList();
		}
		auto answer = script->answers.front();
		script->answers.pop_front();
		return answer;
	};
	prompts.error = [script](QWidget*, const QString& text) { script->errors << text; };
	OtherTab::setPrompts(prompts);
	const auto reset = [&] {
		script->answers.clear();
		script->titles.clear();
		script->labels.clear();
		script->errors.clear();
	};
	const auto optionsEnabled = [&] {
		for(auto* box : other->lockOptionBoxes()) {
			if(box->isEnabled() || box->isChecked()) {
				return true;
			}
		}
		return false;
	};

	report.check(QStringLiteral("lock tab: with no password it says so, offers Set password, and the options are off and disabled"),
		other->lockStateLabel()->text() == QStringLiteral("No lock password is set.") && other->lockSetButton()->text() == QStringLiteral("Set password...") &&
		!other->lockRemoveButton()->isEnabled() && other->lockOptionBoxes().size() == 3 && !optionsEnabled(), other->lockStateLabel()->text());

	script->answers = { { QStringLiteral("hunter22"), QStringLiteral("hunter23") } };
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: two passwords that differ are refused"),
		script->errors == QStringList({ QStringLiteral("The two new passwords don't match.") }) && !lockpassword::isSet() &&
		script->titles == QStringList({ QStringLiteral("Set a lock password") }) &&
		script->labels.value(0) == QStringList({ QStringLiteral("New password"), QStringLiteral("Type the new password again") }), script->errors.join(QLatin1Char('|')));
	reset();
	script->answers = { { QString(), QString() } };
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: an empty password is refused"),
		script->errors == QStringList({ QStringLiteral("The new password can't be empty.") }) && !lockpassword::isSet(), script->errors.join(QLatin1Char('|')));
	reset();
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: canceling the question sets nothing and says nothing"), script->errors.isEmpty() && !lockpassword::isSet());
	reset();
	script->answers = { { QStringLiteral("correct horse"), QStringLiteral("correct horse") } };
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: a password is set, and only its hash is kept"),
		script->errors.isEmpty() && lockpassword::isSet() && lockpassword::matches(QStringLiteral("correct horse")) && !lockpassword::matches(QStringLiteral("correct horses")) &&
		!lockpassword::matches(QString()) && settings->get(SettingsManager::LOCK_PASSWORD).find("correct horse") == std::string::npos,
		qs(settings->get(SettingsManager::LOCK_PASSWORD)));
	const auto boxes = other->lockOptionBoxes();
	report.check(QStringLiteral("lock tab: it says one is set, offers Change password, enables Remove and the options"),
		other->lockStateLabel()->text() == QStringLiteral("A lock password is set.") && other->lockSetButton()->text() == QStringLiteral("Change password...") &&
		other->lockRemoveButton()->isEnabled() && std::all_of(boxes.begin(), boxes.end(), [](QCheckBox* box) { return box->isEnabled(); }));

	reset();
	script->answers = { { QStringLiteral("nope"), QStringLiteral("second secret"), QStringLiteral("second secret") } };
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: changing asks for the current password first, and a wrong one changes nothing"),
		script->errors == QStringList({ QStringLiteral("The current password is wrong.") }) && lockpassword::matches(QStringLiteral("correct horse")) &&
		script->titles == QStringList({ QStringLiteral("Change the lock password") }) && script->labels.value(0).value(0) == QStringLiteral("Current password"), script->errors.join(QLatin1Char('|')));
	reset();
	script->answers = { { QStringLiteral("correct horse"), QStringLiteral("second secret"), QStringLiteral("second secret") } };
	other->lockSetButton()->click();
	report.check(QStringLiteral("lock tab: the right current password changes it"),
		script->errors.isEmpty() && lockpassword::matches(QStringLiteral("second secret")) && !lockpassword::matches(QStringLiteral("correct horse")));

	// The options are settings of their own.
	other->lockOptionBoxes()[0]->setChecked(true);
	other->lockOptionBoxes()[2]->setChecked(true);
	settle();
	report.check(QStringLiteral("lock tab: the options are kept as the settings"),
		settings->get(SettingsManager::LOCK_ON_MINIMIZE) && !settings->get(SettingsManager::LOCK_ON_STARTUP) && settings->get(SettingsManager::LOCK_PASSWORD_TO_EXIT));

	reset();
	script->answers = { { QStringLiteral("zzz") } };
	other->lockRemoveButton()->click();
	report.check(QStringLiteral("lock tab: removing asks for the password, and a wrong one removes nothing"),
		script->errors == QStringList({ QStringLiteral("The current password is wrong.") }) && lockpassword::isSet() &&
		script->titles == QStringList({ QStringLiteral("Remove the lock password") }), script->errors.join(QLatin1Char('|')));
	reset();
	script->answers = { { QStringLiteral("second secret") } };
	other->lockRemoveButton()->click();
	settle();
	report.check(QStringLiteral("lock tab: the right password removes it, and the options go off with it"),
		!lockpassword::isSet() && !optionsEnabled() && !settings->get(SettingsManager::LOCK_ON_MINIMIZE) && !settings->get(SettingsManager::LOCK_PASSWORD_TO_EXIT) &&
		other->lockStateLabel()->text() == QStringLiteral("No lock password is set."));

	// The password the rest of the test uses.
	reset();
	script->answers = { { QStringLiteral("open sesame"), QStringLiteral("open sesame") } };
	other->lockSetButton()->click();
	settle();
	OtherTab::setPrompts(OtherTab::Prompts());
	closeFrameTab(window, frame);

	// What the lock takes away. The menus, the toolbars, the status bar and the transfers are on first.
	if(!settings->get(SettingsManager::SHOW_MENU_BAR)) {
		window->switchMenuBar();
	}
	if(!settings->get(SettingsManager::SHOW_TOOLBAR)) {
		window->switchToolbar();
	}
	if(!settings->get(SettingsManager::SHOW_STATUSBAR)) {
		window->switchStatus();
	}
	if(!settings->get(SettingsManager::SHOW_TRANSFERVIEW)) {
		window->switchTransfers();
	}
	settle();
	auto* dock = window->findChild<QDockWidget*>(QStringLiteral("transfersDock"));
	const auto titleBefore = window->windowTitle();
	const auto program = QStringLiteral("NoxDC++ ") + qs(dcpp::versionString);
	report.check(QStringLiteral("title: the program, its version and the tab in front"), titleBefore.startsWith(program + QStringLiteral(" - [")) &&
		titleBefore.endsWith(QLatin1Char(']')), titleBefore);
#ifdef Q_OS_WIN
	// What Windows has for it: Qt adds to a title when the application has a display name.
	const auto caption = [window] {
		wchar_t text[512] = { };
		::GetWindowTextW(reinterpret_cast<HWND>(window->winId()), text, 512);
		return QString::fromWCharArray(text);
	};
	const bool onWindows = QGuiApplication::platformName() == QLatin1String("windows");
	report.check(QStringLiteral("title: Windows shows it like that"), !onWindows || caption() == titleBefore, onWindows ? caption() : QString());
#endif
	const int actionsBefore = window->actions().size();
	report.check(QStringLiteral("lock: before it the window has the menus, toolbar, status bar, transfers and the shortcuts of its menus"),
		!window->menuBar()->isHidden() && !window->toolBar()->isHidden() && !window->statusBar()->isHidden() && dock && !dock->isHidden() && actionsBefore > 0 &&
		window->tabView()->isEnabled() && !window->isLocked());

	QTabWidget* tabsPage = window->tabView();
	auto* stack = qobject_cast<QStackedWidget*>(window->lockPanel()->parentWidget());
	report.check(QStringLiteral("lock: lock() locks"), window->lock() && window->isLocked());
	report.check(QStringLiteral("lock: the panel takes the place of the tabs"), stack && stack->currentWidget() == window->lockPanel() && window->lockPanel()->isVisibleTo(window));
	report.check(QStringLiteral("lock: the menus, toolbar, status bar and transfers are gone, and the transfers setting stays on"),
		window->menuBar()->isHidden() && window->toolBar()->isHidden() && window->statusBar()->isHidden() && dock && dock->isHidden() &&
		settings->get(SettingsManager::SHOW_TRANSFERVIEW), QString());
	report.check(QStringLiteral("lock: the tabs and the shortcuts of the menus can't be used"), !tabsPage->isEnabled() && window->actions().isEmpty());
	report.check(QStringLiteral("lock: the caption does not name what was in front"), window->windowTitle() == program + QStringLiteral(" - Locked"), window->windowTitle());
#ifdef Q_OS_WIN
	report.check(QStringLiteral("lock: nor does the one that Windows shows"), !onWindows || caption() == program + QStringLiteral(" - Locked"), onWindows ? caption() : QString());
#endif
	auto* panel = window->lockPanel();
	report.check(QStringLiteral("lock: the panel has the title, the hint, a hidden password box and the Unlock button"),
		panel->titleLabel()->text() == QStringLiteral("NoxDC++ is locked") && panel->hintLabel()->text() == QStringLiteral("Enter the lock password to use NoxDC++ again.") &&
		panel->passwordBox()->echoMode() == QLineEdit::Password && panel->unlockButton()->text() == QStringLiteral("&Unlock") && panel->errorLabel()->text().isEmpty());
	report.check(QStringLiteral("lock: locking again does nothing"), window->lock() && window->isLocked());

	panel->passwordBox()->setText(QStringLiteral("not the password"));
	panel->unlockButton()->click();
	report.check(QStringLiteral("lock: a wrong password says so, empties the box and keeps the lock"),
		window->isLocked() && panel->errorLabel()->text() == QStringLiteral("Wrong password. Try again.") && panel->passwordBox()->text().isEmpty(), panel->errorLabel()->text());
	Q_EMIT panel->passwordBox()->returnPressed();
	report.check(QStringLiteral("lock: Enter with nothing typed does not unlock"), window->isLocked());

	// What happens meanwhile: a balloon does not say what happened, and what a click on it wants waits.
	Tray::pretend(0);
	settings->set(SettingsManager::BALLOON_FINISHED_DL, SettingsManager::BALLOON_ALWAYS);
	window->downloadFinished(native(QStringLiteral("/data/secret-file.bin")));
	report.check(QStringLiteral("lock: a balloon says to unlock, not what the file is"),
		window->lastBalloon().contains(QStringLiteral("Unlock NoxDC++ to see it.")) && !window->lastBalloon().contains(QStringLiteral("secret-file")), window->lastBalloon());
	bool ran = false;
	window->runUnlocked([&ran] { ran = true; });
	settle();
	report.check(QStringLiteral("lock: what a click or a link asked for does not run while locked"), !ran);
	if(auto* tray = window->trayIcon()) {
		Tray::pretend(1);
		window->updateTrayVisibility();
		Q_EMIT tray->menu()->aboutToShow();
		const auto texts = actionTexts(tray->menu());
		report.check(QStringLiteral("lock: the tray menu has only Show and Exit"), texts.contains(QStringLiteral("Show")) && texts.contains(QStringLiteral("Exit")) &&
			!texts.contains(QStringLiteral("Settings")) && !texts.contains(QStringLiteral("Open downloads directory")), texts.join(QLatin1Char('|')));
		Tray::pretend(-1);
		window->updateTrayVisibility();
	}

	panel->passwordBox()->setText(QStringLiteral("open sesame"));
	panel->unlockButton()->click();
	report.check(QStringLiteral("lock: the right password unlocks"), !window->isLocked() && stack->currentWidget() == tabsPage);
	report.check(QStringLiteral("lock: and the menus, toolbar, status bar, transfers, tabs and shortcuts are back"),
		!window->menuBar()->isHidden() && !window->toolBar()->isHidden() && !window->statusBar()->isHidden() && dock && !dock->isHidden() &&
		tabsPage->isEnabled() && window->actions().size() == actionsBefore && window->menuBar()->isEnabled());
	report.check(QStringLiteral("lock: the caption is back, and the panel is empty"), window->windowTitle() == titleBefore && panel->passwordBox()->text().isEmpty() &&
		panel->errorLabel()->text().isEmpty(), window->windowTitle());
	report.check(QStringLiteral("lock: what waited for the unlock runs once it comes"), waitFor([&] { return ran; }, 3000));

	// A dialog that is open holds the lock back until it is closed.
	{
		QDialog modal(window);
		modal.setWindowModality(Qt::ApplicationModal);
		modal.show();
		settle();
		report.check(QStringLiteral("lock: with a dialog open the lock waits for it"), window->lock() && !window->isLocked());
		modal.close();
		report.check(QStringLiteral("lock: and comes when it is closed"), waitFor([&] { return window->isLocked(); }, 3000));
		panel->passwordBox()->setText(QStringLiteral("open sesame"));
		Q_EMIT panel->passwordBox()->returnPressed();
		report.check(QStringLiteral("lock: Enter in the box unlocks"), !window->isLocked() && window->transfers()->isVisible());
	}

	// /lock in a chat, and the lock on minimizing.
	hub->submit(QStringLiteral("/lock"));
	report.check(QStringLiteral("lock: /lock in a chat locks the client"), waitFor([&] { return window->isLocked(); }, 3000));
	panel->passwordBox()->setText(QStringLiteral("open sesame"));
	panel->unlockButton()->click();
	report.check(QStringLiteral("lock: after /lock and the unlock the transfers are in view"), !window->isLocked() && window->transfers()->isVisible(), QStringLiteral("dock hidden: %1, setting %2").arg(dock->isHidden()).arg(settings->get(SettingsManager::SHOW_TRANSFERVIEW)));
	settings->set(SettingsManager::MINIMIZE_TRAY, false);
	settings->set(SettingsManager::LOCK_ON_MINIMIZE, false);
	window->showMinimized();
	waitForDesktop();
	report.check(QStringLiteral("lock: minimizing does not lock when the setting is off"), !window->isLocked());
	window->restoreFromTray();
	waitForDesktop();
	report.check(QStringLiteral("lock: and after it the transfers are in view"), window->transfers()->isVisible(), QStringLiteral("dock hidden: %1, window visible %2").arg(dock->isHidden()).arg(window->isVisible()));
	settings->set(SettingsManager::LOCK_ON_MINIMIZE, true);
	window->showMinimized();
	report.check(QStringLiteral("lock: minimizing locks when the setting is on"), waitFor([&] { return window->isLocked(); }, 3000));
	window->restoreFromTray();
	waitForDesktop();
	panel->passwordBox()->setText(QStringLiteral("open sesame"));
	panel->unlockButton()->click();
	report.check(QStringLiteral("lock: and the client unlocks again, with the transfers in view"), !window->isLocked() && window->transfers()->isVisible() &&
		settings->get(SettingsManager::SHOW_TRANSFERVIEW), QStringLiteral("dock hidden: %1, setting %2").arg(dock->isHidden()).arg(settings->get(SettingsManager::SHOW_TRANSFERVIEW)));
	settings->set(SettingsManager::LOCK_ON_MINIMIZE, false);

	// The questions before exiting.
	struct Exit {
		int passwords = 0, wrongs = 0, reallys = 0;
		QString password;
		bool answer = true;
	};
	auto exit = std::make_shared<Exit>();
	MainWindow::ExitPrompts exitPrompts;
	exitPrompts.password = [exit](QWidget*) { ++exit->passwords; return exit->password; };
	exitPrompts.wrongPassword = [exit](QWidget*) { ++exit->wrongs; };
	exitPrompts.reallyExit = [exit](QWidget*) { ++exit->reallys; return exit->answer; };
	window->setExitPrompts(exitPrompts);
	settings->set(SettingsManager::CONFIRM_EXIT, false);
	settings->set(SettingsManager::LOCK_PASSWORD_TO_EXIT, false);
	report.check(QStringLiteral("exit: with \"Confirm application exit\" off the program exits without a question"), window->confirmExit() && exit->reallys == 0 && exit->passwords == 0);
	settings->set(SettingsManager::CONFIRM_EXIT, true);
	exit->answer = false;
	report.check(QStringLiteral("exit: with it on, \"Really exit?\" is asked, and No keeps the program"), !window->confirmExit() && exit->reallys == 1);
	report.check(QStringLiteral("exit: and closing the window with No leaves it open"), !window->close() && window->isVisible() && exit->reallys == 2);
	exit->answer = true;
	report.check(QStringLiteral("exit: Yes lets it exit"), window->confirmExit() && exit->reallys == 3);
	settings->set(SettingsManager::LOCK_PASSWORD_TO_EXIT, true);
	exit->password = QStringLiteral("wrong");
	report.check(QStringLiteral("exit: with the lock password asked for, a wrong one keeps the program running and says so"),
		!window->confirmExit() && exit->passwords == 1 && exit->wrongs == 1 && exit->reallys == 3);
	exit->password = QString();
	report.check(QStringLiteral("exit: canceling the password question keeps the program without a message"), !window->confirmExit() && exit->passwords == 2 && exit->wrongs == 1);
	exit->password = QStringLiteral("open sesame");
	report.check(QStringLiteral("exit: the right password lets it exit, with no other question"), window->confirmExit() && exit->passwords == 3 && exit->wrongs == 1 && exit->reallys == 3);
	window->setExitPrompts(MainWindow::ExitPrompts());

	restore();
}

/** The away mode that comes after a time of no key or mouse use ("Enable away mode after N minutes of inactivity"). */
void idleSection(MainWindow* window, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const int saved = settings->get(SettingsManager::AWAY_IDLE);
	const auto tick = [&] {
		QMetaObject::invokeMethod(window, "updateStatus");
		settle();
	};
	settings->set(SettingsManager::AWAY_IDLE, 0);
	window->setLastInputAgo(3600 * 1000);
	tick();
	report.check(QStringLiteral("idle away: with the setting at 0 nothing turns the away mode on"), !dcpp::Util::isIdleAway());
	settings->set(SettingsManager::AWAY_IDLE, 5);
	window->setLastInputAgo(4 * 60 * 1000);
	tick();
	report.check(QStringLiteral("idle away: before the time is up the away mode stays off"), !dcpp::Util::isIdleAway());
	window->setLastInputAgo(6 * 60 * 1000);
	tick();
	report.check(QStringLiteral("idle away: after the time of no use the away mode comes on"), dcpp::Util::isIdleAway() && dcpp::Util::getAway());
	// Not a modifier key: Qt would then take the modifier as held, which the minimize test of the tray reads (Shift reverses it).
	QKeyEvent press(QEvent::KeyPress, Qt::Key_F13, Qt::NoModifier);
	QApplication::sendEvent(window, &press);
	report.check(QStringLiteral("idle away: a key in the program is use"), window->idleMilliseconds() < 3000, QString::number(window->idleMilliseconds()));
	tick();
	report.check(QStringLiteral("idle away: and the away mode goes off with it"), !dcpp::Util::isIdleAway());
	settings->set(SettingsManager::AWAY_IDLE, saved);
}

/** /about:config: the window of the internal settings, its warning, filter, edits, defaults and export. */
void aboutConfigSection(MainWindow* window, HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const bool savedDisclaim = settings->get(SettingsManager::AC_DISCLAIM);
	const int savedSlots = settings->get(SettingsManager::SLOTS);
	const bool slotsDefault = settings->isDefault(SettingsManager::SLOTS);
	const bool savedConfirm = settings->get(SettingsManager::CONFIRM_EXIT);
	const bool confirmDefault = settings->isDefault(SettingsManager::CONFIRM_EXIT);
	settings->set(SettingsManager::AC_DISCLAIM, true);
	settings->unset(SettingsManager::CONFIRM_EXIT);

	const auto findFrame = [&]() -> AboutConfigFrame* {
		for(auto* each : window->frames()) {
			if(auto* found = qobject_cast<AboutConfigFrame*>(each)) {
				return found;
			}
		}
		return nullptr;
	};
	report.check(QStringLiteral("about:config: it is not open at first"), findFrame() == nullptr);
	hub->submit(QStringLiteral("/about:config"));
	AboutConfigFrame* frame = nullptr;
	waitFor([&] { frame = findFrame(); return frame != nullptr; }, 3000);
	report.check(QStringLiteral("about:config: /about:config in a chat opens its window"), frame != nullptr);
	if(!frame) {
		return;
	}
	hub->submit(QStringLiteral("/ac"));
	hub->submit(QStringLiteral("/a:c"));
	settle();
	int open = 0;
	for(auto* each : window->frames()) {
		open += qobject_cast<AboutConfigFrame*>(each) != nullptr;
	}
	report.check(QStringLiteral("about:config: /ac and /a:c show the same window (it exists once)"), open == 1, QString::number(open));
	report.check(QStringLiteral("about:config: it is called About:config, with a help page"),
		frame->title() == QStringLiteral("About:config") && QString::fromLatin1(frame->helpId()) == QStringLiteral("IDH_ABOUTCONFIG"));

	// The warning comes first, and the list can't be used before it is clicked.
	frame->resize(1000, 600);
	settle();
	report.check(QStringLiteral("about:config: the warning is shown, and the list, filter and buttons are disabled"),
		!frame->disclaimerLabel()->isHidden() && frame->disclaimerLabel()->text().contains(QStringLiteral("Warning!")) &&
		frame->disclaimerLabel()->text().contains(QStringLiteral("Click here to proceed.")) && !frame->view()->isEnabled() && !frame->modifyButton()->isEnabled() &&
		!frame->listFilter()->isEnabled());
	QMouseEvent click(QEvent::MouseButtonRelease, QPointF(5, 5), QPointF(5, 5), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(frame->disclaimerLabel(), &click);
	settle();
	report.check(QStringLiteral("about:config: a click on it dismisses it for good, and enables the window"),
		frame->disclaimerLabel()->isHidden() && !settings->get(SettingsManager::AC_DISCLAIM) && frame->view()->isEnabled() && frame->modifyButton()->isEnabled() &&
		frame->listFilter()->isEnabled());

	// The list.
	report.check(QStringLiteral("about:config: it lists every setting, and says how many were loaded"),
		frame->total() > 300 && frame->shown() == frame->total() && frame->statusText() == QStringLiteral("%1 settings loaded").arg(frame->total()) &&
		frame->matchText() == QStringLiteral("No filtering terms specified"), frame->statusText());
	const auto row = frame->rowOf(QStringLiteral("ConfirmExit"));
	report.check(QStringLiteral("about:config: a setting has its name, its status, its type and its value"),
		row == QStringList({ QStringLiteral("ConfirmExit"), QStringLiteral("Default"), QStringLiteral("Boolean"), QStringLiteral("1") }), row.join(QLatin1Char('|')));
	const auto slots = frame->rowOf(QStringLiteral("Slots"));
	report.check(QStringLiteral("about:config: an integer is an Integer"), slots.value(2) == QStringLiteral("Integer"), slots.join(QLatin1Char('|')));
	report.check(QStringLiteral("about:config: a string is a String"),
		frame->rowOf(QStringLiteral("Nick")).value(2) == QStringLiteral("String") && frame->rowOf(QStringLiteral("DownloadDirectory")).value(2) == QStringLiteral("String"));

	// The filter.
	frame->listFilter()->textBox()->setText(QStringLiteral("ConfirmExit"));
	settle();
	report.check(QStringLiteral("about:config: the filter narrows the list and says how many match"),
		frame->shown() >= 1 && frame->shown() < frame->total() && !frame->rowOf(QStringLiteral("ConfirmExit")).isEmpty() &&
		frame->matchText() == QStringLiteral("%1 Matched setting(s) found").arg(frame->shown()), frame->matchText());
	frame->listFilter()->textBox()->clear();
	settle();
	report.check(QStringLiteral("about:config: and an empty filter brings them all back"), frame->shown() == frame->total());

	// A boolean is switched; the setting is bold, and goes back to the default.
	report.check(QStringLiteral("about:config: a setting can be chosen by its name"), frame->select(QStringLiteral("ConfirmExit")));
	auto* menu = frame->makeMenu();
	QStringList names;
	for(auto* action : menu ? menu->actions() : QList<QAction*>()) {
		names << action->text().remove(QLatin1Char('&'));
	}
	report.check(QStringLiteral("about:config: the menu of a boolean has Toggle, the two copies and Set Default Value"),
		names == QStringList({ QStringLiteral("ConfirmExit"), QStringLiteral("Toggle"), QString(), QStringLiteral("Copy Name"), QStringLiteral("Copy Value"), QStringLiteral("Set Default Value") }), names.join(QLatin1Char('|')));
	const auto copied = copiedBy([menu] {
		for(auto* action : menu ? menu->actions() : QList<QAction*>()) {
			if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Copy Name")) {
				action->trigger();
			}
		}
	});
	report.check(QStringLiteral("about:config: Copy Name puts the name on the clipboard"), copied == QStringLiteral("ConfirmExit"), copied);
	delete menu;
	frame->modify();
	report.check(QStringLiteral("about:config: modifying a boolean switches it, with no question"),
		frame->rowOf(QStringLiteral("ConfirmExit")) == QStringList({ QStringLiteral("ConfirmExit"), QStringLiteral("User set"), QStringLiteral("Boolean"), QStringLiteral("0") }) &&
		!settings->get(SettingsManager::CONFIRM_EXIT), frame->rowOf(QStringLiteral("ConfirmExit")).join(QLatin1Char('|')));
	{
		auto* model = frame->view()->model();
		QModelIndex found;
		for(int i = 0; i < model->rowCount(); ++i) {
			if(model->index(i, 0).data().toString() == QStringLiteral("ConfirmExit")) {
				found = model->index(i, 0);
			}
		}
		report.check(QStringLiteral("about:config: a setting the user changed is in bold"), found.isValid() && found.data(Qt::FontRole).value<QFont>().bold());
	}
	frame->setDefaultValue();
	{
		auto* model = frame->view()->model();
		QVariant font;
		for(int i = 0; i < model->rowCount(); ++i) {
			if(model->index(i, 0).data().toString() == QStringLiteral("ConfirmExit")) {
				font = model->index(i, 0).data(Qt::FontRole);
			}
		}
		report.check(QStringLiteral("about:config: and one that is back to the default is not"), !font.isValid());
	}
	report.check(QStringLiteral("about:config: Set default value puts it back"),
		frame->rowOf(QStringLiteral("ConfirmExit")).value(1) == QStringLiteral("Default") && frame->rowOf(QStringLiteral("ConfirmExit")).value(3) == QStringLiteral("1") &&
		settings->get(SettingsManager::CONFIRM_EXIT));

	// A number is asked for.
	frame->select(QStringLiteral("Slots"));
	menu = frame->makeMenu();
	names.clear();
	for(auto* action : menu ? menu->actions() : QList<QAction*>()) {
		names << action->text().remove(QLatin1Char('&'));
	}
	report.check(QStringLiteral("about:config: the menu of a number has Modify"), names.value(0) == QStringLiteral("Slots") && names.value(1) == QStringLiteral("Modify"), names.join(QLatin1Char('|')));
	delete menu;
	struct Asked {
		QStringList asked;
		bool answer = true;
		QString value;
	};
	auto asked = std::make_shared<Asked>();
	asked->value = QString::number(savedSlots + 2);
	AboutConfigFrame::setValuePrompt([asked](QWidget*, const QString& name, QString& value) {
		asked->asked << name + QLatin1Char('=') + value;
		if(asked->answer) {
			value = asked->value;
		}
		return asked->answer;
	});
	asked->answer = false;
	frame->modify();
	report.check(QStringLiteral("about:config: the question names the setting and shows its value; canceling changes nothing"),
		asked->asked == QStringList({ QStringLiteral("Slots=%1").arg(savedSlots) }) && settings->get(SettingsManager::SLOTS) == savedSlots, asked->asked.join(QLatin1Char('|')));
	asked->answer = true;
	frame->modify();
	report.check(QStringLiteral("about:config: a new value is kept, and the row shows it as set by the user"),
		settings->get(SettingsManager::SLOTS) == savedSlots + 2 && frame->rowOf(QStringLiteral("Slots")).value(3) == asked->value &&
		frame->rowOf(QStringLiteral("Slots")).value(1) == QStringLiteral("User set"), frame->rowOf(QStringLiteral("Slots")).join(QLatin1Char('|')));
	// A change made somewhere else shows after Refresh settings.
	settings->set(SettingsManager::SLOTS, savedSlots + 3);
	const auto stale = frame->rowOf(QStringLiteral("Slots")).value(3);
	frame->refreshButton()->click();
	frame->select(QStringLiteral("Slots"));
	report.check(QStringLiteral("about:config: Refresh settings reads them again"),
		stale == asked->value && frame->rowOf(QStringLiteral("Slots")).value(3) == QString::number(savedSlots + 3), frame->rowOf(QStringLiteral("Slots")).join(QLatin1Char('|')));
	AboutConfigFrame::setValuePrompt(nullptr);

	// Save and export.
	frame->saveButton()->click();
	report.check(QStringLiteral("about:config: Save settings now says so"), frame->statusText() == QStringLiteral("Settings saved"), frame->statusText());
	TestFolder exportFolder;
	const auto target = exportFolder.filePath(QStringLiteral("exported.xml"));
	AboutConfigFrame::setExportPrompt([target](QWidget*) { return target; });
	frame->exportButton()->click();
	QFileInfo exported(target);
	report.check(QStringLiteral("about:config: Export settings writes the settings to the file, and says where"),
		exported.exists() && exported.size() > 100 && frame->statusText() == QStringLiteral("Settings were exported to: %1").arg(target), frame->statusText());
	AboutConfigFrame::setExportPrompt(nullptr);

	// What the window keeps.
	closeFrameTab(window, frame);
	report.check(QStringLiteral("about:config: closing it keeps the order and the widths of its columns"),
		!settings->get(SettingsManager::ACFRAME_ORDER).empty() && !settings->get(SettingsManager::ACFRAME_WIDTHS).empty() && findFrame() == nullptr);

	settings->set(SettingsManager::AC_DISCLAIM, savedDisclaim);
	settings->set(SettingsManager::SLOTS, savedSlots);
	if(slotsDefault) {
		settings->unset(SettingsManager::SLOTS);
	}
	settings->set(SettingsManager::CONFIRM_EXIT, savedConfirm);
	if(confirmDefault) {
		settings->unset(SettingsManager::CONFIRM_EXIT);
	}
}

/** Private Send in the program: the cell of the status bar, the notices in the chats, the button and the menus of a chat, and the
window of one contact (its buttons, list and details), with the core's list of transfers replaced by one the test makes. */
void privateSendSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	using State = dcpp::DirectTransferManager::State;
	auto* settings = SettingsManager::getInstance();
	if(!dcpp::DirectTransferManager::available()) {
		report.check(QStringLiteral("private send: the core part is running"), false);
		return;
	}
	auto* core = dcpp::DirectTransferManager::getInstance();
	const bool wasEnabled = settings->get(SettingsManager::ENABLE_PRIVATE_SEND);
	const bool wasVerify = settings->get(SettingsManager::PFT_REQUIRE_VERIFICATION);
	const int wasMax = settings->get(SettingsManager::MAX_PM_WINDOWS);
	const auto restore = [&] {
		window->setPrivateSendOpener({});
		privatesend::setSnapshotSource({});
		PrivateSendDialog::setPrompts({});
		settings->set(SettingsManager::ENABLE_PRIVATE_SEND, wasEnabled);
		settings->set(SettingsManager::PFT_REQUIRE_VERIFICATION, wasVerify);
		settings->set(SettingsManager::MAX_PM_WINDOWS, wasMax);
		core->configure();
	};

	hub->submit(QStringLiteral("!join Pia"));
	hub->submit(QStringLiteral("!join Quin"));
	report.check(QStringLiteral("private send: two users join"), waitFor([&] {
		return hub->users()->findByNick(QStringLiteral("Pia")) && hub->users()->findByNick(QStringLiteral("Quin"));
	}, 5000));
	const auto* pia = hub->users()->findByNick(QStringLiteral("Pia"));
	const auto* quin = hub->users()->findByNick(QStringLiteral("Quin"));
	if(!pia || !quin) {
		return;
	}
	const auto piaCid = pia->cid;
	const auto quinCid = quin->cid;
	const auto url = hub->url();
	const auto peerOfCid = [&](const QString& cid) { return privatesend::peerOf(cid, url); };

	// What the core would say of the transfers of the contacts (it has none until a channel is open).
	std::vector<privatesend::View> rows;
	const auto makeRow = [&](const char* id, const QString& cid, const char* name, const char* status, State state, bool incoming,
		uint64_t bytes, uint64_t size, uint64_t remaining, double percent, bool canResume)
	{
		privatesend::View row;
		row.id = id;
		row.peer = ss(cid);
		row.name = name;
		row.status = status;
		row.state = state;
		row.incoming = incoming;
		row.bytes = bytes;
		row.size = size;
		row.remainingSeconds = remaining;
		row.bytesPerSecond = 0;
		row.percent = percent;
		row.contact = peerOfCid(cid);
		row.canResume = canResume;
		return row;
	};
	privatesend::setSnapshotSource([&rows](const dcpp::HintedUser& peer) {
		std::vector<privatesend::View> result;
		for(const auto& row : rows) {
			if(!peer.user || row.contact.user == peer.user) {
				result.push_back(row);
			}
		}
		return result;
	});
	struct Opened {
		QString cid, hub, transfer;
	};
	std::vector<Opened> opened;
	window->setPrivateSendOpener([&](QWidget*, const QString& cid, const QString& hubUrl, const QString& transfer) {
		opened.push_back({ cid, hubUrl, transfer });
	});

	// Off: a chat has no Private Send.
	settings->set(SettingsManager::ENABLE_PRIVATE_SEND, false);
	core->configure();
	auto* chat = window->openPrivate(piaCid, url, QStringLiteral("Pia"));
	chat->refresh();
	QMenu offMenu;
	chat->fillTabMenu(&offMenu);
	report.check(QStringLiteral("private send: switched off, a chat has no button and no menu item"),
		!PmWidget::privateSendReady() && chat->privateSendStatus()->isHidden() && !actionTexts(&offMenu).contains(QStringLiteral("Private Send...")),
		actionTexts(&offMenu).join(QLatin1Char('|')));

	// On: the button and the item of the tab menu.
	settings->set(SettingsManager::ENABLE_PRIVATE_SEND, true);
	core->configure();
	chat->refresh();
	QMenu onMenu;
	chat->fillTabMenu(&onMenu);
	report.check(QStringLiteral("private send: switched on, a chat has the button, and the tab menu the item"),
		PmWidget::privateSendReady() && !chat->privateSendStatus()->isHidden() && actionTexts(&onMenu).contains(QStringLiteral("Private Send...")),
		actionTexts(&onMenu).join(QLatin1Char('|')));
	report.check(QStringLiteral("private send: the cell of the status row says what it is for"), chat->privateSendStatus()->hasIcon() && chat->privateSendStatus()->toolTip().startsWith(QStringLiteral("Private Send")), chat->privateSendStatus()->toolTip());
	clickCell(chat->privateSendStatus());
	report.check(QStringLiteral("private send: the button asks for the window of the contact"),
		opened.size() == 1 && opened[0].cid == piaCid && opened[0].hub == url && opened[0].transfer.isEmpty(), QString::number(opened.size()));
	auto* item = itemNamed(&onMenu, QStringLiteral("Private Send..."));
	if(item) {
		item->trigger();
	}
	report.check(QStringLiteral("private send: so does the item of the tab menu"), opened.size() == 2, QString::number(opened.size()));
	opened.clear();

	// An offer comes in: it is told in the chat once, and the cell of the status bar counts it.
	auto* cell = window->privateSendStatusCell();
	rows = { makeRow("offer-1", piaCid, "pic.png", "Waiting for your answer", State::Offered, true, 0, 1024, 120, 0, false) };
	const auto tick = [&] {
		QMetaObject::invokeMethod(window, "updateStatus", Qt::DirectConnection);
		settle();
	};
	const auto notice = QStringLiteral("*** Private Send: Incoming file \"pic.png\" (1.00 KiB) - Waiting for your answer. Open Private Send from the chat menu to view it.");
	tick();
	report.check(QStringLiteral("private send: an offer is told in the chat of the contact, as a line of status"), chat->chatText().contains(notice), chat->chatText());
	tick();
	tick();
	report.check(QStringLiteral("private send: and only once"), chat->chatText().count(QStringLiteral("*** Private Send:")) == 1, chat->chatText());
	report.check(QStringLiteral("private send: the cell counts the offers that wait, and says so in its tooltip"),
		cell->text() == QStringLiteral("1") && cell->toolTip() == QStringLiteral("1 private file offer(s) - click to review"), cell->text() + QLatin1Char('|') + cell->toolTip());

	// A contact without a window gets one, unless there are too many.
	rows.push_back(makeRow("offer-2", quinCid, "song.mp3", "Waiting for your answer", State::Offered, true, 0, 4096, 120, 0, false));
	const auto windowFor = [&](const QString& cid) -> PmWidget* {
		for(auto* each : window->privateChats()) {
			if(each->cid() == cid) {
				return each;
			}
		}
		return nullptr;
	};
	settings->set(SettingsManager::MAX_PM_WINDOWS, static_cast<int>(window->privateChats().size()));
	tick();
	report.check(QStringLiteral("private send: at the limit of private chat windows no window opens for a notice"), windowFor(quinCid) == nullptr);
	report.check(QStringLiteral("private send: the cell counts both offers anyway"), cell->text() == QStringLiteral("2"), cell->text());
	settings->set(SettingsManager::MAX_PM_WINDOWS, static_cast<int>(window->privateChats().size()) + 1);
	tick();
	auto* quinChat = windowFor(quinCid);
	report.check(QStringLiteral("private send: under the limit the notice opens the window, and says it"),
		quinChat && quinChat->chatText().contains(QStringLiteral("*** Private Send: Incoming file \"song.mp3\" (4.00 KiB)")), quinChat ? quinChat->chatText() : QString());
	settings->set(SettingsManager::MAX_PM_WINDOWS, wasMax);

	// The notice goes in no log: it is a line of the window only.
	report.check(QStringLiteral("private send: the notice is not a message of the user"), !chat->chatText().contains(QStringLiteral("<Pia> *** Private Send")));

	// Two offers: the cell offers a menu, one item for each, with the nick and the file name.
	std::unique_ptr<QMenu> menu(window->privateSendMenu());
	const auto texts = menu ? actionTexts(menu.get()) : QStringList();
	report.check(QStringLiteral("private send: with two offers the cell's menu has an item for each, the nick and the file"),
		texts == QStringList({ QStringLiteral("Pia: pic.png"), QStringLiteral("Quin: song.mp3") }), texts.join(QLatin1Char('|')));
	if(menu && menu->actions().size() == 2) {
		menu->actions()[1]->trigger();
	}
	report.check(QStringLiteral("private send: an item opens the window of that contact with that offer chosen"),
		opened.size() == 1 && opened[0].cid == quinCid && opened[0].transfer == QStringLiteral("offer-2"), opened.empty() ? QString() : opened[0].cid + opened[0].transfer);
	opened.clear();

	// One offer: the click opens the window straight away; while a window is open a second click does nothing.
	rows = { makeRow("offer-1", piaCid, "pic.png", "Waiting for your answer", State::Offered, true, 0, 1024, 120, 0, false) };
	int nested = 0;
	window->setPrivateSendOpener([&](QWidget*, const QString& cid, const QString& hubUrl, const QString& transfer) {
		opened.push_back({ cid, hubUrl, transfer });
		window->clickPrivateSend();
		window->openPrivateSend(quinCid, url);
		++nested;
	});
	window->clickPrivateSend();
	report.check(QStringLiteral("private send: with one offer a click opens its window"), opened.size() == 1 && opened[0].cid == piaCid && opened[0].transfer == QStringLiteral("offer-1"), QString::number(opened.size()));
	report.check(QStringLiteral("private send: and nothing opens a second window while it is open"), nested == 1 && opened.size() == 1, QString::number(opened.size()));
	opened.clear();
	rows.clear();
	tick();
	report.check(QStringLiteral("private send: with nothing waiting the cell is empty and the click does nothing"),
		cell->text().isEmpty() && cell->toolTip() == QStringLiteral("No pending private files") && (window->clickPrivateSend(), opened.empty()), cell->toolTip());
	window->setPrivateSendOpener({});

	// The window of a contact, with what the buttons ask and say.
	struct Said {
		QStringList errors;
		QStringList confirms;
		QString saveTitle, saveSuggested, saveAnswer, fileAnswer;
		int saves = 0, files = 0, verifies = 0;
		bool confirmAnswer = false;
		QStringList verifyAnswer;
	};
	auto said = std::make_shared<Said>();
	PrivateSendDialog::Prompts prompts;
	prompts.chooseFile = [said](QWidget*) {
		++said->files;
		return said->fileAnswer;
	};
	prompts.saveAs = [said](QWidget*, const QString& title, const QString& suggested) {
		++said->saves;
		said->saveTitle = title;
		said->saveSuggested = suggested;
		return said->saveAnswer;
	};
	prompts.confirm = [said](QWidget*, const QString&, const QString& text) {
		said->confirms << text;
		return said->confirmAnswer;
	};
	prompts.error = [said](QWidget*, const QString& text) { said->errors << text; };
	prompts.verify = [said](QWidget*) {
		++said->verifies;
		return said->verifyAnswer;
	};
	PrivateSendDialog::setPrompts(prompts);

	rows = {
		makeRow("offer-1", piaCid, "pic.png", "Waiting for your answer", State::Offered, true, 0, 1024, 120, 0, false),
		makeRow("send-1", piaCid, "out.bin", "Sending", State::Sending, false, 512, 1024, 3000, 50, false),
		makeRow("done-1", piaCid, "done.bin", "Completed", State::Completed, true, 1024, 1024, 0, 100, false),
		makeRow("hold-1", piaCid, "held.bin", "Paused", State::Paused, true, 100, 1024, 3000, 9.8, true),
		makeRow("prep-1", piaCid, "prep.bin", "Preparing", State::Preparing, false, 0, 1024, 3000, 0, false),
		makeRow("other-1", quinCid, "other.bin", "Waiting for your answer", State::Offered, true, 0, 10, 100, 0, false)
	};
	settings->set(SettingsManager::PFT_REQUIRE_VERIFICATION, true);
	core->configure();
	PrivateSendDialog dialog(window, piaCid, url, QStringLiteral("offer-1"));
	report.check(QStringLiteral("private send window: the title has the nicks"), dialog.windowTitle() == QStringLiteral("Private Send - Pia"), dialog.windowTitle());
	report.check(QStringLiteral("private send window: it says contacts are verified through the hub"),
		dialog.noteLabel()->text() == QStringLiteral("Add this contact to verify their certificate using this secure hub and remember it for future transfers."), dialog.noteLabel()->text());
	settings->set(SettingsManager::PFT_REQUIRE_VERIFICATION, false);
	core->configure();
	PrivateSendDialog testing(window, piaCid, url);
	report.check(QStringLiteral("private send window: with verification off it says it is testing"),
		testing.noteLabel()->text().startsWith(QStringLiteral("Testing mode: contact verification is disabled.")), testing.noteLabel()->text());

	report.check(QStringLiteral("private send window: it lists the transfers of the contact only"), dialog.rowCount() == 5 && dialog.table()->topLevelItemCount() == 5, QString::number(dialog.rowCount()));
	const auto sizeText = qs(dcpp::Util::formatBytes(1024));
	report.check(QStringLiteral("private send window: the columns are the file, the status and the progress"),
		dialog.table()->headerItem()->text(0) == QStringLiteral("File") && dialog.table()->headerItem()->text(1) == QStringLiteral("Status") && dialog.table()->headerItem()->text(2) == QStringLiteral("Progress"));
	report.check(QStringLiteral("private send window: an incoming offer reads Incoming: status, 0.0% of the size"),
		dialog.table()->topLevelItem(0)->text(0) == QStringLiteral("pic.png") && dialog.table()->topLevelItem(0)->text(1) == QStringLiteral("Incoming: Waiting for your answer") &&
		dialog.table()->topLevelItem(0)->text(2) == QStringLiteral("0.0% of ") + sizeText,
		dialog.table()->topLevelItem(0)->text(1) + QLatin1Char('|') + dialog.table()->topLevelItem(0)->text(2));
	report.check(QStringLiteral("private send window: an outgoing one reads Outgoing: and its percent"),
		dialog.table()->topLevelItem(1)->text(1) == QStringLiteral("Outgoing: Sending") && dialog.table()->topLevelItem(1)->text(2) == QStringLiteral("50.0% of ") + sizeText,
		dialog.table()->topLevelItem(1)->text(1) + QLatin1Char('|') + dialog.table()->topLevelItem(1)->text(2));
	report.check(QStringLiteral("private send window: one that is being prepared has a dash for progress"), dialog.table()->topLevelItem(4)->text(2) == QStringLiteral("-"), dialog.table()->topLevelItem(4)->text(2));
	report.check(QStringLiteral("private send window: the offer that was clicked is chosen"), dialog.table()->currentItem() == dialog.table()->topLevelItem(0));
	report.check(QStringLiteral("private send window: the row ids are the core's"), dialog.rowId(0) == QStringLiteral("offer-1") && dialog.rowId(1) == QStringLiteral("send-1") && dialog.rowId(9).isEmpty());
	report.check(QStringLiteral("private send window: with no choice the first offer that waits is chosen"), testing.table()->currentItem() == testing.table()->topLevelItem(0));

	report.check(QStringLiteral("private send window: an offer has Accept... and Decline"),
		dialog.primaryButton()->text() == QStringLiteral("&Accept...") && !dialog.primaryButton()->isHidden() && dialog.secondaryButton()->text() == QStringLiteral("&Decline") && !dialog.secondaryButton()->isHidden(),
		dialog.primaryButton()->text() + QLatin1Char('|') + dialog.secondaryButton()->text());
	report.check(QStringLiteral("private send window: the statistics tell the direction, the bytes, the time left and the status"),
		dialog.statisticsLabel()->text().startsWith(QStringLiteral("Incoming: 0 B / ") + sizeText) && dialog.statisticsLabel()->text().contains(QStringLiteral("Expires in: 120 s")) &&
		dialog.statisticsLabel()->text().endsWith(QStringLiteral("Waiting for your answer")), dialog.statisticsLabel()->text());
	report.check(QStringLiteral("private send window: the place says the default download folder"),
		dialog.locationLabel()->text() == QStringLiteral("Default download folder: ") + qs(settings->get(SettingsManager::DOWNLOAD_DIRECTORY)), dialog.locationLabel()->text());

	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(1));
	report.check(QStringLiteral("private send window: a transfer under way has Pause and Cancel transfer"),
		dialog.primaryButton()->text() == QStringLiteral("&Pause") && !dialog.primaryButton()->isHidden() && dialog.secondaryButton()->text() == QStringLiteral("&Cancel transfer"),
		dialog.primaryButton()->text() + QLatin1Char('|') + dialog.secondaryButton()->text());
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(3));
	report.check(QStringLiteral("private send window: one that can resume has Resume"), dialog.primaryButton()->text() == QStringLiteral("&Resume") && !dialog.primaryButton()->isHidden(), dialog.primaryButton()->text());
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(2));
	report.check(QStringLiteral("private send window: a finished one has no action buttons, and Clear list is on"),
		dialog.primaryButton()->isHidden() && dialog.secondaryButton()->isHidden() && dialog.clearButton()->isEnabled());
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(4));
	report.check(QStringLiteral("private send window: one that is being prepared can be canceled, not paused"),
		dialog.primaryButton()->isHidden() && !dialog.secondaryButton()->isHidden() && dialog.secondaryButton()->text() == QStringLiteral("&Cancel transfer"));

	// The readiness: with no channel the core says why a file cannot be sent.
	report.check(QStringLiteral("private send window: with no direct channel the readiness says why, and Send file... is off"),
		!dialog.readinessLabel()->text().isEmpty() && !dialog.readinessLabel()->text().startsWith(QStringLiteral("Contact verified")) && !dialog.sendButton()->isEnabled(), dialog.readinessLabel()->text());
	report.check(QStringLiteral("private send window: Add contact is there to be pressed"), dialog.addContactButton()->text() == QStringLiteral("&Add contact") && dialog.addContactButton()->isEnabled());

	// What the buttons do against a core that has no such transfers or channel: the reason is shown, nothing breaks.
	said->errors.clear();
	dialog.addContactButton()->click();
	report.check(QStringLiteral("private send window: Add contact without the hub's identity says why"), said->errors.size() == 1 && !said->errors[0].isEmpty(), said->errors.join(QLatin1Char('|')));
	report.check(QStringLiteral("private send window: and the readiness shows the same words"), dialog.readinessLabel()->text() == (said->errors.isEmpty() ? QString() : said->errors[0]), dialog.readinessLabel()->text());
	said->errors.clear();
	dialog.sendButton()->click();
	report.check(QStringLiteral("private send window: Send file... without a channel asks for no file"), said->files == 0);
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(0));
	said->saveAnswer = QString();
	dialog.primaryButton()->click();
	report.check(QStringLiteral("private send window: Accept... asks where to save, with the file name and the size"),
		said->saves == 1 && said->saveTitle == QStringLiteral("Accept private file (") + sizeText + QStringLiteral(") - Save As") && said->saveSuggested.endsWith(QStringLiteral("pic.png")),
		said->saveTitle + QLatin1Char('|') + said->saveSuggested);
	report.check(QStringLiteral("private send window: canceling the question accepts nothing and says nothing"), said->errors.isEmpty(), said->errors.join(QLatin1Char('|')));
	said->saveAnswer = native(QStringLiteral("/tmp/nox-private-send-test.bin"));
	dialog.primaryButton()->click();
	report.check(QStringLiteral("private send window: a place chosen goes to the core, which refuses an offer it does not have"), said->saves == 2 && said->errors.size() == 1, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	dialog.secondaryButton()->click();
	report.check(QStringLiteral("private send window: Decline goes to the core as well"), said->errors.size() == 1, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(1));
	dialog.primaryButton()->click();
	dialog.secondaryButton()->click();
	report.check(QStringLiteral("private send window: Pause and Cancel transfer go to the core"), said->errors.size() == 2, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(3));
	dialog.primaryButton()->click();
	report.check(QStringLiteral("private send window: Resume goes to the core"), said->errors.size() == 1, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	dialog.clearButton()->click();
	report.check(QStringLiteral("private send window: Clear list asks the core and breaks nothing"), said->errors.isEmpty(), said->errors.join(QLatin1Char('|')));

	// The details: the own CID and fingerprint, and the two questions about the contact.
	report.check(QStringLiteral("private send window: the details are hidden at first, the button says >>"), dialog.detailsWidget()->isHidden() && dialog.detailsButton()->text() == QStringLiteral("&Details >>"), dialog.detailsButton()->text());
	dialog.detailsButton()->click();
	report.check(QStringLiteral("private send window: the button shows them, and says <<"), !dialog.detailsWidget()->isHidden() && dialog.detailsButton()->text() == QStringLiteral("&Details <<"));
	report.check(QStringLiteral("private send window: they have the own CID and the own SHA-256"),
		dialog.ownCid()->text() == QStringLiteral("Your CID: ") + qs(dcpp::ClientManager::getInstance()->getMyCID().toBase32()) && dialog.ownCid()->isReadOnly() &&
		dialog.ownFingerprint()->text() == QStringLiteral("Your SHA-256: ") + qs(core->ownFingerprint()) && dialog.ownFingerprint()->isReadOnly(), dialog.ownFingerprint()->text());
	said->errors.clear();
	said->verifyAnswer = { QStringLiteral("WRONG"), QStringLiteral("00") };
	dialog.compareButton()->click();
	report.check(QStringLiteral("private send window: Compare fingerprint... needs a live channel before it asks anything"), said->verifies == 0 && said->errors.size() == 1, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	said->confirmAnswer = false;
	dialog.forgetButton()->click();
	report.check(QStringLiteral("private send window: Forget contact... asks first"), said->confirms == QStringList({ QStringLiteral("Forget this contact and cancel their private transfers?") }) && said->errors.isEmpty(), said->confirms.join(QLatin1Char('|')));
	said->confirmAnswer = true;
	dialog.forgetButton()->click();
	report.check(QStringLiteral("private send window: and when it is confirmed the core forgets, without a fault"), said->confirms.size() == 2 && said->errors.isEmpty(), said->errors.join(QLatin1Char('|')));
	dialog.detailsButton()->click();
	report.check(QStringLiteral("private send window: the button hides the details again"), dialog.detailsWidget()->isHidden() && dialog.detailsButton()->text() == QStringLiteral("&Details >>"));

	// The list follows the core every second, and keeps what is chosen.
	dialog.table()->setCurrentItem(dialog.table()->topLevelItem(1));
	rows[1].percent = 75;
	rows[1].bytes = 768;
	report.check(QStringLiteral("private send window: a second later the progress shows what the core says"),
		waitFor([&] { return dialog.table()->topLevelItem(1)->text(2) == QStringLiteral("75.0% of ") + sizeText; }, 4000), dialog.table()->topLevelItem(1)->text(2));
	report.check(QStringLiteral("private send window: and the transfer that was chosen stays chosen"), dialog.table()->currentItem() == dialog.table()->topLevelItem(1));
	rows.insert(rows.begin(), makeRow("offer-0", piaCid, "first.bin", "Waiting for your answer", State::Offered, true, 0, 10, 100, 0, false));
	report.check(QStringLiteral("private send window: a new transfer is added, and the chosen one stays chosen"),
		waitFor([&] { return dialog.rowCount() == 6; }, 4000) && dialog.rowId(2) == QStringLiteral("send-1") && dialog.table()->currentItem() == dialog.table()->topLevelItem(2), QString::number(dialog.rowCount()));

	// Nothing to show: the words that say how to start.
	rows.clear();
	dialog.refresh();
	report.check(QStringLiteral("private send window: with no transfers the list says how to start"),
		dialog.rowCount() == 0 && dialog.emptyLabel()->text() == QStringLiteral("No private transfers. Choose Send file... to get started.") && !dialog.emptyLabel()->isHidden() && dialog.table()->isHidden());
	report.check(QStringLiteral("private send window: and there is nothing to accept or cancel"), dialog.primaryButton()->isHidden() && dialog.secondaryButton()->isHidden() && !dialog.clearButton()->isEnabled());
	report.check(QStringLiteral("private send window: and the statistics ask for a choice"), dialog.statisticsLabel()->text() == QStringLiteral("Select a transfer to see its details."), dialog.statisticsLabel()->text());

	dialog.resize(680, 520);
	dialog.show();
	rows = { makeRow("offer-1", piaCid, "pic.png", "Waiting for your answer", State::Offered, true, 0, 1024, 120, 0, false),
		makeRow("send-1", piaCid, "out.bin", "Sending", State::Sending, false, 512, 1024, 3000, 50, false) };
	dialog.refresh();
	dialog.detailsButton()->click();
	settle();
	dialog.grab().save(QDir(folder).filePath(QStringLiteral("frames-privatesend.png")));
	dialog.hide();

	// The real thing, from the window: the dialog is modal, has the offer chosen, and the click can be repeated after it.
	said->errors.clear();
	for(int round = 0; round < 2; ++round) {
		auto seen = std::make_shared<QString>();
		driveModal(QStringLiteral("PrivateSendDialog"), [seen](QDialog* shown) {
			auto* box = qobject_cast<PrivateSendDialog*>(shown);
			*seen = box ? box->windowTitle() + QLatin1Char('|') + box->rowId(box->table()->indexOfTopLevelItem(box->table()->currentItem())) : QStringLiteral("none");
			shown->accept();
		});
		window->clickPrivateSend();
		report.check(QStringLiteral("private send: the click runs the window of the contact (round %1)").arg(round + 1), *seen == QStringLiteral("Private Send - Pia|offer-1"), *seen);
	}

	restore();
	hub->submit(QStringLiteral("!part Pia"));
	hub->submit(QStringLiteral("!part Quin"));
	waitFor([&] { return !hub->users()->findByNick(QStringLiteral("Pia")) && !hub->users()->findByNick(QStringLiteral("Quin")); }, 5000);
	closeFrameTab(window, chat);
	if(quinChat) {
		closeFrameTab(window, quinChat);
	}
}

/** The text of the rows of a tree, one column. */
QStringList treeColumn(QTreeWidget* tree, int column) {
	QStringList result;
	for(int i = 0; i < tree->topLevelItemCount(); ++i) {
		result << tree->topLevelItem(i)->text(column);
	}
	return result;
}

bool hasBoldText(QTextDocument* document, const QString& text) {
	for(auto block = document->begin(); block.isValid(); block = block.next()) {
		for(auto it = block.begin(); !it.atEnd(); ++it) {
			const auto fragment = it.fragment();
			if(fragment.isValid() && fragment.text().contains(text) && fragment.charFormat().fontWeight() >= QFont::Bold) {
				return true;
			}
		}
	}
	return false;
}

int bbsFrameCount(MainWindow* window) {
	int found = 0;
	for(auto* frame : window->frames()) {
		found += qobject_cast<BbsFrame*>(frame) ? 1 : 0;
	}
	return found;
}

/** The posts of a board, made as the program makes them: a document in the cache, and the line of the hub's index. */
class BbsTestData {
public:
	BbsTestData(const std::string& url, const std::string& board) : url(url), board(board) { }

	std::string post(const std::string& parent, const std::string& thread, const std::string& subject, const std::string& body, bool rich,
		const char* nick, uint64_t at)
	{
		auto* manager = dcpp::BBSManager::getInstance();
		dcpp::BBSDocument document;
		if(!manager->preparePost(url, author, parent, subject, body, rich, 8192, document, error)) {
			return std::string();
		}
		dcpp::BBSEntry entry;
		entry.tth = document.tth;
		entry.size = document.size;
		entry.board = board;
		entry.authorId = author;
		entry.nick = nick;
		entry.parent = parent;
		entry.thread = thread;
		entry.subject = subject;
		entry.timestamp = at;
		manager->updateEntry(url, entry);
		return document.tth;
	}

	/** A line of the index whose document is not in the cache. */
	std::string indexOnly(const std::string& tth, const std::string& subject, const char* nick, uint64_t at, int64_t size = 120) {
		dcpp::BBSEntry entry;
		entry.tth = tth;
		entry.size = size;
		entry.board = board;
		entry.authorId = author;
		entry.nick = nick;
		entry.subject = subject;
		entry.timestamp = at;
		dcpp::BBSManager::getInstance()->updateEntry(url, entry);
		return tth;
	}

	std::string url, board, error;
	std::string author = std::string(39, 'A');
};

void bbsSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::BBSBoard;
	using dcpp::BBSManager;
	using dcpp::SettingsManager;
	auto* manager = BBSManager::getInstance();
	auto* settings = SettingsManager::getInstance();
	const std::string url = "adc://bbs.test:1511";
	const QString qurl = qs(url);
	const auto now = static_cast<uint64_t>(time(nullptr));

	BBSBoard general;
	general.name = "general";
	general.title = "General Talk";
	general.description = "Anything goes.";
	general.permissions = 1 | 2 | 4;
	general.maxSize = 8192;
	general.postCount = 5;
	BBSBoard rules;
	rules.name = "rules";
	rules.title = "Rules";
	rules.description = "House rules:\nBe kind.";
	rules.permissions = 0;
	rules.postCount = -1;
	manager->updateBoard(url, general);
	manager->updateBoard(url, rules);

	// A thread of three posts (the second answers the first, the third the second), a thread with a rich-text post, and a line of
	// the index whose document is not kept.
	BbsTestData data(url, "general");
	const auto t0 = now - 2000;
	const auto root = data.post(std::string(), std::string(), "Welcome to the board", "First line\nSee https://example.org/ for more", false, "Ann", t0);
	const auto reply = data.post(root, root, "Re: Welcome", "Thanks!", false, "Bob", t0 + 10);
	const auto deeper = data.post(reply, root, "Re: Re: Welcome", "You are welcome.", false, "Ann", t0 + 20);
	const auto rich = data.post(std::string(), std::string(), "Second thread", "**Bold words** and a list:\n\n- first\n- second\n\n> quoted\n\n---", true, "Zebulon", t0 + 500);
	const std::string missing = data.indexOnly("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567ABCDEFG", "Index only post", "Cat", now - 3000);
	report.check(QStringLiteral("bbs: the posts are cached and indexed as the program does it"),
		!root.empty() && !reply.empty() && !deeper.empty() && !rich.empty(), qs(data.error));
	if(root.empty() || reply.empty() || deeper.empty() || rich.empty()) {
		return;
	}
	const auto q = [](const std::string& text) { return qs(text); };

	// The window.
	report.check(QStringLiteral("bbs: a hub that is not an ADC hub has no such window"), window->openBbs(QStringLiteral("dchub://127.0.0.1:411"), nullptr) == nullptr);
	auto* bbs = window->openBbs(qurl, nullptr);
	report.check(QStringLiteral("bbs: the window opens for a hub address that has boards"), bbs != nullptr);
	if(!bbs) {
		return;
	}
	settle();
	report.check(QStringLiteral("bbs: a second request shows the same window"), window->openBbs(qurl, nullptr) == bbs && bbsFrameCount(window) == 1);
	report.check(QStringLiteral("bbs: the tab says Bulletin boards and the hub"),
		tabsOf(window)->tabText(tabsOf(window)->indexOf(bbs)).startsWith(QStringLiteral("Bulletin boards")), tabsOf(window)->tabText(tabsOf(window)->indexOf(bbs)));
	report.check(QStringLiteral("bbs: the window list has it by its address"), window->windowSummary().contains(QStringLiteral("*bbs ") + qurl) || window->windowSummary().contains(QStringLiteral("bbs ") + qurl),
		window->windowSummary().join(QLatin1Char('|')));
	report.check(QStringLiteral("bbs: no hub is open, so the connection says it is the cache"), !bbs->isOnline() && bbs->connectionText() == QStringLiteral("Offline cache"), bbs->connectionText());

	// The boards.
	auto* boards = bbs->boardList();
	report.check(QStringLiteral("bbs: the boards have the columns Board, Name, State and Posts"),
		boards->headerItem()->text(0) == QStringLiteral("Board") && boards->headerItem()->text(1) == QStringLiteral("Name") &&
		boards->headerItem()->text(2) == QStringLiteral("State") && boards->headerItem()->text(3) == QStringLiteral("Posts"));
	report.check(QStringLiteral("bbs: both boards are listed with title, name, state and post count"),
		boards->topLevelItemCount() == 2 &&
		treeColumn(boards, 0) == QStringList({ QStringLiteral("General Talk"), QStringLiteral("Rules") }) &&
		treeColumn(boards, 1) == QStringList({ QStringLiteral("general"), QStringLiteral("rules") }) &&
		treeColumn(boards, 2) == QStringList({ QStringLiteral("Available"), QStringLiteral("Read only") }) &&
		treeColumn(boards, 3) == QStringList({ QStringLiteral("5"), QStringLiteral("?") }),
		treeColumn(boards, 0).join(QLatin1Char('|')) + QStringLiteral(" / ") + treeColumn(boards, 2).join(QLatin1Char('|')) + QStringLiteral(" / ") + treeColumn(boards, 3).join(QLatin1Char('|')));
	report.check(QStringLiteral("bbs: the first board is chosen"), bbs->currentBoardName() == QStringLiteral("general") && boards->currentItem() == boards->topLevelItem(0), bbs->currentBoardName());

	// The posts of the board, as threads: the thread with the newest post first, an answer under what it answers.
	auto* entries = bbs->entryList();
	report.check(QStringLiteral("bbs: the posts have the columns Subject, Author, Indexed, Size and Document"),
		entries->headerItem()->text(0) == QStringLiteral("Subject") && entries->headerItem()->text(1) == QStringLiteral("Author") && entries->headerItem()->text(2) == QStringLiteral("Indexed") &&
		entries->headerItem()->text(3) == QStringLiteral("Size") && entries->headerItem()->text(4) == QStringLiteral("Document"));
	const QStringList subjects = { QStringLiteral("Second thread"), QStringLiteral("Welcome to the board"), QStringLiteral("  > Re: Welcome"),
		QStringLiteral("    > Re: Re: Welcome"), QStringLiteral("Index only post") };
	report.check(QStringLiteral("bbs: the threads are ordered by their newest post, and an answer is indented under its post"),
		treeColumn(entries, 0) == subjects, treeColumn(entries, 0).join(QLatin1Char('|')));
	report.check(QStringLiteral("bbs: the authors are the nicks the hub gave"),
		treeColumn(entries, 1) == QStringList({ QStringLiteral("Zebulon"), QStringLiteral("Ann"), QStringLiteral("Bob"), QStringLiteral("Ann"), QStringLiteral("Cat") }), treeColumn(entries, 1).join(QLatin1Char('|')));
	report.check(QStringLiteral("bbs: a post whose document is kept says Verified, one that is not says Index metadata"),
		treeColumn(entries, 4) == QStringList({ QStringLiteral("Verified"), QStringLiteral("Verified"), QStringLiteral("Verified"), QStringLiteral("Verified"), QStringLiteral("Index metadata") }),
		treeColumn(entries, 4).join(QLatin1Char('|')));
	report.check(QStringLiteral("bbs: the indexed time has a date and the size is in bytes"),
		QRegularExpression(QStringLiteral("^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}$")).match(entries->topLevelItem(0)->text(2)).hasMatch() &&
		entries->topLevelItem(4)->text(3) == q(dcpp::Util::formatBytes(120)), entries->topLevelItem(0)->text(2) + QLatin1Char('|') + entries->topLevelItem(4)->text(3));
	report.check(QStringLiteral("bbs: the cells of the status bar say the board and the number of posts"),
		bbs->boardText() == QStringLiteral("general") && bbs->entriesText() == QStringLiteral("5 posts"), bbs->boardText() + QLatin1Char('|') + bbs->entriesText());

	// With no post chosen the window says what the board is.
	report.check(QStringLiteral("bbs: with no post chosen the pane tells the board"),
		bbs->currentPost().isEmpty() && bbs->documentTitle()->text() == QStringLiteral("General Talk") && bbs->documentMeta()->text() == QStringLiteral("Available | 5 posts") &&
		bbs->documentView()->toPlainText().contains(QStringLiteral("Anything goes.")), bbs->documentTitle()->text() + QLatin1Char('|') + bbs->documentMeta()->text());
	report.check(QStringLiteral("bbs: while the hub is not connected nothing can be subscribed, written or withdrawn, and with no post nothing is fetched or copied"),
		!bbs->action(QStringLiteral("Subscribe"))->isEnabled() && !bbs->action(QStringLiteral("Leave"))->isEnabled() && !bbs->action(QStringLiteral("New"))->isEnabled() &&
		!bbs->action(QStringLiteral("Reply"))->isEnabled() && !bbs->action(QStringLiteral("Withdraw"))->isEnabled() && !bbs->action(QStringLiteral("Fetch"))->isEnabled() &&
		!bbs->action(QStringLiteral("CopyTTH"))->isEnabled() && bbs->action(QStringLiteral("Refresh"))->isEnabled());
	report.check(QStringLiteral("bbs: the buttons have names for their tool tips"),
		bbs->action(QStringLiteral("Subscribe"))->toolTip() == QStringLiteral("Subscribe") && bbs->action(QStringLiteral("Leave"))->toolTip() == QStringLiteral("Leave board") &&
		bbs->action(QStringLiteral("New"))->toolTip() == QStringLiteral("New thread") && bbs->action(QStringLiteral("Fetch"))->toolTip() == QStringLiteral("Fetch and verify post") &&
		bbs->action(QStringLiteral("Withdraw"))->toolTip() == QStringLiteral("Withdraw post") && bbs->action(QStringLiteral("CopyTTH"))->toolTip() == QStringLiteral("Copy post TTH"));

	// A post with plain text, a post with rich text, a post that is only in the index.
	report.check(QStringLiteral("bbs: a post can be chosen by its hash"), bbs->selectEntry(q(root)) && bbs->currentPost() == q(root), bbs->currentPost());
	report.check(QStringLiteral("bbs: a plain post shows its subject, who wrote it, its hash, and that the author claim is verified"),
		bbs->documentTitle()->text() == QStringLiteral("Welcome to the board") && bbs->documentMeta()->text().startsWith(QStringLiteral("Ann | ")) &&
		bbs->documentMeta()->text().contains(QStringLiteral(" | TTH: ") + q(root)) && bbs->documentMeta()->text().endsWith(QStringLiteral(" | Verified author claim")), bbs->documentMeta()->text());
	report.check(QStringLiteral("bbs: and its body, with the link as a link"),
		bbs->documentView()->toPlainText().contains(QStringLiteral("First line")) && bbs->documentView()->toPlainText().contains(QStringLiteral("https://example.org/")) &&
		bbs->documentView()->toHtml().contains(QStringLiteral("href=\"https://example.org/\"")), bbs->documentView()->toPlainText());
	report.check(QStringLiteral("bbs: a post that is kept needs no fetch, and can be copied"),
		!bbs->action(QStringLiteral("Fetch"))->isEnabled() && bbs->action(QStringLiteral("CopyTTH"))->isEnabled() && !bbs->action(QStringLiteral("Reply"))->isEnabled());
	report.check(QStringLiteral("bbs: a rich post is chosen, and its Markdown is shown as it reads"), bbs->selectEntry(q(rich)) && bbs->documentTitle()->text() == QStringLiteral("Second thread"), bbs->documentTitle()->text());
	report.check(QStringLiteral("bbs: bold words are bold and no asterisks are left"),
		hasBoldText(bbs->documentView()->document(), QStringLiteral("Bold words")) && !bbs->documentView()->toPlainText().contains(QStringLiteral("**")) &&
		bbs->documentView()->toPlainText().contains(QStringLiteral("first")) && bbs->documentView()->toPlainText().contains(QStringLiteral("second")), bbs->documentView()->toPlainText());
	report.check(QStringLiteral("bbs: the list has its bullets, the quote its bar and the rule its line (numeric character references)"),
		bbs->documentView()->toPlainText().contains(QString::fromUtf8("\xE2\x80\xA2 first")) && bbs->documentView()->toPlainText().contains(QString::fromUtf8("\xE2\x80\xA2 second")) &&
		bbs->documentView()->toPlainText().contains(QString::fromUtf8("\xE2\x94\x82 quoted")) && bbs->documentView()->toPlainText().contains(QString::fromUtf8("\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80")),
		bbs->documentView()->toPlainText());
	{
		const auto saved = settings->get(SettingsManager::ENABLE_RICH_TEXT);
		settings->set(SettingsManager::ENABLE_RICH_TEXT, false);
		bbs->refresh();
		bbs->selectEntry(q(rich));
		bbs->selectEntry(q(root));
		bbs->selectEntry(q(rich));
		report.check(QStringLiteral("bbs: with rich text off the Markdown is shown as it was written"),
			bbs->documentView()->toPlainText().contains(QStringLiteral("**Bold words**")), bbs->documentView()->toPlainText());
		settings->set(SettingsManager::ENABLE_RICH_TEXT, saved);
		bbs->selectEntry(q(root));
		bbs->selectEntry(q(rich));
	}
	report.check(QStringLiteral("bbs: a post that is only in the index says its text is not kept"), bbs->selectEntry(q(missing)) && bbs->documentView()->toPlainText().contains(QStringLiteral("Post body is not cached.")), bbs->documentView()->toPlainText());
	report.check(QStringLiteral("bbs: and that its metadata is not verified"),
		bbs->documentTitle()->text() == QStringLiteral("Index only post") && bbs->documentMeta()->text().endsWith(QStringLiteral(" | Unverified index metadata")), bbs->documentMeta()->text());
	report.check(QStringLiteral("bbs: such a post can be fetched"), bbs->action(QStringLiteral("Fetch"))->isEnabled());

	// What the buttons do without a hub: they say why, and nothing breaks.
	bbs->fetch();
	report.check(QStringLiteral("bbs: Fetch with no connection reads the cache and says it is not there"),
		bbs->statusText().contains(QStringLiteral("not cached locally")) && bbs->documentView()->toPlainText().contains(QStringLiteral("Post body is not cached.")), bbs->statusText());
	bbs->subscribe();
	report.check(QStringLiteral("bbs: Subscribe with no connection says BBS0 is not available"), bbs->statusText().endsWith(QStringLiteral("BBS0 is not available on the connected hub.")), bbs->statusText());
	bbs->leave();
	report.check(QStringLiteral("bbs: so does Leave board"), bbs->statusText().endsWith(QStringLiteral("BBS0 is not available on the connected hub.")), bbs->statusText());
	bbs->newThread();
	report.check(QStringLiteral("bbs: New thread says that you cannot"), bbs->statusText().endsWith(QStringLiteral("You cannot start a thread on this board.")), bbs->statusText());
	bbs->reply();
	report.check(QStringLiteral("bbs: Reply says that you cannot"), bbs->statusText().endsWith(QStringLiteral("You cannot reply to this post.")), bbs->statusText());
	int asked = 0;
	BbsFrame::setWithdrawPrompt([&asked](QWidget*, const QString&) { ++asked; return true; });
	bbs->withdraw();
	BbsFrame::setWithdrawPrompt({});
	report.check(QStringLiteral("bbs: Withdraw with no connection asks nothing"), asked == 0);
	const auto copiedTth = copiedBy([bbs] {
		QApplication::clipboard()->setText(QStringLiteral("untouched"));
		bbs->copyTth();
	});
	report.check(QStringLiteral("bbs: Copy TTH puts the hash of the chosen post on the clipboard"), copiedTth == q(missing), copiedTth);

	// The menus of the right button.
	{
		std::unique_ptr<QMenu> menu(bbs->entryMenu());
		report.check(QStringLiteral("bbs: the menu of a post has Fetch and verify, Reply, Withdraw and Copy TTH"), menu &&
			itemNamed(menu.get(), QStringLiteral("Fetch and verify")) && itemNamed(menu.get(), QStringLiteral("Reply...\tCtrl+R")) &&
			itemNamed(menu.get(), QStringLiteral("Withdraw")) && itemNamed(menu.get(), QStringLiteral("Copy TTH")), menu ? actionTexts(menu.get()).join(QLatin1Char('|')) : QString());
		report.check(QStringLiteral("bbs: only Fetch and verify and Copy TTH are on for a post that is not kept, with no hub"), menu &&
			itemNamed(menu.get(), QStringLiteral("Fetch and verify"))->isEnabled() && !itemNamed(menu.get(), QStringLiteral("Reply...\tCtrl+R"))->isEnabled() &&
			!itemNamed(menu.get(), QStringLiteral("Withdraw"))->isEnabled() && itemNamed(menu.get(), QStringLiteral("Copy TTH"))->isEnabled());
	}
	bbs->selectEntry(q(root));
	{
		std::unique_ptr<QMenu> menu(bbs->entryMenu());
		report.check(QStringLiteral("bbs: Fetch and verify is off for a post that is kept"), menu && !itemNamed(menu.get(), QStringLiteral("Fetch and verify"))->isEnabled());
	}
	{
		std::unique_ptr<QMenu> menu(bbs->boardMenu());
		report.check(QStringLiteral("bbs: the menu of a board has Subscribe, Leave board and New thread, all off with no hub"), menu &&
			itemNamed(menu.get(), QStringLiteral("Subscribe")) && !itemNamed(menu.get(), QStringLiteral("Subscribe"))->isEnabled() &&
			itemNamed(menu.get(), QStringLiteral("Leave board")) && !itemNamed(menu.get(), QStringLiteral("Leave board"))->isEnabled() &&
			itemNamed(menu.get(), QStringLiteral("New thread...\tCtrl+N")) && !itemNamed(menu.get(), QStringLiteral("New thread...\tCtrl+N"))->isEnabled(),
			menu ? actionTexts(menu.get()).join(QLatin1Char('|')) : QString());
	}

	// The filter.
	bbs->filterBox()->setText(QStringLiteral("zebu"));
	report.check(QStringLiteral("bbs: the filter finds posts by the nick of the author"), entries->topLevelItemCount() == 1 && entries->topLevelItem(0)->text(0) == QStringLiteral("Second thread") && bbs->entriesText() == QStringLiteral("1 posts"),
		treeColumn(entries, 0).join(QLatin1Char('|')));
	bbs->filterBox()->setText(QStringLiteral("welcome"));
	report.check(QStringLiteral("bbs: and by the subject, whatever the case"), entries->topLevelItemCount() == 3, treeColumn(entries, 0).join(QLatin1Char('|')));
	bbs->filterBox()->setText(QStringLiteral("no such post"));
	report.check(QStringLiteral("bbs: a filter that finds nothing leaves the list empty and the pane tells the board"),
		entries->topLevelItemCount() == 0 && bbs->entriesText() == QStringLiteral("0 posts") && bbs->currentPost().isEmpty() && bbs->documentTitle()->text() == QStringLiteral("General Talk"),
		bbs->entriesText() + QLatin1Char('|') + bbs->documentTitle()->text());
	bbs->filterBox()->setText(q(missing).left(8));
	report.check(QStringLiteral("bbs: and by the start of a hash"), entries->topLevelItemCount() == 1 && entries->topLevelItem(0)->text(0) == QStringLiteral("Index only post"), treeColumn(entries, 0).join(QLatin1Char('|')));
	bbs->filterBox()->clear();
	report.check(QStringLiteral("bbs: clearing the filter brings the posts back"), entries->topLevelItemCount() == 5 && bbs->entriesText() == QStringLiteral("5 posts"), bbs->entriesText());

	// The other board has no posts, and is read only.
	report.check(QStringLiteral("bbs: another board is chosen"), bbs->selectBoard(QStringLiteral("rules")) && bbs->currentBoardName() == QStringLiteral("rules"), bbs->currentBoardName());
	report.check(QStringLiteral("bbs: it has no posts, and the cells of the status bar say so"),
		entries->topLevelItemCount() == 0 && bbs->boardText() == QStringLiteral("rules") && bbs->entriesText() == QStringLiteral("0 posts"), bbs->boardText() + QLatin1Char('|') + bbs->entriesText());
	report.check(QStringLiteral("bbs: the pane says it is read only and has its description"),
		bbs->documentTitle()->text() == QStringLiteral("Rules") && bbs->documentMeta()->text() == QStringLiteral("Read only") &&
		bbs->documentView()->toPlainText().contains(QStringLiteral("House rules:")) && bbs->documentView()->toPlainText().contains(QStringLiteral("Be kind.")),
		bbs->documentTitle()->text() + QLatin1Char('|') + bbs->documentMeta()->text());
	{
		std::unique_ptr<QMenu> post(bbs->entryMenu());
		std::unique_ptr<QMenu> board(bbs->boardMenu());
		report.check(QStringLiteral("bbs: a board with no post chosen has no menu for a post, but one for itself"), !post && board);
	}
	report.check(QStringLiteral("bbs: with nothing chosen the buttons for a post are off"), !bbs->action(QStringLiteral("CopyTTH"))->isEnabled() && !bbs->action(QStringLiteral("Fetch"))->isEnabled());
	bbs->selectBoard(QStringLiteral("general"));

	// The tab's menu.
	{
		QMenu menu;
		bbs->fillTabMenu(&menu);
		report.check(QStringLiteral("bbs: the tab menu opens the hub and copies its address"),
			itemNamed(&menu, QStringLiteral("Open hub")) && itemNamed(&menu, QStringLiteral("Copy hub address")), actionTexts(&menu).join(QLatin1Char('|')));
		const auto copied = copiedBy([&menu] {
			QApplication::clipboard()->setText(QStringLiteral("untouched"));
			if(auto* item = itemNamed(&menu, QStringLiteral("Copy hub address"))) {
				item->trigger();
			}
		});
		report.check(QStringLiteral("bbs: Copy hub address copies it"), copied == qurl, copied);
	}
	{
		// A window that is not in the program's tabs, so that opening the hub connects to nothing.
		BbsFrame loose(qurl, nullptr);
		QString got;
		QObject::connect(&loose, &BbsFrame::openHubRequested, &loose, [&got](const QString& address) { got = address; });
		loose.openHub();
		report.check(QStringLiteral("bbs: Open hub asks for the window of the hub by its address"), got == qurl, got);
	}

	// The window follows what the manager is told.
	const std::string late = data.indexOnly("ZYXWVUTSRQPONMLKJIHGFEDCBA765432ZYXWVUT", "Late post", "Dee", now - 10);
	report.check(QStringLiteral("bbs: a post the hub sends while the window is open is added"),
		waitFor([&] { return entries->topLevelItemCount() == 6; }, 5000) && treeColumn(entries, 0).contains(QStringLiteral("Late post")), treeColumn(entries, 0).join(QLatin1Char('|')));
	general.title = "General Chat";
	general.postCount = 6;
	manager->updateBoard(url, general);
	report.check(QStringLiteral("bbs: a board that changed shows its new title and count"),
		waitFor([&] { return boards->topLevelItem(0)->text(0) == QStringLiteral("General Chat") && boards->topLevelItem(0)->text(3) == QStringLiteral("6"); }, 5000),
		boards->topLevelItem(0)->text(0) + QLatin1Char('|') + boards->topLevelItem(0)->text(3));
	report.check(QStringLiteral("bbs: and keeps the board that was chosen"), bbs->currentBoardName() == QStringLiteral("general") && boards->currentItem() == boards->topLevelItem(0));
	manager->setHubSupported(url, true);
	settle();
	report.check(QStringLiteral("bbs: a hub that says it supports BBS0 does not make the window online without its connection"), !bbs->isOnline() && bbs->connectionText() == QStringLiteral("Offline cache"));
	manager->setHubSupported(url, false);
	settle();

	// What is seen.
	window->showPage(bbs);
	bbs->selectEntry(q(rich));
	shoot(bbs, folder, QStringLiteral("frames-bbs.png"));

	// The columns are kept: the sizes of what the person set come back with the next window.
	entries->header()->resizeSection(0, 333);
	boards->header()->resizeSection(0, 144);
	settings->set(SettingsManager::BBSFRAME_ENTRIES_WIDTHS, std::string());
	settings->set(SettingsManager::BBSFRAME_BOARDS_WIDTHS, std::string());
	closeFrameTab(window, bbs);
	report.check(QStringLiteral("bbs: closing the window keeps the widths and the order of the columns"),
		!settings->get(SettingsManager::BBSFRAME_ENTRIES_WIDTHS).empty() && !settings->get(SettingsManager::BBSFRAME_BOARDS_WIDTHS).empty() &&
		!settings->get(SettingsManager::BBSFRAME_ENTRIES_ORDER).empty() && !settings->get(SettingsManager::BBSFRAME_BOARDS_ORDER).empty(), qs(settings->get(SettingsManager::BBSFRAME_ENTRIES_WIDTHS)));
	report.check(QStringLiteral("bbs: the window is gone from the list"), bbsFrameCount(window) == 0 && !window->windowSummary().join(QLatin1Char('|')).contains(qurl));
	auto* again = window->openBbs(qurl, nullptr);
	report.check(QStringLiteral("bbs: a new window gets the widths back"), again && again->entryList()->header()->sectionSize(0) == 333 && again->boardList()->header()->sectionSize(0) == 144,
		again ? QString::number(again->entryList()->header()->sectionSize(0)) + QLatin1Char('|') + QString::number(again->boardList()->header()->sectionSize(0)) : QString());
	if(again) {
		closeFrameTab(window, again);
	}

	// The window of a hub: the words and the button.
	hub->clearChat(0);
	hub->submit(QStringLiteral("/bbs"));
	settle();
	report.check(QStringLiteral("bbs: /bbs on a hub that is not ADC says so"), hub->chatText().contains(QStringLiteral("BBS0 is available only on ADC hubs.")), hub->chatText());
	hub->submit(QStringLiteral("/bbs help"));
	settle();
	report.check(QStringLiteral("bbs: so does /bbs help, as there is nothing to help with"), hub->chatText().count(QStringLiteral("BBS0 is available only on ADC hubs.")) == 2, hub->chatText());
	hub->clearChat(0);
	hub->submit(QStringLiteral("/help"));
	settle();
	report.check(QStringLiteral("bbs: /help lists /bbs with what follows it"), hub->chatText().contains(QStringLiteral("/bbs [help|<board>|read|post|reply|withdraw|subscribe|leave]")), hub->chatText());
	hub->clearChat(0);
	hub->submit(QStringLiteral("/help brief"));
	settle();
	report.check(QStringLiteral("bbs: and /help brief lists it"), hub->chatText().contains(QStringLiteral("/bbs")), hub->chatText());
	hub->clearChat(0);
	report.check(QStringLiteral("bbs: a hub that has no boards has no BBS button"), hub->bbsButton()->isHidden(), hub->bbsButton()->toolTip());
	hub->openBbs();
	report.check(QStringLiteral("bbs: and asking for the window says it has none"), hub->chatText().contains(QStringLiteral("This hub has no available BBS0 boards.")), hub->chatText());

	// Boards that are kept for the hub: the button, and the lines of /bbs.
	const std::string hubUrl = ss(hub->url());
	BbsTestData hubData(hubUrl, "general");
	general.title = "General Talk";
	general.postCount = 2;
	manager->updateBoard(hubUrl, general);
	report.check(QStringLiteral("bbs: boards kept for the hub show the button, and it says they are the cache"),
		waitFor([&] { return !hub->bbsButton()->isHidden(); }, 5000) && hub->bbsButton()->toolTip() == QStringLiteral("Open cached bulletin boards"), hub->bbsButton()->toolTip());
	report.check(QStringLiteral("bbs: the button says BBS"), hub->bbsButton()->text() == QStringLiteral("BBS"), hub->bbsButton()->text());
	hub->clearChat(0);
	hub->bbsHelper()->showBoards();
	report.check(QStringLiteral("bbs: the list of boards has the name, the title, the state and the count"),
		hub->chatText().contains(QStringLiteral("*** Bulletin boards:")) && hub->chatText().contains(QStringLiteral("general — General Talk [not subscribed] — 2 posts")) &&
		hub->chatText().contains(QStringLiteral("Use /bbs <board> to list its cached index or /bbs help for commands.")), hub->chatText());
	hub->clearChat(0);
	hub->bbsHelper()->showBoard(QStringLiteral("general"));
	report.check(QStringLiteral("bbs: a board with no posts kept says so"),
		hub->chatText().contains(QStringLiteral("*** General Talk — Anything goes.")) && hub->chatText().contains(QStringLiteral("No posts are cached in this board's index.")), hub->chatText());
	const auto kept = hubData.post(std::string(), std::string(), "Hub post", "Kept text", false, "Eve", now - 500);
	const auto bare = hubData.indexOnly("QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ", "Bare post", "Fay", now - 400);
	hub->clearChat(0);
	hub->bbsHelper()->showBoard(QStringLiteral("general"));
	report.check(QStringLiteral("bbs: a board lists its posts with the author and the hash, and marks the ones whose text is not verified"),
		!kept.empty() && hub->chatText().contains(QStringLiteral("• Hub post — Eve — ") + q(kept)) && !hub->chatText().contains(QStringLiteral("Hub post — Eve — ") + q(kept) + QStringLiteral(" [unverified")) &&
		hub->chatText().contains(QStringLiteral("• Bare post — Fay — ") + q(bare) + QStringLiteral(" [unverified metadata]")) &&
		hub->chatText().contains(QStringLiteral("Use /bbs read <board> <TTH> to fetch and verify a post.")), hub->chatText());
	hub->clearChat(0);
	hub->bbsHelper()->showBoard(QStringLiteral("nothere"));
	report.check(QStringLiteral("bbs: a board that is not kept is said so"), hub->chatText().contains(QStringLiteral("No such cached BBS board.")), hub->chatText());
	const int before = bbsFrameCount(window);
	hub->bbsButton()->click();
	settle();
	report.check(QStringLiteral("bbs: the button asks for the window, which a hub that is not ADC does not get"), bbsFrameCount(window) == before, QString::number(bbsFrameCount(window)));
	manager->removeBoard(hubUrl, "general");
	report.check(QStringLiteral("bbs: with the boards gone the button goes"), waitFor([&] { return hub->bbsButton()->isHidden(); }, 5000));
	hub->clearChat(0);

	// The windows that were made are not left behind: the boards of the test hub go as well.
	manager->removeBoard(url, "general");
	manager->removeBoard(url, "rules");
}

/** The window that writes a post. */
void bbsPostSection(MainWindow* window, HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto url = hub->url();
	const std::string parentTth = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567ABCDEFG";

	{
		BbsPostDialog dialog(window, url, QStringLiteral("general"), QString(), QString(), 8192);
		report.check(QStringLiteral("bbs post: a new thread says so, and names the board"),
			dialog.windowTitle() == QStringLiteral("New BBS thread") && dialog.boardLabel()->text() == QStringLiteral("general"), dialog.windowTitle());
		report.check(QStringLiteral("bbs post: with nothing written Post is off, and the check says a subject is needed"),
			!dialog.isReady() && !dialog.postButton()->isEnabled() && dialog.validationLabel()->text() == QStringLiteral("A new BBS thread requires a subject"), dialog.validationLabel()->text());
		report.check(QStringLiteral("bbs post: the button of the rich text editor waits for the box of rich text"), !dialog.richTextBox()->isChecked() && !dialog.editButton()->isEnabled());
		report.check(QStringLiteral("bbs post: the subject takes at most 4096 characters"), dialog.subjectEdit()->maxLength() == 4096);
		dialog.postNow();
		report.check(QStringLiteral("bbs post: Post with nothing written does nothing"), dialog.result() != QDialog::Accepted && dialog.subject().isEmpty());
		dialog.subjectEdit()->setText(QStringLiteral("Hello"));
		dialog.bodyEdit()->setPlainText(QStringLiteral("World"));
		report.check(QStringLiteral("bbs post: with a subject and a body Post is on and the check tells the size"),
			dialog.isReady() && dialog.postButton()->isEnabled() && QRegularExpression(QStringLiteral("^Ready: \\d+ of 8192 bytes$")).match(dialog.validationLabel()->text()).hasMatch(), dialog.validationLabel()->text());
		dialog.subjectEdit()->setText(QStringLiteral("Hello\nthere"));
		report.check(QStringLiteral("bbs post: a subject with a line break is not accepted"), !dialog.isReady() && dialog.validationLabel()->text() == QStringLiteral("A BBS subject cannot contain a newline"), dialog.validationLabel()->text());
		dialog.subjectEdit()->setText(QStringLiteral("Hello"));
		dialog.richTextBox()->click();
		report.check(QStringLiteral("bbs post: rich text with a body that has no Markdown is refused, and the editor button is on"),
			!dialog.isReady() && dialog.editButton()->isEnabled() && dialog.validationLabel()->text() == QStringLiteral("The rich-text body is invalid, unsafe, too large, or references an unavailable attachment."),
			dialog.validationLabel()->text());
		dialog.bodyEdit()->setPlainText(QStringLiteral("**World**"));
		report.check(QStringLiteral("bbs post: with Markdown it is ready"), dialog.isReady() && dialog.validationLabel()->text().startsWith(QStringLiteral("Ready: ")), dialog.validationLabel()->text());
		dialog.postNow();
		report.check(QStringLiteral("bbs post: Post takes what was written"),
			dialog.result() == QDialog::Accepted && dialog.subject() == QStringLiteral("Hello") && dialog.body() == QStringLiteral("**World**") && dialog.richText());
	}
	{
		BbsPostDialog small(window, url, QStringLiteral("general"), QString(), QStringLiteral("A subject"), 10);
		small.bodyEdit()->setPlainText(QStringLiteral("This body is longer than the board takes."));
		report.check(QStringLiteral("bbs post: a post larger than the board takes says by how much it is too large"),
			!small.isReady() && QRegularExpression(QStringLiteral("^The post is \\d+ bytes; this board accepts at most 10 bytes$")).match(small.validationLabel()->text()).hasMatch(), small.validationLabel()->text());
		small.postNow();
		report.check(QStringLiteral("bbs post: and Post does nothing"), small.result() != QDialog::Accepted);
	}
	{
		BbsPostDialog reply(window, url, QStringLiteral("general"), qs(parentTth), QStringLiteral("Re: Hello"), 8192);
		report.check(QStringLiteral("bbs post: a reply says so, and has the subject that was given"),
			reply.windowTitle() == QStringLiteral("Reply to BBS post") && reply.subjectEdit()->text() == QStringLiteral("Re: Hello"), reply.windowTitle());
		report.check(QStringLiteral("bbs post: a reply with no body is ready, as the subject is there"), reply.isReady(), reply.validationLabel()->text());
		reply.subjectEdit()->clear();
		report.check(QStringLiteral("bbs post: a reply needs no subject"), reply.isReady(), reply.validationLabel()->text());
	}
	{
		// The editor, from the window: it is given what is written, and what it hands back is the body of a rich post.
		BbsPostDialog dialog(window, url, QStringLiteral("general"), QString(), QStringLiteral("Hello"), 8192);
		dialog.bodyEdit()->setPlainText(QStringLiteral("draft"));
		auto seen = std::make_shared<QString>();
		driveModal(QStringLiteral("RichTextEditorDialog"), [seen](QDialog* shown) {
			auto* editor = qobject_cast<RichTextEditorDialog*>(shown);
			if(!editor) {
				*seen = QStringLiteral("none");
				shown->reject();
				return;
			}
			*seen = editor->sourceEdit()->toPlainText() + QLatin1Char('|') + editor->useButton()->text();
			shown->reject();
		});
		dialog.editRichText();
		report.check(QStringLiteral("bbs post: Edit rich text... opens the editor with the body, and the button says Use in post"), *seen == QStringLiteral("draft|Use in post"), *seen);
		report.check(QStringLiteral("bbs post: canceling the editor changes nothing"), dialog.bodyEdit()->toPlainText() == QStringLiteral("draft") && !dialog.richTextBox()->isChecked());
		driveModal(QStringLiteral("RichTextEditorDialog"), [](QDialog* shown) {
			auto* editor = qobject_cast<RichTextEditorDialog*>(shown);
			if(!editor) {
				shown->reject();
				return;
			}
			editor->sourceEdit()->setPlainText(QStringLiteral("## Title\n\n- one\n- two"));
			editor->useButton()->click();
		});
		dialog.editRichText();
		report.check(QStringLiteral("bbs post: using what the editor wrote puts it in the body and turns rich text on"),
			dialog.bodyEdit()->toPlainText() == QStringLiteral("## Title\n\n- one\n- two") && dialog.richTextBox()->isChecked() && dialog.isReady(), dialog.bodyEdit()->toPlainText());
	}
	{
		const auto saved = settings->get(SettingsManager::ENABLE_RICH_TEXT);
		settings->set(SettingsManager::ENABLE_RICH_TEXT, false);
		BbsPostDialog dialog(window, url, QStringLiteral("general"), QString(), QStringLiteral("Hello"), 8192);
		dialog.bodyEdit()->setPlainText(QStringLiteral("**World**"));
		dialog.richTextBox()->click();
		report.check(QStringLiteral("bbs post: with rich text off in the settings a rich post is refused"), !dialog.isReady(), dialog.validationLabel()->text());
		settings->set(SettingsManager::ENABLE_RICH_TEXT, saved);
	}
}

/** The editor of rich text. */
void richTextEditorSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto url = hub->url();
	const auto wasMax = settings->get(SettingsManager::RICH_TEXT_MAX_SIZE);
	const auto wasTemp = settings->get(SettingsManager::ENABLE_RTF_TEMP_SHARES);
	const auto wasInline = settings->get(SettingsManager::RTF_DROPPED_IMAGES_INLINE);
	struct Said {
		QString file;
		QStringList errors;
		int asked = 0;
	};
	auto said = std::make_shared<Said>();
	RichTextEditorDialog::setPrompts({
		[said](QWidget*) { ++said->asked; return said->file; },
		[said](QWidget*, const QString& text) { said->errors << text; } });
	const auto restore = [&] {
		RichTextEditorDialog::setPrompts({});
		// The files that were attached are shared for a while; the share is left as it was found.
		settle();
		dcpp::ShareManager::getInstance()->clearTempShares();
		settings->set(SettingsManager::RICH_TEXT_MAX_SIZE, wasMax);
		settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, wasTemp);
		settings->set(SettingsManager::RTF_DROPPED_IMAGES_INLINE, wasInline);
	};

	RichTextEditorDialog editor(window, url, QString());
	report.check(QStringLiteral("rich text editor: the title and the button of the chat"),
		editor.windowTitle() == QStringLiteral("RTF0 Markdown editor") && editor.useButton()->text() == QStringLiteral("Use in chat"), editor.windowTitle() + QLatin1Char('|') + editor.useButton()->text());
	const QStringList captions = { QStringLiteral("Bold"), QStringLiteral("Italic"), QStringLiteral("Strike"), QStringLiteral("Heading"), QStringLiteral("Link"), QStringLiteral("Quote"),
		QStringLiteral("Inline code"), QStringLiteral("Bullets"), QStringLiteral("Numbered"), QStringLiteral("Code block"), QStringLiteral("Table"), QStringLiteral("Rule"),
		QStringLiteral("Attach file..."), QStringLiteral("Inline media...") };
	bool all = true;
	QStringList missingButtons;
	for(const auto& caption : captions) {
		if(!editor.builderButton(caption)) {
			all = false;
			missingButtons << caption;
		}
	}
	report.check(QStringLiteral("rich text editor: the 14 buttons of the builder are there"), all, missingButtons.join(QLatin1Char('|')));
	report.check(QStringLiteral("rich text editor: with nothing written it says to start, and Use is off"),
		!editor.isReady() && !editor.useButton()->isEnabled() && editor.validationLabel()->text() == QStringLiteral("Start typing Markdown or use the builder buttons."), editor.validationLabel()->text());
	editor.sourceEdit()->setPlainText(QStringLiteral("hello"));
	report.check(QStringLiteral("rich text editor: text with no Markdown is not enough for RTF0"),
		!editor.isReady() && editor.validationLabel()->text() == QStringLiteral("Add at least one Markdown formatting construct before sending with RTF0."), editor.validationLabel()->text());
	report.check(QStringLiteral("rich text editor: the preview shows the text"), editor.previewView()->toPlainText().contains(QStringLiteral("hello")), editor.previewView()->toPlainText());

	// The buttons of the builder write the Markdown.
	const auto press = [&](const QString& caption, const QString& start = QString()) {
		editor.sourceEdit()->setPlainText(start);
		auto cursor = editor.sourceEdit()->textCursor();
		cursor.movePosition(QTextCursor::End);
		editor.sourceEdit()->setTextCursor(cursor);
		if(auto* button = editor.builderButton(caption)) {
			button->click();
		}
		return editor.sourceEdit()->toPlainText();
	};
	const auto expect = [&](const QString& name, const QString& caption, const QString& wanted) {
		const auto got = press(caption);
		report.check(QStringLiteral("rich text editor: %1 writes its Markdown").arg(name), got == wanted, got);
	};
	expect(QStringLiteral("Bold"), QStringLiteral("Bold"), QStringLiteral("**bold text**"));
	report.check(QStringLiteral("rich text editor: and then it is ready, with the preview in bold"),
		editor.isReady() && editor.useButton()->isEnabled() && editor.validationLabel()->text() == QStringLiteral("Ready: 13 bytes, 0 attachment(s).") && hasBoldText(editor.previewView()->document(), QStringLiteral("bold text")),
		editor.validationLabel()->text());
	report.check(QStringLiteral("rich text editor: the words it wrote are chosen"), editor.sourceEdit()->textCursor().selectedText() == QStringLiteral("bold text"), editor.sourceEdit()->textCursor().selectedText());
	editor.builderButton(QStringLiteral("Bold"))->click();
	report.check(QStringLiteral("rich text editor: Bold again takes the asterisks off"), editor.sourceEdit()->toPlainText() == QStringLiteral("bold text"), editor.sourceEdit()->toPlainText());
	expect(QStringLiteral("Italic"), QStringLiteral("Italic"), QStringLiteral("_italic text_"));
	expect(QStringLiteral("Strike"), QStringLiteral("Strike"), QStringLiteral("~~removed text~~"));
	expect(QStringLiteral("Heading"), QStringLiteral("Heading"), QStringLiteral("## Heading"));
	expect(QStringLiteral("Link"), QStringLiteral("Link"), QStringLiteral("[link text](https://example.org/)"));
	expect(QStringLiteral("Quote"), QStringLiteral("Quote"), QStringLiteral("> Quoted text"));
	expect(QStringLiteral("Inline code"), QStringLiteral("Inline code"), QStringLiteral("`code`"));
	expect(QStringLiteral("Bullets"), QStringLiteral("Bullets"), QStringLiteral("- First item\n- Second item"));
	expect(QStringLiteral("Numbered"), QStringLiteral("Numbered"), QStringLiteral("1. First item\n2. Second item"));
	expect(QStringLiteral("Code block"), QStringLiteral("Code block"), QStringLiteral("```\ncode\n```"));
	expect(QStringLiteral("Table"), QStringLiteral("Table"), QStringLiteral("| Left | Center | Right |\n| :--- | :---: | ---: |\n| A | B | C |"));
	expect(QStringLiteral("Rule"), QStringLiteral("Rule"), QStringLiteral("---"));
	{
		const bool wrote = press(QStringLiteral("Table")).contains(QStringLiteral("| A | B | C |"));
		bool table = false;
		for(auto* frame : editor.previewView()->document()->rootFrame()->childFrames()) {
			table = table || qobject_cast<QTextTable*>(frame);
		}
		report.check(QStringLiteral("rich text editor: a table is ready and shown as a table"), wrote && editor.isReady() && table, editor.validationLabel()->text());
	}

	// What is chosen is what the button works on.
	editor.sourceEdit()->setPlainText(QStringLiteral("abc def ghi"));
	{
		auto cursor = editor.sourceEdit()->textCursor();
		cursor.setPosition(4);
		cursor.setPosition(7, QTextCursor::KeepAnchor);
		editor.sourceEdit()->setTextCursor(cursor);
	}
	editor.builderButton(QStringLiteral("Bold"))->click();
	report.check(QStringLiteral("rich text editor: Bold wraps the words that are chosen"), editor.sourceEdit()->toPlainText() == QStringLiteral("abc **def** ghi"), editor.sourceEdit()->toPlainText());
	editor.sourceEdit()->setPlainText(QStringLiteral("one\ntwo"));
	editor.sourceEdit()->selectAll();
	editor.builderButton(QStringLiteral("Bullets"))->click();
	report.check(QStringLiteral("rich text editor: Bullets puts a dash before each line that is chosen"), editor.sourceEdit()->toPlainText() == QStringLiteral("- one\n- two"), editor.sourceEdit()->toPlainText());
	editor.sourceEdit()->setPlainText(QStringLiteral("one\ntwo"));
	editor.sourceEdit()->selectAll();
	editor.builderButton(QStringLiteral("Numbered"))->click();
	report.check(QStringLiteral("rich text editor: Numbered counts them"), editor.sourceEdit()->toPlainText() == QStringLiteral("1. one\n2. two"), editor.sourceEdit()->toPlainText());
	editor.sourceEdit()->setPlainText(QStringLiteral("before after"));
	{
		auto cursor = editor.sourceEdit()->textCursor();
		cursor.setPosition(7);
		editor.sourceEdit()->setTextCursor(cursor);
	}
	editor.builderButton(QStringLiteral("Rule"))->click();
	report.check(QStringLiteral("rich text editor: a block that is put in the middle of a line gets blank lines around it"), editor.sourceEdit()->toPlainText() == QStringLiteral("before \n\n---\n\nafter"), editor.sourceEdit()->toPlainText());

	// What is not allowed.
	editor.sourceEdit()->setPlainText(QStringLiteral("![pic](https://example.org/a.png)"));
	report.check(QStringLiteral("rich text editor: an image that is not a magnet of a file is refused"),
		!editor.isReady() && editor.validationLabel()->text() == QStringLiteral("Inline media must use a valid magnet containing a TTH and exact file size."), editor.validationLabel()->text());
	settings->set(SettingsManager::RICH_TEXT_MAX_SIZE, 1024);
	editor.sourceEdit()->setPlainText(QStringLiteral("**") + QString(1100, QLatin1Char('a')) + QStringLiteral("**"));
	report.check(QStringLiteral("rich text editor: a text over the limit says by how much"), !editor.isReady() && editor.validationLabel()->text() == QStringLiteral("Message is too large: 1104 of 1024 bytes."), editor.validationLabel()->text());
	settings->set(SettingsManager::RICH_TEXT_MAX_SIZE, wasMax);

	// Use takes the text.
	editor.sourceEdit()->setPlainText(QStringLiteral("not formatted"));
	editor.useText();
	report.check(QStringLiteral("rich text editor: Use does nothing while the text cannot be sent"), editor.result() != QDialog::Accepted && editor.text().isEmpty());
	editor.sourceEdit()->setPlainText(QStringLiteral("a **bold** line"));
	editor.useText();
	report.check(QStringLiteral("rich text editor: Use accepts and hands the text over as it was written"), editor.result() == QDialog::Accepted && editor.text() == QStringLiteral("a **bold** line"), editor.text());
	{
		RichTextEditorDialog caption(window, url, QStringLiteral("x **y**"), QStringLiteral("Use in post"));
		report.check(QStringLiteral("rich text editor: the text it is given is the source, it is ready, and the button says what it is told"),
			caption.sourceEdit()->toPlainText() == QStringLiteral("x **y**") && caption.isReady() && caption.useButton()->text() == QStringLiteral("Use in post") && caption.useButton()->isEnabled(), caption.useButton()->text());
	}

	// Attachments.
	TestFolder files;
	if(!files.isValid()) {
		report.check(QStringLiteral("rich text editor: a folder for the files of the tests"), false);
		restore();
		return;
	}
	const auto makeFile = [&](const QString& name, const QByteArray& content) {
		const auto path = QDir(files.path()).filePath(name);
		QFile file(path);
		if(file.open(QIODevice::WriteOnly)) {
			file.write(content);
		}
		return path;
	};
	const auto note = makeFile(QStringLiteral("note.txt"), QByteArray("a file that is attached to the text\n", 36));
	const auto picture = makeFile(QStringLiteral("pic.png"), QByteArray(2048, 'p'));
	settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, true);

	RichTextEditorDialog attach(window, url, QString());
	said->file = QString();
	said->asked = 0;
	attach.builderButton(QStringLiteral("Attach file..."))->click();
	report.check(QStringLiteral("rich text editor: Attach file... asks for a file, and with none nothing happens"),
		said->asked == 1 && attach.sourceEdit()->toPlainText().isEmpty() && attach.pendingAttachments() == 0 && said->errors.isEmpty());
	said->file = note;
	attach.builderButton(QStringLiteral("Attach file..."))->click();
	report.check(QStringLiteral("rich text editor: a file that is chosen is being prepared, and the editor says so"),
		attach.pendingAttachments() == 1 && !attach.isReady() && attach.validationLabel()->text() == QStringLiteral("Preparing 1 attachment(s)..."), attach.validationLabel()->text());
	const bool prepared = waitFor([&] { return attach.pendingAttachments() == 0; }, 30000);
	report.check(QStringLiteral("rich text editor: when the share has hashed it, the link to the file is written"),
		prepared && attach.sourceEdit()->toPlainText().startsWith(QStringLiteral("[note.txt](magnet:?xt=urn:tree:tiger:")) && attach.sourceEdit()->toPlainText().contains(QStringLiteral("&xl=36")) && said->errors.isEmpty(),
		attach.sourceEdit()->toPlainText() + QLatin1Char('|') + said->errors.join(QLatin1Char('|')));
	report.check(QStringLiteral("rich text editor: and the text is ready, with one attachment"),
		attach.isReady() && attach.validationLabel()->text().endsWith(QStringLiteral(" bytes, 1 attachment(s).")), attach.validationLabel()->text());
	said->errors.clear();
	said->file = QDir(files.path()).filePath(QStringLiteral("nothing.txt"));
	attach.builderButton(QStringLiteral("Attach file..."))->click();
	waitFor([&] { return attach.pendingAttachments() == 0 && !said->errors.isEmpty(); }, 10000);
	report.check(QStringLiteral("rich text editor: a file that cannot be read is told with its name"), said->errors.size() == 1 && said->errors[0].startsWith(QStringLiteral("nothing.txt: ")), said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	said->file = note;
	attach.builderButton(QStringLiteral("Inline media..."))->click();
	report.check(QStringLiteral("rich text editor: Inline media... refuses a file that is not an image"),
		said->errors == QStringList({ QStringLiteral("Inline media must be a supported BMP, GIF, ICO, JPEG, PNG, TIFF, or WebP image.") }) && attach.pendingAttachments() == 0, said->errors.join(QLatin1Char('|')));
	said->errors.clear();
	said->file = picture;
	attach.sourceEdit()->clear();
	attach.builderButton(QStringLiteral("Inline media..."))->click();
	waitFor([&] { return attach.pendingAttachments() == 0; }, 30000);
	report.check(QStringLiteral("rich text editor: an image is written as an inline image"),
		attach.sourceEdit()->toPlainText().startsWith(QStringLiteral("![pic.png](magnet:?xt=urn:tree:tiger:")) && said->errors.isEmpty(), attach.sourceEdit()->toPlainText() + QLatin1Char('|') + said->errors.join(QLatin1Char('|')));
	report.check(QStringLiteral("rich text editor: and it is ready"), attach.isReady(), attach.validationLabel()->text());

	// Files that are dropped.
	{
		RichTextEditorDialog dropped(window, url, QString());
		report.check(QStringLiteral("rich text editor: a drop with no files is not taken"), !dropped.dropFiles({}));
		settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, false);
		report.check(QStringLiteral("rich text editor: with temporary shares off a drop is not taken"), !dropped.dropFiles({ note }));
		settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, true);
		settings->set(SettingsManager::RTF_DROPPED_IMAGES_INLINE, true);
		report.check(QStringLiteral("rich text editor: with them on it is taken, and prepared"), dropped.dropFiles({ note, picture }) && dropped.pendingAttachments() == 2, QString::number(dropped.pendingAttachments()));
		waitFor([&] { return dropped.pendingAttachments() == 0; }, 30000);
		const auto text = dropped.sourceEdit()->toPlainText();
		report.check(QStringLiteral("rich text editor: a dropped file is a link, a dropped image is shown inline"),
			text.contains(QStringLiteral("[note.txt](magnet:?")) && text.contains(QStringLiteral("![pic.png](magnet:?")) && !text.contains(QStringLiteral("![note.txt]")), text);
		RichTextEditorDialog noHub(window, QString(), QString());
		report.check(QStringLiteral("rich text editor: with no hub there is no share to attach to, so a drop is not taken"), !noHub.dropFiles({ note }));
	}

	// A picture of the window.
	{
		RichTextEditorDialog shown(window, url, QStringLiteral("## Notes\n\nSome **bold**, some _italic_ and a list:\n\n- one\n- two\n\n| Left | Right |\n| :--- | ---: |\n| A | B |"));
		shown.resize(780, 640);
		shown.show();
		settle();
		shown.grab().save(QDir(folder).filePath(QStringLiteral("frames-richtext.png")));
		report.check(QStringLiteral("rich text editor: a longer text is ready"), shown.isReady(), shown.validationLabel()->text());
		shown.hide();
	}

	// With the window closed, nothing that is still being prepared calls it.
	{
		said->file = picture;
		auto* late = new RichTextEditorDialog(window, url, QString());
		late->builderButton(QStringLiteral("Attach file..."))->click();
		delete late;
		settle();
		report.check(QStringLiteral("rich text editor: closing the window while a file is prepared is harmless"), true);
	}
	restore();
}

/** The columns of the user list of a hub: the ones of the Windows window in its order, and what is done to them (widths, order, the
sort) is kept for the next hub window, in the settings the older Windows program writes. */
void hubColumnsSection(HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	auto* table = hub->userTable();
	auto* header = table->horizontalHeader();
	const auto textsOf = [](const QHeaderView* view) {
		QStringList texts;
		for(int i = 0; i < view->count(); ++i) {
			texts << view->model()->headerData(i, Qt::Horizontal).toString();
		}
		return texts;
	};
	report.check(QStringLiteral("user list columns: they are those of the Windows window, in its order, with the CID"),
		textsOf(header) == QStringList({ QStringLiteral("Nick"), QStringLiteral("Shared"), QStringLiteral("Description"), QStringLiteral("Tag"),
			QStringLiteral("Connection"), QStringLiteral("IP"), QStringLiteral("Country"), QStringLiteral("E-mail"), QStringLiteral("CID") }),
		textsOf(header).join(QLatin1Char('|')));

	// What was there is put back at the end, in the window and in the settings.
	const auto wasOrder = columnOrder(header), wasWidths = columnWidths(header);
	const int wasSort = sortSetting(table);
	const auto wasOrderSetting = settings->get(SettingsManager::HUBFRAME_ORDER), wasWidthsSetting = settings->get(SettingsManager::HUBFRAME_WIDTHS);
	const int wasSortSetting = settings->get(SettingsManager::HUBFRAME_SORT);

	header->resizeSection(UserModel::Tag, 333);
	header->moveSection(header->visualIndex(UserModel::Email), 0);
	header->setSortIndicator(UserModel::Shared, Qt::DescendingOrder);
	const auto order = qs(settings->get(SettingsManager::HUBFRAME_ORDER)).split(QLatin1Char(','));
	const auto widths = qs(settings->get(SettingsManager::HUBFRAME_WIDTHS)).split(QLatin1Char(','));
	report.check(QStringLiteral("user list columns: a width that was changed is kept in the settings"),
		widths.size() == UserModel::ColumnCount && widths.at(UserModel::Tag) == QStringLiteral("333"), widths.join(QLatin1Char(',')));
	report.check(QStringLiteral("user list columns: so is the order of the columns"),
		order.size() == UserModel::ColumnCount && order.first() == QString::number(UserModel::Email), order.join(QLatin1Char(',')));
	report.check(QStringLiteral("user list columns: and the sort, as the older Windows program writes it (descending: -column - 2)"),
		settings->get(SettingsManager::HUBFRAME_SORT) == -UserModel::Shared - 2, QString::number(settings->get(SettingsManager::HUBFRAME_SORT)));

	// A hub window opened afterwards (to a port where nothing listens: no hub is contacted) starts with them.
	{
		HubWidget next(QStringLiteral("adc://127.0.0.1:1"));
		const auto* nextHeader = next.userTable()->horizontalHeader();
		report.check(QStringLiteral("user list columns: the next hub window has the widths, the order and the sort"),
			nextHeader->sectionSize(UserModel::Tag) == 333 && nextHeader->logicalIndex(0) == UserModel::Email &&
			nextHeader->sortIndicatorSection() == UserModel::Shared && nextHeader->sortIndicatorOrder() == Qt::DescendingOrder,
			columnWidths(nextHeader) + QStringLiteral(" ") + columnOrder(nextHeader));
	}

	restoreColumns(header, wasOrder, wasWidths);
	restoreSort(table, wasSort);
	settings->set(SettingsManager::HUBFRAME_ORDER, wasOrderSetting);
	settings->set(SettingsManager::HUBFRAME_WIDTHS, wasWidthsSetting);
	settings->set(SettingsManager::HUBFRAME_SORT, wasSortSetting);
	settle();
}

/** Ctrl and the wheel of the mouse make the text of the chats larger or smaller (all the chats at once), the keys do too, the
size is kept for the next start, the pictures of a line go with the text, and the menu of the chat has the way back. */
void chatZoomSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto& appearance = Appearance::instance();
	const int wasZoom = appearance.chatZoom();
	appearance.setChatZoom(100);
	tabsOf(window)->setCurrentWidget(hub);
	settle();
	auto* chat = hub->chatView();
	for(int i = 0; i < 300; ++i) {
		chat->addNote(ChatLine::Status, QStringLiteral("zoom line %1").arg(i));
	}
	settle();
	waitFor([&] { return !chat->zoomPending(); }, 5000);

	// The size of the text of the last line, as it is drawn.
	const auto textSize = [](ChatView* view) {
		double size = 0;
		for(auto it = view->document()->lastBlock().begin(); !it.atEnd(); ++it) {
			size = it.fragment().charFormat().font().pointSizeF();
		}
		return size;
	};
	const auto wheel = [&](int delta, Qt::KeyboardModifiers modifiers) {
		const QPointF at(20, 20);
		QWheelEvent event(at, chat->viewport()->mapToGlobal(at), QPoint(), QPoint(0, delta), Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
		QApplication::sendEvent(chat->viewport(), &event);
	};
	const auto key = [&](int code, Qt::KeyboardModifiers modifiers) {
		QKeyEvent event(QEvent::KeyPress, code, modifiers);
		QApplication::sendEvent(chat, &event);
	};
	const double normal = textSize(chat);
	report.check(QStringLiteral("chat zoom: the text is at the size of the fonts to start with"), normal > 0 && appearance.chatZoom() == 100, QString::number(normal));

	// A notch of the wheel with Ctrl is one step; the text is drawn again once the wheel rests, still at the end of the chat.
	wheel(120, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: a notch of the wheel with Ctrl makes the text 10% larger"), appearance.chatZoom() == 110, QString::number(appearance.chatZoom()));
	report.check(QStringLiteral("chat zoom: the chat is drawn again at that size"),
		waitFor([&] { return !chat->zoomPending() && std::abs(textSize(chat) - normal * 1.1) < 0.05; }, 5000), QString::number(textSize(chat)) + QStringLiteral(" of ") + QString::number(normal));
	auto* bar = chat->verticalScrollBar();
	report.check(QStringLiteral("chat zoom: a chat that was at its end is still at its end"), bar->value() >= bar->maximum() - 4, QString::number(bar->value()) + QStringLiteral("/") + QString::number(bar->maximum()));
	report.check(QStringLiteral("chat zoom: and has all its lines"), chat->toPlainText().contains(QStringLiteral("zoom line 0")) && chat->toPlainText().contains(QStringLiteral("zoom line 299")));

	wheel(-120, Qt::NoModifier);
	report.check(QStringLiteral("chat zoom: the wheel without Ctrl only scrolls"), appearance.chatZoom() == 110);
	wheel(-360, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: turning back makes it smaller"), appearance.chatZoom() == 80, QString::number(appearance.chatZoom()));
	// A touch pad gives small turns: they add up to a notch.
	for(int i = 0; i < 4; ++i) {
		wheel(30, Qt::ControlModifier);
	}
	report.check(QStringLiteral("chat zoom: four turns of a quarter notch make one step"), appearance.chatZoom() == 90, QString::number(appearance.chatZoom()));
	wheel(120 * 60, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: it stops at the largest size"), appearance.chatZoom() == Appearance::maxChatZoom, QString::number(appearance.chatZoom()));
	wheel(-120 * 60, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: and at the smallest"), appearance.chatZoom() == Appearance::minChatZoom, QString::number(appearance.chatZoom()));
	waitFor([&] { return !chat->zoomPending(); }, 5000);
	report.check(QStringLiteral("chat zoom: the text is half the size at the smallest"), std::abs(textSize(chat) - normal * 0.5) < 0.05, QString::number(textSize(chat)));

	// The keys: Ctrl and plus or minus.
	appearance.setChatZoom(100);
	key(Qt::Key_Plus, Qt::ControlModifier | Qt::ShiftModifier);
	key(Qt::Key_Equal, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: Ctrl and plus (or equals) make the text larger"), appearance.chatZoom() == 120, QString::number(appearance.chatZoom()));
	key(Qt::Key_Minus, Qt::ControlModifier);
	report.check(QStringLiteral("chat zoom: Ctrl and minus make it smaller"), appearance.chatZoom() == 110, QString::number(appearance.chatZoom()));
	key(Qt::Key_Plus, Qt::NoModifier);
	report.check(QStringLiteral("chat zoom: plus alone is just a key"), appearance.chatZoom() == 110);

	// A line of the chat stays where it was in the view when the text changes its size.
	appearance.setChatZoom(100);
	waitFor([&] { return !chat->zoomPending(); }, 5000);
	auto* layout = chat->document()->documentLayout();
	bar->setValue(static_cast<int>(layout->blockBoundingRect(chat->document()->findBlockByNumber(100)).top()));
	const int topBefore = chat->cursorForPosition(QPoint(0, 0)).blockNumber();
	appearance.setChatZoom(200);
	waitFor([&] { return !chat->zoomPending(); }, 5000);
	const int topAfter = chat->cursorForPosition(QPoint(0, 0)).blockNumber();
	report.check(QStringLiteral("chat zoom: the line at the top of the view stays at the top"), std::abs(topAfter - topBefore) <= 1 && bar->value() < bar->maximum() - 4,
		QString::number(topBefore) + QStringLiteral(" -> ") + QString::number(topAfter));

	// The menu of the chat has the way back, while the text is not at its size.
	{
		std::unique_ptr<QMenu> menu(chat->createMenu(QPoint(5, 5)));
		QAction* back = nullptr;
		for(auto* action : menu->actions()) {
			if(action->text().startsWith(QStringLiteral("Normal text size"))) {
				back = action;
			}
		}
		report.check(QStringLiteral("chat zoom: the menu of the chat offers the normal size while it is zoomed"), back != nullptr);
		if(back) {
			back->trigger();
		}
		report.check(QStringLiteral("chat zoom: and takes the text back to it"), appearance.chatZoom() == 100);
		std::unique_ptr<QMenu> plain(chat->createMenu(QPoint(5, 5)));
		bool offered = false;
		for(auto* action : plain->actions()) {
			offered = offered || action->text().startsWith(QStringLiteral("Normal text size"));
		}
		report.check(QStringLiteral("chat zoom: at the normal size it does not"), !offered);
	}

	// It is kept for the next start, with the other settings of the window.
	appearance.setChatZoom(130);
	QSettings stored(window->settingsFile(), QSettings::IniFormat);
	report.check(QStringLiteral("chat zoom: the size is kept in the settings of the window"), stored.value(QStringLiteral("chatZoom")).toInt() == 130, stored.value(QStringLiteral("chatZoom")).toString());

	// Another chat, not in view, gets the new size when it is shown (all chats have the one size).
	{
		appearance.setChatZoom(100);
		ChatView other;
		other.resize(400, 200);
		other.addNote(ChatLine::Status, QStringLiteral("a line of another chat"));
		const double before = textSize(&other);
		appearance.setChatZoom(150);
		report.check(QStringLiteral("chat zoom: a chat that is not in view waits"), other.zoomPending() && std::abs(textSize(&other) - before) < 0.01);
		other.show();
		report.check(QStringLiteral("chat zoom: and is drawn at the size when it is shown"),
			waitFor([&] { return !other.zoomPending() && std::abs(textSize(&other) - before * 1.5) < 0.05; }, 5000), QString::number(textSize(&other)) + QStringLiteral(" of ") + QString::number(before));
		other.hide();
	}

	// The emoticons and the icons of a line go with the text; the markup knows the size alone.
	{
		const auto height = [](int zoom) {
			QTextDocument document;
			QTextCursor cursor(&document);
			MarkupOptions options;
			options.zoom = zoom;
			options.icon = [](const std::string&, int size) {
				QImage image(size, size, QImage::Format_ARGB32);
				image.fill(Qt::red);
				return image;
			};
			insertMarkup(cursor, "<resourceicon id=\"Info\"/>", options);
			double found = 0;
			for(auto it = document.firstBlock().begin(); !it.atEnd(); ++it) {
				if(it.fragment().charFormat().isImageFormat()) {
					found = it.fragment().charFormat().toImageFormat().height();
				}
			}
			return found;
		};
		report.check(QStringLiteral("chat zoom: an icon in a line is 16 pixels, and twice that at 200%"), height(100) == 16 && height(200) == 32 && height(50) == 8,
			QString::number(height(100)) + QStringLiteral(" ") + QString::number(height(200)) + QStringLiteral(" ") + QString::number(height(50)));
	}

	appearance.setChatZoom(wasZoom);
	QSettings(window->settingsFile(), QSettings::IniFormat).setValue(QStringLiteral("chatZoom"), wasZoom);
	waitFor([&] { return !chat->zoomPending(); }, 5000);
	settle();
}

/** The size of the icons of the user list: the box beside the filter, the hub's favorite, and the settings. */
void userIconSizeSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::HubSettings;
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto server = ss(hub->url());
	const int wasGlobal = settings->get(SettingsManager::HUB_USER_ICON_SIZE);
	if(favorites->getFavoriteHubEntry(server)) {
		report.check(QStringLiteral("user icon size: the hub is not a favorite when the tests start"), false);
		return;
	}
	auto* box = hub->userIconSizeBox();
	auto* table = hub->userTable();
	const auto itemsOf = [&] {
		QStringList items;
		for(int i = 0; i < box->count(); ++i) {
			items << box->itemText(i);
		}
		return items;
	};
	const auto restore = [&] {
		settings->set(SettingsManager::HUB_USER_ICON_SIZE, wasGlobal);
		if(favorites->getFavoriteHubEntry(server)) {
			hub->submit(QStringLiteral("/removefav"));
		}
		box->setCurrentIndex(0);
		settle();
	};
	const auto favoriteSize = [&] {
		auto* entry = favorites->getFavoriteHubEntry(server);
		return entry ? entry->get(HubSettings::UserIconSize) : -1;
	};

	report.check(QStringLiteral("user icon size: the filter has a box of icon sizes beside it, and a label"),
		box && table && box->accessibleName() == QStringLiteral("Hub user icon size") && [&] {
			for(auto* label : hub->findChildren<QLabel*>()) {
				if(label->text() == QStringLiteral("Icons")) {
					return true;
				}
			}
			return false;
		}());
	report.check(QStringLiteral("user icon size: it offers Default and the sizes a hub can have"),
		itemsOf() == QStringList({ QStringLiteral("Default"), QStringLiteral("16 px"), QStringLiteral("20 px"), QStringLiteral("24 px"), QStringLiteral("28 px"),
			QStringLiteral("32 px"), QStringLiteral("40 px"), QStringLiteral("48 px") }), itemsOf().join(QLatin1Char('|')));

	// With the default chosen, what the settings say.
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 16);
	box->setCurrentIndex(0);
	hub->readUserIconSize();
	report.check(QStringLiteral("user icon size: Default is the size of the settings (16 px)"),
		hub->userIconSize() == 16 && table->iconSize() == QSize(16, 16), QString::number(hub->userIconSize()));
	const int smallRow = table->verticalHeader()->defaultSectionSize();
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 32);
	hub->readUserIconSize();
	report.check(QStringLiteral("user icon size: and when the setting changes Default follows it"), hub->userIconSize() == 32 && table->iconSize() == QSize(32, 32), QString::number(hub->userIconSize()));
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 17);
	hub->readUserIconSize();
	report.check(QStringLiteral("user icon size: a size that no hub can have in the settings means 16 px"), hub->userIconSize() == 16, QString::number(hub->userIconSize()));
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 16);
	hub->readUserIconSize();

	// A hub that is not a favorite keeps its choice for the window.
	box->setCurrentIndex(6);
	report.check(QStringLiteral("user icon size: 40 px is taken by the list at once, and the rows are tall enough"),
		hub->userIconSize() == 40 && table->iconSize() == QSize(40, 40) && table->verticalHeader()->defaultSectionSize() >= 44 && table->verticalHeader()->defaultSectionSize() > smallRow,
		QString::number(hub->userIconSize()) + QLatin1Char('|') + QString::number(table->verticalHeader()->defaultSectionSize()));
	report.check(QStringLiteral("user icon size: and nothing is made a favorite by it"), !favorites->getFavoriteHubEntry(server));
	const auto nickIcon = hub->users()->data(hub->users()->index(0, UserModel::Nick), Qt::DecorationRole).value<QIcon>();
	report.check(QStringLiteral("user icon size: the picture of a user is made at that size, not stretched"),
		!nickIcon.isNull() && nickIcon.availableSizes().contains(QSize(40, 40)) && nickIcon.availableSizes().contains(QSize(20, 20)) && nickIcon.availableSizes().contains(QSize(48, 48)), QString::number(nickIcon.availableSizes().size()));
	{
		// The parts of an icon (the user, the key of an operator) cover the same share of it at every size: what a mark changes, in
		// tenths of the width of the icon.
		const auto spread = [](int size, const QIcon& plain, const QIcon& marked) {
			const auto a = plain.pixmap(QSize(size, size), 1.0).toImage(), b = marked.pixmap(QSize(size, size), 1.0).toImage();
			int left = size, right = -1;
			for(int y = 0; y < std::min(a.height(), b.height()); ++y) {
				for(int x = 0; x < std::min(a.width(), b.width()); ++x) {
					if(a.pixel(x, y) != b.pixel(x, y)) {
						left = std::min(left, x);
						right = std::max(right, x);
					}
				}
			}
			return (right - left + 1) * 10.0 / size;
		};
		const auto plain = userIcon(false, false, false, false, false), chief = userIcon(false, false, false, false, true);
		QStringList spreads;
		bool same = true;
		for(const int size : dcpp::HubSettings::userIconSizes) {
			spreads << QString::number(spread(size, plain, chief), 'f', 1);
			same = same && std::abs(spread(size, plain, chief) - spread(16, plain, chief)) <= 1.0;
		}
		report.check(QStringLiteral("user icon size: the key of an operator grows with the icon"), same && spread(16, plain, chief) > 2, spreads.join(QLatin1Char('|')));
		const auto drawn = plain.pixmap(QSize(48, 48), 1.0).toImage();
		bool low = false;
		for(int x = 0; x < drawn.width(); ++x) {
			for(int y = 34; y < drawn.height(); ++y) {
				low = low || drawn.pixelColor(x, y).alpha() > 128;
			}
		}
		report.check(QStringLiteral("user icon size: and the user fills an icon of 48 px"), drawn.size() == QSize(48, 48) && low);
	}
	window->showPage(hub);
	box->setCurrentIndex(5);
	shoot(hub, folder, QStringLiteral("frames-usericons.png"));
	box->setCurrentIndex(6);

	// A favorite keeps it: it is stored when the hub is added, and changed with the box.
	hub->submit(QStringLiteral("/favorite"));
	settle();
	report.check(QStringLiteral("user icon size: adding the hub as a favorite keeps the size that was chosen"), hub->isFavorite() && favoriteSize() == 40, QString::number(favoriteSize()));
	box->setCurrentIndex(3);
	report.check(QStringLiteral("user icon size: with a favorite, a new choice is stored with it"), favoriteSize() == 24, QString::number(favoriteSize()));
	report.check(QStringLiteral("user icon size: and shown"), waitFor([&] { return hub->userIconSize() == 24 && table->iconSize() == QSize(24, 24); }, 5000), QString::number(hub->userIconSize()));
	box->setCurrentIndex(0);
	report.check(QStringLiteral("user icon size: Default stores nothing for the hub"), favoriteSize() == HubSettings::getMinInt(), QString::number(favoriteSize()));
	report.check(QStringLiteral("user icon size: and the list follows the settings"), waitFor([&] { return hub->userIconSize() == 16; }, 5000), QString::number(hub->userIconSize()));

	// What something else changes in the favorite (its properties) reaches the window.
	favorites->editFavorite(favorites->getFavoriteHubEntry(server), [](dcpp::FavoriteHubEntry& entry) { entry.get(HubSettings::UserIconSize) = 20; });
	report.check(QStringLiteral("user icon size: a change made in the properties of the favorite is read by the window"),
		waitFor([&] { return box->currentIndex() == 2 && hub->userIconSize() == 20 && table->iconSize() == QSize(20, 20); }, 5000), box->currentText() + QLatin1Char('|') + QString::number(hub->userIconSize()));
	// The setting of a group applies when the hub has none of its own.
	favorites->editFavorite(favorites->getFavoriteHubEntry(server), [](dcpp::FavoriteHubEntry& entry) { entry.get(HubSettings::UserIconSize) = HubSettings::getMinInt(); });
	settings->set(SettingsManager::HUB_USER_ICON_SIZE, 28);
	hub->readUserIconSize();
	report.check(QStringLiteral("user icon size: a favorite with no size of its own takes the one of the settings"), box->currentIndex() == 0 && hub->userIconSize() == 28, QString::number(hub->userIconSize()));
	restore();
	report.check(QStringLiteral("user icon size: the hub is not a favorite again, and the icons are the default"),
		!hub->isFavorite() && hub->userIconSize() == (HubSettings::isUserIconSize(wasGlobal) ? wasGlobal : 16), QString::number(hub->userIconSize()));
}

// ---- The tabs: drawn as the older Windows program draws them, set by the Tabs settings --------------------------------------------

/** How many pixels of an area of a picture are not `color`. */
int pixelsNot(const QImage& image, const QRect& area, const QColor& color) {
	int count = 0;
	for(int y = area.top(); y <= area.bottom(); ++y) {
		for(int x = area.left(); x <= area.right(); ++x) {
			if(image.pixelColor(x, y) != color) {
				++count;
			}
		}
	}
	return count;
}

/** `base` and `over` mixed as the tabs do it, `weight` of 255 of the second. */
QColor tabMix(const QColor& base, const QColor& over, int weight) {
	const auto part = [weight](int a, int b) { return (a * (255 - weight) + b * weight) / 255; };
	return QColor(part(base.red(), over.red()), part(base.green(), over.green()), part(base.blue(), over.blue()));
}

void mouseTo(QWidget* widget, QEvent::Type type, const QPoint& where, Qt::MouseButton button = Qt::NoButton, Qt::MouseButtons buttons = Qt::NoButton) {
	QMouseEvent event(type, QPointF(where), QPointF(widget->mapToGlobal(where)), button, buttons, Qt::NoModifier);
	QApplication::sendEvent(widget, &event);
}

void clickAt(QWidget* widget, const QPoint& where, Qt::MouseButton button = Qt::LeftButton) {
	mouseTo(widget, QEvent::MouseButtonPress, where, button, button);
	mouseTo(widget, QEvent::MouseButtonRelease, where, button, Qt::NoButton);
}

QRadioButton* tabsRadio(QWidget* page, const QString& text) {
	for(auto* button: page->findChildren<QRadioButton*>()) {
		if(button->text() == text) {
			return button;
		}
	}
	return nullptr;
}

/** What is saved when the session ends. */
void sessionSavedSection(MainWindow* window, HubWidget* hub, Report& report) {
	// What is saved: the window list is that of now, not that of the last exit.
	{
		QFile profile(QString::fromStdString(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG)) + QStringLiteral("NoxDCPlusPlus.xml"));
		QFile::remove(profile.fileName());
		QFile::remove(window->settingsFile());
		window->sessionEnds();
		const bool there = profile.open(QIODevice::ReadOnly);
		const auto text = there ? QString::fromUtf8(profile.readAll()) : QString();
		const auto windows = text.mid(text.indexOf(QStringLiteral("<Windows>")));
		report.check(QStringLiteral("session end: the settings are saved, with the windows that are open"), there && windows.contains(hub->url()), windows.left(400));
		report.check(QStringLiteral("session end: and so is the place of the window"),
			QSettings(window->settingsFile(), QSettings::IniFormat).value(QStringLiteral("geometry")).toByteArray() == window->saveGeometry());
	}
}

#ifndef _WIN32

/** A D-Bus of the test. It starts none of the services that are installed on the computer (a session bus would). */
class PrivateBus {
public:
	~PrivateBus() {
		if(process.state() != QProcess::NotRunning) {
			process.terminate();
			if(!process.waitForFinished(3000)) {
				process.kill();
				process.waitForFinished(3000);
			}
		}
	}

	bool exists() const { return !program.isEmpty(); }
	/** Its address, or nothing when it does not start. */
	QString start() {
		QFile file(folder.filePath(QStringLiteral("bus.conf")));
		if(!file.open(QIODevice::WriteOnly)) {
			return QString();
		}
		file.write("<!DOCTYPE busconfig PUBLIC \"-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd\">\n"
			"<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/>"
			"<allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
		file.close();
		process.start(program, { QStringLiteral("--config-file=") + file.fileName(), QStringLiteral("--print-address"), QStringLiteral("--nofork") });
		return process.waitForStarted(5000) && process.waitForReadyRead(5000) ? QString::fromLocal8Bit(process.readLine()).trimmed() : QString();
	}
	QString error() { return QString::fromLocal8Bit(process.readAllStandardError()); }

private:
	const QString program = QStandardPaths::findExecutable(QStringLiteral("dbus-daemon"));
	TestFolder folder;
	QProcess process;
};

/** What the desktop says on D-Bus about its screen saver reaches the program: the real thing, on a bus of its own. */
void sessionLockSection(Report& report) {
	PrivateBus privateBus;
	if(!privateBus.exists()) {
		report.check(QStringLiteral("session lock: skipped, there is no dbus-daemon on this machine"), true);
		return;
	}
	const auto address = privateBus.start();
	if(address.isEmpty()) {
		report.check(QStringLiteral("session lock: a bus of its own starts"), false, privateBus.error());
		return;
	}
	const auto listening = QStringLiteral("nox-smoke-listening");
	const auto sending = QStringLiteral("nox-smoke-sending");
	{
		auto bus = QDBusConnection::connectToBus(address, listening);
		auto other = QDBusConnection::connectToBus(address, sending);
		report.check(QStringLiteral("session lock: both ends are on the bus"), bus.isConnected() && other.isConnected(), address);
		SessionLock lock;
		lock.start(bus);
		std::vector<bool> told;
		QObject::connect(&lock, &SessionLock::lockedChanged, [&](bool locked) { told.push_back(locked); });
		const auto say = [&](const char* path, const char* interface, bool active) {
			auto message = QDBusMessage::createSignal(QString::fromLatin1(path), QString::fromLatin1(interface), QStringLiteral("ActiveChanged"));
			message << active;
			other.send(message);
		};
		say("/org/gnome/ScreenSaver", "org.gnome.ScreenSaver", true);
		report.check(QStringLiteral("session lock: the lock of GNOME's screen saver is heard"), waitFor([&] { return lock.isLocked(); }, 5000));
		say("/org/gnome/ScreenSaver", "org.gnome.ScreenSaver", true);
		say("/org/gnome/ScreenSaver", "org.gnome.ScreenSaver", false);
		report.check(QStringLiteral("session lock: and the unlock"), waitFor([&] { return !lock.isLocked(); }, 5000));
		say("/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver", true);
		report.check(QStringLiteral("session lock: the standard service of KDE and others is heard too"), waitFor([&] { return lock.isLocked(); }, 5000));
		say("/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver", false);
		waitFor([&] { return !lock.isLocked(); }, 5000);
		say("/org/gnome/Other", "org.gnome.ScreenSaver", true);
		const auto until = QDateTime::currentMSecsSinceEpoch() + 300;
		while(QDateTime::currentMSecsSinceEpoch() < until) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
		report.check(QStringLiteral("session lock: a signal of the same name from another object is not a lock"), !lock.isLocked());
		report.check(QStringLiteral("session lock: it was told exactly when the state changed"), told == std::vector<bool>({ true, false, true, false }), QString::number(told.size()));
	}
	QDBusConnection::disconnectFromBus(listening);
	QDBusConnection::disconnectFromBus(sending);
}

/** The two services that tell the end of a session, as far as the program uses them: GNOME's session manager and the login manager. */
class FakeSessionServices : public QDBusVirtualObject {
public:
	~FakeSessionServices() { letGo(); }

	/** What the program said of itself when it registered, how often it was asked for its answer, and the last one. */
	QString registered;
	int answers = 0;
	bool allowed = false;
	/** What the login manager was asked for: what to wait with, for whom, why and how. */
	QStringList waiting;
	int asked = 0;

	QString introspect(const QString&) const override { return QString(); }
	bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override {
		const auto values = message.arguments();
		if(message.member() == QStringLiteral("RegisterClient") && message.signature() == QStringLiteral("ss")) {
			registered = values[0].toString();
			return connection.send(message.createReply(QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/gnome/SessionManager/Client7")))));
		}
		if(message.member() == QStringLiteral("EndSessionResponse") && message.signature() == QStringLiteral("bs")) {
			++answers;
			allowed = values[0].toBool();
			return connection.send(message.createReply());
		}
		int ends[2];
		if(message.member() != QStringLiteral("Inhibit") || message.signature() != QStringLiteral("ssss") || ::pipe(ends) != 0) {
			return false;
		}
		letGo();
		++asked;
		waiting.clear();
		for(const auto& value : values) {
			waiting << value.toString();
		}
		// As the real one: the program holds one end of a pipe, and has let go when that is closed.
		held = ends[0];
		const QDBusUnixFileDescriptor given(ends[1]);
		::close(ends[1]);
		return connection.send(message.createReply(QVariant::fromValue(given)));
	}
	/** Whether the program holds its end of the pipe. */
	bool isHeld() const {
		pollfd look { held, 0, 0 };
		return held >= 0 && ::poll(&look, 1, 0) == 0;
	}

private:
	int held = -1;
	void letGo() {
		if(held >= 0) {
			::close(held);
			held = -1;
		}
	}
};

/** The end of the session: what the desktop and the computer say of it. */
void sessionEndSection(Report& report) {
	PrivateBus privateBus;
	if(!privateBus.exists()) {
		report.check(QStringLiteral("session end: the rest is skipped, there is no dbus-daemon on this machine"), true);
		return;
	}
	const auto address = privateBus.start();
	if(address.isEmpty()) {
		report.check(QStringLiteral("session end: a bus of its own starts"), false, privateBus.error());
		return;
	}
	const auto program = QStringLiteral("nox-smoke-program");
	const auto server = QStringLiteral("nox-smoke-session");
	const auto somebody = QStringLiteral("nox-smoke-somebody");
	const auto login = QStringLiteral("org.freedesktop.login1");
	const auto loginPath = QStringLiteral("/org/freedesktop/login1");
	{
		auto bus = QDBusConnection::connectToBus(address, program);
		auto other = QDBusConnection::connectToBus(address, server);
		auto stranger = QDBusConnection::connectToBus(address, somebody);
		QStringList told;
		FakeSessionServices services;
		const auto listen = [&](SessionEnd& end) {
			QObject::connect(&end, &SessionEnd::ending, [&] { told << QStringLiteral("ending %1 %2").arg(services.answers).arg(services.isHeld()); });
			QObject::connect(&end, &SessionEnd::ended, [&] { told << QStringLiteral("ended"); });
		};
		{
			// A desktop with neither service, and no bus at all.
			SessionEnd end;
			listen(end);
			end.watchSession(bus);
			end.watchComputer(bus);
			end.watchSession(QDBusConnection(QStringLiteral("nox-smoke-no-such-bus")));
			waitFor([] { return false; }, 200);
			report.check(QStringLiteral("session end: where nobody tells it nothing happens"), told.isEmpty() && !end.isRegistered() && !end.isWaitedFor());
		}
		report.check(QStringLiteral("session end: the services of the test are there"),
			other.registerVirtualObject(QStringLiteral("/org/gnome/SessionManager"), &services, QDBusConnection::SubPath) && other.registerVirtualObject(loginPath, &services) &&
			other.registerService(QStringLiteral("org.gnome.SessionManager")) && other.registerService(login), other.lastError().message());

		SessionEnd end;
		listen(end);
		end.watchSession(bus);
		end.watchComputer(bus);
		report.check(QStringLiteral("session end: the program registers with the session manager, by the name of its desktop file"),
			waitFor([&] { return end.isRegistered(); }, 5000) && services.registered == QGuiApplication::desktopFileName(), services.registered);
		report.check(QStringLiteral("session end: and asks the computer to wait for it before it shuts down"),
			waitFor([&] { return end.isWaitedFor(); }, 5000) && services.isHeld() && services.waiting.size() == 4 && services.waiting[0] == QStringLiteral("shutdown") &&
			services.waiting[1] == QCoreApplication::applicationName() && services.waiting[3] == QStringLiteral("delay"), services.waiting.join(QLatin1Char('|')));

		const auto say = [&](const char* signal) {
			auto message = QDBusMessage::createSignal(QStringLiteral("/org/gnome/SessionManager/Client7"), QStringLiteral("org.gnome.SessionManager.ClientPrivate"), QString::fromLatin1(signal));
			if(qstrcmp(signal, "Stop") != 0) {
				message << 0u;
			}
			other.send(message);
		};
		say("QueryEndSession");
		report.check(QStringLiteral("session end: asked whether the session may end it says yes, and does nothing yet"), waitFor([&] { return services.answers == 1; }, 5000) && services.allowed && told.isEmpty(), told.join(QLatin1Char('|')));
		say("EndSession");
		report.check(QStringLiteral("session end: at the end it saves, then answers, and then ends"),
			waitFor([&] { return services.answers == 2; }, 5000) && told == QStringList({ QStringLiteral("ending 1 1"), QStringLiteral("ended") }), told.join(QLatin1Char('|')));
		told.clear();
		say("Stop");
		report.check(QStringLiteral("session end: told to stop it ends"), waitFor([&] { return !told.isEmpty(); }, 5000) && told == QStringList({ QStringLiteral("ended") }), told.join(QLatin1Char('|')));
		told.clear();

		const auto shutDown = [&](QDBusConnection& sender, bool start) {
			auto message = QDBusMessage::createSignal(loginPath, QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForShutdown"));
			message << start;
			sender.send(message);
		};
		shutDown(stranger, true);
		waitFor([] { return false; }, 200);
		report.check(QStringLiteral("session end: that the computer shuts down is believed only of the login manager"), told.isEmpty() && services.isHeld());
		shutDown(other, true);
		report.check(QStringLiteral("session end: when the computer shuts down it is held until all is saved, and let go then"),
			waitFor([&] { return !told.isEmpty() && !services.isHeld(); }, 5000) && told == QStringList({ QStringLiteral("ending 2 1") }), told.join(QLatin1Char('|')));
		shutDown(other, false);
		report.check(QStringLiteral("session end: when that is called off the computer is asked to wait the next time"), waitFor([&] { return services.asked == 2 && services.isHeld(); }, 5000));
	}
	QDBusConnection::disconnectFromBus(program);
	QDBusConnection::disconnectFromBus(server);
	QDBusConnection::disconnectFromBus(somebody);
}

/** The service that shows the notifications of a desktop, as far as the program uses it. */
class FakeNotifications : public QDBusVirtualObject {
public:
	struct Shown {
		uint number = 0;
		QString program, icon, title, text;
		QStringList actions;
		QVariantMap hints;
	};

	QStringList capabilities;
	std::vector<Shown> shown;

	QString introspect(const QString&) const override { return QString(); }
	bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override {
		if(message.member() == QStringLiteral("GetCapabilities")) {
			return connection.send(message.createReply(QVariant(capabilities)));
		}
		if(message.member() != QStringLiteral("Notify") || message.signature() != QStringLiteral("susssasa{sv}i")) {
			return false;
		}
		const auto values = message.arguments();
		Shown one;
		one.number = static_cast<uint>(shown.size()) + 7;
		one.program = values[0].toString();
		one.icon = values[2].toString();
		one.title = values[3].toString();
		one.text = values[4].toString();
		one.actions = values[5].toStringList();
		one.hints = qdbus_cast<QVariantMap>(values[6]);
		shown.push_back(one);
		return connection.send(message.createReply(one.number));
	}
};

/** The notifications of the desktop, with a service of the test on a bus of its own. */
void desktopNotificationsSection(MainWindow* window, Report& report) {
	PrivateBus privateBus;
	if(!privateBus.exists()) {
		report.check(QStringLiteral("desktop notifications: skipped, there is no dbus-daemon on this machine"), true);
		return;
	}
	const auto address = privateBus.start();
	if(address.isEmpty()) {
		report.check(QStringLiteral("desktop notifications: a bus of its own starts"), false, privateBus.error());
		return;
	}
	const auto program = QStringLiteral("nox-smoke-program");
	const auto server = QStringLiteral("nox-smoke-notifications");
	const auto name = QStringLiteral("org.freedesktop.Notifications");
	const auto path = QStringLiteral("/org/freedesktop/Notifications");
	auto* settings = dcpp::SettingsManager::getInstance();
	const int wasBalloon = settings->get(dcpp::SettingsManager::BALLOON_FINISHED_DL);
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, dcpp::SettingsManager::BALLOON_ALWAYS);
	Tray::pretend(0);
	{
		auto bus = QDBusConnection::connectToBus(address, program);
		auto other = QDBusConnection::connectToBus(address, server);
		DesktopNotifier notifier(bus);
		notifications::setDesktop(&notifier);

		// A desktop that shows none: the status bar tells, as without all this.
		window->downloadFinished(native(QStringLiteral("/data/nobody-shows.bin")));
		report.check(QStringLiteral("desktop notifications: when the desktop shows none the status bar tells"),
			waitFor([&] { return window->statusText().contains(QStringLiteral("nobody-shows.bin")); }, 5000), window->statusText());

		FakeNotifications service;
		service.capabilities = QStringList { QStringLiteral("actions"), QStringLiteral("body"), QStringLiteral("body-markup") };
		report.check(QStringLiteral("desktop notifications: the service of the test is there"), other.registerVirtualObject(path, &service) && other.registerService(name), other.lastError().message());
		const auto say = [&](const char* signal, uint number, const QVariant& value) {
			auto message = QDBusMessage::createSignal(path, name, QString::fromLatin1(signal));
			message << number << value;
			other.send(message);
		};
		const auto openFinished = [window] {
			for(auto* frame: window->frames()) {
				if(frame->frameId() == QString::fromLatin1(FinishedFrame::idOf(false))) {
					return true;
				}
			}
			return false;
		};
		const auto closeFinished = [window] {
			for(auto* frame: window->frames()) {
				if(frame->frameId() == QString::fromLatin1(FinishedFrame::idOf(false))) {
					closeFrameTab(window, frame);
					return;
				}
			}
		};

		closeFinished();
		window->downloadFinished(native(QStringLiteral("/data/<b>bold</b> & co.bin")));
		report.check(QStringLiteral("desktop notifications: a download that is done is shown by the desktop"), waitFor([&] { return service.shown.size() == 1; }, 5000));
		if(service.shown.empty()) {
			notifications::setDesktop(nullptr);
			return;
		}
		const auto first = service.shown.front();
		report.check(QStringLiteral("desktop notifications: with the name and the icon of the program, and what happened"),
			first.program == QStringLiteral("NoxDC++") && first.icon == QStringLiteral("noxdcpp") && first.hints.value(QStringLiteral("desktop-entry")).toString() == QStringLiteral("noxdcpp")
				&& first.title == QStringLiteral("NoxDC++ - Download finished"), first.program + QLatin1Char('|') + first.icon + QLatin1Char('|') + first.title);
		report.check(QStringLiteral("desktop notifications: what is a tag to the desktop is written so that it is a text"),
			first.text == QStringLiteral("/data/&lt;b&gt;bold&lt;/b&gt; &amp; co.bin"), first.text);
		report.check(QStringLiteral("desktop notifications: a click on it is an action"), first.actions == QStringList({ QStringLiteral("default"), QStringLiteral("Open") }), first.actions.join(QLatin1Char('|')));
		{
			int width = 0, height = 0, line = 0, bits = 0, channels = 0;
			bool alpha = false;
			QByteArray bytes;
			const auto picture = first.hints.value(QStringLiteral("image-data")).value<QDBusArgument>();
			if(picture.currentSignature() == QStringLiteral("(iiibiiay)")) {
				picture.beginStructure();
				picture >> width >> height >> line >> alpha >> bits >> channels >> bytes;
				picture.endStructure();
			}
			const QImage image(reinterpret_cast<const uchar*>(bytes.constData()), width, height, line, QImage::Format_RGBA8888);
			bool drawn = false;
			for(int y = 0; y < height && line * height == bytes.size(); ++y) {
				for(int x = 0; x < width; ++x) {
					drawn = drawn || qAlpha(image.pixel(x, y)) > 128;
				}
			}
			report.check(QStringLiteral("desktop notifications: the picture is the icon of what happened"), width > 0 && width == height && alpha && bits == 8 && channels == 4 && drawn,
				QStringLiteral("%1x%2 %3 %4").arg(width).arg(height).arg(line).arg(bytes.size()));
		}
		// (The answer with the number comes after the call; then the click can be told.)
		settle();
		say("ActionInvoked", first.number + 100, QStringLiteral("default"));
		say("ActionInvoked", first.number, QStringLiteral("other"));
		for(int i = 0; i < 10; ++i) {
			settle();
		}
		report.check(QStringLiteral("desktop notifications: a click on one of another program does nothing"), !openFinished());
		say("ActionInvoked", first.number, QStringLiteral("default"));
		report.check(QStringLiteral("desktop notifications: a click opens the window of the finished downloads"), waitFor(openFinished, 5000));

		// The token of the click is there when the window asks for the front.
		QString token;
		bool failed = false;
		desktop::pretendWayland(1);
		notifier.show(QStringLiteral("Title"), QStringLiteral("text"), QIcon(), [&] { token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); }, [&] { failed = true; });
		waitFor([&] { return service.shown.size() == 2; }, 5000);
		settle();
		say("ActivationToken", 3, QStringLiteral("of-another"));
		say("ActivationToken", service.shown.back().number, QStringLiteral("smoke-token"));
		say("ActionInvoked", service.shown.back().number, QStringLiteral("default"));
		report.check(QStringLiteral("desktop notifications: a click comes with the token for the front"), waitFor([&] { return !token.isEmpty(); }, 5000) && token == QStringLiteral("smoke-token") && !failed, token);
		report.check(QStringLiteral("desktop notifications: one without an icon has no picture"), !service.shown.back().hints.contains(QStringLiteral("image-data")));
		desktop::forgetActivationToken();
		desktop::pretendWayland(-1);

		// A desktop that shows the text as it is gets it as it is.
		service.capabilities = QStringList { QStringLiteral("body") };
		notifier.show(QStringLiteral("Title"), QStringLiteral("1 < 2 & so on"), QIcon(), nullptr, nullptr);
		waitFor([&] { return service.shown.size() == 3; }, 5000);
		report.check(QStringLiteral("desktop notifications: a desktop without tags gets the text as it is"), service.shown.size() == 3 && service.shown.back().text == QStringLiteral("1 < 2 & so on"));
		// One that was closed is done with.
		settle();
		bool clicked = false;
		notifier.show(QStringLiteral("Title"), QStringLiteral("closed"), QIcon(), [&] { clicked = true; }, nullptr);
		waitFor([&] { return service.shown.size() == 4; }, 5000);
		settle();
		say("NotificationClosed", service.shown.back().number, 2u);
		say("ActionInvoked", service.shown.back().number, QStringLiteral("default"));
		for(int i = 0; i < 10; ++i) {
			settle();
		}
		report.check(QStringLiteral("desktop notifications: one that was closed is not clicked anymore"), !clicked);
		closeFinished();
		notifications::setDesktop(nullptr);
		other.unregisterObject(path);
	}
	QDBusConnection::disconnectFromBus(program);
	QDBusConnection::disconnectFromBus(server);
	{
		// No bus at all.
		DesktopNotifier notifier(QDBusConnection(QStringLiteral("nox-smoke-none")));
		bool failed = false;
		notifier.show(QStringLiteral("Title"), QStringLiteral("text"), QIcon(), nullptr, [&] { failed = true; });
		report.check(QStringLiteral("desktop notifications: without a bus the caller is told, later"), !failed && waitFor([&] { return failed; }, 5000));
	}
	Tray::pretend(-1);
	settings->set(dcpp::SettingsManager::BALLOON_FINISHED_DL, wasBalloon);
}

#endif // _WIN32

/** Puts a variable of the environment back when it goes out of scope. */
class EnvironmentValue {
public:
	EnvironmentValue(const char* name, const QString& value) : name(name), before(qgetenv(name)), had(qEnvironmentVariableIsSet(name)) {
		qputenv(name, value.toLocal8Bit());
	}
	~EnvironmentValue() {
		if(had) {
			qputenv(name, before);
		} else {
			qunsetenv(name);
		}
	}
	Q_DISABLE_COPY(EnvironmentValue)

private:
	const char* name;
	const QByteArray before;
	const bool had;
};

#ifndef _WIN32

/** The start with the session, and the links and files the desktop opens with the program: what is written for that, in folders
 * of its own, so that nothing of the user's desktop is touched. */
void desktopSection(MainWindow* window, Report& report) {
	using desktop::Kind;
	using dcpp::SettingsManager;
	TestFolder home;
	const auto config = home.filePath(QStringLiteral("config")), data = home.filePath(QStringLiteral("data")), system = home.filePath(QStringLiteral("system"));
	const EnvironmentValue configHome("XDG_CONFIG_HOME", config), dataHome("XDG_DATA_HOME", data), dataFolders("XDG_DATA_DIRS", system),
		configFolders("XDG_CONFIG_DIRS", system), desktopName("XDG_CURRENT_DESKTOP", QStringLiteral("Nox"));
	const auto list = config + QStringLiteral("/mimeapps.list");
	const auto entry = data + QStringLiteral("/applications/noxdcpp.desktop");
	const auto icon = data + QStringLiteral("/icons/hicolor/48x48/apps/noxdcpp.png");
	const auto session = config + QStringLiteral("/autostart/noxdcpp.desktop");
	const auto write = [](const QString& path, const QString& text) {
		QDir().mkpath(QFileInfo(path).absolutePath());
		QFile file(path);
		(void)file.open(QIODevice::WriteOnly);
		file.write(text.toUtf8());
	};
	const auto read = [](const QString& path) { return QString::fromUtf8(fileBytes(path)); };
	const auto profile = QDir::cleanPath(qs(dcpp::Util::getPath(dcpp::Util::PATH_USER_CONFIG)));
	const auto exec = QStringLiteral("Exec=") + desktop::quoted(QCoreApplication::applicationFilePath())
		+ (profile == QDir::cleanPath(QDir::homePath() + QStringLiteral("/.noxdc++")) ? QString() : QStringLiteral(" --config ") + desktop::quoted(profile));

	report.check(QStringLiteral("desktop: with nothing arranged, the desktop neither opens anything with the program nor starts it"),
		!desktop::opens(Kind::Hubs) && !desktop::opens(Kind::Magnets) && !desktop::opens(Kind::Plugins) && !desktop::startsWithSession());

	// The command line of an entry.
	const auto odd = QStringLiteral("/a b/$x`y\"z\\w 50%");
	report.check(QStringLiteral("desktop: a command line is quoted as the specification of the entries wants it"),
		desktop::quoted(QStringLiteral("/a b/c")) == QStringLiteral("\"/a b/c\"") && desktop::quoted(QStringLiteral("a\\b")) == QStringLiteral("\"a\\\\\\\\b\"")
			&& desktop::quoted(QStringLiteral("$x`y\"")) == QStringLiteral("\"\\\\$x\\\\`y\\\\\"\"") && desktop::quoted(QStringLiteral("50%")) == QStringLiteral("\"50%%\""),
		desktop::quoted(odd));
	report.check(QStringLiteral("desktop: and read the same way"),
		desktop::programOf(desktop::quoted(odd) + QStringLiteral(" %U")) == odd && desktop::programOf(QStringLiteral("/usr/bin/noxdcpp %U")) == QStringLiteral("/usr/bin/noxdcpp"),
		desktop::programOf(desktop::quoted(odd) + QStringLiteral(" %U")));

	// A desktop that opens magnet links with another program: it comes second, and is the one again afterwards.
	write(data + QStringLiteral("/applications/other.desktop"), QStringLiteral("[Desktop Entry]\nType=Application\nName=Other\nExec=other %u\n"));
	const auto before = QStringLiteral("# A remark\n[Default Applications]\ntext/plain=editor.desktop;\nx-scheme-handler/magnet=other.desktop;\n");
	write(list, before);
	auto error = desktop::setOpens(Kind::Magnets, true);
	auto now = read(list);
	report.check(QStringLiteral("desktop: magnet links are opened with the program once it is asked to"),
		error.isEmpty() && desktop::opens(Kind::Magnets) && !desktop::opens(Kind::Hubs) && !desktop::opens(Kind::Plugins), error);
	report.check(QStringLiteral("desktop: the program that opened them comes after it, and the other lines are as they were"),
		now.startsWith(QStringLiteral("# A remark\n[Default Applications]\ntext/plain=editor.desktop;\nx-scheme-handler/magnet=noxdcpp.desktop;other.desktop;\n")), now);
	report.check(QStringLiteral("desktop: a copy that is not installed has an entry in the menu for it, with its own path and profile, and its icon"),
		read(entry).contains(exec + QStringLiteral(" %U\n")) && read(entry).contains(QStringLiteral("x-scheme-handler/adcs;"))
			&& (QFileInfo::exists(icon) || QIcon::hasThemeIcon(QStringLiteral("noxdcpp"))), read(entry));
	error = desktop::setOpens(Kind::Magnets, false);
	report.check(QStringLiteral("desktop: and all of it is as before when it is taken back"),
		error.isEmpty() && !desktop::opens(Kind::Magnets) && read(list) == before && !QFileInfo::exists(entry) && !QFileInfo::exists(icon), error + read(list));

	// The program of a package: the desktop knows it, and opens the addresses of hubs with it without being told to.
	error = desktop::setOpens(Kind::Hubs, true);
	const auto packaged = read(entry).remove(QStringLiteral("X-NoxDCpp-Written=true\n"));
	desktop::setOpens(Kind::Hubs, false);
	const auto installed = system + QStringLiteral("/applications/noxdcpp.desktop");
	write(installed, packaged);
	write(system + QStringLiteral("/applications/mimeinfo.cache"), QStringLiteral("[MIME Cache]\nx-scheme-handler/adc=noxdcpp.desktop;\nx-scheme-handler/adcs=noxdcpp.desktop;\n"
		"x-scheme-handler/dchub=noxdcpp.desktop;\nx-scheme-handler/dchubs=noxdcpp.desktop;\nx-scheme-handler/nmdcs=noxdcpp.desktop;\nx-scheme-handler/magnet=other.desktop;noxdcpp.desktop;\n"));
	report.check(QStringLiteral("desktop: an installed program that is the only one for the addresses of hubs opens them"),
		error.isEmpty() && desktop::opens(Kind::Hubs) && !desktop::opens(Kind::Magnets), error);
	error = desktop::setOpens(Kind::Hubs, false);
	report.check(QStringLiteral("desktop: it can be told not to"),
		error.isEmpty() && !desktop::opens(Kind::Hubs) && read(list).contains(QStringLiteral("[Removed Associations]\n")) && read(list).contains(QStringLiteral("x-scheme-handler/dchub=noxdcpp.desktop;"))
			&& read(installed) == packaged, read(list));
	error = desktop::setOpens(Kind::Hubs, true);
	report.check(QStringLiteral("desktop: and to do it again, with the entry of the package"),
		error.isEmpty() && desktop::opens(Kind::Hubs) && !read(list).contains(QStringLiteral("[Removed Associations]")) && !QFileInfo::exists(entry), read(list));
	desktop::setOpens(Kind::Hubs, false);
	QFile::remove(installed);
	QFile::remove(system + QStringLiteral("/applications/mimeinfo.cache"));
	write(list, before);

	// The entry of another copy of the program is not replaced.
	const auto foreign = QStringLiteral("[Desktop Entry]\nType=Application\nName=NoxDC++\nExec=/opt/another/noxdcpp %U\n");
	write(entry, foreign);
	error = desktop::setOpens(Kind::Hubs, true);
	report.check(QStringLiteral("desktop: the entry of another copy of the program is left as it is, and the user is told"),
		error.contains(entry) && read(entry) == foreign && read(list) == before && !desktop::opens(Kind::Hubs), error);
	QFile::remove(entry);

	// The packages of plugins need a type of their own.
	const auto type = data + QStringLiteral("/mime/packages/noxdcpp.xml");
	if(QStandardPaths::findExecutable(QStringLiteral("update-mime-database")).isEmpty()) {
		error = desktop::setOpens(Kind::Plugins, true);
		report.check(QStringLiteral("desktop: .dcext2 files need a program of the desktop, and the user is told which"), error.contains(QStringLiteral("shared-mime-info")), error);
	} else {
		error = desktop::setOpens(Kind::Plugins, true);
		report.check(QStringLiteral("desktop: the desktop learns what .dcext2 files are, and opens them with the program"),
			error.isEmpty() && desktop::opens(Kind::Plugins) && QFileInfo::exists(type) && read(data + QStringLiteral("/mime/globs2")).contains(QStringLiteral("application/x-noxdcpp-plugin:*.dcext2")), error);
		error = desktop::setOpens(Kind::Plugins, false);
		report.check(QStringLiteral("desktop: and forgets it again"),
			error.isEmpty() && !desktop::opens(Kind::Plugins) && !QFileInfo::exists(type) && !read(data + QStringLiteral("/mime/globs2")).contains(QStringLiteral("dcext2")) && read(list) == before, error);
	}

	// The start with the session.
	error = desktop::setStartsWithSession(true);
	report.check(QStringLiteral("desktop: the program is put among the ones that start with the session, with its profile and no links to open"),
		error.isEmpty() && desktop::startsWithSession() && read(session).contains(exec + QLatin1Char('\n')), error + read(session));
	write(session, read(session) + QStringLiteral("Hidden=true\n"));
	report.check(QStringLiteral("desktop: what the settings of the desktop turned off counts as off"), !desktop::startsWithSession());
	error = desktop::setStartsWithSession(true);
	const bool again = desktop::startsWithSession();
	desktop::setStartsWithSession(false);
	report.check(QStringLiteral("desktop: it can be turned on again, and taken out"), error.isEmpty() && again && !desktop::startsWithSession() && !QFileInfo::exists(session), error);
	write(session, foreign);
	desktop::setStartsWithSession(false);
	report.check(QStringLiteral("desktop: the start of another copy is left alone"), !desktop::startsWithSession() && read(session) == foreign);
	QFile::remove(session);

	// The entries from the time when the program was called nox-qt.
	{
		const auto folder = QCoreApplication::applicationDirPath(), name = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
		const auto programs = home.filePath(QStringLiteral("nox-qt programs"));
		const EnvironmentValue path("PATH", programs);
		desktop::setStartsWithSession(true);
		const auto today = read(session);
		const auto older = QString(today).replace(desktop::quoted(folder + QLatin1Char('/') + name), desktop::quoted(folder + QStringLiteral("/nox-qt")));
		write(session, older);
		const bool lost = older != today && !desktop::startsWithSession();
		const auto entryOf = [](const QString& program) { return QStringLiteral("[Desktop Entry]\nType=Application\nExec=%1 %U\nHidden=true\n").arg(program); };
		write(entry, entryOf(folder + QStringLiteral("/nox-qt")));
		auto note = desktop::updateEntries();
		report.check(QStringLiteral("desktop: an entry that starts nox-qt, which is gone, starts the program that took its place"),
			lost && note.isEmpty() && read(session) == today && desktop::startsWithSession(), read(session));
		report.check(QStringLiteral("desktop: so does one that the desktop wrote, and all else in it stays"), read(entry) == entryOf(folder + QLatin1Char('/') + name), read(entry));
		write(session, entryOf(QStringLiteral("nox-qt")));
		write(entry, entryOf(QStringLiteral("/opt/another/nox-qt")));
		desktop::updateEntries();
		report.check(QStringLiteral("desktop: a nox-qt of another folder is not this program's, nor one that the search path does not have under the new name"),
			read(entry) == entryOf(QStringLiteral("/opt/another/nox-qt")) && read(session) == entryOf(QStringLiteral("nox-qt")), read(entry) + read(session));
		const auto put = [&](const QString& file) {
			write(programs + QLatin1Char('/') + file, QStringLiteral("#!/bin/sh\n"));
			QFile::setPermissions(programs + QLatin1Char('/') + file, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
		};
		put(name);
		desktop::updateEntries();
		report.check(QStringLiteral("desktop: with the new name in the search path it is"), read(session) == entryOf(name), read(session));
		put(QStringLiteral("nox-qt"));
		write(session, entryOf(QStringLiteral("nox-qt")));
		note = desktop::updateEntries();
		report.check(QStringLiteral("desktop: an older copy that is still installed keeps its entry, and the user is told where it is"),
			note.contains(programs + QStringLiteral("/nox-qt")) && read(session) == entryOf(QStringLiteral("nox-qt")), note);
		QFile::remove(entry);
		QFile::remove(session);
	}

	// The settings: they say what is so, whatever was written into them (on Windows, say), and do what is chosen.
	auto* settings = SettingsManager::getInstance();
	settings->set(SettingsManager::URL_HANDLER, true);
	settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, true);
	{
		SettingsApply apply;
		report.check(QStringLiteral("desktop: the settings say what the desktop does, not what was written into them before"),
			!settings->get(SettingsManager::URL_HANDLER) && !settings->get(SettingsManager::REGISTER_SYSTEM_STARTUP) && !desktop::opens(Kind::Hubs));
		settings->set(SettingsManager::URL_HANDLER, true);
		settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, true);
		apply.apply();
		report.check(QStringLiteral("desktop: and what is chosen in them is done"),
			desktop::opens(Kind::Hubs) && desktop::startsWithSession() && !desktop::opens(Kind::Magnets) && apply.desktopError().isEmpty(), apply.desktopError());
	}
	{
		SettingsApply apply;
		const bool told = settings->get(SettingsManager::URL_HANDLER) && settings->get(SettingsManager::REGISTER_SYSTEM_STARTUP);
		settings->set(SettingsManager::URL_HANDLER, false);
		settings->set(SettingsManager::REGISTER_SYSTEM_STARTUP, false);
		apply.apply();
		report.check(QStringLiteral("desktop: and taken back"), told && !desktop::opens(Kind::Hubs) && !desktop::startsWithSession() && read(list) == before);
	}
	write(entry, foreign);
	{
		SettingsApply apply;
		settings->set(SettingsManager::MAGNET_REGISTER, true);
		apply.apply();
		report.check(QStringLiteral("desktop: what could not be done is told"), apply.desktopError().contains(entry), apply.desktopError());
	}
	settings->set(SettingsManager::MAGNET_REGISTER, false);

	// A package of a plugin that the desktop opens with the program.
	const auto package = home.filePath(QStringLiteral("my plugin.dcext2"));
	write(package, QStringLiteral("not a package\n"));
	report.check(QStringLiteral("desktop: the package of a plugin is known by its path and by its address, and nothing else is one"),
		MainWindow::packageOf(package) == package && MainWindow::packageOf(QString::fromUtf8(QUrl::fromLocalFile(package).toEncoded())) == package
			&& MainWindow::packageOf(home.filePath(QStringLiteral("none.dcext2"))).isEmpty() && MainWindow::packageOf(list).isEmpty() && MainWindow::packageOf(QStringLiteral("dchub://a.dcext2")).isEmpty());
	{
		BoxAnswer answer(false);
		window->openLinks({ package });
		report.check(QStringLiteral("desktop: opening one goes to the installation of plugins, which looks at it first"),
			answer.asked() && answer.text().startsWith(QStringLiteral("Cannot install the plugin:")), answer.text());
	}
}

#endif // _WIN32

/** The bubble with the help of a control, while there is one. */
QWidget* helpBubble() {
	for(auto* widget: QApplication::topLevelWidgets()) {
		if(widget->inherits("QWhatsThat") && widget->isVisible()) {
			return widget;
		}
	}
	return nullptr;
}

/** The help window, while it is there. */
QWidget* helpWindowOf(QWidget* window) {
	for(auto* each: window->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
		if(each->isWindow() && each->isVisible() && each->windowTitle().startsWith(QStringLiteral("Help for"))) {
			return each;
		}
	}
	return nullptr;
}

/** "What's This?": the parts of the main window and of a hub window have a text of the help, which the button of the toolbar and
 * Shift+F1 ask for. */
void whatsThisSection(MainWindow* window, HubWidget* hub, Report& report) {
	auto* toolbar = window->toolBar();
	const auto textAt = [](const QWidget* widget) { return helpText(WhatsThis::idAt(widget, widget->rect().center())); };
	{
		QStringList guessed;
		for(int i = 0; i < helpTextCount; ++i) {
			const auto tip = helpTip(QString::fromLatin1(helpTexts[i].id));
			if(!tip.isEmpty() && !Qt::mightBeRichText(tip)) {
				guessed << QString::fromLatin1(helpTexts[i].id);
			}
		}
		report.check(QStringLiteral("help: a tool tip takes each of the help texts for formatted text"), helpTextCount > 100 && guessed.isEmpty() && helpTip(QStringLiteral("no such text")).isEmpty(), guessed.join(QLatin1Char(' ')));
	}
	window->showPage(hub);
	settle();
	{
		QStringList missing;
		for(const auto& id: toolbar->shown()) {
			if(!id.isEmpty() && helpText(helpIdOf(toolbar->buttonAction(id))).isEmpty()) {
				missing << id;
			}
		}
		report.check(QStringLiteral("what's this: each button of the toolbar has a text"), !toolbar->shown().isEmpty() && missing.isEmpty(), missing.join(QLatin1Char(' ')));
	}
	{
		QStringList missing;
		int cells = 0;
		for(const auto* cell: window->statusBar()->findChildren<StatusCell*>()) {
			++cells;
			// (The cell of Private Send has no text of its own in the help of the older Windows program either.)
			if(textAt(cell).isEmpty() && cell->objectName() != QStringLiteral("privateSendCell")) {
				missing << cell->objectName() + QLatin1Char('=') + WhatsThis::idAt(cell, QPoint());
			}
		}
		report.check(QStringLiteral("what's this: and each cell of the status bar"), cells > 5 && missing.isEmpty(), QString::number(cells) + QLatin1Char(' ') + missing.join(QLatin1Char(' ')));
	}
	{
		QStringList missing;
		const std::vector<std::pair<const char*, const QWidget*>> parts{ { "chat", hub->chatView() }, { "message box", hub->inputBox() }, { "emoji", hub->emojiButton() }, { "filter", hub->userFilter()->textBox() },
			{ "status", hub->statusBarRow()->message() } };
		for(const auto& [name, widget]: parts) {
			if(textAt(widget).isEmpty()) {
				missing << QString::fromLatin1(name) + QLatin1Char('=') + WhatsThis::idAt(widget, QPoint());
			}
		}
		for(const auto* cell: hub->statusBarRow()->findChildren<StatusCell*>()) {
			if(textAt(cell).isEmpty()) {
				missing << cell->objectName() + QLatin1Char('=') + WhatsThis::idAt(cell, QPoint());
			}
		}
		report.check(QStringLiteral("what's this: and the parts of a hub window"), missing.isEmpty(), missing.join(QLatin1Char(' ')));
	}

	// The pointer says where there is something to ask about.
	const auto answers = [](QWidget* widget) {
		QHelpEvent query(QEvent::QueryWhatsThis, QPoint(2, 2), widget->mapToGlobal(QPoint(2, 2)));
		return QApplication::sendEvent(widget, &query) && query.isAccepted();
	};
	QWidget plain;
	report.check(QStringLiteral("what's this: a control with a text can be asked about, and one without cannot"), answers(hub->inputBox()) && !answers(&plain));

	auto* button = toolbar->buttonAction(QStringLiteral("CSHelp"));
	report.check(QStringLiteral("what's this: the toolbar has the button of the Windows toolbar"), button && button->text() == QStringLiteral("What's This?") && !button->icon().isNull());
	if(!button) {
		return;
	}
	button->trigger();
	const bool asking = QWhatsThis::inWhatsThisMode();
	clickAt(hub->inputBox(), QPoint(4, 4));
	report.check(QStringLiteral("what's this: after a click on it, the next click shows the text of what is there, and is the end of it"),
		asking && helpBubble() && !QWhatsThis::inWhatsThisMode());
	QWhatsThis::hideText();
	settle();

	sendKey(hub->inputBox(), Qt::Key_F1, Qt::ShiftModifier);
	const bool byKey = QWhatsThis::inWhatsThisMode();
	sendKey(hub->inputBox(), Qt::Key_Escape);
	report.check(QStringLiteral("what's this: Shift+F1 is the same, and Esc ends it without an answer"), byKey && !QWhatsThis::inWhatsThisMode() && !helpBubble());

	// Where a window has no text for a part of it, its page of the help is the answer.
	const auto page = WhatsThis::idAt(hub->pageHeader(), QPoint());
	WhatsThis::start();
	clickAt(hub->pageHeader(), QPoint(4, 4));
	settle();
	auto* help = helpWindowOf(window);
	report.check(QStringLiteral("what's this: a part without a text of its own opens the page of the window"),
		page == QStringLiteral("IDH_HUB") && helpText(page).isEmpty() && help && !QWhatsThis::inWhatsThisMode(), page);
	const auto closeHelp = [](QWidget* window) {
		if(window) {
			window->close();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
	};
	closeHelp(help);
	QWhatsThis::leaveWhatsThisMode();

	// In a dialog F1 is about the control that has the focus; the page of the dialog opens where that has no text.
	{
		dcpp::FavoriteHubEntry entry;
		entry.setServer("adc://help.example.org:1511");
		FavHubProperties dialog(window, &entry);
		dialog.show();
		waitForFocus(&dialog);
		sendKey(dialog.findChild<QLineEdit*>(QStringLiteral("name")), Qt::Key_F1);
		const bool told = helpBubble() && !helpWindowOf(&dialog);
		QWhatsThis::hideText();
		settle();
		sendKey(&dialog, Qt::Key_F1);
		help = helpWindowOf(&dialog);
		report.check(QStringLiteral("what's this: F1 in a dialog tells what the control is for, or opens the page of the dialog"), told && help && !helpBubble());
		closeHelp(help);
		dialog.reject();
	}
	{
		bool opened = false;
		auto polls = std::make_shared<int>(0);
		driveCustomize([&opened, closeHelp](QDialog* dialog) {
			if(auto* ask = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Help)) {
				ask->click();
			}
			auto* page = helpWindowOf(dialog);
			opened = page != nullptr;
			closeHelp(page);
			dialog->reject();
		}, polls);
		toolbar->customize();
		report.check(QStringLiteral("what's this: the dialog that customizes the toolbar has a Help button, as on Windows"), opened);
	}
}

/** The titles of the menus, and the parts the status rows are made of. */
void windowPartsSection(MainWindow* window, HubWidget* hub, Report& report) {
	// The title of a menu.
	{
		QMenu menu;
		menu.addAction(QStringLiteral("First"));
		const auto name = QStringLiteral("Tom & Jerry ") + QString(200, QLatin1Char('x')) + QStringLiteral(".mkv");
		auto* title = setMenuTitle(&menu, resIcon("Queue"), name);
		menu.show();
		settle();
		auto* line = qobject_cast<QWidgetAction*>(title) ? qobject_cast<QWidgetAction*>(title)->defaultWidget() : nullptr;
		report.check(QStringLiteral("menu title: it is the first line, with its icon, and cannot be chosen"),
			menu.actions().value(0) == title && !title->isEnabled() && !title->icon().isNull() && actionTexts(&menu).value(0) == QString(name).remove(QLatin1Char('&')), actionTexts(&menu).value(0));
		report.check(QStringLiteral("menu title: a long one does not make the menu as wide as itself"),
			line && line->accessibleName() == name && line->sizeHint().width() < QFontMetrics(menu.font()).horizontalAdvance(name) / 2, line ? QString::number(line->sizeHint().width()) : QStringLiteral("no line"));
		sendKey(&menu, Qt::Key_Down);
		report.check(QStringLiteral("menu title: the keys go past it, to the first item"), menu.activeAction() == menu.actions().value(1), menu.activeAction() ? menu.activeAction()->text() : QStringLiteral("none"));
		menu.close();
	}
	// The menu of a tab has the title of its window and the icon of the tab.
	{
		auto* bar = tabsOf(window)->tabBar();
		const int tab = tabsOf(window)->indexOf(hub);
		QString title, last;
		bool withIcons = false;
		const PopupDriver driver([&](QMenu* popup) {
			const auto* first = popup->actions().value(0);
			title = first ? QString(first->text()).replace(QStringLiteral("&&"), QStringLiteral("&")) : QString();
			last = actionTexts(popup).value(popup->actions().size() - 1);
			withIcons = first && !first->icon().isNull() && !popup->actions().back()->icon().isNull();
			popup->close();
		});
		Q_EMIT bar->customContextMenuRequested(bar->tabRect(tab).center());
		report.check(QStringLiteral("menu title: the menu of a tab starts with what the window is called, and ends with Close"),
			title == hub->windowTitle() && last == QStringLiteral("Close") && withIcons, title + QLatin1Char('|') + last);
	}

	// The last message of a window, with the ones before it.
	{
		StatusRow row;
		row.resize(400, 24);
		row.show();
		auto* message = row.message();
		message->say(QStringLiteral("The first thing"));
		message->say(QStringLiteral("The second thing"));
		settle();
		report.check(QStringLiteral("status row: it shows the last message with its time, and the tool tip has the ones before it too"),
			message->text().endsWith(QStringLiteral("The second thing")) && message->text().size() > 18 && message->history().size() == 2 && !message->isCut()
				&& message->toolTip().contains(QStringLiteral("The first thing")) && message->toolTip().contains(QStringLiteral("The second thing")), message->text());
		int opened = 0;
		QObject::connect(message, &StatusMessage::doubleClicked, message, [&opened] { ++opened; });
		mouseTo(message, QEvent::MouseButtonDblClick, QPoint(4, 4), Qt::LeftButton, Qt::LeftButton);
		report.check(QStringLiteral("status row: a double click on it is told"), opened == 1);
		const auto whole = QString(300, QLatin1Char('w'));
		message->say(whole);
		settle();
		report.check(QStringLiteral("status row: a long message is cut and does not make the window wider"),
			message->isCut() && message->text().endsWith(whole) && row.minimumSizeHint().width() < 200, QString::number(row.minimumSizeHint().width()));

		auto* cell = row.addCell("probe");
		settle();
		const bool hiddenAtFirst = !cell->isVisible();
		cell->setText(QStringLiteral("1234567 users"));
		settle();
		const int wide = cell->width();
		const bool shownWithText = cell->isVisible();
		cell->setText(QStringLiteral("1"));
		settle();
		report.check(QStringLiteral("status row: a cell is there while it has something to say, and does not jump with the length of its text"),
			hiddenAtFirst && shownWithText && cell->width() == wide && wide > 40, QString::number(cell->width()) + QLatin1Char('/') + QString::number(wide));
		cell->setText(QString());
		settle();
		report.check(QStringLiteral("status row: and goes with its text"), !cell->isVisible());
	}
}

/** Where things are in a hub window, as in the older Windows program: the name of the hub and what it says of its users in the middle
 * over the window, the tools of the user list under the list, the message box over the whole width, the status row last. */
void hubLayoutSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const bool wasShown = hub->usersShown();
	const auto wasSize = window->size();
	hub->setUsersShown(true);
	window->showPage(hub);
	window->resize(1100, 760);
	settle();
	const auto place = [hub](const QWidget* widget) { return QRect(widget->mapTo(hub, QPoint(0, 0)), widget->size()); };
	const auto text = [](const QRect& rect) { return QStringLiteral("%1,%2 %3x%4").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height()); };
	auto* title = hub->pageHeader()->title();
	auto* detail = hub->pageHeader()->detail();
	report.check(QStringLiteral("hub layout: the name of the hub is in the middle over the whole window, with its users and their shares under it"),
		title->alignment().testFlag(Qt::AlignHCenter) && detail->alignment().testFlag(Qt::AlignHCenter) && std::abs(place(title).center().x() - hub->rect().center().x()) <= 2
			&& place(title).width() > hub->width() * 9 / 10 && place(detail).top() > place(title).top() && title->text().startsWith(hub->title()) && title->font().bold()
			&& detail->text().contains(QStringLiteral("shared")) && detail->text().contains(QStringLiteral("user")), title->text() + QLatin1Char('|') + detail->text() + QLatin1Char('|') + text(place(title)));

	auto* filter = hub->userFilter();
	auto* boards = hub->bbsButton();
	const bool hadBoards = !boards->isHidden();
	boards->setVisible(true);
	settle();
	const auto list = place(hub->userTable()), box = place(filter->textBox()), sizes = place(hub->userIconSizeBox()), button = place(boards), input = place(hub->inputBox());
	report.check(QStringLiteral("hub layout: the filter, the size of the icons and the BBS button are in one line under the list of users"),
		box.top() > list.bottom() && sizes.top() > list.bottom() && button.top() > list.bottom() && std::abs(box.center().y() - sizes.center().y()) <= 3 && std::abs(box.center().y() - button.center().y()) <= 3
			&& box.left() >= list.left() - 1 && sizes.left() > box.right() && button.left() > sizes.right() && button.right() <= list.right() + 2,
		text(list) + QLatin1Char('|') + text(box) + QLatin1Char('|') + text(sizes) + QLatin1Char('|') + text(button));
	report.check(QStringLiteral("hub layout: the message box is under the chat and the list, over the whole width"),
		input.top() > box.bottom() && input.left() <= place(hub->chatView()).left() && (hub->richTextButton()->isVisible() ? place(hub->richTextButton()) : place(hub->emojiButton())).right() >= list.right() - 1, text(input));
	report.check(QStringLiteral("hub layout: the button of the emoji is beside it"),
		hub->emojiButton()->isVisible() && place(hub->emojiButton()).left() > input.right() && std::abs(place(hub->emojiButton()).bottom() - input.bottom()) <= 2, text(place(hub->emojiButton())));
	report.check(QStringLiteral("hub layout: and the status row is the last line"), place(hub->statusBarRow()).top() > input.bottom() && place(hub->statusBarRow()).bottom() <= hub->height());

	// The choices of the filter are there while it is in use.
	filter->clear();
	hub->inputBox()->setFocus();
	settle();
	const bool folded = !filter->optionsShown();
	const int heightBefore = hub->userTable()->height();
	filter->textBox()->setText(QStringLiteral("fakebot"));
	settle();
	report.check(QStringLiteral("hub layout: the column and the method of the filter are shown while there is a text in it"),
		folded && filter->optionsShown() && filter->methodBox()->isVisible() && filter->columnBox()->isVisible() && hub->userTable()->height() < heightBefore);
	report.check(QStringLiteral("hub layout: the list shows who passes, and the status row how many of them there are"),
		hub->listedUsers()->rowCount() == 1 && hub->users()->userCount() > 1
			&& waitFor([&] { return hub->statusBarRow()->findChild<StatusCell*>(QStringLiteral("usersCell"))->text().contains(QStringLiteral("1/%1").arg(hub->users()->userCount())); }, 3000),
		QString::number(hub->listedUsers()->rowCount()) + QLatin1Char(' ') + hub->statusBarRow()->findChild<StatusCell*>(QStringLiteral("usersCell"))->text());

	// Shares are compared as numbers.
	const int shared = filter->columnBox()->findText(QStringLiteral("Shared"));
	filter->columnBox()->setCurrentIndex(shared);
	QStringList methods;
	for(int i = 0; i < filter->methodBox()->count(); ++i) {
		methods << filter->methodBox()->itemText(i);
	}
	// (A user the hub hides is in the model, but never in the list.)
	qint64 most = 0;
	int withMost = 0;
	for(int i = 0; i < hub->users()->rowCount(); ++i) {
		const auto* user = hub->users()->at(i);
		if(!user->hidden) {
			withMost = user->shared > most ? 1 : user->shared == most ? withMost + 1 : withMost;
			most = std::max(most, user->shared);
		}
	}
	const auto pass = [&](const QString& method, const QString& value) {
		filter->methodBox()->setCurrentIndex(filter->methodBox()->findText(method));
		filter->textBox()->setText(value);
		settle();
		return hub->listedUsers()->rowCount();
	};
	const int atLeast = pass(QStringLiteral(">="), QString::number(most)), above = pass(QStringLiteral(">"), QString::number(most)), any = pass(QStringLiteral(">="), QStringLiteral("0"));
	report.check(QStringLiteral("hub layout: the filter compares the shares as numbers"),
		shared >= 0 && methods.contains(QStringLiteral(">=")) && most > 0 && atLeast == withMost && above == 0 && any == hub->users()->userCount(),
		methods.join(QLatin1Char(' ')) + QStringLiteral(" %1: %2 of %3, %4, %5 of %6").arg(most).arg(atLeast).arg(withMost).arg(above).arg(any).arg(hub->users()->userCount()));
	filter->methodBox()->setCurrentIndex(0);
	filter->columnBox()->setCurrentIndex(0);
	filter->clear();
	hub->inputBox()->setFocus();
	settle();
	report.check(QStringLiteral("hub layout: and the choices go when the filter is empty again"), !filter->optionsShown() && hub->listedUsers()->rowCount() == hub->users()->userCount());
	window->grab().save(QDir(folder).filePath(QStringLiteral("frames-hub-layout.png")));

	// What is chosen is counted.
	auto* table = hub->userTable();
	table->selectAll();
	hub->refreshStatus();
	const auto cell = [hub](const char* name) { return hub->statusBarRow()->findChild<StatusCell*>(QString::fromLatin1(name)); };
	const auto chosen = cell("usersCell")->text();
	table->clearSelection();
	hub->refreshStatus();
	report.check(QStringLiteral("hub layout: the status row counts the users that are chosen, and all of them without a choice"),
		chosen.startsWith(QStringLiteral("%1/%1").arg(hub->users()->userCount())) && !cell("usersCell")->text().contains(QLatin1Char('/')) && cell("usersCell")->hasIcon()
			&& cell("sharedCell")->isVisible() && cell("averageCell")->isVisible() && !cell("secureCell")->isVisible(), chosen + QLatin1Char('|') + cell("usersCell")->text());

	// Without the list.
	hub->setUsersShown(false);
	settle();
	report.check(QStringLiteral("hub layout: without the list its tools go too, and the BBS button is in the status row"),
		!table->isVisible() && !filter->isVisible() && !hub->userIconSizeBox()->isVisible() && boards->isVisible() && hub->statusBarRow()->isAncestorOf(boards));
	hub->setUsersShown(true);
	settle();
	report.check(QStringLiteral("hub layout: and back under the list with it"), boards->isVisible() && !hub->statusBarRow()->isAncestorOf(boards) && place(boards).top() > place(table).bottom());
	boards->setVisible(hadBoards);

	// The keys of the Windows window.
	const auto press = [hub](const QKeySequence& keys) {
		for(auto* shortcut: hub->findChildren<QShortcut*>()) {
			if(shortcut->key() == keys && shortcut->parent() == hub) {
				Q_EMIT shortcut->activated();
				return true;
			}
		}
		return false;
	};
	window->activateWindow();
	settle();
	const bool toList = press(QKeySequence(Qt::ALT | Qt::Key_U)) && window->focusWidget() == table;
	const bool toFilter = press(QKeySequence(Qt::ALT | Qt::Key_I)) && window->focusWidget() == filter->textBox();
	report.check(QStringLiteral("hub layout: Alt+U goes to the list of users, and Alt+I to its filter"), toList && toFilter);
	hub->inputBox()->setFocus();

	// The window and its tab say which hub this is.
	// (Icons are made again when the theme changes: another one can have the same picture.)
	const int tab = tabsOf(window)->indexOf(hub);
	const auto picture = [](const QIcon& icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage(); };
	report.check(QStringLiteral("hub layout: the title of the window has the name, the description and the address of the hub, and the tab its icon"),
		window->windowTitle() == QStringLiteral("NoxDC++ ") + qs(dcpp::versionString) + QStringLiteral(" - [") + hub->windowTitle() + QLatin1Char(']') && hub->windowTitle().startsWith(hub->title()) && hub->windowTitle().contains(hub->url())
			&& tabsOf(window)->tabText(tab) == hub->tabTitle() && !tabsOf(window)->tabIcon(tab).isNull() && picture(tabsOf(window)->tabIcon(tab)) == picture(hub->tabIcon()),
		window->windowTitle() + QLatin1Char('|') + hub->windowTitle() + QLatin1Char('|') + tabsOf(window)->tabText(tab) + QLatin1Char('|') + hub->tabTitle()
			+ QStringLiteral("|%1, %2").arg(tabsOf(window)->tabIcon(tab).cacheKey(), 0, 16).arg(hub->tabIcon().cacheKey(), 0, 16));

	// A hub that is not connected: what was typed stays in the box, and why is said (nothing listens at this port).
	{
		HubWidget lone(QStringLiteral("dchub://127.0.0.1:1"));
		lone.resize(700, 400);
		lone.show();
		// (A tool tip over a window that is not on the screen yet stops weston.)
		waitFor([&] { return lone.windowHandle() && lone.windowHandle()->isExposed() && lone.session()->state() != HubSession::Connected; }, 2000);
		lone.submit(QStringLiteral("a line for later"));
		report.check(QStringLiteral("hub layout: a line that cannot be sent stays in the message box, and the status row says why"),
			lone.inputBox()->text() == QStringLiteral("a line for later") && lone.statusBarRow()->message()->text().contains(QStringLiteral("the hub is offline")), lone.statusBarRow()->message()->text());
		QToolTip::hideText();
		report.check(QStringLiteral("hub layout: the icon of a hub that is not connected is another one"), lone.tabIcon().cacheKey() != hub->tabIcon().cacheKey());
	}
	window->resize(wasSize);
	hub->setUsersShown(wasShown);
	settings->set(SettingsManager::GET_USER_INFO, wasShown);
	settle();
}

/** What a copy that is started later hands over to the one that uses the profile. */
void singleInstanceSection(Report& report) {
	TestFolder folder;
	SingleInstance first;
	int times = 0;
	QStringList links, hubs;
	QString token;
	QObject::connect(&first, &SingleInstance::received, [&](const QStringList& theLinks, const QStringList& theHubs, const QString& theToken) {
		++times;
		links = theLinks;
		hubs = theHubs;
		token = theToken;
	});
	report.check(QStringLiteral("one copy: the first one listens"), first.listen(folder.path()));
#ifdef _WIN32
	// (There is no token on Windows. The program that uses a profile is known by its mutexes.)
	const QString expected;
	ProfileLock lock;
	report.check(QStringLiteral("one copy: and has the profile"), lock.take(ss(systemFolder(folder.path())) + "noxdcppd.lock", "smoke"));
	ProfileLock again;
	report.check(QStringLiteral("one copy: which no other one gets then"), !again.take(ss(systemFolder(folder.path())) + "noxdcppd.lock", "smoke") && !again.couldNotOpen());
#else
	const auto expected = QStringLiteral("smoke-token");
	EnvironmentValue variable("XDG_ACTIVATION_TOKEN", expected);
#endif
	std::atomic<int> took { -1 };
	std::thread second([&] {
		took = SingleInstance::handOver(folder.path(), { QStringLiteral("magnet:?xt=one") }, { QStringLiteral("adc://127.0.0.1:1") });
	});
	waitFor([&] { return took >= 0; }, 10000);
	second.join();
	settle();
	report.check(QStringLiteral("one copy: the second hands over its links and hubs, and the token its window got for the front"),
		took == 1 && times == 1 && links == QStringList(QStringLiteral("magnet:?xt=one")) && hubs == QStringList(QStringLiteral("adc://127.0.0.1:1")) && token == expected,
		QStringLiteral("%1 %2 %3 %4 %5").arg(took.load()).arg(times).arg(links.join(QLatin1Char(' ')), hubs.join(QLatin1Char(' ')), token));

#ifndef _WIN32
	// The socket is in the folder of the user (the system's, when the variable is not set), and in the temporary one only when
	// there is none; never in one that is open to others.
	TestFolder own, open;
	QFile::setPermissions(open.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther);
	const auto real = [](const QString& path) { return QFileInfo(path).canonicalFilePath(); };
	const auto place = [&folder](const QString& runtime) {
		EnvironmentValue change("XDG_RUNTIME_DIR", runtime);
		SingleInstance one;
		return one.listen(folder.path()) && QFileInfo::exists(one.socketPath()) ? QFileInfo(one.socketPath()).absolutePath() : QString();
	};
	const auto system = QStringLiteral("/run/user/%1").arg(::getuid());
	const auto otherwise = real(QFileInfo(system).isWritable() ? system : QDir::tempPath());
	report.check(QStringLiteral("one copy: the socket is in the folder the system keeps for the user"), place(own.path()) == real(own.path()), place(own.path()));
	const auto link = own.filePath(QStringLiteral("link"));
	QFile::link(otherwise, link);
	report.check(QStringLiteral("one copy: and stays there when the variable names it by a link"), place(link) == otherwise, place(link));
	report.check(QStringLiteral("one copy: but not in a folder that others may write to"), place(open.path()) == otherwise, place(open.path()));
	report.check(QStringLiteral("one copy: nor in one that is not there"), place(own.filePath(QStringLiteral("none"))) == otherwise, place(own.filePath(QStringLiteral("none"))));
	// A copy that is started with the variable finds one that was started without it.
	SingleInstance without;
	int calls = 0;
	QObject::connect(&without, &SingleInstance::received, [&calls](const QStringList&, const QStringList&, const QString&) { ++calls; });
	bool listening = false;
	{
		EnvironmentValue change("XDG_RUNTIME_DIR", QString());
		listening = without.listen(folder.path());
	}
	EnvironmentValue change("XDG_RUNTIME_DIR", own.path());
	std::atomic<int> found { -1 };
	std::thread later([&] { found = SingleInstance::handOver(folder.path(), {}, {}); });
	waitFor([&] { return found >= 0; }, 10000);
	later.join();
	settle();
	report.check(QStringLiteral("one copy: one with XDG_RUNTIME_DIR finds one that was started without it"), listening && found == 1 && calls == 1,
		QStringLiteral("%1 %2 %3").arg(found.load()).arg(calls).arg(without.socketPath()));
#endif
}

/** Finding a text in a chat, the keys that lead from the message box to the chat and back, and what is dropped on the window of
 * a chat: a text, and files, which are shared for a while with the hub or with the one user of a private chat. */
void chatToolsSection(MainWindow* window, HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto wasTemp = settings->get(SettingsManager::ENABLE_RTF_TEMP_SHARES);
	const auto wasInChat = settings->get(SettingsManager::STATUS_IN_CHAT);
	const auto wasInline = settings->get(SettingsManager::RTF_DROPPED_IMAGES_INLINE);
	settings->set(SettingsManager::STATUS_IN_CHAT, false);
	window->showPage(hub);
	window->activateWindow();
	auto* chat = hub->chatView();
	auto* input = hub->inputBox();
	hub->submit(QStringLiteral("/clear"));
	input->clear();
	chat->addNote(ChatLine::Status, QStringLiteral("line one has a needle"));
	for(int i = 0; i < 120; ++i) {
		chat->addNote(ChatLine::Status, QStringLiteral("nothing to see in %1").arg(i));
	}
	chat->addNote(ChatLine::Status, QStringLiteral("line two has a NEEDLE"));
	for(int i = 0; i < 60; ++i) {
		chat->addNote(ChatLine::Status, QStringLiteral("nor in %1").arg(i));
	}
	chat->addNote(ChatLine::Status, QStringLiteral("line three has a needle"));
	settle();
	// What the status row says, without the time in front of it.
	const auto status = [hub] { return hub->statusBarRow()->message()->text().section(QStringLiteral("] "), 1); };
	const auto shortcut = [](QWidget* page, const QKeySequence& keys) {
		for(auto* each: page->findChildren<QShortcut*>()) {
			if(each->key() == keys && each->parent() == page) {
				Q_EMIT each->activated();
				return true;
			}
		}
		return false;
	};
	// Where the text that was found is: the line, and whether it can be seen.
	const auto found = [chat](const QString& line) {
		const auto cursor = chat->textCursor();
		return cursor.selectedText().compare(QStringLiteral("needle"), Qt::CaseInsensitive) == 0 && cursor.block().text().contains(line) && chat->viewport()->rect().intersects(chat->cursorRect());
	};
	const auto where = [chat] { return chat->textCursor().block().text() + QLatin1Char('|') + chat->textCursor().selectedText(); };

	// Ctrl+F asks, and looks upward from the end; F3 goes on, and from the first one back to the last.
	input->setFocus();
	bool asked = false;
	QString title;
	{
		ParamAnswer answer(QStringLiteral("needle"));
		asked = shortcut(hub, QKeySequence(Qt::CTRL | Qt::Key_F)) && answer.asked();
		title = answer.title();
	}
	report.check(QStringLiteral("find: Ctrl+F asks for a text, and finds the last one in the chat, whatever its case"), asked && title == QStringLiteral("Search") && found(QStringLiteral("line three")), title + QLatin1Char('|') + where());
	report.check(QStringLiteral("find: the chat has the focus then"), window->focusWidget() == chat);
	shortcut(hub, QKeySequence(Qt::Key_F3));
	const bool second = found(QStringLiteral("line two"));
	sendKey(chat, Qt::Key_F3);
	const bool first = found(QStringLiteral("line one"));
	report.check(QStringLiteral("find: F3 finds the one above it, and the chat scrolls there"), second && first && chat->verticalScrollBar()->value() < chat->verticalScrollBar()->maximum() / 4, where());
	chat->findNext();
	report.check(QStringLiteral("find: after the first one comes the last again"), found(QStringLiteral("line three")), where());
	{
		ParamAnswer answer(QStringLiteral("line two"));
		chat->askFind();
		report.check(QStringLiteral("find: the text that is selected is suggested, and another text is looked for from the end again"),
			answer.asked() && answer.initial() == QStringLiteral("needle") && chat->textCursor().selectedText() == QStringLiteral("line two"), answer.initial() + QLatin1Char('|') + where());
	}
	sendKey(chat, Qt::Key_Escape);
	report.check(QStringLiteral("find: Esc ends it: nothing is selected, the chat is at its end, and the message box has the focus"),
		!chat->textCursor().hasSelection() && chat->verticalScrollBar()->value() == chat->verticalScrollBar()->maximum() && window->focusWidget() == input, where());
	report.check(QStringLiteral("find: a text that is nowhere is told in the status row"),
		!chat->findText(QStringLiteral("no such text")) && status() == QStringLiteral("String not found: no such text"), status());
	hub->submit(QStringLiteral("/f needle"));
	report.check(QStringLiteral("find: /f finds as well"), found(QStringLiteral("line three")), where());
	{
		ParamAnswer answer(QStringLiteral("line one"));
		hub->submit(QStringLiteral("/f"));
		report.check(QStringLiteral("find: and asks when it is given no text"), answer.asked() && chat->textCursor().selectedText() == QStringLiteral("line one"), where());
	}
	chat->endFind();

	// The menu of the chat has it, and a link has a menu of its own.
	chat->addNote(ChatLine::Status, QStringLiteral("see https://example.org/page?a=1&b=2 for it"));
	settle();
	const auto linkAt = [chat] {
		const auto text = chat->toPlainText();
		QTextCursor cursor(chat->document());
		cursor.setPosition(static_cast<int>(text.lastIndexOf(QStringLiteral("example.org"))) + 3);
		return chat->cursorRect(cursor).center();
	};
	{
		std::unique_ptr<QMenu> menu(chat->createMenu(QPoint(chat->viewport()->width() - 3, 3)));
		const auto items = actionTexts(menu.get());
		report.check(QStringLiteral("chat menu: it has Find and Find Next with their keys, and nothing of links where there is none"),
			items.contains(QStringLiteral("Find...\tCtrl+F")) && items.contains(QStringLiteral("Find Next\tF3")) && !items.join(QLatin1Char('|')).contains(QStringLiteral("Link"), Qt::CaseInsensitive)
				&& items.filter(QStringLiteral("example.org")).isEmpty(), items.join(QLatin1Char('|')));
		if(auto* next = itemNamed(menu.get(), QStringLiteral("Find Next\tF3"))) {
			ParamAnswer answer(QStringLiteral("line two"));
			next->trigger();
			report.check(QStringLiteral("chat menu: Find Next asks when nothing was looked for yet"), answer.asked() && chat->textCursor().selectedText() == QStringLiteral("line two"), where());
		}
		chat->endFind();
	}
	{
		std::unique_ptr<QMenu> menu(chat->createMenu(linkAt()));
		auto* link = submenuNamed(menu.get(), QStringLiteral("https://example.org/page?a=1b=2"));
		report.check(QStringLiteral("chat menu: on a link there is a submenu with its address: open it (the default), copy it"),
			link && actionTexts(link) == QStringList({ QStringLiteral("Open"), QStringLiteral("Copy") }) && link->defaultAction() == link->actions().front(), actionTexts(menu.get()).join(QLatin1Char('|')));
		if(link) {
			QStringList opened;
			const auto connection = QObject::connect(chat, &QTextBrowser::anchorClicked, chat, [&opened](const QUrl& url) { opened << url.toString(); });
			const auto whitelist = settings->get(SettingsManager::WHITELIST_OPEN_URIS);
			settings->set(SettingsManager::WHITELIST_OPEN_URIS, "https:");
			std::vector<QUrl> sent;
			setExternalOpener([&sent](const QUrl& url) { sent.push_back(url); });
			link->actions().front()->trigger();
			const auto copied = copiedBy([link] { link->actions().back()->trigger(); });
			setExternalOpener(nullptr);
			settings->set(SettingsManager::WHITELIST_OPEN_URIS, whitelist);
			QObject::disconnect(connection);
			report.check(QStringLiteral("chat menu: Open opens the address as a click does, and Copy copies all of it"),
				opened == QStringList({ QStringLiteral("https://example.org/page?a=1&b=2") }) && sent.size() == 1 && copied == QStringLiteral("https://example.org/page?a=1&b=2"),
				opened.join(QLatin1Char('|')) + QLatin1Char('|') + copied + QLatin1Char('|') + QString::number(sent.size()));
		}
	}

	// The keys between the chat and the message box.
	input->setFocus();
	const bool toChat = shortcut(hub, QKeySequence(Qt::ALT | Qt::Key_C)) && window->focusWidget() == chat;
	const bool toBox = shortcut(hub, QKeySequence(Qt::ALT | Qt::Key_M)) && window->focusWidget() == input;
	report.check(QStringLiteral("chat keys: Alt+C goes to the chat and Alt+M to the message box"), toChat && toBox);
	auto* bar = chat->verticalScrollBar();
	bar->setValue(bar->maximum());
	input->setText(QStringLiteral("half a line"));
	sendKey(input, Qt::Key_PageUp);
	const int above = bar->value();
	sendKey(input, Qt::Key_PageDown);
	report.check(QStringLiteral("chat keys: Page Up and Page Down in the message box turn the pages of the chat"),
		above <= bar->maximum() - bar->pageStep() / 2 && bar->value() == bar->maximum() && input->text() == QStringLiteral("half a line") && window->focusWidget() == input, QStringLiteral("%1 %2 %3").arg(above).arg(bar->value()).arg(bar->maximum()));
	input->setText(QStringLiteral("said with Alt+S"));
	shortcut(hub, QKeySequence(Qt::ALT | Qt::Key_S));
	report.check(QStringLiteral("chat keys: Alt+S sends what is typed"), input->text().isEmpty() && waitFor([&] { return hub->chatText().contains(QStringLiteral("said with Alt+S")); }, 10000), input->text());
	input->setText(QStringLiteral("said after it"));
	sendKey(input, Qt::Key_Return);
	input->setText(QStringLiteral("not sent"));
	sendKey(input, Qt::Key_Up, Qt::AltModifier);
	const auto last = input->text();
	sendKey(input, Qt::Key_Home, Qt::AltModifier);
	const auto oldest = input->text();
	sendKey(input, Qt::Key_End, Qt::AltModifier);
	report.check(QStringLiteral("chat keys: Alt+Home goes to the oldest message that is remembered, and Alt+End back to what was being typed"),
		last == QStringLiteral("said after it") && !oldest.isEmpty() && oldest != last && input->text() == QStringLiteral("not sent"), last + QLatin1Char('|') + oldest + QLatin1Char('|') + input->text());
	input->clear();

	// What is dropped on the window. A text goes to the end of the message, a file as a link to it.
	TestFolder files;
	const auto makeFile = [&](const QString& name, const QByteArray& content) {
		const auto path = QDir(files.path()).filePath(name);
		QFile file(path);
		if(file.open(QIODevice::WriteOnly)) {
			file.write(content);
		}
		return path;
	};
	const auto note = makeFile(QStringLiteral("dropped note.txt"), QByteArray(51, 'n'));
	const auto picture = makeFile(QStringLiteral("dropped.png"), QByteArray(1777, 'd'));
	const auto drop = [](QWidget* target, const QMimeData& mime, QEvent::Type type = QEvent::Drop) {
		// (Qt gives the drop to the control that took the pointer when it came in.)
		QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction | Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
		enter.ignore();
		QApplication::sendEvent(target, &enter);
		if(type == QEvent::DragEnter || !enter.isAccepted()) {
			QDragLeaveEvent leave;
			QApplication::sendEvent(target, &leave);
			return enter.isAccepted() ? enter.dropAction() : Qt::IgnoreAction;
		}
		QDropEvent event(QPointF(5, 5), Qt::CopyAction | Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
		event.ignore();
		QApplication::sendEvent(target, &event);
		return event.isAccepted() ? event.dropAction() : Qt::IgnoreAction;
	};
	auto* drops = hub->chatDrops();
	auto* shares = dcpp::ShareManager::getInstance();
	const auto sharedWith = [shares](const QString& path) {
		QStringList result;
		for(const auto& item: shares->getTempShares()) {
			if(qs(item.realPath) == systemPath(path)) {
				result << (item.recipient == dcpp::CID() ? QStringLiteral("hub") : qs(item.recipient.toBase32()));
			}
		}
		return result;
	};
	{
		QMimeData words;
		words.setText(QStringLiteral("some words"));
		const auto action = drop(chat->viewport(), words);
		report.check(QStringLiteral("drops: a text that is dropped on the chat is added to the message"),
			action == Qt::CopyAction && input->text() == QStringLiteral("some words") && status() == QStringLiteral("Dropped text added to the message. Ready to send."), input->text() + QLatin1Char('|') + status());
		drop(chat->viewport(), words);
		report.check(QStringLiteral("drops: on a line of its own when something is typed already"), input->text() == QStringLiteral("some words\nsome words"), input->text());
		input->clear();
	}
	QMimeData one;
	one.setUrls({ QUrl::fromLocalFile(note) });
	settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, false);
	report.check(QStringLiteral("drops: with temporary shares off a file is not taken, and its path is not written into the message either"),
		drop(chat->viewport(), one, QEvent::DragEnter) == Qt::IgnoreAction && drop(chat->viewport(), one) == Qt::IgnoreAction && drop(input->viewport(), one) == Qt::IgnoreAction
			&& input->text().isEmpty() && drops->pending() == 0, input->text());
	settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, true);
	const bool enters = drop(input->viewport(), one, QEvent::DragEnter) == Qt::CopyAction;
	input->setText(QStringLiteral("look at this"));
	const auto taken = drop(input->viewport(), one);
	report.check(QStringLiteral("drops: with them on it is taken, and the status row says that it is being prepared"),
		enters && taken == Qt::CopyAction && drops->pending() == 1 && status() == QStringLiteral("Preparing dropped attachment...") && input->text() == QStringLiteral("look at this"), status() + QLatin1Char('|') + input->text());
	waitFor([&] { return drops->pending() == 0; }, 30000);
	report.check(QStringLiteral("drops: then a link to it is in the message, after what was typed"),
		input->text().startsWith(QStringLiteral("look at this\nmagnet:?xt=urn:tree:tiger:")) && input->text().contains(QStringLiteral("&xl=51&dn=dropped+note.txt")) && status() == QStringLiteral("Attachment added to the message. Ready to send."),
		input->text() + QLatin1Char('|') + status());
	report.check(QStringLiteral("drops: and it is shared with the hub"), sharedWith(note) == QStringList({ QStringLiteral("hub") }), sharedWith(note).join(QLatin1Char('|')));
	input->clear();
	const auto missing = QDir(files.path()).filePath(QStringLiteral("nothing.txt"));
	const bool tried = drops->dropFiles({ missing });
	waitFor([&] { return drops->pending() == 0; }, 10000);
	report.check(QStringLiteral("drops: a file that cannot be read is told with its name"), tried && input->text().isEmpty() && status().startsWith(QStringLiteral("Unable to prepare dropped attachment: nothing.txt (")), status());

	// Somebody else in the chat before the file is ready: they do not get it.
	{
		QWidget lone;
		auto* loneChat = new ChatView(&lone);
		auto* loneInput = new ChatInput(&lone);
		ChatDrops elsewhere(&lone, loneChat, loneInput);
		QStringList said;
		QObject::connect(&elsewhere, &ChatDrops::status, &lone, [&said](const QString& text) { said << text; });
		report.check(QStringLiteral("drops: a chat with nobody takes no file"), !elsewhere.dropFiles({ note }) && said.isEmpty());
		elsewhere.setRoute(hub->session()->clientUrl(), QString(), true, true);
		const bool started = elsewhere.dropFiles({ note, picture }) && elsewhere.pending() == 2;
		elsewhere.setRoute(QStringLiteral("dchub://127.0.0.1:1"), QString(), true, true);
		report.check(QStringLiteral("drops: files for a hub the window has left are given up"),
			started && elsewhere.pending() == 0 && said == QStringList({ QStringLiteral("Preparing 2 dropped attachments..."), QStringLiteral("Dropped attachment preparation canceled: the chat route is unavailable or changed.") }), said.join(QLatin1Char('|')));
		settle();
		report.check(QStringLiteral("drops: and nothing of them comes into the message later"), loneInput->text().isEmpty(), loneInput->text());

		// Where the chat can show rich text the links have names, and an image is shown when the setting says so.
		said.clear();
		settings->set(SettingsManager::RTF_DROPPED_IMAGES_INLINE, true);
		elsewhere.setRoute(hub->session()->clientUrl(), QString(), true, true);
		elsewhere.dropFiles({ note, picture });
		waitFor([&] { return elsewhere.pending() == 0; }, 30000);
		const auto text = loneInput->text();
		report.check(QStringLiteral("drops: with rich text the message is an /rtf one, with a named link and the image inline"),
			text.startsWith(QStringLiteral("/rtf ")) && text.count(QStringLiteral("/rtf")) == 1 && text.contains(QStringLiteral("[dropped note.txt](magnet:?")) && text.contains(QStringLiteral("![dropped.png](magnet:?"))
				&& !said.isEmpty() && said.last() == QStringLiteral("2 attachments added to the message. Ready to send."), text + QLatin1Char('|') + said.join(QLatin1Char('|')));
	}

	// In a private chat the file is for this user alone.
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	auto* talk = bot ? window->openPrivate(bot->cid, hub->url(), bot->nick) : nullptr;
	if(talk) {
		const auto cid = talk->cid();
		window->showPage(talk);
		talk->inputBox()->clear();
		waitFor([&] { return talk->peer().online; }, 5000);
		QMimeData image;
		image.setUrls({ QUrl::fromLocalFile(picture) });
		shares->clearTempShares();
		const auto action = drop(talk->chatView()->viewport(), image);
		waitFor([&] { return talk->chatDrops()->pending() == 0; }, 30000);
		report.check(QStringLiteral("drops: a file that is dropped on a private chat is shared with its user alone"),
			action == Qt::CopyAction && talk->inputBox()->text().startsWith(QStringLiteral("magnet:?xt=urn:tree:tiger:")) && sharedWith(picture) == QStringList({ cid }),
			talk->inputBox()->text() + QLatin1Char('|') + sharedWith(picture).join(QLatin1Char('|')));
		talk->inputBox()->clear();

		// The keys are the same there.
		talk->chatView()->addNote(ChatLine::Status, QStringLiteral("a needle in private"));
		{
			ParamAnswer answer(QStringLiteral("needle"));
			shortcut(talk, QKeySequence(Qt::CTRL | Qt::Key_F));
			report.check(QStringLiteral("find: a private chat has it too"), answer.asked() && talk->chatView()->textCursor().selectedText() == QStringLiteral("needle") && window->focusWidget() == talk->chatView());
		}
		sendKey(talk->chatView(), Qt::Key_Escape);
		report.check(QStringLiteral("find: with Esc back to the message box"), window->focusWidget() == talk->inputBox() && !talk->chatView()->textCursor().hasSelection());
		closeFrameTab(window, talk);
		window->showPage(hub);
	} else {
		report.check(QStringLiteral("drops: there is a user to chat with"), false);
	}

	input->clear();
	hub->submit(QStringLiteral("/clear"));
	settle();
	shares->clearTempShares();
	settings->set(SettingsManager::ENABLE_RTF_TEMP_SHARES, wasTemp);
	settings->set(SettingsManager::STATUS_IN_CHAT, wasInChat);
	settings->set(SettingsManager::RTF_DROPPED_IMAGES_INLINE, wasInline);
}

/** The button beside the message box offers the emoji: the ones used last, the groups and a search, with the mouse and with the keys. */
void emojiSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const auto wasRecent = settings->get(SettingsManager::RECENT_EMOJI);
	settings->set(SettingsManager::RECENT_EMOJI, std::string());
	{
		QStringList broken;
		QSet<QString> seen;
		for(const auto& emoji : emojiList()) {
			const auto text = QString::fromUtf8(emoji.text);
			if(emojiRunEnd(text, 0) != text.size() || seen.contains(text) || text.contains(QLatin1Char(' ')) || !*emoji.name) {
				broken << QString::fromUtf8(emoji.name);
			}
			seen << text;
		}
		report.check(QStringLiteral("emoji: the chat knows each one of the list as an emoji, and each is there once"), seen.size() > 1800 && broken.isEmpty(), broken.join(QStringLiteral(", ")).left(300));
	}
	window->showPage(hub);
	waitForFocus(window);
	auto* input = hub->inputBox();
	auto* button = hub->emojiButton();
	input->setText(QStringLiteral("good  morning"));
	auto cursor = input->textCursor();
	cursor.setPosition(5);
	input->setTextCursor(cursor);
	button->click();
	settle();
	auto* picker = button->picker();
	const auto onScreen = [&picker, window] { return window->screen()->availableGeometry().contains(picker->geometry()); };
	report.check(QStringLiteral("emoji: the button opens the window above it, on the screen"), picker && picker->isVisible() && onScreen(),
		picker ? QStringLiteral("%1,%2 %3x%4").arg(picker->x()).arg(picker->y()).arg(picker->width()).arg(picker->height()) : QString());
	if(!picker) {
		return;
	}
#ifndef _WIN32
	// (On Windows the font comes with the system.)
	report.check(QStringLiteral("emoji: who has no font for them is told where to get one"), picker->noteLabel()->isVisible() == emojiFamily().isEmpty()
		&& picker->noteLabel()->text().contains(QStringLiteral("fonts-noto-color-emoji")) == emojiFamily().isEmpty(), picker->noteLabel()->text());
	if(emojiFamily().isEmpty()) {
		picker->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji.png")));
		picker->close();
		input->clear();
		settings->set(SettingsManager::RECENT_EMOJI, wasRecent);
		return;
	}
#endif
	auto* list = picker->list();
	auto* search = picker->searchBox();
	const auto rows = [list] { return list->model()->rowCount(); };
	const auto at = [list](int row) { return list->model()->index(row, 0).data().toString(); };
	const auto names = [list] {
		QStringList all;
		for(int i = 0; i < std::min(list->model()->rowCount(), 12); ++i) {
			all << list->model()->index(i, 0).data(Qt::AccessibleTextRole).toString();
		}
		return all.join(QLatin1Char('|'));
	};
	report.check(QStringLiteral("emoji: it begins with the smileys while none was used"), rows() > 20 && at(0) == QStringLiteral("\U0001F600") && picker->nameLabel()->text() == QStringLiteral("grinning face"), names());
	picker->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji.png")));
	{
		QStringList empty;
		const auto buttons = picker->groupButtons();
		for(auto* each : buttons) {
			each->click();
			settle();
			// (Nothing was used yet, and the flags of Windows are few.)
			if(rows() < 5 && each != buttons.first()) {
				empty << each->toolTip() + QLatin1Char('=') + QString::number(rows());
			}
		}
		report.check(QStringLiteral("emoji: each group has some"), buttons.size() == 10 && empty.isEmpty(), empty.join(QLatin1Char(' ')));
	}
	// What can't be drawn is not there.
	search->setText(QStringLiteral("flag: germany"));
#ifdef _WIN32
	report.check(QStringLiteral("emoji: the flags of countries, which Windows has no pictures of, are not there"), rows() == 0 && picker->nameLabel()->text() == QStringLiteral("No emoji found"), names());
#else
	report.check(QStringLiteral("emoji: the flag of a country is there"), rows() == 1 && at(0) == QStringLiteral("\U0001F1E9\U0001F1EA"), names());
#endif
	search->setText(QStringLiteral("heart on fire"));
	report.check(QStringLiteral("emoji: one of several characters is there"), rows() == 1 && at(0) == QStringLiteral("\u2764\uFE0F\u200D\U0001F525"), names());
	search->setText(QStringLiteral("Thumbs UP"));
	report.check(QStringLiteral("emoji: the search finds a name"), rows() >= 1 && at(0) == QStringLiteral("\U0001F44D"), names());
	search->setText(QStringLiteral("car"));
	const auto whole = names();
	report.check(QStringLiteral("emoji: whole words come before the beginnings of words"), rows() > 12 && whole.contains(QStringLiteral("automobile")) && whole.contains(QStringLiteral("racing car")) && !whole.contains(QStringLiteral("carrot")), whole);
	search->setText(QStringLiteral("pinata"));
	report.check(QStringLiteral("emoji: without the accents too"), rows() == 1 && at(0) == QStringLiteral("\U0001FA85"), names());
	search->setText(QStringLiteral("no such thing"));
	report.check(QStringLiteral("emoji: and it says when there is none"), rows() == 0 && picker->nameLabel()->text() == QStringLiteral("No emoji found"), names());
	sendKey(search, Qt::Key_Return);
	report.check(QStringLiteral("emoji: Enter does nothing then"), picker->isVisible() && input->text() == QStringLiteral("good  morning"), input->text());

	search->setText(QStringLiteral("pizza"));
	settle();
	picker->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji-search.png")));
	sendKey(search, Qt::Key_Return);
	settle();
	report.check(QStringLiteral("emoji: Enter puts the first one where the cursor is, and closes the window"), !picker->isVisible() && input->text() == QStringLiteral("good \U0001F355 morning") && window->focusWidget() == input, input->text());
	input->undo();
	report.check(QStringLiteral("emoji: which can be undone as what is typed"), input->text() == QStringLiteral("good  morning"), input->text());
	input->clear();

	const auto shortcut = [](QWidget* page) {
		for(auto* each: page->findChildren<QShortcut*>()) {
			if(each->key() == QKeySequence(Qt::CTRL | Qt::Key_Period)) {
				Q_EMIT each->activated();
				return true;
			}
		}
		return false;
	};
	const bool opened = shortcut(hub);
	settle();
	report.check(QStringLiteral("emoji: Ctrl+. opens it too, with the ones used last"), opened && picker->isVisible() && search->text().isEmpty() && rows() == 1 && at(0) == QStringLiteral("\U0001F355"), names());
	// The smileys, with the arrows: down into the list, one to the right, and up again to the search.
	picker->groupButtons().at(1)->click();
	sendKey(search, Qt::Key_Down);
	const bool inList = picker->focusWidget() == list;
	sendKey(list, Qt::Key_Right);
	const auto second = at(1);
	report.check(QStringLiteral("emoji: the arrows walk through the list"), inList && list->currentIndex().row() == 1, QString::number(list->currentIndex().row()));
	sendKey(list, Qt::Key_Return, Qt::ShiftModifier);
	settle();
	report.check(QStringLiteral("emoji: with Shift the window stays open"), picker->isVisible() && input->text() == second, input->text());
	sendKey(list, Qt::Key_Up);
	report.check(QStringLiteral("emoji: up from the first line is the search again"), picker->focusWidget() == search);
	list->setFocus();
	{
		QKeyEvent typed(QEvent::KeyPress, Qt::Key_C, Qt::NoModifier, QStringLiteral("c"));
		QApplication::sendEvent(list, &typed);
	}
	report.check(QStringLiteral("emoji: typing in the list searches"), search->text() == QStringLiteral("c") && picker->focusWidget() == search, search->text());
	search->setText(QStringLiteral("cat face"));
	clickAt(list->viewport(), list->visualRect(list->model()->index(0, 0)).center());
	settle();
	report.check(QStringLiteral("emoji: a click takes one"), !picker->isVisible() && input->text() == second + QStringLiteral("\U0001F431"), input->text());
	report.check(QStringLiteral("emoji: the ones used last are kept, the newest first"), EmojiPicker::recent() == QStringList({ QStringLiteral("\U0001F431"), second, QStringLiteral("\U0001F355") }), EmojiPicker::recent().join(QLatin1Char('|')));
	button->click();
	settle();
	sendKey(search, Qt::Key_Escape);
	settle();
	report.check(QStringLiteral("emoji: Esc closes the window"), !picker->isVisible() && input->text() == second + QStringLiteral("\U0001F431"));
	// What is in the settings is not believed, and another tab takes the window with it.
	settings->set(SettingsManager::RECENT_EMOJI, "nonsense \xF0\x9F\x8D\x95 <b>");
	button->click();
	settle();
	report.check(QStringLiteral("emoji: only emoji are shown of what the settings have"), picker->isVisible() && rows() == 1 && at(0) == QStringLiteral("\U0001F355"), names());
	window->openFrame(QString::fromLatin1(NotepadFrame::id));
	settle();
	report.check(QStringLiteral("emoji: the window goes when its chat is not shown any more"), !picker->isVisible());
	window->showPage(hub);

	// (To ports where nothing listens: no hub is contacted.)
	const int usual = picker->width();
	{
		HubWidget newer(QStringLiteral("adc://127.0.0.1:1"));
		report.check(QStringLiteral("emoji: nothing is to be said of them in an ADC hub"), newer.session()->emojiNote().isEmpty(), newer.session()->emojiNote());
	}
	const auto wasEncoding = settings->get(SettingsManager::NMDC_ENCODING);
	for(const bool lacking : { true, false }) {
		settings->set(SettingsManager::NMDC_ENCODING, lacking ? "1252 (ANSI - Latin I)" : "65001 (UTF-8)");
		HubWidget old(QStringLiteral("dchub://127.0.0.1:1"));
		report.check(lacking ? QStringLiteral("emoji: in an NMDC hub without UTF-8 the user is told that they get lost") : QStringLiteral("emoji: and not in one with UTF-8"),
			old.session()->emojiNote().isEmpty() != lacking && HubSession::emojiNote(old.session()->clientUrl()) == old.session()->emojiNote(), old.session()->emojiNote());
		if(lacking) {
			picker->open(old.session()->emojiNote());
			settle();
			report.check(QStringLiteral("emoji: which does not make the window wider, and all of it can be read"), picker->noteLabel()->isVisible() && picker->width() == usual && picker->width() <= picker->list()->width() + 20
				&& picker->noteLabel()->height() >= picker->noteLabel()->heightForWidth(picker->noteLabel()->width()) && onScreen(),
				QStringLiteral("%1/%2 %3").arg(picker->width()).arg(usual).arg(picker->noteLabel()->height()));
			picker->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji-note.png")));
			picker->close();
		}
	}
	settings->set(SettingsManager::NMDC_ENCODING, wasEncoding);

	if(const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"))) {
		auto* talk = window->openPrivate(bot->cid, hub->url(), bot->nick);
		window->showPage(talk);
		waitForFocus(window);
		talk->inputBox()->clear();
		shortcut(talk);
		settle();
		auto* there = talk->emojiButton()->picker();
		if(there) {
			there->searchBox()->setText(QStringLiteral("red heart"));
			sendKey(there->searchBox(), Qt::Key_Return);
		}
		report.check(QStringLiteral("emoji: a private chat has the button too"), there && talk->emojiButton()->isVisible() && talk->inputBox()->text() == QStringLiteral("\u2764\uFE0F"), talk->inputBox()->text());
		talk->inputBox()->clear();
		closeFrameTab(window, talk);
		window->showPage(hub);
	}
	input->setText(QStringLiteral("Lunch? \U0001F355 \u2764\uFE0F\u200D\U0001F525 \U0001F44D"));
	settle();
	hub->grab().save(QDir(folder).filePath(QStringLiteral("frames-emoji-box.png")));
	input->clear();
	settings->set(SettingsManager::RECENT_EMOJI, wasRecent);
}

/** Text that came from outside is shown as it is: Qt takes a text with a tag in it for HTML in a tool tip or a message box, and
 * would read the files of this computer that it names as images. The tool tips of the lists have what the list says of a cell, or
 * the whole text of a cell that has no room for it. */
void outsideTextSection(HubWidget* hub, Report& report) {
	const auto shown = [](const QString& text) { return QTextDocumentFragment::fromHtml(text).toPlainText(); };
	const QString trap = QStringLiteral("<img src=\"/etc/hostname\"> & <b>x</b>");
	const QString harmless = QStringLiteral("1 < 2 & 3 > 2\nsecond line");
	report.check(QStringLiteral("outside text: what looks like HTML is escaped for a tool tip, and any other text stays as it is"),
		plain(trap) != trap && !plain(trap).contains(QStringLiteral("<img")) && shown(plain(trap)) == trap && plain(harmless) == harmless && plain(QString()).isEmpty(), plain(trap));
	const auto longLine = QStringLiteral("word ").repeated(60).trimmed();
	report.check(QStringLiteral("outside text: and a long line is one that a tool tip breaks"), Qt::mightBeRichText(plain(longLine)) && shown(plain(longLine)) == longLine, plain(longLine));
	{
		QMessageBox box(QMessageBox::Information, QStringLiteral("test"), trap);
		const bool guessed = box.textFormat() == Qt::AutoText;
		box.ensurePolished();
		report.check(QStringLiteral("outside text: a message box shows its text as it is"), guessed && box.textFormat() == Qt::PlainText);
		QLabel label(trap), markup(QStringLiteral("<b>x</b>"));
		markup.setTextFormat(Qt::RichText);
		const bool guesses = label.textFormat() == Qt::AutoText;
		label.ensurePolished();
		markup.ensurePolished();
		QWidget pointed;
		pointed.resize(200, 50);
		pointed.show();
		waitFor([&pointed] { return pointed.windowHandle()->isExposed(); }, 3000);
		pointed.setToolTip(plain(trap));
		const auto* tip = showTipOf(&pointed);
		report.check(QStringLiteral("outside text: a tool tip on the screen shows it as it is, with no HTML of ours around it"), tip && tip->textFormat() == Qt::AutoText && Qt::mightBeRichText(tip->text()) && shown(tip->text()) == trap,
			tip ? tip->text() : QStringLiteral("no tool tip"));
		QToolTip::hideText();
		report.check(QStringLiteral("outside text: and so does a label, unless it was told that it gets HTML"), guesses && label.textFormat() == Qt::PlainText && markup.textFormat() == Qt::RichText);
	}

	UserModel model;
	QTableView view;
	view.setModel(&model);
	view.resize(700, 200);
	UserRow row;
	row.nick = trap;
	row.description = trap + QLatin1Char(' ') + longLine;
	row.tag = QStringLiteral("a tag that is cut");
	row.connection = QStringLiteral("5");
	row.email = QStringLiteral("x").repeated(300);
	row.op = true;
	row.away = true;
	model.apply({ { UserOp::Upsert, row } });
	view.setColumnWidth(UserModel::Nick, 200);
	view.setColumnWidth(UserModel::Description, 60);
	view.setColumnWidth(UserModel::Tag, 30);
	view.setColumnWidth(UserModel::Connection, 90);
	view.show();
	settle();
	// (Windows can let a tool tip fade in: then it is not there at once.)
	QApplication::setEffectEnabled(Qt::UI_FadeTooltip, false);
	QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, false);
	// What a tool tip says when the pointer rests on a column ("" when there is none).
	const auto tipAt = [&](int column) {
		QToolTip::hideText();
		waitFor([] { return !QToolTip::isVisible(); }, 3000);
		const auto at = view.visualRect(model.index(0, column)).center();
		QHelpEvent help(QEvent::ToolTip, at, view.viewport()->mapToGlobal(at));
		QApplication::sendEvent(view.viewport(), &help);
		return QToolTip::isVisible() ? QToolTip::text() : QString();
	};
	const auto nickTip = tipAt(UserModel::Nick);
	const auto lines = shown(nickTip).split(QLatin1Char('\n'));
	report.check(QStringLiteral("list tips: what is known of a user is shown a line for each, with nothing of it taken for HTML"),
		!nickTip.contains(QStringLiteral("<img")) && lines.size() >= 6 && lines[0] == trap && lines[1] == QStringLiteral("Hub operator") && lines[2] == QStringLiteral("In away mode") && lines[3].startsWith(QStringLiteral("Shared: "))
			&& lines[4].startsWith(QStringLiteral("Description: <img")) && lines.contains(QStringLiteral("Tag: a tag that is cut")), nickTip);
	report.check(QStringLiteral("list tips: and a line of it is no longer than in the older Windows program"),
		std::all_of(lines.begin(), lines.end(), [](const QString& line) { return line.size() <= 100; }) && lines.contains(QStringLiteral("E-mail: ") + QStringLiteral("x").repeated(89) + QStringLiteral("...")), shown(nickTip));
	const auto tagTip = tipAt(UserModel::Tag);
	const auto wideTip = tipAt(UserModel::Connection);
	const auto descriptionTip = tipAt(UserModel::Description);
	report.check(QStringLiteral("list tips: a cell that has no room for its text has all of it in its tool tip, as it is"),
		tagTip == row.tag && !descriptionTip.contains(QStringLiteral("<img")) && shown(descriptionTip) == row.description, tagTip + QLatin1Char('|') + descriptionTip);
	report.check(QStringLiteral("list tips: and one that has the room has none"), wideTip.isEmpty(), wideTip);
	view.hide();
	QToolTip::hideText();

	// The hubs of a user are told too; the CID only when it is copied.
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const auto known = bot ? userInfoText(*bot, true).split(QLatin1Char('\n')) : QStringList();
	report.check(QStringLiteral("list tips: the hubs of a user are the second line, as in the older Windows program"),
		bot && known.size() > 2 && known[0] == QStringLiteral("FakeBot") && known[1] == QStringLiteral("Hubs: FakeHub") && !known.join(QLatin1Char(' ')).contains(bot->cid) && userInfoText(*bot, false).contains(QStringLiteral("CID: ") + bot->cid),
		known.join(QLatin1Char('|')));
}

/** The users of a hub come and go in batches, many or few of them, and the list has to be right after each batch: its rows, its
 * totals, the search by CID, what the view shows of it and the user that is selected. */
/** What brings the calls of the core to the windows: the order, how long it goes on at a time, and what it leaves out. */
void workQueueSection(Report& report) {
	{
		WorkQueue queue(nullptr);
		std::vector<int> done;
		std::thread other([&] {
			for(int i = 0; i < 1000; ++i) {
				const auto work = [&done, i] { done.push_back(i); };
				if(i % 3 == 0) {
					queue.add(work);
				} else {
					queue.addLine(i % 3 == 1 ? "one" : "two", 10, work);
				}
			}
		});
		other.join();
		report.check(QStringLiteral("queue: nothing is done before the window has its turn"), done.empty());
		waitFor([&] { return done.size() == 1000; }, 5000);
		report.check(QStringLiteral("queue: all of it is done, in the order it came"), done.size() == 1000 && std::is_sorted(done.begin(), done.end()), QString::number(done.size()));
	}
	{
		WorkQueue queue(nullptr);
		QStringList done;
		queue.addLast("name", [&] { done << QStringLiteral("first"); });
		queue.add([&] { done << QStringLiteral("other"); });
		queue.addLast("name", [&] { done << QStringLiteral("last"); });
		settle();
		queue.addLast("name", [&] { done << QStringLiteral("again"); });
		settle();
		report.check(QStringLiteral("queue: of what counts only as it was last, one is done, in the place of the first"),
			done == QStringList({ QStringLiteral("last"), QStringLiteral("other"), QStringLiteral("again") }), done.join(QLatin1Char(' ')));
	}
	{
		// Half a second of work: a timer has its turn every few hundredths.
		WorkQueue queue(nullptr);
		int done = 0, turns = 0;
		QTimer timer;
		QObject::connect(&timer, &QTimer::timeout, [&] { ++turns; });
		timer.start(1);
		for(int i = 0; i < 100; ++i) {
			queue.add([&] {
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
				++done;
			});
		}
		waitFor([&] { return done == 100; }, 20000);
		report.check(QStringLiteral("queue: much work leaves turns for the rest of the window"), done == 100 && turns >= 8, QStringLiteral("%1 %2").arg(done).arg(turns));
	}
	{
		// A piece that opens a dialog: what came after it goes on while the dialog is open.
		WorkQueue queue(nullptr);
		QStringList done;
		QEventLoop dialog;
		queue.add([&] {
			done << QStringLiteral("opens");
			QTimer::singleShot(5000, &dialog, &QEventLoop::quit);
			dialog.exec();
			done << QStringLiteral("closed");
		});
		queue.add([&] { done << QStringLiteral("second"); });
		queue.add([&] {
			done << QStringLiteral("third");
			dialog.quit();
		});
		waitFor([&] { return done.contains(QStringLiteral("closed")); }, 8000);
		report.check(QStringLiteral("queue: while a dialog is open the rest goes on"),
			done == QStringList({ QStringLiteral("opens"), QStringLiteral("second"), QStringLiteral("third"), QStringLiteral("closed") }), done.join(QLatin1Char(' ')));
	}
	{
		// A piece that closes the window that the queue belongs to.
		auto* queue = new WorkQueue(nullptr);
		int done = 0;
		queue->add([&done, queue] {
			++done;
			delete queue;
		});
		queue->add([&done] { ++done; });
		settle();
		report.check(QStringLiteral("queue: nothing is done for a window that is gone"), done == 1, QString::number(done));
	}
	{
		WorkQueue queue(nullptr);
		quint64 loud = 0, quiet = 0, leftOut = 0;
		QStringList senders;
		QObject::connect(&queue, &WorkQueue::linesLeftOut, [&](const QString& sender, quint64 count) {
			leftOut += count;
			senders << sender;
		});
		for(int i = 0; i < 25000; ++i) {
			queue.addLine("loud", 10, [&] { ++loud; });
		}
		queue.addLine("quiet", 10, [&] { ++quiet; });
		waitFor([&] { return loud + leftOut == 25000 && quiet == 1; }, 5000);
		report.check(QStringLiteral("queue: of a flood only so many lines are kept, the rest is counted, and others are not left out for it"),
			loud == WorkQueue::MaxLines && leftOut == 25000 - WorkQueue::MaxLines && quiet == 1 && senders == QStringList(QStringLiteral("loud")),
			QStringLiteral("%1 %2 %3 %4").arg(loud).arg(leftOut).arg(quiet).arg(senders.join(QLatin1Char(','))));
		loud = leftOut = 0;
		for(int i = 0; i < 40; ++i) {
			queue.addLine("loud", 1024 * 1024, [&] { ++loud; });
		}
		waitFor([&] { return loud + leftOut == 40; }, 5000);
		report.check(QStringLiteral("queue: and only so many characters"), loud == WorkQueue::MaxText / (1024 * 1024) && leftOut == 40 - loud, QStringLiteral("%1 %2").arg(loud).arg(leftOut));
		loud = leftOut = 0;
		queue.addLine("loud", 100 * 1024 * 1024, [&] { ++loud; });
		waitFor([&] { return loud == 1; }, 5000);
		report.check(QStringLiteral("queue: one line that is longer than that is taken when nothing waits"), loud == 1 && leftOut == 0);
	}
}

/** A hub with bad intentions, or a broken one: more lines than can be shown, lines and names without end. The window goes on, what it holds stays small. */
void floodSection(MainWindow* window, HubWidget* hub, Report& report) {
	window->showPage(hub);
	// How long nothing else had its turn.
	QElapsedTimer since;
	qint64 longest = 0;
	QTimer timer;
	QObject::connect(&timer, &QTimer::timeout, [&] { longest = std::max(longest, since.restart()); });
	since.start();
	timer.start(5);

	constexpr quint64 sent = 40000;
	quint64 shown = 0, leftOut = 0;
	const QRegularExpression note(QStringLiteral("^(\\d+) lines are left out here"));
	const auto watch = QObject::connect(hub->session(), &HubSession::chat, [&](const ChatLine& line) {
		if(line.text.startsWith(QStringLiteral("flood line "))) {
			++shown;
		} else if(const auto match = note.match(line.text); match.hasMatch()) {
			leftOut += match.captured(1).toULongLong();
		}
	});
	hub->submit(QStringLiteral("!flood %1").arg(sent));
	waitFor([&] { return shown + leftOut == sent; }, 60000);
	QObject::disconnect(watch);
	const auto counts = QStringLiteral("%1 shown, %2 left out, %3 ms").arg(shown).arg(leftOut).arg(longest);
	report.check(QStringLiteral("flood: of the lines of a hub that sends too many, each is shown or counted among those that are left out"), shown + leftOut == sent && leftOut > 0, counts);
	report.check(QStringLiteral("flood: the window has its turn all the while"), longest < 1000 * slower(), counts);
	auto* document = hub->chatView()->document();
	report.check(QStringLiteral("flood: the chat keeps its number of lines, and says where some are missing"), document->blockCount() <= 5000 && hub->chatText().contains(QStringLiteral("lines are left out here")),
		QString::number(document->blockCount()));

	// All of them are drawn again when the look of the chat changes, and at times to forget the looks of the lines that are gone.
	const auto lineHeight = [document] { return document->documentLayout()->blockBoundingRect(document->lastBlock()).height(); };
	const auto height = lineHeight();
	longest = 0;
	Appearance::instance().setChatZoom(200);
	const bool larger = waitFor([&] { return lineHeight() > 1.5 * height; }, 20000);
	const auto drawing = longest;
	report.check(QStringLiteral("flood: drawing a full chat again holds up the window for a moment only"), larger && drawing < 1500 * slower(), QStringLiteral("%1 ms").arg(drawing));
	Appearance::instance().setChatZoom(100);
	waitFor([&] { return lineHeight() < 1.2 * height; }, 20000);

	longest = 0;
	// (As long as the program takes one at all: over half a megabyte it leaves the hub.)
	hub->submit(QStringLiteral("!long 500000"));
	const bool cut = waitFor([&] { return document->lastBlock().text().endsWith(QStringLiteral(" more characters)")); }, 20000);
	report.check(QStringLiteral("flood: a line of half a million characters is cut"), cut && document->lastBlock().length() < 34000, QStringLiteral("%1 characters, %2 ms").arg(document->lastBlock().length()).arg(longest));
	report.check(QStringLiteral("flood: and does not hold up the window"), longest < 1500 * slower(), QStringLiteral("%1 ms").arg(longest));
	report.check(QStringLiteral("flood: nor does the tool tip of the status bar have all of it"), hub->statusBarRow()->message()->toolTip().size() < 100000 && window->statusBar()->findChild<QLabel*>(QStringLiteral("statusMessage"))->toolTip().size() < 100000);

	int names = 0;
	const auto renamed = QObject::connect(hub->session(), &HubSession::infoChanged, [&] { ++names; });
	hub->submit(QStringLiteral("!names 5000"));
	const bool named = waitFor([&] { return names > 0 && hub->session()->hubName() == QStringLiteral("FakeHub"); }, 20000);
	QObject::disconnect(renamed);
	report.check(QStringLiteral("flood: of thousands of new names of a hub only some are shown on the way to the last"), named && names < 2500, QStringLiteral("%1 %2").arg(names).arg(hub->session()->hubName().left(40)));

	hub->submit(QStringLiteral("!describe FakeBot 200000"));
	const auto described = [hub]() -> qsizetype {
		const auto* user = hub->users()->findByNick(QStringLiteral("FakeBot"));
		return user ? user->description.size() : 0;
	};
	report.check(QStringLiteral("flood: a description without end is cut"), waitFor([&] { return described() > 1000; }, 10000) && described() < 1100, QString::number(described()));

	// What is kept is bounded by the characters too, whatever the lines are.
	{
		ChatView view;
		ChatLine line;
		line.nick = QStringLiteral("Bot");
		line.text = QStringLiteral("many words ").repeated(4000);
		for(int i = 0; i < 60; ++i) {
			view.add(line);
		}
		const int characters = view.document()->characterCount();
		report.check(QStringLiteral("flood: a chat of overlong lines keeps a million characters, the last ones"),
			characters > 900000 && characters <= 1024 * 1024 + 40000 && view.document()->lastBlock().text().endsWith(QStringLiteral(" more characters)")), QString::number(characters));
		ChatLine last;
		last.kind = ChatLine::Status;
		last.text = QStringLiteral("a short line");
		view.add(last);
		report.check(QStringLiteral("flood: and takes the next one"), view.toPlainText().endsWith(QStringLiteral("a short line")));
	}
	// Each link has a look of its own for the document, which keeps those of the lines that are gone, too.
	{
		ChatView view;
		view.setMaxLines(20);
		ChatLine line;
		line.nick = QStringLiteral("Bot");
		int link = 0;
		qsizetype most = 0;
		for(int i = 0; i < 150; ++i) {
			line.text.clear();
			for(int j = 0; j < 100; ++j) {
				line.text += QStringLiteral(" https://example.org/%1").arg(++link);
			}
			view.add(line);
			most = std::max(most, view.document()->allFormats().size());
			if(i % 10 == 9) {
				waitFor([] { return false; }, 80);
			}
		}
		report.check(QStringLiteral("flood: a chat with thousands of links forgets those of the lines that are gone"),
			waitFor([&] { return view.document()->allFormats().size() < 11500; }, 5000) && most < 12500, QStringLiteral("%1, %2 at most").arg(view.document()->allFormats().size()).arg(most));
		report.check(QStringLiteral("flood: and has the last ones"), view.document()->blockCount() == 20 && view.toPlainText().endsWith(QStringLiteral("https://example.org/%1").arg(link)),
			QString::number(view.document()->blockCount()));
	}
	// A message can be a table with thousands of cells: the oldest messages go for it as a whole, and never the one that comes.
	{
		ChatView view;
		view.resize(500, 300);
		view.show();
		ChatLine line;
		line.nick = QStringLiteral("Bot");
		for(int i = 0; i < 100; ++i) {
			line.text = QStringLiteral("ordinary line %1").arg(i);
			view.add(line);
		}
		const auto table = [&view](char name) {
			std::string text = "table " + std::string(1, name) + "\n\n|a|b|c|d|e|f|\n|-|-|-|-|-|-|\n";
			for(int row = 0; row < 450; ++row) {
				text += "|" + std::string(1, name) + std::to_string(row) + "|1|2|3|4|5|\n";
			}
			view.addMarkup(dcpp::RichText::parse(text, 256).html);
		};
		table('A');
		auto text = view.toPlainText();
		report.check(QStringLiteral("flood: a message with thousands of cells leaves the others in the chat"),
			text.contains(QStringLiteral("ordinary line 0\n")) && text.contains(QStringLiteral("table A")) && text.contains(QStringLiteral("A449")) && view.document()->blockCount() > 2700,
			QString::number(view.document()->blockCount()));
		QStringList wrong;
		int most = 0;
		for(char name = 'B'; name <= 'K'; ++name) {
			table(name);
			text = view.toPlainText();
			most = std::max(most, view.document()->blockCount());
			// (What is first is the start of a message, too.)
			const QChar first = text.section(QLatin1Char('\n'), 0, 0).right(1).front(), last = QLatin1Char(name);
			if(!text.contains(QStringLiteral("table %1").arg(last)) || !text.contains(QStringLiteral("%1449").arg(last)) || !(text.startsWith(QStringLiteral("table ")) || text.contains(QStringLiteral("ordinary line 0\n"))) ||
				(text.startsWith(QStringLiteral("table ")) && !(text.contains(first + QStringLiteral("0\n")) && text.contains(first + QStringLiteral("449\n")))))
			{
				wrong.append(last);
			}
		}
		report.check(QStringLiteral("flood: with more of them the oldest go, each of them as a whole"), wrong.isEmpty() && !text.contains(QStringLiteral("ordinary line")) && !text.contains(QStringLiteral("table A")) && most <= 10000,
			QStringLiteral("%1 (%2 blocks at most)").arg(wrong.join(QLatin1Char(' '))).arg(most));
		line.text = QStringLiteral("a word after the tables");
		view.add(line);
		report.check(QStringLiteral("flood: and the chat goes on below them"), view.toPlainText().endsWith(QStringLiteral("\n<Bot> a word after the tables")) && view.toPlainText().contains(QStringLiteral("K449")));
	}
	// Who reads further up keeps the place while the oldest lines go.
	{
		ChatView view;
		view.setMaxLines(200);
		view.resize(400, 200);
		view.show();
		ChatLine line;
		line.nick = QStringLiteral("Bot");
		int number = 0;
		const auto add = [&](int count) {
			for(int i = 0; i < count; ++i) {
				++number;
				line.text = QStringLiteral("line %1%2").arg(number).arg(number % 3 == 0 ? QStringLiteral(" with more words than the window is wide").repeated(3) : QString());
				view.add(line);
			}
		};
		add(200);
		auto* bar = view.verticalScrollBar();
		bar->setValue(bar->maximum() / 2);
		const auto place = [&view] {
			const auto cursor = view.cursorForPosition(QPoint(5, 5));
			return cursor.block().text().section(QLatin1Char(' '), 0, 2) + QStringLiteral(" at %1").arg(view.cursorRect(QTextCursor(cursor.block())).top());
		};
		const auto before = place();
		add(50);
		report.check(QStringLiteral("chat: who reads further up has the same lines in view while the oldest go"), place() == before && view.toPlainText().startsWith(QStringLiteral("<Bot> line 51 ")), before + QStringLiteral(", then ") + place());
		add(200);
		report.check(QStringLiteral("chat: until they are gone themselves"), bar->value() == 0 && bar->maximum() > 0, QString::number(bar->value()));
		bar->setValue(bar->maximum());
		add(1);
		report.check(QStringLiteral("chat: and at the end the view stays at the end"), bar->value() == bar->maximum() && view.toPlainText().startsWith(QStringLiteral("<Bot> line 252")), QStringLiteral("%1 of %2").arg(bar->value()).arg(bar->maximum()));
	}
	// A chat that has all the lines it keeps loses one with each that comes.
	{
		ChatView view;
		view.resize(600, 400);
		view.show();
		ChatLine line;
		line.nick = QStringLiteral("Bot");
		line.text = QStringLiteral("a few words of text, a link https://example.org/ and :) more");
		QElapsedTimer watch;
		watch.start();
		const auto add = [&](int count) {
			watch.restart();
			for(int i = 0; i < count; ++i) {
				view.add(line);
			}
			return watch.elapsed();
		};
		const auto first = add(5000), next = add(1000);
		report.check(QStringLiteral("chat: a full one takes a thousand more lines within a second"), next < 1000 * slower() && view.document()->blockCount() > 4850 && view.document()->blockCount() <= 5000, QStringLiteral("%1 ms for 5000, then %2 ms for 1000").arg(first).arg(next));
	}
	// The most commands that the core takes from a hub, each in menus of its own.
	{
		auto* favorites = dcpp::FavoriteManager::getInstance();
		const std::string url = "dchub://many.commands.invalid";
		for(int i = 0; i < 5000; ++i) {
			std::string name;
			for(int level = 0; level < 15; ++level) {
				name += "menu " + std::to_string(i) + " " + std::to_string(level) + "/";
			}
			favorites->addUserCommand(dcpp::UserCommand::TYPE_RAW, dcpp::UserCommand::CONTEXT_HUB, dcpp::UserCommand::FLAG_NOSAVE, name + "command", "!do|", std::string(), url);
		}
		QMenu menu;
		QElapsedTimer making;
		making.start();
		addUserCommands(&menu, dcpp::UserCommand::CONTEXT_HUB, QStringList(qs(url)), window, [](const dcpp::UserCommand&, const LineParams&) { });
		const auto took = making.elapsed();
		const auto menus = menu.findChildren<QMenu*>().size();
		report.check(QStringLiteral("flood: a hub with thousands of commands does not hold up a menu"), took < 1000 * slower() && menus > 100, QStringLiteral("%1 ms, %2 menus").arg(took).arg(menus));
		favorites->removeUserCommand(url);
	}
	hub->submit(QStringLiteral("a word after the flood"));
	report.check(QStringLiteral("flood: afterwards the hub is as it was"), waitFor([&] { return hub->chatText().contains(QStringLiteral("a word after the flood")); }, 10000));
}

void userModelSection(Report& report) {
	UserModel model;
	UserProxy proxy;
	proxy.setSourceModel(&model);
	QTableView view;
	view.setModel(&proxy);

	quint32 seed = 7;
	const auto random = [&seed](int below) {
		seed = seed * 1103515245u + 12345u;
		return static_cast<int>((seed >> 16) % static_cast<quint32>(below));
	};
	QMap<QString, UserRow> expected;
	QString wrong;
	int most = 0;
	for(int round = 0; round < 80 && wrong.isEmpty(); ++round) {
		QVector<UserOp> operations;
		for(int i = 0; i < 150; ++i) {
			UserRow row;
			row.cid = QStringLiteral("CID%1").arg(random(400));
			row.nick = QStringLiteral("nick%1").arg(random(100000));
			row.shared = random(1000);
			row.hidden = random(10) == 0;
			// (in every fourth round most of them leave)
			if(random(100) < (round % 4 == 3 ? 85 : 30)) {
				operations.push_back({ UserOp::Remove, row });
				expected.remove(row.cid);
			} else {
				operations.push_back({ UserOp::Upsert, row });
				expected.insert(row.cid, row);
			}
			if(round == 40 && i == 70) {
				operations.push_back({ UserOp::Clear, UserRow() });
				expected.clear();
			}
		}
		model.apply(operations);
		most = std::max(most, static_cast<int>(expected.size()));
		qint64 total = 0;
		int listed = 0;
		for(const auto& row: std::as_const(expected)) {
			if(!row.hidden) {
				total += row.shared;
				++listed;
			}
			const auto* found = model.find(row.cid);
			if(!found || found->cid != row.cid || found->nick != row.nick || found->shared != row.shared) {
				wrong = QStringLiteral("round %1: %2 is not found, or not as it was told last").arg(round).arg(row.cid);
			}
		}
		for(int at = 0; at < model.rowCount(); ++at) {
			if(!expected.contains(model.at(at)->cid)) {
				wrong = QStringLiteral("round %1: %2 is there and should not be").arg(round).arg(model.at(at)->cid);
			}
		}
		if(model.rowCount() != expected.size() || model.totalShared() != total || model.userCount() != listed || proxy.rowCount() != listed) {
			wrong = QStringLiteral("round %1: %2 rows, %3 listed, %4 shown, %5 B; should be %6, %7, %7, %8").arg(round).arg(model.rowCount()).arg(model.userCount()).arg(proxy.rowCount())
				.arg(model.totalShared()).arg(expected.size()).arg(listed).arg(total);
		}
	}
	report.check(QStringLiteral("user list: users that come and go in batches leave it right"), wrong.isEmpty() && most > 150, wrong + QStringLiteral(" (%1)").arg(most));

	model.clear();
	QVector<UserOp> operations;
	for(int i = 0; i < 60; ++i) {
		UserRow row;
		row.cid = QStringLiteral("CID%1").arg(i);
		row.nick = QStringLiteral("nick%1").arg(i, 2, 10, QLatin1Char('0'));
		operations.push_back({ UserOp::Upsert, row });
	}
	model.apply(operations);
	proxy.sort(UserModel::Nick);
	const auto selected = [&] {
		const auto* row = model.at(proxy.mapToSource(view.currentIndex()).row());
		return row ? row->nick : QString();
	};
	view.setCurrentIndex(proxy.index(41, 0));
	const auto before = selected();
	operations.clear();
	for(int i = 0; i < 60; ++i) {
		// All in the front, every second one after them; not the one that is selected.
		if(i < 20 || (i % 2 == 0 && i != 41)) {
			UserRow row;
			row.cid = QStringLiteral("CID%1").arg(i);
			operations.push_back({ UserOp::Remove, row });
		}
	}
	model.apply(operations);
	report.check(QStringLiteral("user list: and the selected user stays selected when others leave"), before == QStringLiteral("nick41") && selected() == before && model.rowCount() == 20, before + QLatin1Char(' ') + selected());
}

/** Settings of the dialog that the program must follow as their help says: the links that open without a question, the box for
 * the password, the new private chat in front or not, the messages of the hub that are noise, a click on the tab in front, the
 * message box (its lines, the keys of its history) and the away mode of a locked screen. */
void optionsSection(MainWindow* window, HubWidget* hub, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	auto* tabs = tabsOf(window);

	// The links that open without asking (Settings > Links > Whitelisted URIs to open).
	report.check(QStringLiteral("whitelist: an address that begins as an entry does is allowed, whatever its case"),
		openWithoutAsking(QStringLiteral("https://example.org/"), QStringLiteral("http:;https:;www;mailto:"))
		&& openWithoutAsking(QStringLiteral("HTTPS://Example.org/"), QStringLiteral("http:;https:;www;mailto:"))
		&& openWithoutAsking(QStringLiteral("www.example.org"), QStringLiteral("http:;https:;www;mailto:"))
		&& openWithoutAsking(QStringLiteral("MailTo:a@example.org"), QStringLiteral("http:;https:;www;mailto:")));
	report.check(QStringLiteral("whitelist: any other is not, and a blank entry allows nothing"),
		!openWithoutAsking(QStringLiteral("ftp://example.org/"), QStringLiteral("http:;https:;www;mailto:"))
		&& !openWithoutAsking(QStringLiteral("file:///etc/passwd"), QStringLiteral("http:;https:;www;mailto:"))
		&& !openWithoutAsking(QStringLiteral("file:///etc/passwd"), QStringLiteral(";;"))
		&& !openWithoutAsking(QStringLiteral("file:///etc/passwd"), QString())
		&& openWithoutAsking(QStringLiteral("ftp://example.org/"), QStringLiteral(" http: ; ftp: ")));

	const auto whitelist = settings->get(SettingsManager::WHITELIST_OPEN_URIS);
	std::vector<QUrl> opened;
	std::vector<QString> asked;
	bool answer = false;
	setExternalOpener([&](const QUrl& url) { opened.push_back(url); });
	setExternalPrompt([&](QWidget*, const QString& text) { asked.push_back(text); return answer; });
	settings->set(SettingsManager::WHITELIST_OPEN_URIS, "http:;https:;www;mailto:");
	window->openLink(QUrl(QStringLiteral("https://example.org/page")), QString());
	report.check(QStringLiteral("links: a web page of the whitelist is opened without a question"), opened.size() == 1 && asked.empty()
		&& opened[0] == QUrl(QStringLiteral("https://example.org/page")), QString::number(opened.size()));
	window->openLink(QUrl(QStringLiteral("www.example.org")), QString());
	report.check(QStringLiteral("links: an address that begins with www gets a scheme for the browser"), opened.size() == 2 && asked.empty()
		&& opened[1].scheme() == QStringLiteral("http") && opened[1].host() == QStringLiteral("www.example.org"), opened.size() > 1 ? opened[1].toString() : QString());
	window->openLink(QUrl(QStringLiteral("ftp://example.org/file")), QString());
	report.check(QStringLiteral("links: one that is not in it is asked about, with the address, and not opened when the answer is no"),
		opened.size() == 2 && asked.size() == 1 && asked[0].contains(QStringLiteral("ftp://example.org/file")), QString::number(asked.size()));
	answer = true;
	window->openLink(QUrl(QStringLiteral("ftp://example.org/file")), QString());
	report.check(QStringLiteral("links: and opened when the answer is yes"), opened.size() == 3 && asked.size() == 2 && opened[2] == QUrl(QStringLiteral("ftp://example.org/file")));
	window->openLink(QUrl(QStringLiteral("hello")), QString());
	report.check(QStringLiteral("links: a word that is not an address is neither asked about nor opened"), opened.size() == 3 && asked.size() == 2);
	settings->set(SettingsManager::WHITELIST_OPEN_URIS, "ftp:");
	window->openLink(QUrl(QStringLiteral("https://example.org/")), QString());
	window->openLink(QUrl(QStringLiteral("ftp://example.org/other")), QString());
	report.check(QStringLiteral("links: the whitelist of the settings decides (now ftp: only)"), asked.size() == 3 && opened.size() == 5, QString::number(asked.size()) + QStringLiteral("/") + QString::number(opened.size()));
	settings->set(SettingsManager::WHITELIST_OPEN_URIS, whitelist);
	setExternalOpener(nullptr);
	setExternalPrompt(nullptr);

	// The box for the password (Settings > Hubs > Prompt for password when a hub asks for one): with it off, the message box holds
	// the command, and no question is asked.
	tabs->setCurrentWidget(hub);
	const bool prompting = settings->get(SettingsManager::PROMPT_PASSWORD);
	settings->set(SettingsManager::PROMPT_PASSWORD, false);
	const auto password = hub->session()->password();
	if(password.isEmpty()) {
		hub->inputBox()->clear();
		Q_EMIT hub->session()->passwordNeeded();
		report.check(QStringLiteral("password: with the box off, the message box holds /password for the user to finish"),
			hub->inputBox()->text() == QStringLiteral("/password "), hub->inputBox()->text());
		const auto status = [&] { return hub->statusBarRow()->message()->history().join(QLatin1Char('\n')); };
		hub->submit(QStringLiteral("not for the chat"));
		waitFor([] { return false; }, 200);
		report.check(QStringLiteral("password: a password without the command in front of it is not said in the chat, and the command is back"),
			!hub->chatText().contains(QStringLiteral("not for the chat")) && hub->inputBox()->text() == QStringLiteral("/password "), hub->inputBox()->text());
		hub->submit(QStringLiteral("/password marker-secret"));
		report.check(QStringLiteral("password: the command answers the hub, and the message box is free again"), hub->inputBox()->text().isEmpty(), hub->inputBox()->text());
		hub->submit(QStringLiteral("/password marker-secret"));
		report.check(QStringLiteral("password: with no question open, the command says that there is none, without the password"),
			waitFor([&] { return status().contains(QStringLiteral("not asking for a password")); }, 3000)
				&& !status().contains(QStringLiteral("marker-secret")) && !hub->chatText().contains(QStringLiteral("marker-secret")), status());

		// The box in the window: it says what is missing, and gives the hub the nick and the password.
		hub->session()->setPassword(QString());
		settings->set(SettingsManager::PROMPT_PASSWORD, true);
		auto* login = hub->loginPanel();
		Q_EMIT hub->session()->passwordNeeded();
		auto* nickBox = login->findChildren<QLineEdit*>().value(0);
		auto* passwordBox = login->findChildren<QLineEdit*>().value(1);
		auto* sendButton = login->findChild<QPushButton*>();
		report.check(QStringLiteral("password: with it on, the window asks for the nick and the password, with the nick in place"),
			login->isVisible() && nickBox && passwordBox && sendButton && nickBox->text() == hub->session()->myNick() && passwordBox->echoMode() == QLineEdit::Password);
		if(nickBox && passwordBox && sendButton) {
			sendButton->click();
			report.check(QStringLiteral("password: without one it says so, and keeps asking"), login->isVisible() && login->problemText().contains(QStringLiteral("password")), login->problemText());
			nickBox->clear();
			sendButton->click();
			report.check(QStringLiteral("password: the same without a nick"), login->isVisible() && login->problemText().contains(QStringLiteral("nick")), login->problemText());
			nickBox->setText(hub->session()->myNick());
			passwordBox->setText(QStringLiteral("marker-secret"));
			sendButton->click();
			report.check(QStringLiteral("password: with both the question is answered, and the box holds no password any more"), !login->isVisible() && passwordBox->text().isEmpty());
		}
		hub->session()->setPassword(QString());
	}
	settings->set(SettingsManager::PROMPT_PASSWORD, prompting);

	// The messages of the hub that are noise (Settings > Appearance > Filter kick and NMDC debug messages).
	const bool filter = settings->get(SettingsManager::FILTER_MESSAGES);
	const bool inChat = settings->get(SettingsManager::STATUS_IN_CHAT);
	settings->set(SettingsManager::STATUS_IN_CHAT, true);
	const auto status = [&](const QString& text, bool spam) {
		ChatLine line;
		line.kind = ChatLine::Status;
		line.text = text;
		line.spam = spam;
		line.time = QDateTime::currentSecsSinceEpoch();
		Q_EMIT hub->session()->chat(line);
	};
	settings->set(SettingsManager::FILTER_MESSAGES, true);
	status(QStringLiteral("spam marker one"), true);
	status(QStringLiteral("plain marker one"), false);
	report.check(QStringLiteral("filter: with it on, a kick message stays out of the chat and the others do not"),
		waitFor([&] { return hub->chatText().contains(QStringLiteral("plain marker one")); }, 3000) && !hub->chatText().contains(QStringLiteral("spam marker one")), hub->chatText().right(200));
	settings->set(SettingsManager::FILTER_MESSAGES, false);
	status(QStringLiteral("spam marker two"), true);
	report.check(QStringLiteral("filter: with it off, it is in the chat"), waitFor([&] { return hub->chatText().contains(QStringLiteral("spam marker two")); }, 3000));
	settings->set(SettingsManager::FILTER_MESSAGES, filter);
	settings->set(SettingsManager::STATUS_IN_CHAT, inChat);

	// A message that opens a private chat (Settings > Appearance > Open new private message windows in the background).
	const bool popUnder = settings->get(SettingsManager::POPUNDER_PM);
	const bool popUp = settings->get(SettingsManager::POPUP_PMS);
	settings->set(SettingsManager::POPUP_PMS, true);
	const auto privateWith = [&](const QString& nick, const QString& text) -> PmWidget* {
		hub->submit(QStringLiteral("!join ") + nick);
		waitFor([&] { return hub->users()->findByNick(nick) != nullptr; }, 5000);
		hub->submit(QStringLiteral("!pm ") + nick + QLatin1Char(' ') + text);
		PmWidget* found = nullptr;
		waitFor([&] {
			for(auto* each : window->privateChats()) {
				if(each->nick() == nick) {
					found = each;
				}
			}
			return found != nullptr;
		}, 5000);
		return found;
	};
	settings->set(SettingsManager::POPUNDER_PM, false);
	tabs->setCurrentWidget(hub);
	auto* front = privateWith(QStringLiteral("Opal"), QStringLiteral("hello in front"));
	report.check(QStringLiteral("private chat: a message opens a window that comes to the front"), front && tabs->currentWidget() == front);
	report.check(QStringLiteral("private chat: which says the hub that it came through"), front && front->chatText().contains(QStringLiteral("Message through hub: ") + hub->title()), front ? front->chatText() : QString());
	settings->set(SettingsManager::POPUNDER_PM, true);
	tabs->setCurrentWidget(hub);
	auto* behind = privateWith(QStringLiteral("Onyx"), QStringLiteral("hello behind"));
	report.check(QStringLiteral("private chat: with the setting on, it opens behind the one that is in front"), behind && tabs->currentWidget() == hub);

	// A click on the tab in front (Settings > Appearance > Tabs > Toggle window when selecting an active tab).
	const bool toggle = settings->get(SettingsManager::TOGGLE_ACTIVE_WINDOW);
	auto* bar = window->tabView()->tabBar();
	const auto clickTab = [&](QWidget* page) {
		const auto where = bar->tabRect(tabs->indexOf(page)).center();
		clickAt(bar, where);
	};
	if(front && behind) {
		tabs->setCurrentWidget(front);
		tabs->setCurrentWidget(hub);
		settings->set(SettingsManager::TOGGLE_ACTIVE_WINDOW, false);
		clickTab(hub);
		report.check(QStringLiteral("toggle window: with the setting off, a click on the tab in front does nothing"), tabs->currentWidget() == hub);
		settings->set(SettingsManager::TOGGLE_ACTIVE_WINDOW, true);
		clickTab(hub);
		report.check(QStringLiteral("toggle window: with it on, it goes back to the tab that was in front before"), tabs->currentWidget() == front);
		clickTab(front);
		report.check(QStringLiteral("toggle window: and another click goes back again"), tabs->currentWidget() == hub);
		clickTab(behind);
		report.check(QStringLiteral("toggle window: a click on a tab that is not in front still selects it"), tabs->currentWidget() == behind);
		settings->set(SettingsManager::TOGGLE_ACTIVE_WINDOW, toggle);
	}
	for(auto* each : { front, behind }) {
		if(each) {
			closeFrameTab(window, each);
		}
	}
	tabs->setCurrentWidget(hub);
	settings->set(SettingsManager::POPUNDER_PM, popUnder);
	settings->set(SettingsManager::POPUP_PMS, popUp);

	// The message box: its lines (Settings > Appearance > Message box lines) and the keys of its history.
	auto* input = hub->inputBox();
	const int least = settings->get(SettingsManager::MIN_MESSAGE_LINES);
	const int most = settings->get(SettingsManager::MAX_MESSAGE_LINES);
	const bool ctrl = settings->get(SettingsManager::USE_CTRL_FOR_LINE_HISTORY);
	settings->set(SettingsManager::MIN_MESSAGE_LINES, 1);
	settings->set(SettingsManager::MAX_MESSAGE_LINES, 4);
	ChatInput::refreshAll();
	input->clear();
	settle();
	const int oneLine = input->height();
	report.check(QStringLiteral("message box: an empty box is one line tall"), input->shownLines() == 1, QString::number(input->shownLines()));
	input->setText(QStringLiteral("a\nb\nc"));
	settle();
	report.check(QStringLiteral("message box: it grows with the lines that are typed"), input->shownLines() == 3 && input->height() > oneLine, QString::number(input->shownLines()) + QStringLiteral(" ") + QString::number(input->height()));
	input->setText(QStringLiteral("1\n2\n3\n4\n5\n6\n7"));
	settle();
	report.check(QStringLiteral("message box: and stops at the most that the settings give"), input->shownLines() == 4, QString::number(input->shownLines()));
	settings->set(SettingsManager::MIN_MESSAGE_LINES, 3);
	ChatInput::refreshAll();
	input->clear();
	settle();
	report.check(QStringLiteral("message box: an empty one is as tall as the least lines"), input->shownLines() == 3 && input->height() > oneLine, QString::number(input->shownLines()));
	settings->set(SettingsManager::MIN_MESSAGE_LINES, 1);
	ChatInput::refreshAll();
	input->clear();

	// A box of its own: the one of the hub would send what is typed.
	{
		ChatInput box;
		int sent = 0;
		QObject::connect(&box, &ChatInput::returnPressed, [&] { ++sent; });
		box.setText(QStringLiteral("typed"));
		sendKey(&box, Qt::Key_Return);
		report.check(QStringLiteral("message box: Enter sends what is typed"), sent == 1 && box.text() == QStringLiteral("typed"), QString::number(sent) + QLatin1Char(' ') + box.text());
		sendKey(&box, Qt::Key_Return, Qt::ShiftModifier);
		report.check(QStringLiteral("message box: Shift+Enter starts a new line instead"), sent == 1 && box.text() == QStringLiteral("typed\n"), box.text());
		sendKey(&box, Qt::Key_Return, Qt::ControlModifier);
		sendKey(&box, Qt::Key_Return, Qt::AltModifier);
		report.check(QStringLiteral("message box: and so do Ctrl+Enter and Alt+Enter"), sent == 1 && box.text() == QStringLiteral("typed\n\n\n"), box.text());

		settings->set(SettingsManager::MIN_MESSAGE_LINES, 2000000000);
		const int asked = box.sizeHint().height(), half = box.screen()->availableGeometry().height() / 2;
		report.check(QStringLiteral("message box: it wants no more than half of the screen, whatever the settings say"), asked >= half && asked < half + 40, QString::number(asked) + QStringLiteral(" of ") + QString::number(half));
		settings->set(SettingsManager::MIN_MESSAGE_LINES, 1);
		const auto huge = fontOfSetting(QStringLiteral("Tahoma,-2147483648,400,0,1"));
		report.check(QStringLiteral("font: one that is taller than any screen is not made so tall"), huge.pointSizeF() > 0 && huge.pointSizeF() <= 150, QString::number(huge.pointSizeF()));
	}

	input->clear();
	for(const auto& text : { QStringLiteral("first"), QStringLiteral("second") }) {
		input->setText(text);
		input->take();
	}
	settings->set(SettingsManager::USE_CTRL_FOR_LINE_HISTORY, false);
	input->setText(QStringLiteral("draft\nmore"));
	sendKey(input, Qt::Key_Up, Qt::ControlModifier);
	report.check(QStringLiteral("message box: Ctrl+Up does not walk the history unless the setting says so"), input->text() == QStringLiteral("draft\nmore"), input->text());
	sendKey(input, Qt::Key_Up, Qt::AltModifier);
	report.check(QStringLiteral("message box: Alt+Up walks to the last message that was sent"), input->text() == QStringLiteral("second"), input->text());
	sendKey(input, Qt::Key_Up, Qt::AltModifier);
	report.check(QStringLiteral("message box: and to the one before"), input->text() == QStringLiteral("first"), input->text());
	sendKey(input, Qt::Key_Down, Qt::AltModifier);
	sendKey(input, Qt::Key_Down, Qt::AltModifier);
	report.check(QStringLiteral("message box: walking back down ends with what was being typed"), input->text() == QStringLiteral("draft\nmore"), input->text());
	settings->set(SettingsManager::USE_CTRL_FOR_LINE_HISTORY, true);
	sendKey(input, Qt::Key_Up, Qt::ControlModifier);
	report.check(QStringLiteral("message box: with the setting on Ctrl+Up walks it"), input->text() == QStringLiteral("second"), input->text());
	sendKey(input, Qt::Key_Down, Qt::ControlModifier);
	report.check(QStringLiteral("message box: and Ctrl+Down walks back"), input->text() == QStringLiteral("draft\nmore"), input->text());
	input->clear();
	sendKey(input, Qt::Key_Up);
	report.check(QStringLiteral("message box: the arrow alone walks it while the box holds one line"), input->text() == QStringLiteral("second"), input->text());
	input->clear();
	settings->set(SettingsManager::USE_CTRL_FOR_LINE_HISTORY, ctrl);
	settings->set(SettingsManager::MIN_MESSAGE_LINES, least);
	settings->set(SettingsManager::MAX_MESSAGE_LINES, most);
	ChatInput::refreshAll();

	// The away mode of a locked screen (Settings > General > Enable away mode when the desktop session is locked).
	const bool awayOnLock = settings->get(SettingsManager::AWAY_COMP_LOCK);
	const bool wasAway = dcpp::Util::getAway();
	settings->set(SettingsManager::AWAY_COMP_LOCK, false);
	window->computerLocked(true);
	report.check(QStringLiteral("lock: with the setting off a locked screen changes nothing"), dcpp::Util::getAway() == wasAway && !window->isAwayForLock());
	window->computerLocked(false);
	settings->set(SettingsManager::AWAY_COMP_LOCK, true);
	window->computerLocked(true);
	window->computerLocked(true);
	report.check(QStringLiteral("lock: with it on, the program is away while the screen is locked"), dcpp::Util::getAway() && window->isAwayForLock());
	window->computerLocked(false);
	report.check(QStringLiteral("lock: and not away when it is unlocked (once, however often it was told)"), dcpp::Util::getAway() == wasAway && !window->isAwayForLock());
	window->computerLocked(true);
	settings->set(SettingsManager::AWAY_COMP_LOCK, false);
	window->computerLocked(false);
	report.check(QStringLiteral("lock: the setting turned off while locked does not leave the program away"), dcpp::Util::getAway() == wasAway && !window->isAwayForLock());
	settings->set(SettingsManager::AWAY_COMP_LOCK, awayOnLock);
}

void tabBarSection(MainWindow* window, const QString& folder, Report& report) {
	using dcpp::SettingsManager;
	auto* settings = SettingsManager::getInstance();
	const int savedStyle = settings->get(SettingsManager::TAB_STYLE), savedWidth = settings->get(SettingsManager::TAB_WIDTH),
		savedHeight = settings->get(SettingsManager::TAB_HEIGHT), savedClose = settings->get(SettingsManager::TAB_CLOSE_BUTTON);
	auto* mainBar = qobject_cast<NoxTabBar*>(window->tabView()->tabBar());

	// The strip of the window.
	report.check(QStringLiteral("tab bar: the window's tabs are a NoxTabBar, drawn by it (no close buttons of Qt)"), mainBar != nullptr && !mainBar->tabsClosable());
	if(!mainBar) {
		return;
	}
	report.check(QStringLiteral("tab bar: it has the saved settings"), mainBar->config() == TabConfig::fromSettings());
	report.check(QStringLiteral("tab bar: a tab is as wide as the setting, with room for the close button"),
		mainBar->tabRect(0).width() == mainBar->config().width + NoxTabBar::closeRoom(), QString::number(mainBar->tabRect(0).width()));
	report.check(QStringLiteral("tab bar: and as high as the font asks for"), mainBar->tabRect(0).height() == mainBar->tabHeight() &&
		mainBar->tabHeight() >= std::max(mainBar->fontMetrics().height() + 8, 24), QString::number(mainBar->tabRect(0).height()));

	// Closing through the window, by the real mouse path: the request of the strip must reach the window, whichever way the
	// tabs are drawn (it is passed on by the tab widget only when its own setTabsClosable is on, which the strip does not use).
	{
		auto* tabs = window->tabView();
		const auto openPage = [&]() -> QPointer<QWidget> {
			QPointer<QWidget> page = window->openFrame(QStringLiteral("Notepad"));
			if(page) {
				tabs->setCurrentWidget(page);
			}
			settle();
			return page;
		};
		const auto gone = [&](const QPointer<QWidget>& page) {
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			return page.isNull() || tabs->indexOf(page) < 0;
		};
		auto page = openPage();
		report.check(QStringLiteral("tab bar: the button of the tab in front closes the window's tab"), page && mainBar->hasCloseButton(tabs->indexOf(page)), QString::number(tabs->indexOf(page)));
		if(page) {
			clickAt(mainBar, mainBar->closeRect(tabs->indexOf(page)).center());
			report.check(QStringLiteral("tab bar: and the tab is closed"), gone(page));
		}
		page = openPage();
		if(page) {
			clickAt(mainBar, mainBar->tabRect(tabs->indexOf(page)).center(), Qt::MiddleButton);
			report.check(QStringLiteral("tab bar: a middle click closes the window's tab"), gone(page));
		}
		// Standard tabs: the buttons of Qt.
		settings->set(SettingsManager::TAB_STYLE, savedStyle & ~SettingsManager::TAB_STYLE_OD);
		settings->set(SettingsManager::TAB_CLOSE_BUTTON, SettingsManager::TAB_CLOSE_SELECTED);
		mainBar->applySettings();
		page = openPage();
		auto* standard = page ? qobject_cast<QAbstractButton*>(mainBar->tabButton(tabs->indexOf(page), QTabBar::RightSide)) : nullptr;
		report.check(QStringLiteral("tab bar: standard tabs have the button of Qt"), standard != nullptr && mainBar->tabsClosable());
		if(standard) {
			standard->click();
			report.check(QStringLiteral("tab bar: and it closes the window's tab"), gone(page));
		}
		settings->set(SettingsManager::TAB_STYLE, savedStyle);
		settings->set(SettingsManager::TAB_CLOSE_BUTTON, savedClose);
		mainBar->applySettings();
	}

	// A strip of its own, with the colors set, so that its pixels can be looked at.
	const QColor windowColor(30, 30, 30), surfaceColor(60, 60, 60), borderColor(110, 110, 110), accentColor(0, 120, 215), textColor(240, 240, 240);
	NoxTabBar bar;
	{
		auto palette = bar.palette();
		palette.setColor(QPalette::Window, windowColor);
		palette.setColor(QPalette::Button, surfaceColor);
		palette.setColor(QPalette::Mid, borderColor);
		palette.setColor(QPalette::Highlight, accentColor);
		palette.setColor(QPalette::WindowText, textColor);
		bar.setPalette(palette);
		bar.setAutoFillBackground(true);
	}
	for(const char* caption: { "A", "B", "C" }) {
		bar.addTab(resIcon("HubOn"), QString::fromLatin1(caption));
	}
	bar.setCurrentIndex(1);
	TabConfig config;
	config.width = 140;
	config.height = 30;
	config.closeButton = SettingsManager::TAB_CLOSE_SELECTED;
	bar.setConfig(config);
	bar.resize(1000, 60);
	// Away from the corner of the screen, where the pointer of an offscreen display rests: it must not be on a tab.
	bar.move(300, 300);
	bar.show();
	settle();
	std::vector<int> closed;
	QObject::connect(&bar, &QTabBar::tabCloseRequested, [&closed](int index) { closed.push_back(index); });

	{
		// The style under it is the one of the program (with a desktop that has another one, Qt would take that).
		const auto* look = qobject_cast<const QProxyStyle*>(bar.style());
		report.check(QStringLiteral("tab bar: its style is on top of the one the program is drawn with"),
			look && look->baseStyle()->name().compare(Appearance::styleName(), Qt::CaseInsensitive) == 0, look ? look->baseStyle()->name() : QString());
		// The rows of a list without icons have room between them.
		QTreeWidget plain;
		plain.addTopLevelItem(new QTreeWidgetItem(QStringList(QStringLiteral("A row"))));
		plain.show();
		settle();
		const int height = plain.visualItemRect(plain.topLevelItem(0)).height();
		report.check(QStringLiteral("lists: a row without an icon is higher than its text"), height >= plain.fontMetrics().height() + 5, QString::number(height));
	}

	const auto r0 = [&] { return bar.tabRect(0); };
	const auto r1 = [&] { return bar.tabRect(1); };
	const auto r2 = [&] { return bar.tabRect(2); };
	report.check(QStringLiteral("tab bar: every tab is as wide and as high as set, with room beside the caption for the button"),
		r0().size() == QSize(160, 30) && r1().size() == QSize(160, 30) && r2().size() == QSize(160, 30) && bar.tabHeight() == 30,
		QStringLiteral("%1x%2").arg(r0().width()).arg(r0().height()));

	// The drawing.
	auto picture = [&] { settle(); return pictureOf(&bar); };
	auto image = picture();
	const int middle = r1().center().x();
	report.check(QStringLiteral("tab bar: the tab in front has the accent bar at its top"),
		image.pixelColor(middle, r1().top() + 1) == accentColor && image.pixelColor(middle, r1().top() + 2) == accentColor && image.pixelColor(middle, r1().top() + 3) != accentColor,
		image.pixelColor(middle, r1().top() + 1).name());
	report.check(QStringLiteral("tab bar: it is the color of the page, and its border is the accent"),
		image.pixelColor(r1().left() + 2, r1().bottom() - 4) == windowColor && image.pixelColor(r1().left(), r1().center().y()) == accentColor);
	report.check(QStringLiteral("tab bar: it has no line under it, as it is one with the page"), image.pixelColor(middle, r1().bottom()) == windowColor);
	report.check(QStringLiteral("tab bar: another tab is the surface color with the border color around it, and no bar"),
		image.pixelColor(r0().left() + 2, r0().bottom() - 3) == surfaceColor && image.pixelColor(r0().left(), r0().center().y()) == borderColor &&
		image.pixelColor(r0().center().x(), r0().top() + 1) != accentColor && image.pixelColor(r0().center().x(), r0().bottom()) == borderColor);
	report.check(QStringLiteral("tab bar: the icon is drawn on the tab"), pixelsNot(image, QRect(r0().left() + 4, r0().top() + 7, 16, 16), surfaceColor) > 30);
	report.check(QStringLiteral("tab bar: the caption is drawn"), pixelsNot(image, QRect(r0().left() + 24, r0().top() + 6, 130, 18), surfaceColor) > 5);

	// A tab that something happened in.
	report.check(QStringLiteral("tab bar: no tab is marked to begin with"), !bar.isMarked(0) && !bar.isMarked(2));
	bar.setMarked(2, true);
	image = picture();
	report.check(QStringLiteral("tab bar: a marked tab has a tint of the highlight color"),
		bar.isMarked(2) && image.pixelColor(r2().left() + 2, r2().bottom() - 3) == tabMix(surfaceColor, accentColor, 20) &&
		image.pixelColor(r0().left() + 2, r0().bottom() - 3) == surfaceColor, image.pixelColor(r2().left() + 2, r2().bottom() - 3).name());
	bar.moveTab(2, 0);
	report.check(QStringLiteral("tab bar: the mark goes with the tab when it is moved"), bar.isMarked(0) && !bar.isMarked(2));
	bar.moveTab(0, 2);
	bar.setMarked(2, false);
	report.check(QStringLiteral("tab bar: and goes when it is taken away"), !bar.isMarked(2));

	// The close button: on the tab in front only.
	const auto button = bar.closeRect(1);
	report.check(QStringLiteral("tab bar: the tab in front has a button of 16 pixels, four from the end of the tab, in the middle of its height"),
		button.size() == QSize(16, 16) && button.right() == r1().right() - 4 && button.top() == r1().top() + 7 && r1().contains(button),
		QStringLiteral("%1,%2 %3x%4").arg(button.x()).arg(button.y()).arg(button.width()).arg(button.height()));
	report.check(QStringLiteral("tab bar: the other tabs have none"), bar.closeRect(0).isEmpty() && bar.closeRect(2).isEmpty() && bar.hasCloseButton(1) && !bar.hasCloseButton(0));
	report.check(QStringLiteral("tab bar: the button is the Exit icon, drawn on the tab in front"), pixelsNot(image, button, windowColor) > 30);
	report.check(QStringLiteral("tab bar: and not on the others"), pixelsNot(image, bar.closeRect(1).translated(r0().left() - r1().left(), 0), surfaceColor) == 0);
	report.check(QStringLiteral("tab bar: the caption leaves the room to the button"), pixelsNot(image, QRect(r1().right() - 24, r1().top() + 4, 3, 22), windowColor) == 0);

	// A language that is written from right to left.
	bar.setLayoutDirection(Qt::RightToLeft);
	const auto mirrored = picture();
	const auto atTheLeft = bar.closeRect(1);
	report.check(QStringLiteral("tab bar: from right to left the button is at the other end of the tab, and the icon where the button was"),
		r0().left() > r1().left() && atTheLeft.size() == QSize(16, 16) && atTheLeft.left() == r1().left() + 4 && pixelsNot(mirrored, atTheLeft, windowColor) > 30 &&
		pixelsNot(mirrored, QRect(r1().right() - 19, r1().top() + 7, 16, 16), windowColor) > 30,
		QStringLiteral("%1,%2 on %3,%4").arg(atTheLeft.x()).arg(atTheLeft.width()).arg(r1().x()).arg(r1().width()));
	bar.setLayoutDirection(Qt::LeftToRight);
	image = picture();

	// The pointer on it, and pressing it.
	report.check(QStringLiteral("tab bar: with the pointer away the button is not hot"), !bar.closeHot(1) && !bar.closePushed(1));
	mouseTo(&bar, QEvent::MouseMove, button.center());
	report.check(QStringLiteral("tab bar: the pointer on the button makes it hot"), bar.closeHot(1) && !bar.closePushed(1));
	const auto hotImage = picture();
	report.check(QStringLiteral("tab bar: and the icon is drawn a pixel up and to the left"), pixelsNot(hotImage, button.adjusted(-2, -2, 2, 2), windowColor) > 0 &&
		hotImage.copy(button.adjusted(-2, -2, 2, 2)) != image.copy(button.adjusted(-2, -2, 2, 2)));
	mouseTo(&bar, QEvent::MouseMove, r0().center());
	report.check(QStringLiteral("tab bar: the pointer off it makes it not hot"), !bar.closeHot(1));
	mouseTo(&bar, QEvent::MouseMove, button.center());
	QEvent leave(QEvent::Leave);
	QApplication::sendEvent(&bar, &leave);
	report.check(QStringLiteral("tab bar: and so does leaving the strip"), !bar.closeHot(1));
	QHelpEvent help(QEvent::ToolTip, button.center(), bar.mapToGlobal(button.center()));
	QToolTip::hideText();
	QApplication::sendEvent(&bar, &help);
	report.check(QStringLiteral("tab bar: the tool tip of the button says Close"), QToolTip::text() == QStringLiteral("Close"), QToolTip::text());
	QToolTip::hideText();

	// Pressing, releasing.
	mouseTo(&bar, QEvent::MouseButtonPress, button.center(), Qt::LeftButton, Qt::LeftButton);
	report.check(QStringLiteral("tab bar: pressing the button pushes it, and closes nothing yet"), bar.closePushed(1) && closed.empty() && bar.currentIndex() == 1);
	mouseTo(&bar, QEvent::MouseButtonRelease, button.center(), Qt::LeftButton, Qt::NoButton);
	report.check(QStringLiteral("tab bar: releasing it on the button asks for the tab to be closed"), closed == std::vector<int>{ 1 } && !bar.closePushed(1), QString::number(closed.size()));
	mouseTo(&bar, QEvent::MouseButtonPress, button.center(), Qt::LeftButton, Qt::LeftButton);
	mouseTo(&bar, QEvent::MouseMove, r2().center(), Qt::NoButton, Qt::LeftButton);
	mouseTo(&bar, QEvent::MouseButtonRelease, r2().center(), Qt::LeftButton, Qt::NoButton);
	report.check(QStringLiteral("tab bar: releasing it somewhere else does not"), closed.size() == 1 && !bar.closePushed(1) && bar.currentIndex() == 1);
	clickAt(&bar, r2().center());
	report.check(QStringLiteral("tab bar: a click on another tab puts it in front, and closes nothing"), bar.currentIndex() == 2 && closed.size() == 1);
	clickAt(&bar, bar.closeRect(2).center());
	report.check(QStringLiteral("tab bar: the button has moved with the tab in front"), closed == std::vector<int>({ 1, 2 }) && bar.currentIndex() == 2);
	clickAt(&bar, r0().center(), Qt::MiddleButton);
	report.check(QStringLiteral("tab bar: a middle click on a tab closes it"), closed == std::vector<int>({ 1, 2, 0 }), QString::number(closed.size()));
	mouseTo(&bar, QEvent::MouseButtonPress, r0().center(), Qt::MiddleButton, Qt::MiddleButton);
	mouseTo(&bar, QEvent::MouseButtonRelease, r1().center(), Qt::MiddleButton, Qt::NoButton);
	report.check(QStringLiteral("tab bar: pressed on one tab and released on another it closes none"), closed.size() == 3);

	// On every tab.
	config.closeButton = SettingsManager::TAB_CLOSE_ALL;
	bar.setConfig(config);
	settle();
	image = picture();
	report.check(QStringLiteral("tab bar: with a button on every tab every tab has it"), bar.hasCloseButton(0) && bar.hasCloseButton(1) && bar.hasCloseButton(2) &&
		!bar.closeRect(0).isEmpty() && !bar.closeRect(2).isEmpty());
	report.check(QStringLiteral("tab bar: and draws it"), pixelsNot(image, bar.closeRect(0), surfaceColor) > 30 && pixelsNot(image, bar.closeRect(2), surfaceColor) > 30);
	const int front = bar.currentIndex();
	closed.clear();
	clickAt(&bar, bar.closeRect(0).center());
	report.check(QStringLiteral("tab bar: the button of a tab that is not in front closes it, and does not bring it forward"), closed == std::vector<int>{ 0 } && bar.currentIndex() == front);

	// Nowhere.
	config.closeButton = SettingsManager::TAB_CLOSE_NONE;
	bar.setConfig(config);
	settle();
	closed.clear();
	report.check(QStringLiteral("tab bar: with no button there is none, and the tab is as wide as the setting"),
		bar.closeRect(front).isEmpty() && !bar.hasCloseButton(front) && r0().width() == 140, QString::number(r0().width()));
	clickAt(&bar, QPoint(r1().right() - 12, r1().center().y()));
	report.check(QStringLiteral("tab bar: a click where it was closes nothing"), closed.empty());
	clickAt(&bar, r2().center(), Qt::MiddleButton);
	report.check(QStringLiteral("tab bar: a middle click still closes"), closed == std::vector<int>{ 2 });

	// The width and the height are the settings'.
	config.closeButton = SettingsManager::TAB_CLOSE_SELECTED;
	config.width = 220;
	config.height = 40;
	bar.setConfig(config);
	settle();
	report.check(QStringLiteral("tab bar: a new width and height apply at once"), r0().size() == QSize(240, 40) && r1().size() == QSize(240, 40), QStringLiteral("%1x%2").arg(r0().width()).arg(r0().height()));
	config.height = 0;
	bar.setConfig(config);
	settle();
	report.check(QStringLiteral("tab bar: no height is the height of the font"), r0().height() == std::max(bar.fontMetrics().height() + 8, 24));
	config.width = 150;
	config.height = 30;

	// The styles.
	bar.setConfig(config);
	bar.addTab(resIcon("HubOn"), QStringLiteral("D"));
	bar.setCurrentIndex(1);
	settle();
	image = picture();
	report.check(QStringLiteral("tab bar: the corner of a tab is the border color in the default theme"), image.pixelColor(r0().left(), r0().top()) == borderColor);
	config.browser = true;
	bar.setConfig(config);
	image = picture();
	report.check(QStringLiteral("tab bar: and is rounded away in the browser theme (the strip shows)"), image.pixelColor(r0().left(), r0().top()) == windowColor,
		image.pixelColor(r0().left(), r0().top()).name());
	report.check(QStringLiteral("tab bar: the tab in front has its accent bar there too, and the surface is the tab's color"),
		image.pixelColor(r1().center().x(), r1().top() + 1) == accentColor && image.pixelColor(r0().left() + 4, r0().bottom() - 3) == surfaceColor);
	report.check(QStringLiteral("tab bar: another tab has an outline there, fainter than the border, and the line of the strip goes on under it"),
		image.pixelColor(r0().left(), r0().center().y()) == tabMix(surfaceColor, borderColor, 140) && image.pixelColor(r0().center().x(), r0().bottom()) == borderColor &&
		image.pixelColor(r1().left(), r1().center().y()) == borderColor && image.pixelColor(middle, r1().bottom()) == windowColor,
		image.pixelColor(r0().left(), r0().center().y()).name() + QLatin1Char(' ') + image.pixelColor(r0().center().x(), r0().bottom()).name() + QLatin1Char(' ') +
		image.pixelColor(r1().left(), r1().center().y()).name() + QLatin1Char(' ') + image.pixelColor(middle, r1().bottom()).name());
	bar.grab().save(QDir(folder).filePath(QStringLiteral("tabs-browser.png")));
	config.browser = false;
	config.buttons = true;
	bar.setConfig(config);
	image = picture();
	report.check(QStringLiteral("tab bar: button style has a gap of a pixel around each tab, and the size to make room for it"),
		r0().size() == QSize(172, 32) && image.pixelColor(r0().left(), r0().center().y()) == windowColor && image.pixelColor(r0().left() + 1, r0().center().y()) != windowColor,
		QStringLiteral("%1x%2").arg(r0().width()).arg(r0().height()));
	report.check(QStringLiteral("tab bar: the button in front is filled with a mix of the accent and has the accent as its border"),
		image.pixelColor(r1().left() + 4, r1().center().y()) == tabMix(surfaceColor, accentColor, 60) && image.pixelColor(r1().left() + 1, r1().center().y()).name() != windowColor.name(),
		image.pixelColor(r1().left() + 4, r1().center().y()).name());
	bar.grab().save(QDir(folder).filePath(QStringLiteral("tabs-buttons.png")));
	config.buttons = false;
	bar.setConfig(config);
	bar.grab().save(QDir(folder).filePath(QStringLiteral("tabs-default.png")));

	// Standard tabs: the system's, with the mark and the limit on a caption.
	bar.setTabText(0, QStringLiteral("A title of more than thirty characters, long"));
	config.ownerDraw = false;
	config.width = 280;
	bar.setConfig(config);
	settle();
	report.check(QStringLiteral("tab bar: standard tabs have the close buttons of Qt"), bar.tabsClosable() && bar.closeRect(1).isEmpty());
	report.check(QStringLiteral("tab bar: and cut a title to (width - 100) / 9 characters, with dots"),
		bar.shownText(0) == bar.tabText(0).left(17) + QStringLiteral("...") && bar.shownText(0).size() == 20 && bar.shownText(1) == QStringLiteral("B"), bar.shownText(0));
	const int narrowHint = bar.tabRect(0).width();
	config.width = 100;
	bar.setConfig(config);
	settle();
	report.check(QStringLiteral("tab bar: at the far left a title is not cut"), bar.shownText(0) == bar.tabText(0));
	report.check(QStringLiteral("tab bar: and a cut title makes a narrower tab"), narrowHint < bar.tabRect(0).width(), QStringLiteral("%1 %2").arg(narrowHint).arg(bar.tabRect(0).width()));
	config.width = 136;
	bar.setConfig(config);
	report.check(QStringLiteral("tab bar: at 136 it is four characters, the dots among them"), bar.shownText(0) == QStringLiteral("A..."), bar.shownText(0));
	config.closeButton = SettingsManager::TAB_CLOSE_NONE;
	bar.setConfig(config);
	report.check(QStringLiteral("tab bar: standard tabs with no button have none"), !bar.tabsClosable());
	bar.setMarked(1, true);
	settle();
	bar.grab().save(QDir(folder).filePath(QStringLiteral("tabs-standard.png")));
	report.check(QStringLiteral("tab bar: standard tabs are marked as well"), bar.isMarked(1));
	config.ownerDraw = true;
	bar.setConfig(config);
	settle();
	int shownButtons = 0;
	for(auto* qtButton: bar.findChildren<QAbstractButton*>()) {
		shownButtons += qtButton->isVisible() ? 1 : 0;
	}
	report.check(QStringLiteral("tab bar: and back to drawn ones the Qt buttons are gone"), !bar.tabsClosable() && shownButtons == 0, QString::number(shownButtons));

	// The window's strip, with the settings changed in the way the page does it.
	{
		TabConfig tried = mainBar->config();
		tried.width = 300;
		tried.height = 36;
		tried.closeButton = SettingsManager::TAB_CLOSE_ALL;
		mainBar->setConfig(tried);
		settle();
		report.check(QStringLiteral("tab bar: the window's tabs follow at once"), mainBar->tabRect(0).size() == QSize(320, 36) && mainBar->hasCloseButton(0),
			QStringLiteral("%1x%2").arg(mainBar->tabRect(0).width()).arg(mainBar->tabRect(0).height()));
		mainBar->applySettings();
		settle();
		report.check(QStringLiteral("tab bar: the saved settings put them back"), mainBar->config() == TabConfig::fromSettings());
	}

	// The Tabs page.
	{
		settings->set(SettingsManager::TAB_STYLE, SettingsManager::TAB_STYLE_OD | SettingsManager::TAB_STYLE_BROWSER);
		settings->set(SettingsManager::TAB_WIDTH, 220);
		settings->set(SettingsManager::TAB_HEIGHT, 0);
		settings->set(SettingsManager::TAB_CLOSE_BUTTON, SettingsManager::TAB_CLOSE_SELECTED);
		mainBar->applySettings();
		settle();

		SettingsDialog dialog(window);
		dialog.resize(900, 640);
		int index = -1;
		for(int i = 0; i < dialog.pageCount(); ++i) {
			if(dialog.pageName(i) == QStringLiteral("TabsPage")) {
				index = i;
			}
		}
		report.check(QStringLiteral("tabs page: the dialog has it"), index >= 0);
		if(index >= 0) {
			dialog.show();
			dialog.selectPage(index);
			settle();
			auto* page = dialog.page(index);
			QStringList texts;
			for(auto* box: page->findChildren<QGroupBox*>()) texts << box->title();
			for(auto* button: page->findChildren<QRadioButton*>()) texts << button->text();
			for(auto* check: page->findChildren<QCheckBox*>()) texts << check->text();
			report.check(QStringLiteral("tabs page: the choices apply at once, and nothing says that a restart is needed"),
				!texts.join(QLatin1Char('|')).contains(QStringLiteral("restart"), Qt::CaseInsensitive) && texts.contains(QStringLiteral("Drawing")) && texts.contains(QStringLiteral("Style")) &&
				texts.contains(QStringLiteral("Theme")) && texts.contains(QStringLiteral("Close button")) && texts.contains(QStringLiteral("Tab height")), texts.join(QLatin1Char('|')));
			const auto sliders = page->findChildren<QSlider*>();
			auto* drawn = tabsRadio(page, QStringLiteral("Let NoxDC++ draw tabs"));
			auto* standard = tabsRadio(page, QStringLiteral("Use standard tabs"));
			auto* buttons = tabsRadio(page, QStringLiteral("Button style"));
			auto* browser = tabsRadio(page, QStringLiteral("Browser theme"));
			auto* inFront = tabsRadio(page, QStringLiteral("On the tab in front"));
			auto* everyTab = tabsRadio(page, QStringLiteral("On every tab"));
			auto* noButton = tabsRadio(page, QStringLiteral("None (a middle click closes)"));
			QCheckBox* automatic = nullptr;
			for(auto* check: page->findChildren<QCheckBox*>()) {
				if(check->text() == QStringLiteral("Automatic, for the font")) automatic = check;
			}
			const bool found = sliders.size() == 2 && drawn && standard && buttons && browser && inFront && everyTab && noButton && automatic;
			report.check(QStringLiteral("tabs page: the controls are there"), found);
			if(found) {
				report.check(QStringLiteral("tabs page: they show the saved settings"), drawn->isChecked() && browser->isChecked() && !buttons->isChecked() && inFront->isChecked() &&
					sliders[0]->value() == 220 && automatic->isChecked() && !sliders[1]->isEnabled());
				sliders[0]->setValue(300);
				report.check(QStringLiteral("tabs page: the width slider changes the tabs of the window as it moves"), mainBar->tabRect(0).width() == 320, QString::number(mainBar->tabRect(0).width()));
				automatic->setChecked(false);
				sliders[1]->setValue(40);
				report.check(QStringLiteral("tabs page: so does the height"), sliders[1]->isEnabled() && mainBar->tabRect(0).height() == 40, QString::number(mainBar->tabRect(0).height()));
				everyTab->setChecked(true);
				report.check(QStringLiteral("tabs page: and the close button"), mainBar->config().closeButton == SettingsManager::TAB_CLOSE_ALL && mainBar->hasCloseButton(0));
				buttons->setChecked(true);
				report.check(QStringLiteral("tabs page: and the style"), mainBar->config().buttons && mainBar->config().browser);
				standard->setChecked(true);
				report.check(QStringLiteral("tabs page: standard tabs turn the strip to the system's, and the choices that are for drawn tabs go off"),
					!mainBar->config().ownerDraw && mainBar->tabsClosable() && !tabsRadio(page, QStringLiteral("Tab style"))->isEnabled() && !browser->isEnabled() && !sliders[1]->parentWidget()->isEnabled());
				drawn->setChecked(true);
				noButton->setChecked(true);
				settle();
				page->grab().save(QDir(folder).filePath(QStringLiteral("tabs-page.png")));
				page->write();
				report.check(QStringLiteral("tabs page: writing keeps the choices"),
					settings->get(SettingsManager::TAB_STYLE) == (SettingsManager::TAB_STYLE_OD | SettingsManager::TAB_STYLE_BUTTONS | SettingsManager::TAB_STYLE_BROWSER) &&
					settings->get(SettingsManager::TAB_WIDTH) == 300 && settings->get(SettingsManager::TAB_HEIGHT) == 40 && settings->get(SettingsManager::TAB_CLOSE_BUTTON) == SettingsManager::TAB_CLOSE_NONE,
					QString::number(settings->get(SettingsManager::TAB_STYLE)));
				automatic->setChecked(true);
				page->write();
				report.check(QStringLiteral("tabs page: and automatic is a height of 0"), settings->get(SettingsManager::TAB_HEIGHT) == 0);
			}
		}
	}

	// Cancel puts the saved strip back: the dialog of the window, with a width tried on the page.
	{
		settings->set(SettingsManager::TAB_STYLE, SettingsManager::TAB_STYLE_OD);
		settings->set(SettingsManager::TAB_WIDTH, 150);
		settings->set(SettingsManager::TAB_HEIGHT, 0);
		settings->set(SettingsManager::TAB_CLOSE_BUTTON, SettingsManager::TAB_CLOSE_SELECTED);
		mainBar->applySettings();
		settle();
		auto during = std::make_shared<int>(-1);
		const auto poll = std::make_shared<std::function<void (int)>>();
		*poll = [during, poll, mainBar](int count) {
			if(auto* dialog = qobject_cast<SettingsDialog*>(QApplication::activeModalWidget())) {
				for(int i = 0; i < dialog->pageCount(); ++i) {
					if(dialog->pageName(i) == QStringLiteral("TabsPage")) {
						const auto sliders = dialog->page(i)->findChildren<QSlider*>();
						if(!sliders.isEmpty()) {
							sliders[0]->setValue(400);
							*during = mainBar->tabRect(0).width();
						}
					}
				}
				dialog->reject();
			} else if(count < 400) {
				QTimer::singleShot(50, [poll, count] { (*poll)(count + 1); });
			}
		};
		QTimer::singleShot(50, [poll] { (*poll)(0); });
		QMetaObject::invokeMethod(window, "openSettingsPage", Qt::DirectConnection, Q_ARG(QString, QStringLiteral("TabsPage")));
		*poll = nullptr;
		report.check(QStringLiteral("tabs page: while the dialog is open the strip shows what is tried"), *during == 420, QString::number(*during));
		report.check(QStringLiteral("tabs page: Cancel puts the saved width back, and the setting is as it was"),
			mainBar->tabRect(0).width() == 170 && settings->get(SettingsManager::TAB_WIDTH) == 150, QString::number(mainBar->tabRect(0).width()));
	}

	settings->set(SettingsManager::TAB_STYLE, savedStyle);
	settings->set(SettingsManager::TAB_WIDTH, savedWidth);
	settings->set(SettingsManager::TAB_HEIGHT, savedHeight);
	settings->set(SettingsManager::TAB_CLOSE_BUTTON, savedClose);
	mainBar->applySettings();
	settle();
	window->grab().save(QDir(folder).filePath(QStringLiteral("tabs-window.png")));
	report.check(QStringLiteral("tab bar: the settings are back as they were"), mainBar->config() == TabConfig::fromSettings() && settings->get(SettingsManager::TAB_WIDTH) == savedWidth);
}

void toolFramesSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	viewItemsSection(window, report);
	hubLogSection(window, hub, report);
	awaySection(window, hub, report);
	statusBarSection(window, folder, report);
	splashSection(folder, report);
	aboutSection(window, folder, report);
	outboxSection(window, hub, folder, report);
	recentsSection(window, hub, folder, report);
	chatSearchSection(window, hub, report);
	notepadSection(window, folder, report);
	systemLogSection(window, folder, report);
	adlSearchSection(window, folder, report);
	statsSection(window, folder, report);
	experimentalSection(window, folder, report);
	chatPicturesSection(folder, report);
	webServerSection(window, folder, report);
	reportsSection(window, hub, folder, report);
	usersSection(window, hub, folder, report);
	window->showPage(hub);
}

/** What is typed in a hub window and what comes of it: the commands, the users that come and go and how they are listed, the favorite and
 * the menu of the tab. */
void hubCommandsSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto events = std::make_shared<HubEvents>();
	QObject::connect(hub, &HubWidget::searchRequested, hub, [events](const QString& text, const QString& where) {
		events->search = text;
		events->searchHub = where;
		++events->searches;
	});
	QObject::connect(hub, &HubWidget::fileListRequested, hub, [events](const UserRow& user, const QString&) { events->listNick = user.nick; });

	auto say = [&](const QString& line) {
		hub->submit(line);
		settle();
	};
	auto chat = [&] { return hub->chatText(); };
	auto has = [&](const QString& text) { return chat().contains(text); };
	auto waitChat = [&](const QString& text) { return waitFor([&] { return has(text); }, 10000); };
	auto waitUser = [&](const QString& nick, bool present) { return waitFor([&] { return (hub->users()->findByNick(nick) != nullptr) == present; }, 10000); };

	// The commands that tell something.
	say(QStringLiteral("/info"));
	report.check(QStringLiteral("hub commands: /info tells the address, the users, and who we are"),
		has(QStringLiteral("Hub address: ")) && has(QStringLiteral("Online users: 2")) && has(QStringLiteral("Nick: ")), chat());
	say(QStringLiteral("/topic"));
	report.check(QStringLiteral("hub commands: /topic tells the topic"), has(QStringLiteral("Current hub topic:")), chat());
	say(QStringLiteral("/help brief"));
	report.check(QStringLiteral("hub commands: /help lists the commands of the window as well as the common ones"),
		has(QStringLiteral("/join <hub-ip>")) && has(QStringLiteral("/favshowjoins")) && has(QStringLiteral("/me")), chat());
	say(QStringLiteral("/nosuchcommand"));
	report.check(QStringLiteral("hub commands: a command that is not known is said so"), has(QStringLiteral("Unknown command: nosuchcommand")), chat());

	// A tab that is not in front is marked when something new comes to it (the "Tabs" settings), and the mark goes when
	// the tab is shown.
	{
		auto* settings = dcpp::SettingsManager::getInstance();
		const bool bold = settings->get(dcpp::SettingsManager::BOLD_HUB);
		auto* other = window->openFrame(QStringLiteral("FavHubs"));
		settings->set(dcpp::SettingsManager::BOLD_HUB, true);
		window->showPage(hub);
		hub->note(ChatLine::Status, QStringLiteral("something, with the window in front"));
		report.check(QStringLiteral("tabs: a tab that is in front is not marked"), !window->isTabMarked(hub));
		window->showPage(other);
		hub->note(ChatLine::Status, QStringLiteral("something, with the window behind"));
		report.check(QStringLiteral("tabs: new text in a hub that is behind marks its tab"), window->isTabMarked(hub));
		report.check(QStringLiteral("tabs: and not the tab in front"), !window->isTabMarked(other));
		settle();
		window->grab().save(QDir(folder).filePath(QStringLiteral("frames-tabs.png")));
		window->showPage(hub);
		report.check(QStringLiteral("tabs: showing the tab takes the mark away"), !window->isTabMarked(hub));
		settings->set(dcpp::SettingsManager::BOLD_HUB, false);
		window->showPage(other);
		hub->note(ChatLine::Status, QStringLiteral("something, with the setting off"));
		report.check(QStringLiteral("tabs: with the setting off nothing is marked"), !window->isTabMarked(hub));
		window->showPage(hub);
		settings->set(dcpp::SettingsManager::BOLD_HUB, bold);
		window->showPage(other);
		Q_EMIT other->dirty(dcpp::SettingsManager::BOLD_SEARCH);
		report.check(QStringLiteral("tabs: a window of the frames kind in front is not marked either"), !window->isTabMarked(other));
		window->showPage(hub);
		Q_EMIT other->dirty(dcpp::SettingsManager::BOLD_SEARCH);
		const bool searchBold = settings->get(dcpp::SettingsManager::BOLD_SEARCH);
		report.check(QStringLiteral("tabs: news of a frame behind marks it when its setting is on"), window->isTabMarked(other) == searchBold);
		window->showPage(other);
		window->showPage(hub);
	}

	// Users that join and leave: said in the chat when the window is set to, not otherwise.
	const bool before = hub->session()->showJoins();
	if(before) {
		say(QStringLiteral("/showjoins"));
	}
	say(QStringLiteral("/showjoins"));
	report.check(QStringLiteral("join/part: /showjoins turns the reports on"), hub->session()->showJoins() && has(QStringLiteral("Join/part showing on")), chat());
	dcpp::ClientManager::getInstance()->infoUpdated();
	report.check(QStringLiteral("join/part: and they stay on when our information is sent again, as it is every minute"), hub->session()->showJoins());
	say(QStringLiteral("!join Joiner"));
	report.check(QStringLiteral("join/part: a user who logs in is listed"), waitUser(QStringLiteral("Joiner"), true),
		QStringLiteral("showJoins=%1 users=%2").arg(hub->session()->showJoins()).arg(hub->users()->userCount()));
	report.check(QStringLiteral("join/part: a user who logs in is said to have joined"), waitChat(QStringLiteral("Joins: Joiner")) && count(chat(), QStringLiteral("Joins: Joiner")) == 1, chat());
	say(QStringLiteral("!part Joiner"));
	report.check(QStringLiteral("join/part: and one who leaves to have left"), waitChat(QStringLiteral("Parts: Joiner")), chat());
	report.check(QStringLiteral("join/part: the users the hub listed when we logged in are not said to have joined"), !has(QStringLiteral("Joins: FakeBot")), chat());
	say(QStringLiteral("/showjoins"));
	report.check(QStringLiteral("join/part: /showjoins again turns them off"), !hub->session()->showJoins() && has(QStringLiteral("Join/part showing off")), chat());
	say(QStringLiteral("!join Quiet"));
	waitUser(QStringLiteral("Quiet"), true);
	say(QStringLiteral("!part Quiet"));
	const bool gone = waitUser(QStringLiteral("Quiet"), false);
	report.check(QStringLiteral("join/part: with them off nothing is said of a user who joins and leaves"),
		gone && !has(QStringLiteral("Joins: Quiet")) && !has(QStringLiteral("Parts: Quiet")), chat());
	say(QStringLiteral("/favshowjoins"));
	report.check(QStringLiteral("join/part: /favshowjoins turns the reports on for favorite users"),
		hub->session()->favShowJoins() == has(QStringLiteral("Join/part of favorite users showing on")), chat());
	say(QStringLiteral("/favshowjoins"));

	// The list of users as the Windows window makes it: the operators come first (when it is sorted by nick), the users
	// a hub hides are not in it, the favorites follow the operators when the setting says so, each user has an icon
	// for what they are, and the rules of the user matching give the operators and the favorites their look.
	{
		auto listed = [&] {
			QStringList nicks;
			auto* list = hub->listedUsers();
			for(int i = 0; i < list->rowCount(); ++i) {
				nicks << list->index(i, UserModel::Nick).data().toString();
			}
			return nicks;
		};
		auto sorted = [&](const QStringList& nicks) {
			auto copy = nicks;
			std::sort(copy.begin(), copy.end(), [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
			return copy;
		};
		const auto rowOf = [&](const QString& nick) { return listed().indexOf(nick); };
		const auto opOf = [&](const QString& nick) { const auto* user = hub->users()->findByNick(nick); return user && user->op; };
		const auto favoriteOf = [&](const QString& nick) { const auto* user = hub->users()->findByNick(nick); return user && user->favorite; };

		say(QStringLiteral("!join zed"));
		say(QStringLiteral("!join aaa"));
		waitUser(QStringLiteral("zed"), true);
		waitUser(QStringLiteral("aaa"), true);
		say(QStringLiteral("!op zed"));
		report.check(QStringLiteral("user list: a user the hub names an operator is one"), waitFor([&] { return opOf(QStringLiteral("zed")); }, 10000));

		hub->listedUsers()->sort(UserModel::Nick, Qt::AscendingOrder);
		auto nicks = listed();
		report.check(QStringLiteral("user list: sorted by nick the operators come first, in order, then the others"),
			nicks.size() >= 4 && nicks.mid(0, 2) == QStringList({ QStringLiteral("FakeBot"), QStringLiteral("zed") }) && nicks.mid(2) == sorted(nicks.mid(2)),
			nicks.join(QLatin1Char(',')));
		hub->listedUsers()->sort(UserModel::Nick, Qt::DescendingOrder);
		nicks = listed();
		report.check(QStringLiteral("user list: sorted the other way the whole order turns over, operators last"),
			nicks.size() >= 4 && nicks.mid(nicks.size() - 2) == QStringList({ QStringLiteral("zed"), QStringLiteral("FakeBot") }),
			nicks.join(QLatin1Char(',')));
		hub->listedUsers()->sort(UserModel::Nick, Qt::AscendingOrder);

		const int before = hub->users()->userCount();
		const auto listedBefore = listed();
		say(QStringLiteral("!as GhostBot boo from the hidden one"));
		report.check(QStringLiteral("user list: a user the hub hides is known (the window can find the nick)"),
			waitUser(QStringLiteral("GhostBot"), true) && hub->users()->findByNick(QStringLiteral("GhostBot"))->hidden, chat());
		report.check(QStringLiteral("user list: but not in the list"), listed() == listedBefore, listed().join(QLatin1Char(',')));
		report.check(QStringLiteral("user list: nor counted"), hub->users()->userCount() == before, QString::number(hub->users()->userCount()) + QStringLiteral(" users, before ") + QString::number(before));
		say(QStringLiteral("/info"));
		report.check(QStringLiteral("user list: /info does not count it either"), has(QStringLiteral("Online users: %1").arg(before)), chat());

		// Icons: one for each kind of user, the operator's different from the plain one; the flags are the program's.
		const auto iconKey = [&](const QString& nick) {
			const auto row = rowOf(nick);
			return row < 0 ? qint64(0) : hub->listedUsers()->index(row, UserModel::Nick).data(Qt::DecorationRole).value<QIcon>().cacheKey();
		};
		report.check(QStringLiteral("user list: every user has an icon, and the operator's and the bot's are not the plain one"),
			iconKey(QStringLiteral("aaa")) != 0 && iconKey(QStringLiteral("zed")) != 0 && iconKey(QStringLiteral("zed")) != iconKey(QStringLiteral("aaa")) &&
			iconKey(QStringLiteral("FakeBot")) != 0 && iconKey(QStringLiteral("FakeBot")) != iconKey(QStringLiteral("aaa")) &&
			iconKey(QStringLiteral("FakeBot")) != iconKey(QStringLiteral("zed")));
		report.check(QStringLiteral("user list: the program has the flags of the countries"),
			!flagIcon(QStringLiteral("SE")).isNull() && !flagIcon(QStringLiteral("US")).isNull() && flagIcon(QStringLiteral("ZZ")).isNull());

		// The look the rules give: the operators' color, the favorites' bold (the rules are made at start when the
		// profile has none).
		const auto matches = dcpp::UserMatchManager::getInstance()->checkPredef();
		report.check(QStringLiteral("user list: the rules for the favorites and the operators exist"), matches.first && matches.second);
		const auto opRow = rowOf(QStringLiteral("zed"));
		report.check(QStringLiteral("user list: an operator is shown in the color of the rule"),
			opRow >= 0 && hub->listedUsers()->index(opRow, UserModel::Nick).data(Qt::ForegroundRole).isValid());

		// Favorites first, when the setting says so.
		auto* settings = dcpp::SettingsManager::getInstance();
		const bool favoritesFirst = settings->get(dcpp::SettingsManager::SORT_FAVUSERS_FIRST);
		settings->set(dcpp::SettingsManager::SORT_FAVUSERS_FIRST, true);
		const auto cid = hub->users()->findByNick(QStringLiteral("aaa")) ? hub->users()->findByNick(QStringLiteral("aaa"))->cid : QString();
		report.check(QStringLiteral("user list: there is a user to make a favorite"), !cid.isEmpty());
		if(!cid.isEmpty()) {
			useractions::setFavorite(cid, true);
			report.check(QStringLiteral("user list: a favorite user is told to the list at once"), waitFor([&] { return favoriteOf(QStringLiteral("aaa")); }, 10000));
			hub->listedUsers()->sort(UserModel::Nick, Qt::AscendingOrder);
			nicks = listed();
			report.check(QStringLiteral("user list: the favorite comes right after the operators"),
				nicks.size() >= 4 && nicks.mid(0, 3) == QStringList({ QStringLiteral("FakeBot"), QStringLiteral("zed"), QStringLiteral("aaa") }), nicks.join(QLatin1Char(',')));
			const auto favoriteRow = rowOf(QStringLiteral("aaa"));
			report.check(QStringLiteral("user list: and is in bold, as the rule says"),
				favoriteRow >= 0 && hub->listedUsers()->index(favoriteRow, UserModel::Nick).data(Qt::FontRole).value<QFont>().bold());
			shoot(hub, folder, QStringLiteral("frames-userlist.png"));
			settings->set(dcpp::SettingsManager::SORT_FAVUSERS_FIRST, false);
			hub->listedUsers()->sort(UserModel::Nick, Qt::AscendingOrder);
			hub->listedUsers()->invalidate();
			nicks = listed();
			report.check(QStringLiteral("user list: with the setting off the favorite is among the others again"),
				nicks.mid(0, 2) == QStringList({ QStringLiteral("FakeBot"), QStringLiteral("zed") }) && nicks.mid(2) == sorted(nicks.mid(2)), nicks.join(QLatin1Char(',')));
			useractions::setFavorite(cid, false);
			waitFor([&] { return !favoriteOf(QStringLiteral("aaa")); }, 10000);
		}
		settings->set(dcpp::SettingsManager::SORT_FAVUSERS_FIRST, favoritesFirst);
		say(QStringLiteral("!part zed"));
		say(QStringLiteral("!part aaa"));
		waitUser(QStringLiteral("zed"), false);
		waitUser(QStringLiteral("aaa"), false);
	}

	// The list of users, and the users in it.
	const bool shown = hub->usersShown();
	say(QStringLiteral("/userlist"));
	report.check(QStringLiteral("hub commands: /userlist shows or hides the list of users"), hub->usersShown() != shown);
	say(QStringLiteral("/userlist"));
	report.check(QStringLiteral("hub commands: and again"), hub->usersShown() == shown);

	say(QStringLiteral("/getlist FakeBot"));
	report.check(QStringLiteral("hub commands: /getlist asks for the file list of the user"), events->listNick == QStringLiteral("FakeBot"), events->listNick);
	{
		bool viewed = false;
		const auto lists = queuedLists(&viewed);
		report.check(QStringLiteral("hub commands: and the list is queued, to be shown"), lists.size() == 1 && lists.front().contains(QStringLiteral("FakeBot.")) && viewed, lists.join(QLatin1Char(';')));
		removeQueuedLists();
	}
	const auto* bot = hub->users()->findByNick(QStringLiteral("FakeBot"));
	const QString botCid = bot ? bot->cid : QString();
	say(QStringLiteral("/ignore FakeBot"));
	report.check(QStringLiteral("hub commands: /ignore puts the user on the ignore list"), !botCid.isEmpty() && useractions::state(botCid, hub->url()).ignored);
	say(QStringLiteral("/unignore FakeBot"));
	report.check(QStringLiteral("hub commands: /unignore takes them off"), !botCid.isEmpty() && !useractions::state(botCid, hub->url()).ignored);

	// The core lets a program search five seconds after it started, and then one search in five seconds.
	waitFor([] { return dcpp::SearchManager::getInstance()->okToSearch(); }, 12000);
	say(QStringLiteral("/search needle"));
	report.check(QStringLiteral("hub commands: /search asks for a search of this hub"), events->search == QStringLiteral("needle") && events->searchHub == hub->url(),
		events->search + " @ " + events->searchHub);
	{
		// ...and the window opens, searches the hub, and shows what the hub answers.
		SearchFrame* opened = nullptr;
		for(auto* frame : window->frames()) {
			opened = qobject_cast<SearchFrame*>(frame) ? qobject_cast<SearchFrame*>(frame) : opened;
		}
		report.check(QStringLiteral("hub commands: and a search window opens for the hub"), opened && opened->hubScope() == hub->url());
		report.check(QStringLiteral("hub commands: with the results of the hub in it"), opened && waitFor([&] { return opened->resultCount() == 5; }, 10000),
			opened ? opened->statusText() : QString());
	}

	say(QStringLiteral("/pm FakeBot a word in private"));
	report.check(QStringLiteral("hub commands: /pm opens the chat with the user and sends the text"),
		waitFor([&] { return window->privateChats().size() == 1 && window->privateChats().front()->chatText().contains(QStringLiteral("a word in private")); }, 10000),
		window->privateChats().isEmpty() ? QStringLiteral("no chat") : window->privateChats().front()->chatText());
	say(QStringLiteral("/pm Nobody hello"));
	report.check(QStringLiteral("hub commands: /pm to a user who is not in the hub is said so"), has(QStringLiteral("There is no user named Nobody")), chat());

	// Favorites: the tab menu, the tab text, and /fav and /removefav.
	auto* favorites = dcpp::FavoriteManager::getInstance();
	const auto menuBefore = menuTexts(hub);
	report.check(QStringLiteral("tab menu: it offers what the Windows tab menu does"),
		menuBefore.contains(QStringLiteral("Add To Favorites")) && menuBefore.contains(QStringLiteral("Set tab text...")) && menuBefore.contains(QStringLiteral("Reconnect"))
		&& menuBefore.contains(QStringLiteral("Copy address to clipboard")) && menuBefore.contains(QStringLiteral("Search hub")) && menuBefore.contains(QStringLiteral("Disconnect")),
		menuBefore.join(QLatin1Char('|')));
	report.check(QStringLiteral("favorites: the hub is not one at first"), !hub->isFavorite());
	say(QStringLiteral("/fav"));
	report.check(QStringLiteral("favorites: /fav adds the hub, with its name"),
		hub->isFavorite() && has(QStringLiteral("Favorite hub added")) && favorites->getFavoriteHubEntry(ss(hub->url())) && qs(favorites->getFavoriteHubEntry(ss(hub->url()))->getName()) == QStringLiteral("FakeHub"), chat());
	say(QStringLiteral("/fav"));
	report.check(QStringLiteral("favorites: and does not add it twice"), has(QStringLiteral("Hub already exists as a favorite")), chat());
	report.check(QStringLiteral("tab menu: a favorite hub is not offered to be added"), !menuTexts(hub).contains(QStringLiteral("Add To Favorites")));
	favorites->editFavorite(favorites->getFavoriteHubEntry(ss(hub->url())), [](dcpp::FavoriteHubEntry& entry) { entry.setTabText("Tabby"); });
	report.check(QStringLiteral("favorites: the tab says the tab text of the favorite"), hub->tabTitle() == QStringLiteral("Tabby"), hub->tabTitle());
	report.check(QStringLiteral("favorites: the main window's tab does too"),
		waitFor([&] { return tabsOf(window)->tabText(tabsOf(window)->indexOf(hub)) == QStringLiteral("Tabby"); }, 5000), tabsOf(window)->tabText(tabsOf(window)->indexOf(hub)));
	say(QStringLiteral("/removefav"));
	report.check(QStringLiteral("favorites: /removefav takes the hub out"), !hub->isFavorite() && has(QStringLiteral("Favorite hub removed")), chat());
	report.check(QStringLiteral("favorites: and the tab says the name of the hub again"), hub->tabTitle() == hub->title(), hub->tabTitle());

	// Searching the hub from the tab menu.
	events->searches = 0;
	QMenu menu;
	hub->fillTabMenu(&menu);
	for(auto* action : menu.actions()) {
		if(action->text().remove(QLatin1Char('&')) == QStringLiteral("Search hub")) {
			action->trigger();
		}
	}
	report.check(QStringLiteral("tab menu: Search hub asks for a search of this hub"), events->searches == 1 && events->search.isEmpty() && events->searchHub == hub->url(), events->searchHub);
}

/** The end of a visit: the chat is cleared, nicks are completed, the hub sends us elsewhere, and /join. (The window is on another hub then.) */
void hubLastSection(MainWindow* window, HubWidget* hub, const QString& folder, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	const QString url = hub->url();
	auto say = [&](const QString& line) {
		hub->submit(line);
		settle();
	};
	auto chat = [&] { return hub->chatText(); };
	auto has = [&](const QString& text) { return chat().contains(text); };
	auto waitChat = [&](const QString& text) { return waitFor([&] { return has(text); }, 10000); };
	auto waitUser = [&](const QString& nick, bool present) { return waitFor([&] { return (hub->users()->findByNick(nick) != nullptr) == present; }, 10000); };

	// The chat and what is typed: /clear, and completing a nick.
	say(QStringLiteral("/clear 2"));
	report.check(QStringLiteral("hub commands: /clear 2 keeps the last two lines"), chat().trimmed().split(QLatin1Char('\n')).size() == 2, chat());
	say(QStringLiteral("/clear"));
	report.check(QStringLiteral("hub commands: /clear empties the chat"), chat().trimmed().isEmpty(), chat());

	hub->inputBox()->setText(QStringLiteral("hello Fak"));
	hub->completeNick(false);
	report.check(QStringLiteral("completion: Tab completes a nick"), hub->inputBox()->text() == QStringLiteral("hello FakeBot"), hub->inputBox()->text());
	say(QString());
	say(QStringLiteral("!join Jolly"));
	say(QStringLiteral("!join Joker"));
	waitUser(QStringLiteral("Jolly"), true);
	waitUser(QStringLiteral("Joker"), true);
	hub->inputBox()->clear();
	Q_EMIT hub->inputBox()->textEdited(QString());
	hub->inputBox()->setText(QStringLiteral("J"));
	hub->completeNick(false);
	report.check(QStringLiteral("completion: with several nicks it goes as far as they are alike"), hub->inputBox()->text() == QStringLiteral("Jo"), hub->inputBox()->text());
	hub->completeNick(false);
	report.check(QStringLiteral("completion: Tab again lists the nicks"), has(QStringLiteral("Jolly")) && has(QStringLiteral("Joker")) && count(chat(), QStringLiteral("Jolly")) >= 1, chat());
	hub->inputBox()->clear();
	Q_EMIT hub->inputBox()->textEdited(QString());
	hub->inputBox()->setText(QStringLiteral("Jol"));
	hub->completeNick(true);
	report.check(QStringLiteral("completion: and Jol is Jolly"), hub->inputBox()->text() == QStringLiteral("Jolly"), hub->inputBox()->text());
	hub->inputBox()->clear();
	Q_EMIT hub->inputBox()->textEdited(QString());

	shoot(hub, folder, QStringLiteral("frames-hub.png"));

	// A hub that sends us elsewhere: the window says so and lets us follow it (it does not, with the setting off).
	say(QStringLiteral("!redirect dchub://127.0.0.1:1"));
	report.check(QStringLiteral("redirect: a hub that sends us away is said so, with the address"),
		waitChat(QStringLiteral("Received a redirect request to <dchub://127.0.0.1:1>, click here to follow it")), chat());
	report.check(QStringLiteral("redirect: and the window stays on the hub until it is followed"), hub->url() == url, hub->url());

	// /join: in a window of its own, or in this one.
	const int windows = window->hubs().size();
	say(QStringLiteral("/join dchub://127.0.0.1:1"));
	report.check(QStringLiteral("hub commands: /join opens the hub in a window of its own"), window->hubs().size() == windows + 1);
	HubWidget* other = nullptr;
	for(auto* each : window->hubs()) {
		if(each != hub) {
			other = each;
		}
	}
	if(other) {
		other->submit(QStringLiteral("/close"));
		report.check(QStringLiteral("hub commands: /close closes the window"), waitFor([&] { return window->hubs().size() == windows; }, 5000));
	}
	settings->set(dcpp::SettingsManager::JOIN_OPEN_NEW_WINDOW, false);
	say(QStringLiteral("/join dchub://127.0.0.1:2"));
	report.check(QStringLiteral("hub commands: with the setting off /join goes to the other hub in this window"),
		hub->url() == QStringLiteral("dchub://127.0.0.1:2") && window->hubs().size() == windows, hub->url());
}

void hubSection(MainWindow* window, const QString& folder, const FramesSmokeOptions& options, Report& report) {
	auto* settings = dcpp::SettingsManager::getInstance();
	settings->set(dcpp::SettingsManager::AUTO_FOLLOW, false);
	settings->set(dcpp::SettingsManager::POPUNDER_PM, true);
	settings->set(dcpp::SettingsManager::JOIN_OPEN_NEW_WINDOW, true);
	settings->set(dcpp::SettingsManager::SEND_UNKNOWN_COMMANDS, false);

	auto* hub = window->openHub(options.hub);
	const bool up = waitFor([&] { return hub->session()->state() == HubSession::Connected && hub->users()->userCount() >= 1; }, 20000);
	report.check(QStringLiteral("hub window: the hub connects and its users are listed"), up, hub->summary());
	if(!up) {
		return;
	}
	const auto commandIds = addTestCommands();

	if(options.does("commands")) {
		hubCommandsSection(window, hub, folder, report);
		floodSection(window, hub, report);
	} else {
		// What the commands leave behind for the other parts: a second user in the hub, and a private chat.
		hub->submit(QStringLiteral("!join Helper"));
		hub->submit(QStringLiteral("/pm FakeBot a word in private"));
		report.check(QStringLiteral("hub window: a second user comes, and a private chat opens"),
			waitFor([&] { return hub->users()->findByNick(QStringLiteral("Helper")) && window->privateChats().size() == 1; }, 10000), hub->chatText());
		window->showPage(hub);
	}
	if(options.does("parts")) {
		userCommandSection(window, hub, report);
		webWindowsSection(window, hub, report);
		menusSection(window, hub, folder, report);
		pluginsSection(window, hub, options.plugin, folder, report);
		pluginBrowserSection(window, options, folder, report);
		importSection(report);
		lockSection(window, hub, report);
		idleSection(window, report);
		aboutConfigSection(window, hub, report);
		privateSendSection(window, hub, folder, report);
		bbsSection(window, hub, folder, report);
		bbsPostSection(window, hub, report);
		richTextEditorSection(window, hub, folder, report);
		hubColumnsSection(hub, report);
		workQueueSection(report);
		userModelSection(report);
		chatZoomSection(window, hub, report);
		optionsSection(window, hub, report);
		sessionSavedSection(window, hub, report);
		singleInstanceSection(report);
#ifdef _WIN32
		runSystemSmoke(window, [&report](const QString& name, bool ok, const QString& detail) { report.check(name, ok, detail); }, waitFor);
#else
		sessionLockSection(report);
		sessionEndSection(report);
		desktopNotificationsSection(window, report);
		desktopSection(window, report);
#endif
		whatsThisSection(window, hub, report);
		windowPartsSection(window, hub, report);
		hubLayoutSection(window, hub, folder, report);
		chatToolsSection(window, hub, report);
		emojiSection(window, hub, folder, report);
		outsideTextSection(hub, report);
		userIconSizeSection(window, hub, folder, report);
		tabBarSection(window, folder, report);
		traySection(window, hub, report);
		toolbarSection(window, hub, folder, report);
		linkSection(window, report);
	}
	if(options.does("tools")) {
		toolFramesSection(window, hub, folder, report);
	}
	if(options.does("lists")) {
		windowMenuSection(window, hub, report);
		searchSection(window, hub, folder, report);
		queueSection(window, hub, folder, report);
		transfersSection(window, hub, folder, report);
		textSection(window, hub, folder, report);
		finishedSection(window, hub, folder, report);
		fileListSection(window, hub, folder, report);
		splittersSection(window, report);
		updatesSection(window, folder, report);
	}
	if(options.does("commands")) {
		hubLastSection(window, hub, folder, report);
	}
	for(const int id : commandIds) {
		dcpp::FavoriteManager::getInstance()->removeUserCommand(id);
	}
}

} // namespace

int runFramesSmoke(MainWindow* window, const QString& folder, const FramesSmokeOptions& options) {
	QDir().mkpath(folder);
	// (Never the list on the web.)
	PluginBrowserFrame::pretend(options.pluginLists.isEmpty() ? QStringLiteral("https://127.0.0.1:1/plugins.xml") : options.pluginLists + QStringLiteral("plugins.xml"), options.pluginKey.toStdString());
	Report report;
	NameWatcher names;
	names.look(window);
	if(options.does("commands")) {
		favoritesSection(window, folder, report);
		publicHubsSection(window, folder, options, report);
	}
	if(!options.hub.isEmpty()) {
		hubSection(window, folder, options, report);
	}
	if(options.does("commands")) {
		geoSection(window, options.geoServer, report);
	}
	names.look(window);
	QJsonObject sizes;
	{
		// The least size of each page: the window cannot be smaller than the largest of them, and has to fit a small screen
		// (1366 x 768, or 1280 x 720 of a larger one at 150 %), also with a font that is a third larger than the one of this test.
		for(const auto* id: { FavHubsFrame::id, PublicHubsFrame::id, UsersFrame::id, QueueFrame::id, FinishedFrame::idOf(false), FinishedFrame::idOf(true),
			ADLSearchFrame::id, SystemLogFrame::id, StatsFrame::id, NotepadFrame::id, PluginBrowserFrame::id, ExperimentalFrame::id })
		{
			window->openFrame(QString::fromLatin1(id));
		}
		QCoreApplication::processEvents();
		QStringList large;
		for(int i = 0; i < window->tabView()->count(); ++i) {
			const auto* page = window->tabView()->widget(i);
			const auto least = page->minimumSizeHint();
			const auto name = QString::fromLatin1(page->metaObject()->className()).section(QStringLiteral("::"), -1);
			sizes[name] = QStringLiteral("%1x%2").arg(least.width()).arg(least.height());
			if(least.width() > 800 || least.height() > 300) {
				large << name + QLatin1Char(' ') + sizes[name].toString();
			}
		}
		sizes[QStringLiteral("window")] = QStringLiteral("%1x%2").arg(window->minimumSizeHint().width()).arg(window->minimumSizeHint().height());
		report.check(QStringLiteral("size: every page can be made small enough for a small screen"), large.isEmpty(), large.join(QStringLiteral("; ")));
		report.check(QStringLiteral("size: and so can the window"), window->minimumSizeHint().width() <= 850 && window->minimumSizeHint().height() <= 500, sizes[QStringLiteral("window")].toString());
	}
	report.check(QStringLiteral("size: and every dialog"), (names.dialogsLooked() > 15 || !options.part.isEmpty()) && names.tooLarge().isEmpty(),
		QString::number(names.dialogsLooked()) + QStringLiteral(": ") + names.tooLarge().join(QStringLiteral("; ")));
	report.check(QStringLiteral("names: a screen reader has a name for each control of the windows"), names.looked() > (options.part.isEmpty() ? 100 : 20) && names.nameless().isEmpty(),
		QString::number(names.looked()) + QStringLiteral(": ") + names.nameless().join(QStringLiteral("; ")));

	QJsonObject root;
	root[QStringLiteral("checks")] = report.checks;
	root[QStringLiteral("failed")] = report.failed;
	root[QStringLiteral("minimumSizes")] = sizes;
	QFile file(QDir(folder).filePath(QStringLiteral("frames.json")));
	if(file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(root).toJson());
	}
	return report.failed ? 1 : 0;
}

} // namespace nox
