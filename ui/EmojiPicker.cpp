/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"
#include "EmojiPicker.h"

#include "ChatInput.h"
#include "Convert.h"
#include "EmojiList.h"
#include "EmojiText.h"
#include "LineEdit.h"

#include <algorithm>
#include <array>
#include <vector>

#include <QAbstractListModel>
#include <QApplication>
#include <QButtonGroup>
#include <QGlyphRun>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QPainter>
#include <QRawFont>
#include <QScreen>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QToolButton>
#include <QVBoxLayout>

#include <dcpp/settings/SettingsManager.h>

namespace nox {

namespace {

using dcpp::SettingsManager;

/** The one group that is not of Unicode: what was used last. */
constexpr int recentGroup = -1;
constexpr int columns = 9;
constexpr int rows = 7;
constexpr qsizetype maxRecent = columns * 4;

struct Entry {
	QString text, name;
	/** The name, and the name with the other words: in lower case, with one blank before each word and one at the end. */
	QString nameWords, allWords;
	int group;
};

QString wordsOf(const QString& text) {
	QString words(QLatin1Char(' '));
	for(const auto character : text.toLower()) {
		const bool between = character.isSpace() || QStringView(u":,()\u201C\u201D").contains(character);
		if(!between) {
			words += character;
		} else if(!words.endsWith(QLatin1Char(' '))) {
			words += QLatin1Char(' ');
		}
	}
	return words.endsWith(QLatin1Char(' ')) ? words : words + QLatin1Char(' ');
}

/** Finds out what the font draws as one picture. What it does not have would be an empty box, and what it does not know as a whole
 * falls apart: a family into its members, and on Windows the flag of a country into two letters. */
class Drawable {
public:
	explicit Drawable(const QFont& font) : font(font), raw(QRawFont::fromFont(font)), one(shape(QStringLiteral("\U0001F600")).width) { }

	bool operator()(const QString& text) const {
		const auto codes = text.toUcs4();
		if(codes.isEmpty() || !std::all_of(codes.begin(), codes.end(), [this](char32_t code) { return code == joiner || code == asPicture || raw.supportsCharacter(code); })) {
			return false;
		}
		if(codes.size() == 1 || (codes.size() == 2 && codes[1] == asPicture)) {
			return true;
		}
		const auto shaped = shape(text);
		const bool country = codes[0] >= 0x1F1E6 && codes[0] <= 0x1F1FF;
		return shaped.width <= one * 1.3 && (!country || shaped.glyphs == 1);
	}

private:
	static constexpr char32_t joiner = 0x200D, asPicture = 0xFE0F;

	struct Shape {
		qreal width;
		qsizetype glyphs;
	};

	Shape shape(const QString& text) const {
		QTextLayout layout(text, font);
		layout.beginLayout();
		const auto line = layout.createLine();
		layout.endLayout();
		qsizetype glyphs = 0;
		for(const auto& run : layout.glyphRuns()) {
			glyphs += run.glyphIndexes().size();
		}
		return { line.naturalTextWidth(), glyphs };
	}

	QFont font;
	QRawFont raw;
	qreal one;
};

/** The emoji this computer can draw: looked up once, the first time they are needed. */
const std::vector<Entry>& entries() {
	static const auto all = [] {
		std::vector<Entry> found;
		found.reserve(emojiList().size());
		const Drawable drawable(emojiFont(QApplication::font()));
		for(const auto& emoji : emojiList()) {
			auto text = QString::fromUtf8(emoji.text);
			if(drawable(text)) {
				const auto name = QString::fromUtf8(emoji.name);
				found.push_back({ std::move(text), name, wordsOf(name), wordsOf(name + QLatin1Char(' ') + QString::fromUtf8(emoji.words)), static_cast<int>(emoji.group) });
			}
		}
		return found;
	}();
	return all;
}

/** How well an entry suits what is searched for, 0 for best; negative when it does not. */
int rankOf(const Entry& entry, const QString& wanted, const QStringList& words) {
	if(entry.text == wanted.trimmed() || entry.nameWords.startsWith(wanted + QLatin1Char(' '))) {
		return 0;
	}
	const auto has = [&words](const QString& text, bool whole) {
		return std::all_of(words.begin(), words.end(), [&](const QString& word) { return text.contains(QLatin1Char(' ') + word + (whole ? QStringLiteral(" ") : QString())); });
	};
	return has(entry.nameWords, true) ? 1 : has(entry.allWords, true) ? 2 : has(entry.nameWords, false) ? 3 : has(entry.allWords, false) ? 4 : -1;
}

/** A picture in the color of the text of the button, so it suits every theme and needs no font. */
class SmileyEngine : public QIconEngine {
public:
	explicit SmileyEngine(const QWidget* widget) : widget(widget) { }

