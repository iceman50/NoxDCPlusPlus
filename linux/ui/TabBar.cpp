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
#include "TabBar.h"

#include "settings/Icons.h"
#include "theme/Appearance.h"

#include <dcpp/settings/SettingsManager.h>

#include <QApplication>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionTab>
#include <QStyleOptionTabBarBase>
#include <QToolTip>

#include <algorithm>

namespace nox {

namespace {

// As dwt::TabView::draw has them: a margin of four pixels, and a button of 16.
const int margin = 4;
const int buttonSize = 16;

QColor mix(const QColor& base, const QColor& over, int weight) {
	const auto part = [weight](int a, int b) { return (a * (255 - weight) + b * weight) / 255; };
	return QColor(part(base.red(), over.red()), part(base.green(), over.green()), part(base.blue(), over.blue()));
}

} // namespace

// ---- TabConfig -----------------------------------------------------------------------------------------------

TabConfig TabConfig::fromSettings() {
	auto* settings = dcpp::SettingsManager::getInstance();
	const int style = settings->get(dcpp::SettingsManager::TAB_STYLE);
	TabConfig config;
	config.ownerDraw = (style & dcpp::SettingsManager::TAB_STYLE_OD) != 0;
	config.buttons = (style & dcpp::SettingsManager::TAB_STYLE_BUTTONS) != 0;
	config.browser = (style & dcpp::SettingsManager::TAB_STYLE_BROWSER) != 0;
	config.width = std::clamp(settings->get(dcpp::SettingsManager::TAB_WIDTH), 100, 1000);
	const int height = settings->get(dcpp::SettingsManager::TAB_HEIGHT);
	config.height = height <= 0 ? 0 : std::clamp(height, 20, 64);
	config.closeButton = std::clamp(settings->get(dcpp::SettingsManager::TAB_CLOSE_BUTTON), int(dcpp::SettingsManager::TAB_CLOSE_SELECTED), int(dcpp::SettingsManager::TAB_CLOSE_NONE));
	return config;
}

bool TabConfig::operator==(const TabConfig& other) const {
	return ownerDraw == other.ownerDraw && buttons == other.buttons && browser == other.browser && width == other.width &&
		height == other.height && closeButton == other.closeButton;
}

// ---- NoxTabBar -----------------------------------------------------------------------------------------------

NoxTabBar::NoxTabBar(QWidget* parent) : QTabBar(parent) {
	auto* look = new NoxTabStyle(Appearance::styleName());
	look->setParent(this);
	setStyle(look);
	setMouseTracking(true);
	setExpanding(false);
	setDrawBase(true);
	// A strip with more tabs than room scrolls, as the strip of the Windows program does (or wraps); the tabs keep their
	// width, and a caption is cut by the drawing.
	setElideMode(Qt::ElideNone);
	setUsesScrollButtons(true);
	connect(this, &QTabBar::currentChanged, this, [this] {
		forget();
		update();
	});
	connect(this, &QTabBar::tabMoved, this, [this] { forget(); });
	setAttribute(Qt::WA_Hover, true);
	current = TabConfig::fromSettings();
	apply();
}

void NoxTabBar::setConfig(const TabConfig& config) {
	if(config == current) {
		return;
	}
	current = config;
	apply();
}

void NoxTabBar::apply() {
	forget();
	// Standard tabs have the close buttons of Qt (on every tab); owner-drawn ones are drawn here. Qt deletes the ones it had
	// when it gets to it, which may be later than the next picture of the strip.
	for(int i = 0; i < count(); ++i) {
		for(auto side: { QTabBar::LeftSide, QTabBar::RightSide }) {
			if(auto* button = tabButton(i, side)) {
				button->hide();
			}
		}
	}
	setTabsClosable(!current.ownerDraw && current.closeButton != dcpp::SettingsManager::TAB_CLOSE_NONE);
	// Qt lays the tabs out again when the style or the font changes.
	QEvent change(QEvent::StyleChange);
	QApplication::sendEvent(this, &change);
	updateGeometry();
	update();
}

void NoxTabBar::applySettings() {
	setConfig(TabConfig::fromSettings());
}

bool NoxTabBar::isMarked(int index) const {
	return index >= 0 && index < count() && tabData(index).toBool();
}

void NoxTabBar::setMarked(int index, bool marked) {
	if(index >= 0 && index < count() && tabData(index).toBool() != marked) {
		setTabData(index, marked);
		update();
	}
}

QString NoxTabBar::shownText(int index) const {
	const auto text = tabText(index);
	if(current.ownerDraw) {
		return text;
	}
	// The limit of a standard tab, as the Windows program cuts the title: (width - 100) / 9 characters, and none at the far left.
	const int limit = (current.width - 100) / 9;
	if(limit <= 3 || text.size() <= limit) {
		return text;
	}
	return text.left(limit - 3) + QStringLiteral("...");
}

int NoxTabBar::tabHeight() const {
	if(current.height > 0) {
		return current.height;
	}
	return std::max(fontMetrics().height() + 8, buttonSize + 8);
}

int NoxTabBar::closeRoom() {
	return margin + buttonSize;
}

bool NoxTabBar::hasCloseButton(int index) const {
	return current.ownerDraw && current.closeButton != dcpp::SettingsManager::TAB_CLOSE_NONE && index >= 0 && index < count() &&
		(current.closeButton == dcpp::SettingsManager::TAB_CLOSE_ALL || index == currentIndex());
}

QRect NoxTabBar::closeRect(int index) const {
	if(!hasCloseButton(index)) {
		return QRect();
	}
	return closeRectOn(tabRect(index), current.buttons, layoutDirection());
}

QRect NoxTabBar::closeRectOn(const QRect& tab, bool buttonStyle, Qt::LayoutDirection direction) {
	const int inset = margin + (buttonStyle ? 1 : 0);
	return QStyle::visualRect(direction, tab, QRect(tab.right() - inset - buttonSize + 1, tab.top() + (tab.height() - buttonSize) / 2, buttonSize, buttonSize));
}

int NoxTabBar::closeAt(const QPoint& position) const {
	const int index = tabAt(position);
	return index >= 0 && closeRect(index).contains(position) ? index : -1;
}

QSize NoxTabBar::tabSizeHint(int index) const {
	if(!current.ownerDraw) {
		return QTabBar::tabSizeHint(index);
	}
	// Every tab is as wide as the setting says, with room for the button beside it; a button-style tab has a gap around it.
	const int gap = current.buttons ? 2 : 0;
	const int room = current.closeButton == dcpp::SettingsManager::TAB_CLOSE_NONE ? 0 : closeRoom();
	return QSize(current.width + room + gap, tabHeight() + gap);
}

QSize NoxTabBar::minimumTabSizeHint(int index) const {
	return current.ownerDraw ? tabSizeHint(index) : QTabBar::minimumTabSizeHint(index);
}

void NoxTabBar::forget() {
	hotClose = pushedClose = middleTab = -1;
}

void NoxTabBar::tabRemoved(int index) {
	QTabBar::tabRemoved(index);
	forget();
}

void NoxTabBar::mousePressEvent(QMouseEvent* event) {
	if(event->button() == Qt::LeftButton) {
		const int index = closeAt(event->position().toPoint());
		if(index >= 0) {
			// The button is pressed, not the tab: no selecting, no dragging.
			pushedClose = index;
			hotClose = index;
			update(tabRect(index));
			event->accept();
			return;
		}
	} else if(event->button() == Qt::MiddleButton) {
		middleTab = tabAt(event->position().toPoint());
		event->accept();
		return;
	}
	pressedCurrent = event->button() == Qt::LeftButton && tabAt(event->position().toPoint()) == currentIndex() && currentIndex() >= 0;
	pressedOnCurrent = event->position().toPoint();
	QTabBar::mousePressEvent(event);
}

void NoxTabBar::mouseMoveEvent(QMouseEvent* event) {
	const int over = closeAt(event->position().toPoint());
	if(over != hotClose) {
		const int before = hotClose;
		hotClose = over;
		if(before >= 0) update(tabRect(before));
		if(over >= 0) update(tabRect(over));
	}
	if(pushedClose >= 0) {
		event->accept();
		return;
	}
	QTabBar::mouseMoveEvent(event);
}

void NoxTabBar::mouseReleaseEvent(QMouseEvent* event) {
	const auto position = event->position().toPoint();
	if(event->button() == Qt::LeftButton && pushedClose >= 0) {
		const int index = pushedClose;
		pushedClose = -1;
		update(tabRect(index));
		event->accept();
		// What the button was pressed on, and the pointer is still on it.
		if(closeAt(position) == index) {
			Q_EMIT tabCloseRequested(index);
		}
		return;
	}
	if(event->button() == Qt::MiddleButton && middleTab >= 0) {
		const int index = middleTab;
		middleTab = -1;
		event->accept();
		if(tabAt(position) == index) {
			Q_EMIT tabCloseRequested(index);
		}
		return;
	}
	const bool click = event->button() == Qt::LeftButton && pressedCurrent && tabAt(position) == currentIndex()
		&& (position - pressedOnCurrent).manhattanLength() < QApplication::startDragDistance();
	pressedCurrent = false;
	QTabBar::mouseReleaseEvent(event);
	if(click && dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::TOGGLE_ACTIVE_WINDOW)) {
		Q_EMIT activeTabClicked();
	}
}

