/*
 * Copyright (C) 2001-2025 Jacek Sieka, arnetheduck on gmail point com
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

#include "stdafx.h"
#include <dcpp/core/header/format.h>
#include <dcpp/user/HintedUser.h>
#include <dcpp/util/Util.h>
#include <win32/util/AppAppearance.h>
#include <win32/util/ClipboardActions.h>
#include <win32/util/ColorUtil.h>
#include <win32/util/ControlSeeds.h>
#include <win32/util/IconManager.h>
#include <win32/util/UiFonts.h>
#include <win32/components/KeyState.h>
#include <win32/components/TableActions.h>
#include <win32/components/TableLayout.h>
#include <win32/util/UserPresentation.h>
#include <win32/frames/users/UsersFrame.h>

#include <dcpp/favorites/FavoriteManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/queue/QueueManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/core/classes/ScopedFunctor.h>

#include <dcpp/core/version.h>

#include <dwt/Application.h>
#include <dwt/Appearance.h>
#include <dwt/widgets/Grid.h>
#include <dwt/widgets/Label.h>
#include <dwt/widgets/MessageBox.h>
#include <dwt/widgets/Splitter.h>
#include <dwt/widgets/SplitterContainer.h>
#include <dwt/widgets/Table.h>
#include <dwt/widgets/TextBox.h>

#include <win32/dialog/ParamDlg.h>
#include <win32/components/HoldRedraw.h>
#include <win32/components/TypedTable.h>

using std::for_each;
using dwt::Grid;
using dwt::GridInfo;
using dwt::Label;
using dwt::SplitterContainer;

const string UsersFrame::id = "Users";
const string& UsersFrame::getId() const { return id; }

dwt::ImageListPtr UsersFrame::userIcons;

static const TableLayout::ColumnInfo usersColumns[] = {
	{ N_("Favorite"), 25, false },
	{ N_("Auto grant slot"), 25, false },
	{ N_("Nick"), 125, false },
	{ N_("Client"), 60, false },
	{ N_("Version"), 60, false },
	{ N_("Protocol"), 60, false },
	{ N_("Hub(s)"), 300, false },
	{ N_("Status / Time last seen"), 150, false },
	{ N_("Description"), 200, false },
	{ N_("CID"), 300, false }
};

/** The colors that the list shows its rows in: those of the content, as in the other lists of the program. */
static void infoColors(HWND list, COLORREF& text, COLORREF& background) {
	text = ListView_GetTextColor(list);
	background = ListView_GetBkColor(list);
	if(text == CLR_NONE) {
		text = ::GetSysColor(COLOR_WINDOWTEXT);
	}
	if(background == CLR_NONE) {
		background = ::GetSysColor(COLOR_WINDOW);
	}
}

