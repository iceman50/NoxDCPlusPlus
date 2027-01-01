/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "SettingsDialog.h"

#include "HelpTexts.h"
#include "HelpViewer.h"
#include "Icons.h"
#include "Pages.h"
#include "SettingsPage.h"

#include <dcpp/settings/SettingsManager.h>

#include <QApplication>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHelpEvent>
#include <QPainter>
#include <QScrollBar>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>

using dcpp::SettingsManager;

namespace nox {

namespace {

// the rows of the tree are a quarter higher than the native tree's (as in the older Windows dialog)
class RowDelegate : public QStyledItemDelegate {
public:
	explicit RowDelegate(QObject* parent) : QStyledItemDelegate(parent) { }

	QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
		auto size = QStyledItemDelegate::sizeHint(option, index);
		size.setHeight(std::max(option.fontMetrics.height() + 4, 18) * 5 / 4);
		return size;
	}
};

}

SettingsDialog::SettingsDialog(QWidget* parent) :
QDialog(parent),
tree(nullptr),
stack(nullptr),
help(nullptr),
current(-1)
{
	setSizeGripEnabled(true);

	// A group is a line round its contents with the title on the line, as the older Windows dialog draws it. (Two pixels above the title
	// are for what other languages have on their capital letters.)
	setStyleSheet(QStringLiteral(
		"QGroupBox { border: 1px solid palette(mid); margin-top: 0.8em; padding: 0.35em 0 0 0; }"
		"QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; top: 2px; left: 8px; padding: 0 3px; }"
		"QGroupBox[titleRight=\"true\"]::title { subcontrol-position: top right; left: 0; right: 8px; }"));

	// the grid of the older Windows dialog: 8 pixels around and between (inside the frame drawn round the window), a column for the
	// tree of 170 pixels or what the longest title needs
	auto outer = new QGridLayout(this);
	outer->setContentsMargins(8 + borderWidth, 8 + borderWidth, 8 + borderWidth, 8 + borderWidth);
	outer->setSpacing(8);
	outer->setColumnStretch(1, 1);

	tree = new QTreeWidget(this);
	tree->setAccessibleName(tr("Pages of the settings"));
	tree->setFixedWidth(170);
	tree->setFrameShape(QFrame::StyledPanel);
	// the width is taken from every title, not only from the ones in view
	tree->header()->setResizeContentsPrecision(-1);
	tree->setHeaderHidden(true);
	tree->setRootIsDecorated(false);
	tree->setItemsExpandable(false);
	tree->setIndentation(17);
	// a title is never cut: the tree is made as wide as the longest one (fitTree)
	tree->setTextElideMode(Qt::ElideNone);
	tree->header()->setStretchLastSection(false);
	tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
	tree->setIconSize(QSize(16, 16));
	tree->setUniformRowHeights(true);
	tree->setItemDelegate(new RowDelegate(tree));
	setHelp(tree, "IDH_SETTINGS_TREE");
	outer->addWidget(tree, 0, 0);

	auto right = new QVBoxLayout;
	right->setSpacing(8);
	outer->addLayout(right, 0, 1);

	stack = new QStackedWidget(this);
	right->addWidget(stack, 1);

	help = new QTextBrowser(this);
	help->setAccessibleName(tr("Help for the selected option"));
	help->setFrameShape(QFrame::StyledPanel);
	help->setOpenLinks(false);
	help->setFixedHeight(help->fontMetrics().lineSpacing() * 6 + 2 * help->frameWidth() +
		static_cast<int>(help->document()->documentMargin()) * 2);
	right->addWidget(help);

	auto buttons = new QHBoxLayout;
	buttons->setSpacing(8);
	buttons->addStretch(1);
	auto ok = new QPushButton(resIcon("OK"), tr("OK"), this);
	ok->setDefault(true);
	setHelp(ok, "IDH_DCPP_OK");
	auto cancel = new QPushButton(resIcon("Cancel"), tr("Cancel"), this);
	setHelp(cancel, "IDH_DCPP_CANCEL");
	auto helpButton = new QPushButton(resIcon("Help"), tr("Help"), this);
	setHelp(helpButton, "IDH_DCPP_HELP");
	buttons->addWidget(ok);
	buttons->addWidget(cancel);
	buttons->addWidget(helpButton);
	right->addLayout(buttons);

	connect(ok, &QPushButton::clicked, this, &QDialog::accept);
	connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
	connect(helpButton, &QPushButton::clicked, this, &SettingsDialog::handleHelp);
	connect(tree, &QTreeWidget::currentItemChanged, this, [this] { handleSelectionChanged(); });

	registerPages(*this);

	connect(new QShortcut(QKeySequence(Qt::Key_F1), this), &QShortcut::activated, this, [this] { handleHelp(); });

	// Ctrl+Tab and Ctrl+Shift+Tab go through the pages
	connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Tab), this), &QShortcut::activated, this, [this] { cycle(false); });
	connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), this), &QShortcut::activated, this, [this] { cycle(true); });

	auto* settings = SettingsManager::getInstance();
	const auto width = std::max(settings->get(SettingsManager::SETTINGS_WIDTH), 200);
	auto height = std::max(settings->get(SettingsManager::SETTINGS_HEIGHT), 200);
	const auto available = (parent ? parent : this)->screen()->availableSize();
	if(settings->isDefault(SettingsManager::SETTINGS_HEIGHT)) {
		// Until the user has chosen a size, every page but the one of the manual connection is shown whole, on a screen with room for it.
		height = std::max(height, std::min(49 * fontMetrics().lineSpacing(), available.height() * 9 / 10));
	}
	resize(QSize(width, height).boundedTo(available));

	tree->installEventFilter(this);
	watch(this);
	showHelp(helpIdOf(tree));
	fitTree();
}