	void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State) override {
		const qreal size = std::min(rect.width(), rect.height());
		painter->save();
		painter->setRenderHint(QPainter::Antialiasing);
		painter->translate(QRectF(rect).center());
		painter->scale(size / 16, size / 16);
		const auto color = widget->palette().color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active, QPalette::ButtonText);
		painter->setPen(QPen(color, 1.3, Qt::SolidLine, Qt::RoundCap));
		painter->drawEllipse(QPointF(0, 0), 6.8, 6.8);
		painter->drawArc(QRectF(-3.7, -3.7, 7.4, 7.4), 200 * 16, 140 * 16);
		painter->setPen(Qt::NoPen);
		painter->setBrush(color);
		painter->drawEllipse(QPointF(-2.4, -1.9), 1.1, 1.1);
		painter->drawEllipse(QPointF(2.4, -1.9), 1.1, 1.1);
		painter->restore();
	}

	QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
		QPixmap picture(size);
		picture.fill(Qt::transparent);
		QPainter painter(&picture);
		paint(&painter, QRect(QPoint(0, 0), size), mode, state);
		return picture;
	}

	QIconEngine* clone() const override { return new SmileyEngine(widget); }

private:
	// (The button has the icon, so it is there as long as this is.)
	const QWidget* widget;
};

} // namespace

class EmojiModel : public QAbstractListModel {
public:
	using QAbstractListModel::QAbstractListModel;

	int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : static_cast<int>(shown.size()); }

	QVariant data(const QModelIndex& index, int role) const override {
		if(!index.isValid()) {
			return QVariant();
		}
		const auto& entry = *shown[static_cast<size_t>(index.row())];
		switch(role) {
		case Qt::DisplayRole: return entry.text;
		case Qt::AccessibleTextRole: return entry.name;
		default: return QVariant();
		}
	}

	void show(std::vector<const Entry*> next) {
		beginResetModel();
		shown = std::move(next);
		endResetModel();
	}

private:
	std::vector<const Entry*> shown;
};

namespace {

/** One emoji in the middle of its cell. */
class EmojiDelegate : public QStyledItemDelegate {
public:
	EmojiDelegate(int cell, const QFont& font, QObject* parent) : QStyledItemDelegate(parent), cell(cell), font(font) { }

	QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return QSize(cell, cell); }

	void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
		auto background = option;
		// (The one that Enter takes looks the same while the keyboard is in the search box.)
		background.state |= QStyle::State_Active;
		option.widget->style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &background, painter, option.widget);
		painter->save();
		painter->setFont(font);
		painter->setPen(option.palette.color(option.state.testFlag(QStyle::State_Selected) ? QPalette::HighlightedText : QPalette::Text));
		painter->drawText(option.rect, Qt::AlignCenter | Qt::TextDontClip, index.data().toString());
		painter->restore();
	}

private:
	int cell;
	QFont font;
};

} // namespace