UsersFrame::UsersFrame(TabViewPtr parent) :
BaseType(parent, T_("Users"), IDH_USERS, IDI_USERS, false),
grid(0),
splitter(0),
users(0),
userInfo(0),
infoTable(0),
infoHeadingFont(0),
infoHeadingBase(0),
filter(usersColumns, COLUMN_LAST, [this] { updateList(); })
{
	grid = addChild(Grid::Seed(2, 1));
	grid->column(0).mode = GridInfo::FILL;
	grid->row(0).mode = GridInfo::FILL;
	grid->row(0).align = GridInfo::STRETCH;

	{
		splitter = grid->addChild(SplitterContainer::Seed(SETTING(USERS_PANED_POS)));

		if(!userIcons) {
			const dwt::Point size(16, 16);
			userIcons = dwt::ImageListPtr(new dwt::ImageList(size));
			userIcons->add(*IconManager::load(IDI_FAVORITE_USER_OFF, size.x));
			userIcons->add(*IconManager::load(IDI_FAVORITE_USER_ON, size.x));
			userIcons->add(*IconManager::load(IDI_RED_BALL, size.x));
			userIcons->add(*IconManager::load(IDI_GREEN_BALL, size.x));
			userIcons->add(*IconManager::load(IDI_DCPP, size.x));
			userIcons->add(*IconManager::load(IDI_WHATS_THIS, size.x));
			userIcons->add(*IconManager::load(IDI_USER_BOT, size.x));
			userIcons->add(*IconManager::load(IDI_TRUSTED, size.x));
			userIcons->add(*IconManager::load(IDI_DCPP_WARNING, size.x));
		}

		WidgetUsers::Seed cs(ControlSeeds::table);
		cs.lvStyle |= LVS_EX_SUBITEMIMAGES;
		users = splitter->addChild(cs);
		addWidget(users);

		TableLayout::makeColumns(users, usersColumns, COLUMN_LAST, SETTING(USERSFRAME_ORDER), SETTING(USERSFRAME_WIDTHS));
		TableLayout::setTableSort(users, COLUMN_LAST, SettingsManager::USERSFRAME_SORT, COLUMN_NICK);

		// TODO check default (browse vs get)
		users->onDblClicked([this] { handleGetList(getParent()); });
		users->onKeyDown([this](int c) { return handleKeyDown(c); });
		users->onContextMenu([this](dwt::ScreenCoordinate pt) { return handleContextMenu(pt); });
		users->setSmallImageList(userIcons);
		users->onLeftMouseDown([this](const dwt::MouseEvent &me) { return handleClick(me); });

		userInfo = splitter->addChild(Grid::Seed(1,1));
		userInfo->column(0).mode = GridInfo::FILL;
		userInfo->column(0).align = GridInfo::STRETCH;
		userInfo->row(0).mode = GridInfo::FILL;
		userInfo->row(0).align = GridInfo::STRETCH;

		auto group = userInfo->addChild(GroupBox::Seed(T_("User information")));
		// A list rather than a text box: the headings are drawn in a style of their own, and the rows can still be
		// selected, copied and read by a screen reader.
		auto seed = ControlSeeds::table;
		seed.style &= ~WS_HSCROLL;
		seed.style |= LVS_NOCOLUMNHEADER;
		seed.lvStyle &= ~LVS_EX_HEADERDRAGDROP;
		infoTable = group->addChild(seed);
		infoTable->setHelpId(IDH_USERS_DETAILS);
		addWidget(infoTable);
		infoTable->addColumn(tstring(), 100);
		infoTable->addColumn(tstring(), 100);
		infoTable->onCustomDraw([this](NMLVCUSTOMDRAW& data) { return handleInfoDraw(data); });
		infoTable->onKeyDown([this](int c) { return handleInfoKeyDown(c); });
		infoTable->onContextMenu([this](dwt::ScreenCoordinate pt) { return handleInfoContextMenu(pt); });
		infoTable->onSized([this](const dwt::SizedEvent&) { layoutInfo(); });
		infoTable->onGetEmptyText([this] { return infoEmpty; });
		infoEmpty = T_("Select a user to see their details");
	}

	{
		auto cur = grid->addChild(Grid::Seed(1, 8));
		cur->column(1).mode = GridInfo::FILL;

		auto ls = ControlSeeds::label;
		ls.caption = T_("Filter:");
		cur->addChild(ls);

		filter.createTextBox(cur);
		filter.text->setHelpId(IDH_USERS_FILTER);
		filter.text->setCue(T_("Filter users"));
		addWidget(filter.text);

		filter.createColumnBox(cur);
		filter.column->setHelpId(IDH_USERS_FILTER);
		addWidget(filter.column);

		filter.createMethodBox(cur);
		filter.method->setHelpId(IDH_USERS_FILTER);
		addWidget(filter.method);

		auto addFilterBox = [this, cur](const tstring& text, SettingsManager::BoolSetting setting, unsigned helpId) {
			auto box = cur->addChild(ControlSeeds::checkBox);
			box->setHelpId(helpId);
			addWidget(box);
			box->setText(text);
			box->setChecked(SettingsManager::getInstance()->get(setting, true));
			box->onClicked([=] {
				SettingsManager::getInstance()->set(setting, box->getChecked());
				updateList();
			});
		};

		addFilterBox(T_("Online"), SettingsManager::USERS_FILTER_ONLINE, IDH_USERS_FILTER_ONLINE);
		addFilterBox(T_("Favorite"), SettingsManager::USERS_FILTER_FAVORITE, IDH_USERS_FILTER_FAVORITE);
		addFilterBox(T_("Pending download"), SettingsManager::USERS_FILTER_QUEUE, IDH_USERS_FILTER_QUEUE);
		addFilterBox(T_("Pending upload"), SettingsManager::USERS_FILTER_WAITING, IDH_USERS_FILTER_WAITING);
	}

	{
		auto lock = ClientManager::getInstance()->lock();
		for(auto& i: ClientManager::getInstance()->getUsers()) {
			addUser(i.second);
		}
	}

	FavoriteManager::getInstance()->addListener(this);
	ClientManager::getInstance()->addListener(this);
	UploadManager::getInstance()->addListener(this);
	QueueManager::getInstance()->addListener(this);

	initStatus();

	setTimer([this]() -> bool { updateUserInfo(); return true; }, 500);

	addAccel(FALT, 'I', [this] { filter.text->setFocus(); });
	initAccels();

	layout();

	updateList();
}