SettingsDialog::~SettingsDialog() {
}

QTreeWidgetItem* SettingsDialog::addPage(const QString& name, const QString& title, const char* icon,
	std::function<SettingsPage* (QWidget*)> create, QTreeWidgetItem* parent)
{
	auto item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
	item->setText(0, title);
	item->setIcon(0, resIcon(icon));
	item->setData(0, Qt::UserRole, static_cast<int>(pages.size()));
	pages.push_back({ name, title, QString::fromLatin1(icon), item, std::move(create), nullptr, nullptr });
	if(parent) {
		parent->setExpanded(true);
	}
	return item;
}

void SettingsDialog::activatePage(const QString& name) {
	for(size_t i = 0; i < pages.size(); ++i) {
		if(pages[i].name == name) {
			selectPage(static_cast<int>(i));
			return;
		}
	}
}

void SettingsDialog::setInitialPage(const QString& name) {
	initialPage = name;
}

QString SettingsDialog::pageName(int index) const {
	return pages.at(static_cast<size_t>(index)).name;
}

QString SettingsDialog::pageTitle(int index) const {
	auto item = pages.at(static_cast<size_t>(index)).item;
	QString title;
	for(; item; item = item->parent()) {
		title = QStringLiteral(" > ") + item->text(0) + title;
	}
	return tr("Settings") + title;
}

int SettingsDialog::currentIndex() const {
	return current;
}

SettingsPage* SettingsDialog::page(int index) {
	return ensurePage(pages.at(static_cast<size_t>(index)));
}

QStringList SettingsDialog::treeTitles() const {
	QStringList titles;
	for(auto& info : pages) {
		int depth = 0;
		for(auto item = info.item->parent(); item; item = item->parent()) {
			++depth;
		}
		titles << QString(depth * 2, QLatin1Char(' ')) + info.title;
	}
	return titles;
}

QString SettingsDialog::helpBoxText() const {
	return help->toPlainText();
}

QString SettingsDialog::helpBoxHtml() const {
	return help->toHtml();
}

void SettingsDialog::selectPage(int index) {
	tree->setCurrentItem(pages.at(static_cast<size_t>(index)).item);
}