void NoxTabBar::leaveEvent(QEvent* event) {
	if(hotClose >= 0) {
		const int index = hotClose;
		hotClose = -1;
		update(tabRect(index));
	}
	QTabBar::leaveEvent(event);
}

bool NoxTabBar::event(QEvent* event) {
	if(event->type() == QEvent::ToolTip) {
		auto* help = static_cast<QHelpEvent*>(event);
		const int index = closeAt(help->pos());
		if(index >= 0) {
			QToolTip::showText(help->globalPos(), tr("Close"), this, closeRect(index));
			return true;
		}
	}
	return QTabBar::event(event);
}

// ---- NoxTabWidget --------------------------------------------------------------------------------------------

NoxTabWidget::NoxTabWidget(QWidget* parent) : QTabWidget(parent) {
	auto* strip = new NoxTabBar(this);
	setTabBar(strip);
	// QTabWidget passes the request of its strip on only when its own setTabsClosable is on, and the strip decides
	// by itself whether it has buttons (drawn ones, Qt's, or none), so the request is passed on here, for the
	// buttons and for the middle click alike.
	connect(strip, &QTabBar::tabCloseRequested, this, &QTabWidget::tabCloseRequested);
	// The order the tabs were in front in, for the click on the tab in front.
	connect(this, &QTabWidget::currentChanged, this, &NoxTabWidget::remember);
	connect(strip, &NoxTabBar::activeTabClicked, this, &NoxTabWidget::toggleActive);
}