UsersFrame::~UsersFrame() {
}

void UsersFrame::layout() {
	dwt::Rectangle r { getClientSize() };

	r.size.y -= status->refresh();

	grid->resize(r);
}

bool UsersFrame::preClosing() {
	FavoriteManager::getInstance()->removeListener(this);
	ClientManager::getInstance()->removeListener(this);
	UploadManager::getInstance()->removeListener(this);
	QueueManager::getInstance()->removeListener(this);

	return true;
}

void UsersFrame::postClosing() {
	SettingsManager::getInstance()->set(SettingsManager::USERS_PANED_POS, splitter->getSplitterPos(0));

	SettingsManager::getInstance()->set(SettingsManager::USERSFRAME_ORDER, TableLayout::toString(users->getColumnOrder()));
	SettingsManager::getInstance()->set(SettingsManager::USERSFRAME_WIDTHS, TableLayout::toString(users->getColumnWidths()));
	SettingsManager::getInstance()->set(SettingsManager::USERSFRAME_SORT, TableLayout::getTableSort(users));
}

UsersFrame::UserInfo::UserInfo(const UserPtr& u, bool visible) :
UserInfoBase(HintedUser(u, Util::emptyString)),
isUnknown(false),
isBot(false),
isNMDC(u->isNMDC()),
isOnline(u->isOnline())
{
	ver = app = _("Unknown");
	update(u, visible);
}

int UsersFrame::UserInfo::getStyle(HFONT& font, COLORREF& textColor, COLORREF& bgColor, int) const {
	const auto ident = ClientManager::getInstance()->getIdentities(user);
	if(!ident.empty()) AppAppearance::applyUserStyle(ident[0].getStyle(), font, textColor, bgColor);
	return CDRF_NEWFONT;
}

void UsersFrame::UserInfo::remove() {
	FavoriteManager::getInstance()->removeFavoriteUser(user);
}

void UsersFrame::UserInfo::update(const UserPtr& u, bool visible) {
	auto ident = ClientManager::getInstance()->getIdentities(u);

	if(!ident.empty()) {
		auto info = ident[0].getInfo();
		for(size_t i = 1; i < ident.size(); ++i) {
			for(auto& j: ident[i].getInfo()) {
				info[j.first] = j.second;
			}
		}

		if(ident[0].isBot() || ident[0].isHub() || ident[0].isHidden()) {
			isBot = true;
		}

		auto application = ident[0].getApplication();
		if(application.empty() && !isBot) {
			isUnknown = true;
		} else {
			isUnknown = false;
			const auto& idx = application.find(' ');
			app = application.substr(0, idx);
			if(app == "++") {
				app = "DC++";//++ is DC++ let's make it look nicer in the table
		}
			ver = application.substr(idx + 1);
		}

		columns[COLUMN_CLIENT] = app.empty() ? T_("Bot") : Text::toT(app);
		columns[COLUMN_VERSION] = ver.empty() ? T_("Bot") : Text::toT(ver);
		columns[COLUMN_PROTOCOL] = isNMDC ? T_("NMDC") : T_("ADC");
	}

	isOnline = u->isOnline();
	auto fu = FavoriteManager::getInstance()->getFavoriteUser(u);
	if(fu) {
		isFavorite = true;
		grantSlot = fu->isSet(FavoriteUser::FLAG_GRANTSLOT);
		columns[COLUMN_NICK] = Text::toT(Text::toDisplayName(fu->getNick()));
		if(!visible) {
			return;
		}
		columns[COLUMN_DESCRIPTION] = Text::toT(fu->getDescription());
		columns[COLUMN_SEEN] = isOnline ? T_("Online") : fu->getLastSeen() > 0 ? Text::toT(Util::formatTime("%Y-%m-%d %H:%M", fu->getLastSeen())) : T_("Offline");
		columns[COLUMN_HUB] = isOnline ?  UserPresentation::getHubNames(u->getCID()).first : Text::toT(fu->getUrl());
	} else {
		isFavorite = false;
		grantSlot = false;
		columns[COLUMN_NICK] = UserPresentation::getNicks(u->getCID());

		if(!visible) {
			return;
		}

		if(isOnline) {
			columns[COLUMN_SEEN] = T_("Online");
			columns[COLUMN_HUB] = UserPresentation::getHubNames(u->getCID()).first;
		}  else {
			columns[COLUMN_SEEN] = T_("Offline");
		}
	}

	columns[COLUMN_CID] = Text::toT(u->getCID().toBase32());
}