void SettingsDialog::fitTree() {
	if(!tree) {
		// a change of style or font during the making of the dialog
		return;
	}
	// Wide enough for the longest title with its icon and indent, in any font, so that the tree needs no bar to scroll to the
	// side. A bar to scroll down takes room too, while there is one.
	tree->header()->resizeSections(QHeaderView::ResizeToContents);
	auto width = tree->header()->sectionSize(0) + 2 * tree->frameWidth() + 4;
	if(tree->verticalScrollBar()->isVisible()) {
		width += tree->verticalScrollBar()->width();
	}
	width = std::max(width, 170);
	if(tree->minimumWidth() != width || tree->maximumWidth() != width) {
		tree->setFixedWidth(width);
	}
}

int SettingsDialog::treeWidth() const {
	return tree->width();
}

bool SettingsDialog::treeScrollsSideways() const {
	return tree->horizontalScrollBar()->maximum() > 0;
}

bool SettingsDialog::pageScrollsSideways() const {
	return current >= 0 && pages[static_cast<size_t>(current)].scroll->horizontalScrollBar()->maximum() > 0;
}

void SettingsDialog::makeRoom(const PageInfo& info) {
	if(!isVisible() || width() < widened || isMaximized() || isFullScreen()) {
		// The user made it smaller after it was made wider: so be it.
		return;
	}
	const int frame = 2 * info.scroll->frameWidth();
	const auto needed = info.page->minimumSizeHint().expandedTo(info.page->minimumSize());
	int room = stack->width() - frame;
	if(needed.height() > stack->height() - frame) {
		// (It is scrolled down.)
		room -= info.scroll->verticalScrollBar()->sizeHint().width();
	}
	if(needed.width() <= room) {
		return;
	}
	const auto available = screen()->availableGeometry();
	resize(std::max(width(), std::min(width() + needed.width() - room, available.width())), height());
	widened = width();
	if(const auto around = frameGeometry(); around.right() > available.right()) {
		move(std::max(available.left(), pos().x() - (around.right() - available.right())), pos().y());
	}
}

void SettingsDialog::paintEvent(QPaintEvent* event) {
	QDialog::paintEvent(event);
	// A frame round the window, so that it is told apart from what lies behind it (the window is as dark as the program).
	QPainter painter(this);
	const QColor color = palette().color(QPalette::Highlight);
	painter.fillRect(0, 0, width(), borderWidth, color);
	painter.fillRect(0, height() - borderWidth, width(), borderWidth, color);
	painter.fillRect(0, 0, borderWidth, height(), color);
	painter.fillRect(width() - borderWidth, 0, borderWidth, height(), color);
}

void SettingsDialog::resizeEvent(QResizeEvent* event) {
	QDialog::resizeEvent(event);
	fitTree();
}

void SettingsDialog::changeEvent(QEvent* event) {
	QDialog::changeEvent(event);
	if(event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
		fitTree();
	}
}

void SettingsDialog::showEvent(QShowEvent* event) {
	QDialog::showEvent(event);
	fitTree();
	if(!shown) {
		shown = true;
		// the page of the last time (or the one asked for), chosen once the dialog has its size
		int wanted = SettingsManager::getInstance()->get(SettingsManager::SETTINGS_PAGE);
		if(!initialPage.isEmpty()) {
			for(size_t i = 0; i < pages.size(); ++i) {
				if(pages[i].name == initialPage) {
					wanted = static_cast<int>(i);
				}
			}
		}
		if(wanted < 0 || wanted >= pageCount()) {
			wanted = 0;
		}
		selectPage(wanted);
		tree->scrollToItem(pages[static_cast<size_t>(wanted)].item);
		tree->setFocus();
	}
}

SettingsPage* SettingsDialog::ensurePage(PageInfo& info) {
	if(info.page) {
		return info.page;
	}

	// a page scrolls on its own when the dialog is smaller than it needs
	info.scroll = new QScrollArea(stack);
	info.scroll->setFrameShape(QFrame::StyledPanel);
	info.scroll->setWidgetResizable(true);
	info.scroll->setFocusPolicy(Qt::NoFocus);   // (the Tab key goes from the tree to the first field)
	info.page = info.create(info.scroll);
	info.scroll->setWidget(info.page);
	stack->addWidget(info.scroll);
	watch(info.page);
	return info.page;
}