void NoxTabWidget::remember(int index) {
	auto* page = widget(index);
	if(!page) {
		return;
	}
	recent.removeAll(page);
	recent.prepend(page);
	// Pages that were closed leave the list.
	recent.erase(std::remove_if(recent.begin(), recent.end(), [this](const QPointer<QWidget>& each) { return !each || indexOf(each) < 0; }), recent.end());
}

int NoxTabWidget::previousTab() const {
	for(int i = 1; i < recent.size(); ++i) {
		if(recent.at(i) && indexOf(recent.at(i)) >= 0) {
			return indexOf(recent.at(i));
		}
	}
	return -1;
}

void NoxTabWidget::tabInserted(int index) {
	QTabWidget::tabInserted(index);
	Q_EMIT pagesChanged();
}

void NoxTabWidget::tabRemoved(int index) {
	QTabWidget::tabRemoved(index);
	Q_EMIT pagesChanged();
}

void NoxTabWidget::toggleActive() {
	const int tab = previousTab();
	if(tab >= 0) {
		setCurrentIndex(tab);
	}
}

NoxTabBar* NoxTabWidget::bar() const {
	return static_cast<NoxTabBar*>(tabBar());
}

// ---- NoxTabStyle ---------------------------------------------------------------------------------------------

void NoxTabStyle::drawOwn(const QStyleOptionTab* tab, QPainter* painter, const NoxTabBar* bar) const {
	const auto& config = bar->config();
	const int index = tab->tabIndex;
	const bool enabled = tab->state.testFlag(State_Enabled);
	const bool selected = tab->state.testFlag(State_Selected);
	const bool marked = bar->isMarked(index);
	const bool highlighted = enabled && (tab->state.testFlag(State_MouseOver) || marked);
	const auto group = enabled ? QPalette::Active : QPalette::Disabled;

	// The colors the Windows program draws its tabs with: the surface of the interface, its border, its accent.
	const auto& palette = tab->palette;
	const QColor window = palette.color(group, QPalette::Window);
	const QColor surface = palette.color(group, QPalette::Button);
	const QColor border = palette.color(group, QPalette::Mid);
	const QColor accent = palette.color(group, QPalette::Highlight);
	const QColor text = palette.color(group, QPalette::WindowText);

	QRect rect = tab->rect;
	QColor fill;
	if(config.buttons) {
		fill = selected ? mix(surface, accent, 60) : surface;
	} else {
		fill = selected ? window : surface;
	}
	if(highlighted) {
		fill = mix(fill, accent, selected ? 28 : 20);
	}

	painter->save();
	if(config.buttons) {
		// A button of its own, a pixel from the next.
		rect.adjust(1, 1, -1, -1);
		painter->setRenderHint(QPainter::Antialiasing, true);
		QPainterPath path;
		path.addRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
		painter->fillPath(path, fill);
		painter->setPen(QPen(selected ? accent : border, 1));
		painter->drawPath(path);
	} else if(config.browser) {
		// Rounded at the top; the tab in front is the page's color and opens into it.
		painter->setRenderHint(QPainter::Antialiasing, true);
		painter->setClipRect(rect);
		QPainterPath path;
		path.addRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, 8), 6, 6);
		painter->fillPath(path, fill);
		// The others have an outline too, a fainter one: in a light palette their color is next to the color of the strip.
		painter->setPen(QPen(selected ? border : mix(fill, border, 140), 1));
		painter->drawPath(path);
		if(selected) {
			QPainterPath box;
			box.addRect(rect);
			painter->setClipPath(path.intersected(box));
			painter->fillRect(QRect(rect.left(), rect.top(), rect.width(), 2), accent);
		} else {
			// The line under the strip goes on under them.
			painter->setRenderHint(QPainter::Antialiasing, false);
			painter->fillRect(QRect(rect.left(), rect.bottom(), rect.width(), 1), border);
		}
	} else {
		painter->fillRect(rect, fill);
		painter->setPen(QPen(selected ? accent : border, 1));
		painter->setBrush(Qt::NoBrush);
		painter->drawRect(rect.adjusted(0, 0, -1, -1));
		if(selected) {
			painter->fillRect(QRect(rect.left() + 1, rect.top() + 1, std::max(0, rect.width() - 2), 2), accent);
			// No border under it: it is one with the page.
			painter->fillRect(QRect(rect.left() + 1, rect.bottom(), std::max(0, rect.width() - 2), 1), fill);
		}
	}
	painter->restore();

	// The icon, centered on the height; then the caption, and room for the close button when the strip has one. In a language that
	// is written from right to left all of it is the other way around.
	const auto placed = [tab](const QRect& where) { return visualRect(tab->direction, tab->rect, where); };
	const int inset = margin + (config.buttons ? 1 : 0);
	QRect inner = tab->rect.adjusted(inset, 1, -inset, -1);
	const qreal ratio = painter->device()->devicePixelRatioF();
	if(!tab->icon.isNull()) {
		const auto pixmap = tab->icon.pixmap(QSize(buttonSize, buttonSize), ratio, enabled ? QIcon::Normal : QIcon::Disabled);
		painter->drawPixmap(placed(QRect(inner.left(), inner.top() + (inner.height() - buttonSize) / 2, buttonSize, buttonSize)), pixmap);
		inner.setLeft(inner.left() + buttonSize + margin);
	}
	QRect captionRoom = inner;
	if(config.closeButton != dcpp::SettingsManager::TAB_CLOSE_NONE) {
		captionRoom.setRight(inner.right() - NoxTabBar::closeRoom());
	}
	const QString caption = bar->tabText(index);
	QFont regular = painter->font();
	QFont bold = regular;
	bold.setBold(true);
	bool useBold = selected || marked;
	if(useBold && QFontMetrics(bold).horizontalAdvance(caption) > captionRoom.width()) {
		// Bold is wider: a caption that fits only in the regular font keeps that font.
		useBold = QFontMetrics(regular).horizontalAdvance(caption) > captionRoom.width();
	}
	const QFont& font = useBold ? bold : regular;
	const QFontMetrics metrics(font);
	// A caption is centered on the room beside the close button, or on the whole tab when it has no button of its own.
	const QRect area = selected || config.closeButton == dcpp::SettingsManager::TAB_CLOSE_ALL ? captionRoom : inner;
	// A pixel or two to spare, so that rounding never turns a caption that fits into an ellipsis.
	const int width = std::min(metrics.horizontalAdvance(caption) + 2, std::max(0, captionRoom.width()));
	const QRect textRect(area.left() + std::max(0, (area.width() - width) / 2), area.top(), width, area.height());
	painter->setFont(font);
	painter->setPen(text);
	painter->drawText(placed(textRect), Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, metrics.elidedText(caption, Qt::ElideRight, width));

	if(bar->hasCloseButton(index)) {
		const QRect button = NoxTabBar::closeRectOn(tab->rect, config.buttons, tab->direction);
		const bool hot = enabled && bar->closeHot(index);
		const bool pushed = hot && bar->closePushed(index);
		const auto icon = resIcon("Exit");
		if(!icon.isNull()) {
			// The icon the Windows program has there, a pixel up and to the left when the pointer is on it, and a pixel larger when pressed.
			QRect shown = button;
			if(hot) {
				shown.adjust(-1, -1, pushed ? 1 : 0, pushed ? 1 : 0);
			}
			painter->drawPixmap(shown, icon.pixmap(QSize(buttonSize, buttonSize), ratio, enabled ? QIcon::Normal : QIcon::Disabled));
		} else {
			if(hot) {
				painter->fillRect(button, mix(surface, accent, pushed ? 70 : 42));
			}
			const int cross = pushed ? 5 : 4;
			painter->setPen(QPen(text, 1));
			painter->drawLine(button.left() + cross, button.top() + cross, button.right() - cross + 1, button.bottom() - cross + 1);
			painter->drawLine(button.right() - cross, button.top() + cross, button.left() + cross - 1, button.bottom() - cross + 1);
		}
	}
}

void NoxTabStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
	const auto* bar = qobject_cast<const NoxTabBar*>(widget);
	const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option);
	if(bar && tab) {
		if(bar->config().ownerDraw) {
			const bool north = tab->shape == QTabBar::RoundedNorth || tab->shape == QTabBar::TriangularNorth;
			if(north && element == CE_TabBarTab) {
				drawOwn(tab, painter, bar);
				return;
			}
		} else if(element == CE_TabBarTabShape || element == CE_TabBarTabLabel) {
			// A standard tab: the style of the system, with the mark (a tint, and the caption in bold) and the limit on the caption.
			const bool marked = bar->isMarked(tab->tabIndex);
			if(element == CE_TabBarTabShape) {
				QProxyStyle::drawControl(element, option, painter, widget);
				if(marked) {
					painter->save();
					auto tint = tab->palette.color(QPalette::Highlight);
					tint.setAlpha(55);
					painter->fillRect(tab->rect.adjusted(1, 1, -1, 0), tint);
					painter->restore();
				}
				return;
			}
			QStyleOptionTab cut(*tab);
			cut.text = bar->shownText(tab->tabIndex);
			if(marked || (tab->state & State_Selected)) {
				painter->save();
				auto font = painter->font();
				font.setBold(true);
				painter->setFont(font);
				QProxyStyle::drawControl(element, &cut, painter, widget);
				painter->restore();
			} else {
				QProxyStyle::drawControl(element, &cut, painter, widget);
			}
			return;
		}
	}
	QProxyStyle::drawControl(element, option, painter, widget);
}

void NoxTabStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const {
	const auto* bar = qobject_cast<const NoxTabBar*>(widget);
	if(bar && bar->config().ownerDraw && element == PE_FrameTabBarBase) {
		// The line under the strip, which the tab in front is drawn over; button-style tabs have none.
		if(!bar->config().buttons) {
			const bool enabled = option->state.testFlag(State_Enabled);
			painter->fillRect(QRect(option->rect.left(), option->rect.bottom(), option->rect.width(), 1),
				option->palette.color(enabled ? QPalette::Active : QPalette::Disabled, QPalette::Mid));
		}
		return;
	}
	QProxyStyle::drawPrimitive(element, option, painter, widget);
}

QSize NoxTabStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const {
	auto result = QProxyStyle::sizeFromContents(type, option, size, widget);
	const auto* bar = qobject_cast<const NoxTabBar*>(widget);
	if(type == CT_TabBarTab && bar && !bar->config().ownerDraw) {
		if(const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
			// Room for the caption in bold, whichever tab is in front or marked, and no more than the limit lets it have.
			auto font = widget->font();
			font.setBold(true);
			const int more = QFontMetrics(font).horizontalAdvance(bar->shownText(tab->tabIndex)) - tab->fontMetrics.horizontalAdvance(tab->text);
			result.rwidth() += more;
		}
	}
	return result;
}

} // namespace nox