void UsersFrame::addUser(const UserPtr& aUser) {
	if(!show(aUser, true)) {
		return;
	}

	auto ui = userInfos.find(aUser);
	if(ui == userInfos.end()) {
		auto x = userInfos.emplace(aUser, UserInfo(aUser, false)).first;

		if(matches(x->second)) {
			x->second.update(aUser, true);
			users->insert(&x->second);
		}
	} else {
		updateUser(aUser);
	}
}

void UsersFrame::updateUser(const UserPtr& aUser) {
	auto ui = userInfos.find(aUser);
	if(ui != userInfos.end()) {
		ui->second.update(aUser, false);

		if(!show(aUser, false)) {
			users->erase(&ui->second);
			if(!show(aUser, true)) {
				userInfos.erase(aUser);
			}
			return;
		}

		if(matches(ui->second)) {
			ui->second.update(aUser, true);
			auto i = users->find(&ui->second);
			if(i != -1) {
				users->update(i);
			} else {
				users->insert(&ui->second);
			}
		}
	}
}

void UsersFrame::updateUserInfo() {
	UserPtr user;
	if(users->countSelected() == 1) {
		if(auto sel = users->getSelectedData()) {
			user = sel->getUser();
		}
	}
	if(!user && !infoUser) {
		return;
	}

	// Don't change the rows while they are being selected with the mouse.
	if(::GetCapture() == infoTable->handle()) {
		return;
	}

	auto lines = UserDetails::collect(user);
	const bool sameUser = user == infoUser;
	if(sameUser && lines == infoLines) {
		return;
	}

	// An update of the user already shown keeps the reader's place, as long as the rows are the same ones.
	const bool keepSelection = sameUser && lines.size() == infoLines.size();
	infoUser = user;
	infoLines = std::move(lines);
	infoEmpty = user ? T_("No information available") : T_("Select a user to see their details");
	fillInfo(sameUser, keepSelection);
}

int UsersFrame::infoLabelWidth(int width) const {
	return std::max(80, std::min(width * 38 / 100, 220));
}