void SettingsDialog::handleSelectionChanged() {
	auto item = tree->currentItem();
	if(!item) {
		return;
	}
	const auto index = item->data(0, Qt::UserRole).toInt();
	if(index == current) {
		return;
	}

	auto& info = pages[static_cast<size_t>(index)];
	ensurePage(info);
	stack->setCurrentWidget(info.scroll);
	makeRoom(info);
	current = index;
	setWindowIcon(resIcon(info.icon.toLatin1().constData()));
	updateTitle();
}

void SettingsDialog::updateTitle() {
	if(current >= 0) {
		setWindowTitle(pageTitle(current));
	}
}

void SettingsDialog::cycle(bool backwards) {
	// the visible items in order, from the last to the first and round again
	auto item = tree->currentItem();
	QTreeWidgetItem* next = nullptr;
	if(!item) {
		next = tree->topLevelItem(0);
	} else if(backwards) {
		next = tree->itemAbove(item);
		if(!next) {
			next = pages.back().item;
		}
	} else {
		next = tree->itemBelow(item);
		if(!next) {
			next = tree->topLevelItem(0);
		}
	}
	if(next) {
		tree->setCurrentItem(next);
	}
}

// Every field tells the help box what it is when it gets the focus, and shows the help in a tooltip: as the
// Windows dialog does, a list or table has a help of its own for each row.
void SettingsDialog::watch(QWidget* root) {
	root->installEventFilter(this);
	for(auto child : root->findChildren<QWidget*>()) {
		child->installEventFilter(this);
	}
}

bool SettingsDialog::eventFilter(QObject* watched, QEvent* event) {
	auto widget = qobject_cast<QWidget*>(watched);
	if(!widget || widget == help || help->isAncestorOf(widget)) {
		return QDialog::eventFilter(watched, event);
	}

	switch(event->type()) {
	case QEvent::FontChange:
		// the titles of the tree are wider or narrower
		if(widget == tree) {
			fitTree();
		}
		break;
	case QEvent::Show:
	case QEvent::Hide:
		// a bar to scroll down came or went: it takes the width of the tree's titles, or gives it back
		if(widget == tree->verticalScrollBar()) {
			QTimer::singleShot(0, this, [this] { fitTree(); });
		}
		break;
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
	case QEvent::ToolTip:
		{
			auto position = static_cast<QHelpEvent*>(event)->pos();
			const auto text = helpTip(helpIdOf(widget, &position));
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
	return QDialog::eventFilter(watched, event);
}

void SettingsDialog::showHelp(const QString& id) {
	const auto text = helpText(id);
	if(text.isEmpty()) {
		const auto none = tr("No help information available");
		if(help->toPlainText() != none) {
			help->setPlainText(none);
		}
	} else if(help->property("helpId").toString() != id) {
		help->setHtml(text);
	}
	help->setProperty("helpId", text.isEmpty() ? QString() : id);
}

void SettingsDialog::handleHelp() {
	// the help page of the page that is shown
	QString id;
	if(current >= 0) {
		const auto& info = pages[static_cast<size_t>(current)];
		if(info.page) {
			id = info.page->pageHelp();
		}
	}
	nox::showHelp(this, id);
}

void SettingsDialog::write() {
	for(auto& info : pages) {
		if(info.page) {
			info.page->write();
		}
	}
}

void SettingsDialog::closeAndOpenExperimental(int page) {
	openExperimental = true;
	experimentalTab = page;
	accept();
}

void SettingsDialog::closeAndOpenPluginBrowser() {
	openPluginBrowser = true;
	accept();
}

void SettingsDialog::done(int result) {
	// the size and page are kept however the dialog ends
	auto settings = SettingsManager::getInstance();
	settings->set(SettingsManager::SETTINGS_WIDTH, width());
	settings->set(SettingsManager::SETTINGS_HEIGHT, height());
	if(current >= 0) {
		settings->set(SettingsManager::SETTINGS_PAGE, current);
	}
	if(result == QDialog::Accepted) {
		write();
	}
	QDialog::done(result);
}

}