EmojiPicker::EmojiPicker(QWidget* button) : QFrame(button, Qt::Popup), button(button), model(new EmojiModel(this)) {
	setFrameStyle(QFrame::StyledPanel | QFrame::Plain);
	setAccessibleName(tr("Emoji"));

	search = new QLineEdit(this);
	search->setPlaceholderText(tr("Search emoji"));
	search->setAccessibleName(tr("Search emoji"));
	search->setMaxLength(100);
	addClearButton(search);
	search->installEventFilter(this);

	// What is drawn goes with the font of the program, which the user may have made larger.
	const int cell = std::max(32, fontMetrics().height() * 2);
	auto large = emojiFont(font());
	large.setPixelSize(cell * 5 / 8);

	struct Group {
		int group;
		const char16_t* picture;
		QString name;
	};
	const std::array<Group, 10> all { {
		{ recentGroup, u"\U0001F552", tr("Recently used") },
		{ static_cast<int>(EmojiGroup::Smileys), u"\U0001F600", tr("Smileys and emotions") },
		{ static_cast<int>(EmojiGroup::People), u"\U0001F44B", tr("People") },
		{ static_cast<int>(EmojiGroup::Nature), u"\U0001F43B", tr("Animals and nature") },
		{ static_cast<int>(EmojiGroup::Food), u"\U0001F355", tr("Food and drink") },
		{ static_cast<int>(EmojiGroup::Travel), u"\U0001F697", tr("Travel and places") },
		{ static_cast<int>(EmojiGroup::Activities), u"\u26BD", tr("Activities") },
		{ static_cast<int>(EmojiGroup::Objects), u"\U0001F4A1", tr("Objects") },
		{ static_cast<int>(EmojiGroup::Symbols), u"\U0001F523", tr("Symbols") },
		{ static_cast<int>(EmojiGroup::Flags), u"\U0001F3C1", tr("Flags") },
	} };
	groups = new QButtonGroup(this);
	auto* groupRow = new QHBoxLayout;
	groupRow->setSpacing(0);
	auto small = emojiFont(font());
	small.setPixelSize(cell / 2);
	for(const auto& group : all) {
		auto* each = new QToolButton(this);
		each->setFont(small);
		each->setText(QString::fromUtf16(group.picture));
		each->setToolTip(group.name);
		each->setAccessibleName(group.name);
		each->setAutoRaise(true);
		each->setCheckable(true);
		// (Together they are as wide as the list.)
		each->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		each->setFixedHeight(cell);
		// (-1 would have the group of buttons choose a number of its own.)
		groups->addButton(each, group.group + 1);
		groupRow->addWidget(each);
	}
	connect(groups, &QButtonGroup::idClicked, this, [this](int id) {
		search->clear();
		showGroup(id - 1);
		search->setFocus();
	});

	notes = new QLabel(this);
	notes->setTextFormat(Qt::PlainText);
	notes->setWordWrap(true);
	notes->hide();

	view = new QListView(this);
	view->setAccessibleName(tr("Emoji"));
	view->setModel(model);
	view->setItemDelegate(new EmojiDelegate(cell, large, view));
	view->setFlow(QListView::LeftToRight);
	view->setWrapping(true);
	view->setResizeMode(QListView::Adjust);
	view->setUniformItemSizes(true);
	view->setEditTriggers(QAbstractItemView::NoEditTriggers);
	view->setSelectionMode(QAbstractItemView::SingleSelection);
	view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	view->setMouseTracking(true);
	view->setFixedSize(columns * cell + view->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, view) + 2 * view->frameWidth() + 2, rows * cell + 2 * view->frameWidth());
	view->verticalScrollBar()->setSingleStep(cell);
	view->installEventFilter(this);
	view->viewport()->installEventFilter(this);

	// (Neither a long note nor a long name makes the window wider.)
	notes->setFixedWidth(view->width());
	names = new QLabel(this);
	names->setTextFormat(Qt::PlainText);
	names->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);

	auto* layout = new QVBoxLayout(this);
	layout->setContentsMargins(6, 6, 6, 6);
	layout->setSpacing(4);
	layout->addWidget(search);
	layout->addLayout(groupRow);
	layout->addWidget(notes);
	layout->addWidget(view);
	layout->addWidget(names);
	layout->setSizeConstraint(QLayout::SetFixedSize);

	connect(search, &QLineEdit::textChanged, this, &EmojiPicker::showFound);
	connect(view, &QListView::clicked, this, [this](const QModelIndex& index) { take(index, QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)); });
	connect(view, &QListView::entered, this, &EmojiPicker::showName);
	connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, &EmojiPicker::showName);
}

