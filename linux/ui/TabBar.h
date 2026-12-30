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

// The tabs, drawn as the Windows program draws them (dwt::TabView::draw) and set by the "Tabs" settings: the palette of
// the interface for the fill, the border and the bar of the tab in front, the icon, the caption (bold when the tab is in
// front or marked), and the close button of the tab in front (the program's own Exit icon, a pixel up and to the left when
// the pointer is on it). A tab that something happened in while it was behind is marked: its caption is in bold and the
// tab has a tint of the highlight color. A mark belongs to the tab's data, so it stays when the tab is moved.
//
// The Windows program reads its tab style when it starts; here every choice applies at once, and the strip can be tried
// before the settings dialog is closed (setConfig). Beyond the Windows settings: the height of the tabs, and where the
// close button is (on the tab in front, on every tab, or nowhere).

#pragma once

#include <QList>
#include <QPoint>
#include <QPointer>
#include <QProxyStyle>
#include <QTabBar>
#include <QTabWidget>

namespace nox {

/** What the Tabs settings say about the strip, as one value, so that a page can try a choice before it is saved. */
struct TabConfig {
	/** "Let NoxDC++ draw tabs"; off is "Use standard tabs": the style of the system, with the mark and the width as a
	 * limit on the length of the captions. */
	bool ownerDraw = true;
	/** Button style: separate buttons, not tabs that open into the page. */
	bool buttons = false;
	/** Browser theme: rounded tabs. */
	bool browser = false;
	/** The width of a tab (without the room for the close button), or with standard tabs the limit on a caption:
	 * (width - 100) / 9 characters, none at the far left. */
	int width = 150;
	/** The height of a tab in pixels; 0 is what the font asks for. */
	int height = 0;
	/** SettingsManager::TAB_CLOSE_SELECTED, TAB_CLOSE_ALL or TAB_CLOSE_NONE. */
	int closeButton = 0;

	/** The saved settings. */
	static TabConfig fromSettings();

	bool operator==(const TabConfig& other) const;
	bool operator!=(const TabConfig& other) const { return !(*this == other); }
};

class NoxTabBar : public QTabBar {
	Q_OBJECT

public:
	explicit NoxTabBar(QWidget* parent = nullptr);

	const TabConfig& config() const { return current; }
	/** Draw and lay out the tabs after this; applies at once. */
	void setConfig(const TabConfig& config);
	/** Back to the saved settings (after a preview that was not kept). */
	void applySettings();

	bool isMarked(int index) const;
	void setMarked(int index, bool marked);

	/** The caption of a tab as it is shown: with standard tabs cut to the limit of characters and ended with "...". */
	QString shownText(int index) const;

	/** The height an owner-drawn tab has: the setting, or what the font and the icon ask for. */
	int tabHeight() const;
	/** The room beside a caption for the close button. */
	static int closeRoom();

	/** Whether this tab has its close button (drawn by this class; standard tabs have the buttons of Qt). */
	bool hasCloseButton(int index) const;
	/** Where it is, in the coordinates of the bar; empty when the tab has none. */
	QRect closeRect(int index) const;
	/** Where the button is on a tab that is at `tab` (for drawing a tab that is not in its place, as when it is dragged). */
	static QRect closeRectOn(const QRect& tab, bool buttonStyle, Qt::LayoutDirection direction);
	/** The tab whose close button is at this point, or -1. */
	int closeAt(const QPoint& position) const;
	/** The tab that is in front was clicked (pressed and let go in the same place, not dragged), and the setting "Toggle window
	 * when selecting an active tab" is on. */
	Q_SIGNAL void activeTabClicked();
	/** The pointer is on the close button of this tab, or the button is held down. */
	bool closeHot(int index) const { return index >= 0 && hotClose == index; }
	bool closePushed(int index) const { return index >= 0 && pushedClose == index; }

protected:
	QSize tabSizeHint(int index) const override;
	QSize minimumTabSizeHint(int index) const override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void tabRemoved(int index) override;
	bool event(QEvent* event) override;

private:
	void apply();
	void forget();

	TabConfig current;
	int hotClose = -1;
	int pushedClose = -1;
	int middleTab = -1;
	/** Where the left button went down on the tab in front (a click on it toggles); null when it went down elsewhere. */
	QPoint pressedOnCurrent;
	bool pressedCurrent = false;
};

/** A tab widget with the tab bar above. */
class NoxTabWidget : public QTabWidget {
	Q_OBJECT

public:
	explicit NoxTabWidget(QWidget* parent = nullptr);

	NoxTabBar* bar() const;

	/** The tab that was in front before this one (the most recent that is still there), or -1. */
	int previousTab() const;

Q_SIGNALS:
	/** A page was added or taken away. */
	void pagesChanged();

protected:
	void tabInserted(int index) override;
	void tabRemoved(int index) override;

private:
	void remember(int index);
	/** Puts the tab in front that was before the one that is: what a click on the tab in front does with the setting on. */
	void toggleActive();

	/** The pages, the one in front first, then the ones that were in front before, most recent first. */
	QList<QPointer<QWidget>> recent;
};

/** Draws the tabs of a NoxTabBar (and the mark, with standard tabs). */
class NoxTabStyle : public QProxyStyle {
public:
	/** `base` is the style everything else is drawn with: without it a QProxyStyle takes the one of the desktop, whatever the program uses. */
	explicit NoxTabStyle(const QString& base) : QProxyStyle(base) { }

	void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
	void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override;
	QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const override;

private:
	void drawOwn(const QStyleOptionTab* tab, QPainter* painter, const NoxTabBar* bar) const;
};

} // namespace nox