/** The text of a value in parts that each fit in a row, breaking after a space or a separator if there is one. */
std::vector<tstring> UsersFrame::wrapInfoValue(const tstring& value, int width) const {
	std::vector<tstring> parts;
	if(value.empty() || width < 60) {
		parts.push_back(value);
		return parts;
	}

	const auto hdc = ::GetDC(infoTable->handle());
	const auto old = ::SelectObject(hdc, reinterpret_cast<HFONT>(infoTable->sendMessage(WM_GETFONT)));
	size_t pos = 0;
	while(pos < value.size()) {
		int fit = 0;
		SIZE size { 0, 0 };
		::GetTextExtentExPoint(hdc, value.c_str() + pos, static_cast<int>(value.size() - pos), width, &fit, nullptr, &size);
		if(pos + static_cast<size_t>(fit) >= value.size()) {
			parts.push_back(value.substr(pos));
			break;
		}

		size_t cut = pos + static_cast<size_t>(std::max(fit, 1));
		const auto separator = value.find_last_of(_T(" ,;/"), cut - 1);
		if(separator != tstring::npos && separator >= pos && separator - pos >= static_cast<size_t>(fit) / 3) {
			cut = separator + 1;
		} else if(cut > pos + 1 && value[cut - 1] >= 0xD800 && value[cut - 1] < 0xDC00) {
			// Not between the two halves of a character.
			--cut;
		}
		auto part = value.substr(pos, cut - pos);
		while(!part.empty() && part.back() == _T(' ')) {
			part.pop_back();
		}
		parts.push_back(std::move(part));
		pos = cut;
		while(pos < value.size() && value[pos] == _T(' ')) {
			++pos;
		}
	}
	::SelectObject(hdc, old);
	::ReleaseDC(infoTable->handle(), hdc);
	return parts;
}

void UsersFrame::fillInfo(bool sameUser, bool keepSelection) {
	const int width = infoTable->getClientSize().x;
	if(width <= 0) {
		// Not laid out yet; the layout fills it in.
		return;
	}

	// What was selected and shown at the top, in terms of the lines, which outlast the rows.
	std::set<size_t> selectedLines;
	size_t topLine = 0;
	if(sameUser) {
		if(keepSelection) {
			for(const auto row: infoTable->getSelection()) {
				if(row < infoRows.size()) {
					selectedLines.insert(infoRows[row].line);
				}
			}
		}
		const auto top = infoTable->getTopIndex();
		if(top >= 0 && static_cast<size_t>(top) < infoRows.size()) {
			topLine = infoRows[static_cast<size_t>(top)].line;
		}
	}

	const int labelWidth = infoLabelWidth(width);
	infoWrapWidth = width - labelWidth - 14;

	infoRows.clear();
	for(size_t i = 0; i < infoLines.size(); ++i) {
		const auto& line = infoLines[i];
		if(line.kind == UserDetails::Line::SECTION || line.kind == UserDetails::Line::SUBHEADING) {
			infoRows.push_back({ i, line.label, tstring() });
			continue;
		}
		bool first = true;
		for(auto& part: wrapInfoValue(line.value, infoWrapWidth)) {
			infoRows.push_back({ i, first ? line.label : tstring(), std::move(part) });
			first = false;
		}
	}

	HoldRedraw hold { infoTable };
	infoTable->clear();
	infoTable->setColumnWidth(0, labelWidth);
	infoTable->setColumnWidth(1, std::max(20, width - labelWidth));

	int topRow = -1;
	for(size_t i = 0; i < infoRows.size(); ++i) {
		const auto& row = infoRows[i];
		// The kind of line is what the drawing goes by; a value's later rows have no label of their own.
		infoTable->insert({ row.label, row.value }, static_cast<LPARAM>(infoLines[row.line].kind));
		if(selectedLines.count(row.line)) {
			ListView_SetItemState(infoTable->handle(), static_cast<int>(i), LVIS_SELECTED, LVIS_SELECTED);
		}
		if(topRow < 0 && row.line >= topLine) {
			topRow = static_cast<int>(i);
		}
	}
	if(sameUser && topRow > 0) {
		// Scrolling down to the last row of a page and then back to the first leaves the first at the top.
		infoTable->ensureVisible(std::min(static_cast<int>(infoRows.size()) - 1, topRow + infoTable->getCountPerPage() - 1));
		infoTable->ensureVisible(topRow);
	}
}

void UsersFrame::layoutInfo() {
	const int width = infoTable->getClientSize().x;
	if(width <= 0) {
		return;
	}
	const int labelWidth = infoLabelWidth(width);
	if(width - labelWidth - 14 == infoWrapWidth && !infoRows.empty()) {
		infoTable->setColumnWidth(0, labelWidth);
		infoTable->setColumnWidth(1, std::max(20, width - labelWidth));
		return;
	}
	fillInfo(true, true);
}