QList<QToolButton*> EmojiPicker::groupButtons() const {
	QList<QToolButton*> buttons;
	for(auto* each : groups->buttons()) {
		buttons << qobject_cast<QToolButton*>(each);
	}
	return buttons;
}

QStringList EmojiPicker::recent() {
	return qs(SettingsManager::getInstance()->get(SettingsManager::RECENT_EMOJI)).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

void EmojiPicker::open(const QString& note) {
	auto text = note;
#ifndef Q_OS_WIN
	if(emojiFamily().isEmpty()) {
		text = tr("This computer has no font with emoji in color. On Debian and Ubuntu it is in the package fonts-noto-color-emoji, on Fedora in google-noto-color-emoji-fonts and on Arch Linux in noto-fonts-emoji.");
	}
#endif
	notes->setText(text);
	notes->setVisible(!text.isEmpty());
	search->clear();
	showGroup(recent().isEmpty() ? static_cast<int>(EmojiGroup::Smileys) : recentGroup);

	// Its size is needed before it is shown, and the style has a say in it.
	ensurePolished();
	for(auto* each : findChildren<QWidget*>()) {
		each->ensurePolished();
	}
	layout()->invalidate();
	layout()->activate();
	const auto size = this->size();
	const QRect place(button->mapToGlobal(QPoint(0, 0)), button->size());
	const auto screen = button->screen()->availableGeometry();
	// At the end of the line, as the button is: its other side is where the room is.
	const int x = button->isRightToLeft() ? place.left() : place.right() + 1 - size.width();
	const int y = place.top() - size.height() >= screen.top() ? place.top() - size.height() : place.bottom() + 1;
	// (Not move(), which leaves room for the frame that other windows have.)
	setGeometry(QRect(QPoint(std::clamp(x, screen.left(), std::max(screen.left(), screen.right() + 1 - size.width())),
		std::clamp(y, screen.top(), std::max(screen.top(), screen.bottom() + 1 - size.height()))), size));
	setAttribute(Qt::WA_NoMouseReplay, false);
	show();
	search->setFocus(Qt::PopupFocusReason);
}

void EmojiPicker::showGroup(int group) {
	if(auto* each = groups->button(group + 1)) {
		each->setChecked(true);
	}
	std::vector<const Entry*> shown;
	if(group == recentGroup) {
		for(const auto& text : recent()) {
			const auto found = std::find_if(entries().begin(), entries().end(), [&text](const Entry& entry) { return entry.text == text; });
			if(found != entries().end()) {
				shown.push_back(&*found);
			}
		}
	} else {
		for(const auto& entry : entries()) {
			if(entry.group == group) {
				shown.push_back(&entry);
			}
		}
	}
	model->show(std::move(shown));
	view->scrollToTop();
	view->setCurrentIndex(model->index(0, 0));
	showName(view->currentIndex());
}

void EmojiPicker::showFound() {
	const auto wanted = wordsOf(search->text()).chopped(1);
	const auto words = wanted.split(QLatin1Char(' '), Qt::SkipEmptyParts);
	if(words.isEmpty()) {
		showGroup(groups->checkedId() - 1);
		return;
	}
	std::vector<std::pair<int, const Entry*>> ranked;
	for(const auto& entry : entries()) {
		if(const auto rank = rankOf(entry, wanted, words); rank >= 0) {
			ranked.emplace_back(rank, &entry);
		}
	}
	std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	std::vector<const Entry*> shown;
	shown.reserve(ranked.size());
	for(const auto& each : ranked) {
		shown.push_back(each.second);
	}
	model->show(std::move(shown));
	view->scrollToTop();
	view->setCurrentIndex(model->index(0, 0));
	showName(view->currentIndex());
}

void EmojiPicker::showName(const QModelIndex& index) {
	names->setText(index.isValid() ? index.data(Qt::AccessibleTextRole).toString() : model->rowCount() == 0 ? tr("No emoji found") : QString());
}

void EmojiPicker::take(const QModelIndex& index, bool stay) {
	if(!index.isValid()) {
		return;
	}
	const auto emoji = index.data().toString();
	auto used = recent();
	used.removeAll(emoji);
	used.prepend(emoji);
	while(used.size() > maxRecent) {
		used.removeLast();
	}
	SettingsManager::getInstance()->set(SettingsManager::RECENT_EMOJI, ss(used.join(QLatin1Char(' '))));
	if(!stay) {
		close();
	}
	Q_EMIT chosen(emoji);
}

bool EmojiPicker::eventFilter(QObject* watched, QEvent* event) {
	if(watched == view->viewport() && event->type() == QEvent::Leave) {
		showName(view->currentIndex());
	}
	if(event->type() != QEvent::KeyPress || (watched != search && watched != view)) {
		return QFrame::eventFilter(watched, event);
	}
	auto* pressed = static_cast<QKeyEvent*>(event);
	const int key = pressed->key();
	if(key == Qt::Key_Return || key == Qt::Key_Enter || (watched == view && key == Qt::Key_Space)) {
		take(view->currentIndex(), pressed->modifiers().testFlag(Qt::ShiftModifier));
		return true;
	}
	if(watched == search) {
		if(key == Qt::Key_Down && model->rowCount() > 0) {
			view->setFocus(Qt::OtherFocusReason);
			return true;
		}
		if(key == Qt::Key_PageUp || key == Qt::Key_PageDown) {
			view->setFocus(Qt::OtherFocusReason);
			QApplication::sendEvent(view, event);
			return true;
		}
	} else {
		if(key == Qt::Key_Up && view->visualRect(view->currentIndex()).top() <= view->visualRect(model->index(0, 0)).top()) {
			search->setFocus(Qt::OtherFocusReason);
			return true;
		}
		// Typing goes on with the search, wherever the keyboard is.
		const auto text = pressed->text();
		if(key == Qt::Key_Backspace || (!text.isEmpty() && text.at(0).isPrint())) {
			search->setFocus(Qt::OtherFocusReason);
			QApplication::sendEvent(search, event);
			return true;
		}
	}
	return QFrame::eventFilter(watched, event);
}

void EmojiPicker::keyPressEvent(QKeyEvent* event) {
	if(event->key() == Qt::Key_Escape) {
		close();
		return;
	}
	QFrame::keyPressEvent(event);
}

void EmojiPicker::mousePressEvent(QMouseEvent* event) {
	// A click beside the window closes it, and goes to what is there. On the button that would open it again.
	if(button->rect().contains(button->mapFromGlobal(event->globalPosition().toPoint()))) {
		setAttribute(Qt::WA_NoMouseReplay);
	}
	QFrame::mousePressEvent(event);
}

void EmojiPicker::hideEvent(QHideEvent* event) {
	QFrame::hideEvent(event);
	Q_EMIT closed();
}

EmojiButton::EmojiButton(ChatInput* input, QWidget* parent) : QPushButton(parent), input(input) {
	setIcon(QIcon(new SmileyEngine(this)));
	setObjectName(QStringLiteral("emojiButton"));
	setAccessibleName(tr("Emoji"));
	setToolTip(tr("Puts an emoji into the message (Ctrl+.)"));
	connect(this, &QPushButton::clicked, this, &EmojiButton::toggle);
}

void EmojiButton::toggle() {
	if(window && window->isVisible()) {
		window->close();
		return;
	}
	if(!isVisible() || !isEnabled()) {
		return;
	}
	if(!window) {
		window = new EmojiPicker(this);
		connect(window, &EmojiPicker::chosen, this, [this](const QString& emoji) { input->insertPlainText(emoji); });
		connect(window, &EmojiPicker::closed, this, [this] {
			if(isVisible()) {
				input->setFocus(Qt::PopupFocusReason);
			}
		});
	}
	window->open(note ? note() : QString());
}

void EmojiButton::hideEvent(QHideEvent* event) {
	// Another tab, or the program was locked.
	if(window) {
		window->close();
	}
	QPushButton::hideEvent(event);
}

} // namespace nox