LRESULT UsersFrame::handleInfoDraw(NMLVCUSTOMDRAW& data) {
	const auto kind = static_cast<UserDetails::Line::Kind>(data.nmcd.lItemlParam);
	const auto item = static_cast<int>(data.nmcd.dwItemSpec);
	const auto selected = [&] {
		return (ListView_GetItemState(infoTable->handle(), item, LVIS_SELECTED) & LVIS_SELECTED) != 0;
	};

	switch(data.nmcd.dwDrawStage) {
	case CDDS_PREPAINT:
		return CDRF_NOTIFYITEMDRAW;

	case CDDS_ITEMPREPAINT:
		if(kind == UserDetails::Line::SECTION || kind == UserDetails::Line::SUBHEADING) {
			const auto text = infoTable->getText(static_cast<unsigned>(item), 0);
			drawInfoHeading(data, text, kind == UserDetails::Line::SECTION, selected());
			return CDRF_SKIPDEFAULT;
		}
		return CDRF_NOTIFYSUBITEMDRAW;

	case CDDS_ITEMPREPAINT | CDDS_SUBITEM:
		// Labels are quieter than what they label; of a feature it is what the code means that is.
		if(!selected()) {
			COLORREF text, background;
			infoColors(infoTable->handle(), text, background);
			const bool quiet = (data.iSubItem == 0) == (kind != UserDetails::Line::FEATURE);
			data.clrText = quiet ? ColorUtil::blend(text, background, 62) : text;
			data.clrTextBk = background;
		}
		return CDRF_NEWFONT;
	}
	return CDRF_DODEFAULT;
}

/** A title that spans the row, in the style of the cards of the Statistics window. */
void UsersFrame::drawInfoHeading(const NMLVCUSTOMDRAW& data, const tstring& text, bool section, bool selected) {
	if(!infoHeadingFont || infoHeadingBase != UiFonts::font) {
		infoHeadingBase = UiFonts::font;
		infoHeadingFont = UiFonts::font->makeBold();
	}

	const auto hdc = data.nmcd.hdc;
	RECT row = data.nmcd.rc;
	row.left = 0;
	row.right = std::max<LONG>(row.right, infoTable->getClientSize().x);

	COLORREF textColor, listBackground;
	infoColors(infoTable->handle(), textColor, listBackground);
	COLORREF highlight = ::GetSysColor(COLOR_HIGHLIGHT), highlightText = ::GetSysColor(COLOR_HIGHLIGHTTEXT);
	const auto& appearance = dwt::Application::instance().getAppearance();
	if(appearance.isManual()) {
		const auto& palette = appearance.getPalette();
		highlight = palette.accent;
		highlightText = palette.highlightText;
	}
	const auto background = selected ? highlight : section ? ColorUtil::blend(textColor, listBackground, 9) : listBackground;
	const auto foreground = selected ? highlightText : textColor;

	const auto brush = ::CreateSolidBrush(background);
	::FillRect(hdc, &row, brush);
	::DeleteObject(brush);

	if(section) {
		const auto pen = ::CreatePen(PS_SOLID, 1, ColorUtil::blend(textColor, listBackground, 24));
		const auto oldPen = ::SelectObject(hdc, pen);
		::MoveToEx(hdc, row.left, row.bottom - 1, nullptr);
		::LineTo(hdc, row.right, row.bottom - 1);
		::SelectObject(hdc, oldPen);
		::DeleteObject(pen);
	}

	const auto oldFont = ::SelectObject(hdc, infoHeadingFont->handle());
	const auto oldMode = ::SetBkMode(hdc, TRANSPARENT);
	const auto oldColor = ::SetTextColor(hdc, foreground);
	RECT textRect = row;
	textRect.left += 6;
	textRect.right -= 6;
	::DrawText(hdc, text.c_str(), static_cast<int>(text.size()), &textRect,
		DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	::SetTextColor(hdc, oldColor);
	::SetBkMode(hdc, oldMode);
	::SelectObject(hdc, oldFont);
}

bool UsersFrame::handleInfoKeyDown(int c) {
	if(KeyState::isCtrl() && (c == 'C' || c == VK_INSERT)) {
		copyInfo(!infoTable->hasSelected());
		return true;
	}
	return false;
}

bool UsersFrame::handleInfoContextMenu(dwt::ScreenCoordinate pt) {
	if(infoRows.empty()) {
		return false;
	}
	if(pt.x() == -1 && pt.y() == -1) {
		pt = infoTable->getContextMenuPos();
	}

	auto menu = addChild(ControlSeeds::menu);
	menu->appendItem(T_("&Copy"), [this] { copyInfo(false); }, dwt::IconPtr(), infoTable->hasSelected());
	menu->appendItem(T_("Copy &all"), [this] { copyInfo(true); });
	menu->appendSeparator();
	menu->appendItem(T_("Select &all"), [this] { infoTable->selectAll(); });
	menu->open(pt);
	return true;
}

/** The selected lines, or all of them, as text on the clipboard. A value that spans rows is one line. */
void UsersFrame::copyInfo(bool all) {
	std::set<size_t> wanted;
	if(all) {
		for(size_t i = 0; i < infoLines.size(); ++i) {
			wanted.insert(i);
		}
	} else {
		for(const auto row: infoTable->getSelection()) {
			if(row < infoRows.size()) {
				wanted.insert(infoRows[row].line);
			}
		}
	}
	if(wanted.empty()) {
		return;
	}
	ClipboardActions::setClipboard(UserDetails::toText(infoLines, std::vector<size_t>(wanted.begin(), wanted.end())));
}

void UsersFrame::handleDescription() {
	if(users->countSelected() == 1) {
		int i = users->getSelected();
		UserInfo* ui = users->getData(i);
		ParamDlg dlg(this, ui->columns[COLUMN_NICK], T_("Description"), ui->columns[COLUMN_DESCRIPTION]);

		if(dlg.run() == IDOK) {
			FavoriteManager::getInstance()->setUserDescription(ui->getUser(), Text::fromT(dlg.getValue()));
			ui->columns[COLUMN_DESCRIPTION] = dlg.getValue();
		}
	}
}

void UsersFrame::handleRemove() {
	if(!SETTING(CONFIRM_USER_REMOVAL) || dwt::MessageBox(this).show(T_("Really remove?"), Text::toT(appTitle), dwt::MessageBox::BOX_YESNO, dwt::MessageBox::BOX_ICONQUESTION) == dwt::MessageBox::RETBOX_YES)
		users->forEachSelected(&UsersFrame::UserInfo::remove);
}

bool UsersFrame::handleKeyDown(int c) {
	switch(c) {
	case VK_DELETE:
		handleRemove();
		return true;
	case VK_RETURN:
		handleDescription();
		return true;
	}
	return false;
}

bool UsersFrame::handleContextMenu(dwt::ScreenCoordinate pt) {
	size_t sel = users->countSelected();
	if(sel > 0) {
		if(pt.x() == -1 && pt.y() == -1) {
			pt = users->getContextMenuPos();
		}

		auto menu = addChild(ControlSeeds::menu);
		menu->setTitle((sel == 1) ? escapeMenu(users->getSelectedData()->getText(COLUMN_NICK)) : str(TF_("%1% users") % sel));
		appendUserItems(getParent(), menu.get());
		menu->appendSeparator();
		menu->appendItem(T_("&Description"), [this] { handleDescription(); });
		menu->appendItem(T_("&Remove"), [this] { handleRemove(); });
		TableActions::addCopyMenu(menu.get(), users);

		menu->open(pt);

		return true;
	}

	return false;
}

bool UsersFrame::handleClick(const dwt::MouseEvent &me) {
	auto item = users->hitTest(me.pos);
	if(item.first == -1 || item.second == -1) {
		return false;
	}

	auto ui = users->getData(item.first);
	switch(item.second) {
	case COLUMN_FAVORITE:
		if(ui->isFavorite) {
			FavoriteManager::getInstance()->removeFavoriteUser(ui->getUser());
		} else {
			FavoriteManager::getInstance()->addFavoriteUser(ui->getUser());
		}
		break;

	case COLUMN_SLOT:
		FavoriteManager::getInstance()->setAutoGrant(ui->getUser(), !ui->grantSlot);
		break;

	default:
		return false;
	}

	return true;
}

void UsersFrame::updateList() {
	auto i = userInfos.begin();

	auto filterPrep = filter.prepare();
	auto filterInfoF = [this, &i](size_t column) { return Text::fromT(i->second.getText(static_cast<int>(column))); };

	HoldRedraw h { users };
	users->clear();
	for(; i != userInfos.end(); ++i) {
		if((filter.empty() || filter.match(filterPrep, filterInfoF)) && show(i->second.getUser(), false)) {
			i->second.update(i->first, true);
			users->insert(&i->second);
		}
	}
}

bool UsersFrame::matches(const UserInfo &ui) {
	if(!filter.empty() && !filter.match(filter.prepare(), [this, &ui](size_t column) { return Text::fromT(ui.getText(static_cast<int>(column))); })) {
		return false;
	}

	return show(ui.getUser(), false);
}

static bool isFav(const UserPtr &u) { return FavoriteManager::getInstance()->isFavoriteUser(u); }
static bool isWaiting(const UserPtr &u) { return UploadManager::getInstance()->isWaiting(u); }
static bool hasDownload(const UserPtr &u) { return QueueManager::getInstance()->getQueued(u).first > 0; }

bool UsersFrame::show(const UserPtr &u, bool any) const {
	if(any && (u->isOnline() || isFav(u) || isWaiting(u) || hasDownload(u))) {
		return true;
	}

	if(SETTING(USERS_FILTER_ONLINE) && !u->isOnline()) {
		return false;
	}

	if(SETTING(USERS_FILTER_FAVORITE) && !isFav(u)) {
		return false;
	}

	if(SETTING(USERS_FILTER_WAITING) && !isWaiting(u)) {
		return false;
	}

	if(SETTING(USERS_FILTER_QUEUE) && !hasDownload(u)) {
		return false;
	}

	return true;
}

UsersFrame::UserInfoList UsersFrame::selectedUsersImpl() const {
	return usersFromTable(users);
}

void UsersFrame::on(UserAdded, const FavoriteUser& aUser) noexcept {
	auto u = aUser.getUser();
	callAsync([=] { addUser(u); });
}

void UsersFrame::on(FavoriteManagerListener::UserUpdated, const FavoriteUser& aUser) noexcept {
	auto u = aUser.getUser();
	callAsync([=] { updateUser(u); });
}
void UsersFrame::on(UserRemoved, const FavoriteUser& aUser) noexcept {
	auto u = aUser.getUser();
	callAsync([=] { updateUser(u); });
}

void UsersFrame::on(StatusChanged, const UserPtr& aUser) noexcept {
	callAsync([=] { updateUser(aUser); });
}

void UsersFrame::on(UserConnected, const UserPtr& aUser) noexcept {
	callAsync([=] { addUser(aUser); });
}

void UsersFrame::on(ClientManagerListener::UserUpdated, const OnlineUser& aUser) noexcept {
	// Capture the user, not the OnlineUser: the hub may delete that before the UI runs this.
	UserPtr user = aUser.getUser();
	callAsync([=] { updateUser(user); });
}

void UsersFrame::on(UserDisconnected, const UserPtr& aUser) noexcept {
	callAsync([=] { updateUser(aUser); });
}

void UsersFrame::on(WaitingAddFile, const HintedUser& aUser, const string&) noexcept {
	callAsync([=] { addUser(aUser); });
}

void UsersFrame::on(WaitingRemoveUser, const HintedUser& aUser) noexcept {
	callAsync([=] { updateUser(aUser); });
}

void UsersFrame::on(Added, QueueItem* qi) noexcept {
	for(auto& i: qi->getSources()) {
		auto u = i.getUser().user;
		callAsync([=] { addUser(u); });
	}
}

void UsersFrame::on(SourcesUpdated, QueueItem* qi) noexcept {
	for(auto& i: qi->getSources()) {
		auto u = i.getUser().user;
		callAsync([=] { updateUser(u); });
	}
}

void UsersFrame::on(Removed, QueueItem* qi) noexcept {
	for(auto& i: qi->getSources()) {
		auto u = i.getUser().user;
		callAsync([=] { updateUser(u); });
	}
}
