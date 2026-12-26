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

#include "stdafx.h"
#include <dcpp/util/Util.h>
#include <dcpp/util/text/Text.h>
#include <win32/util/ControlSeeds.h>
#include <win32/util/LinkActions.h>
#include <win32/plugins/PluginUiWin.h>

#include <win32/frames/plugin_log/PluginLogFrame.h>

#include <dwt/widgets/Grid.h>

using dwt::Grid;
using dwt::GridInfo;

namespace {
// What is kept of a log: when the text gets longer than the high mark, the oldest lines go until the low mark is left.
const int highMark = 256 * 1024;
const int lowMark = 192 * 1024;
}

PluginLogFrame* PluginLogFrame::openWindow(TabViewPtr parent, uint64_t viewId, const dcpp::PluginLogs::Log& log) {
	return new PluginLogFrame(parent, viewId, log);
}

PluginLogFrame::PluginLogFrame(TabViewPtr parent, uint64_t viewId, const dcpp::PluginLogs::Log& log) :
BaseType(parent, Text::toT(log.ownerName + ": " + log.title), IDH_TEXT_VIEWER, IDI_PLUGINS),
grid(0),
pad(0),
viewId(viewId)
{
	grid = addChild(Grid::Seed(1, 1));
	grid->column(0).mode = GridInfo::FILL;
	grid->row(0).mode = GridInfo::FILL;
	grid->row(0).align = GridInfo::STRETCH;

	{
		TextBox::Seed cs = ControlSeeds::textBox;
		cs.style |= WS_VSCROLL | ES_AUTOVSCROLL | ES_MULTILINE | ES_NOHIDESEL | ES_READONLY;
		pad = grid->addChild(cs);
		addWidget(pad);
		LinkActions::handleDblClicks(pad);
		pad->setTextLimit(0);
		pad->onContextMenu([this](const dwt::ScreenCoordinate& sc) { return handleMenu(sc); });
	}

	initStatus();
	status->setText(STATUS_STATUS, Text::toT(log.ownerName));

	layout();

	if(!log.lines.empty()) {
		string text;
		for(const auto& line: log.lines) {
			if(!text.empty())
				text += "\r\n";
			text += line;
		}
		pad->setText(Text::toT(text));
		pad->scrollToBottom();
	}
}

PluginLogFrame::~PluginLogFrame() {
	PluginUiWin::logFrameGone(viewId);
}

void PluginLogFrame::layout() {
	dwt::Rectangle r { getClientSize() };

	r.size.y -= status->refresh();

	grid->resize(r);
}

bool PluginLogFrame::handleMenu(dwt::ScreenCoordinate pt) {
	if(pt.x() == -1 && pt.y() == -1) {
		pt = pad->getContextMenuPos();
	}
	pad->getMenu()->open(pt);
	return true;
}

void PluginLogFrame::append(const string& line) {
	// Stay at the end while the reader is at the end; leave the view alone for someone who scrolled up.
	SCROLLINFO info { sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS };
	const bool atEnd = !::GetScrollInfo(pad->handle(), SB_VERT, &info) ||
		info.nPos + static_cast<int>(info.nPage) >= info.nMax;

	tstring text = Text::toT(line);
	if(pad->length() > 0)
		text.insert(0, _T("\r\n"));

	pad->addText(text);

	const auto total = static_cast<int>(pad->length());
	if(total > highMark) {
		// Cut whole lines from the top.
		const auto lines = static_cast<int>(pad->getLineCount());
		int cut = 0;
		for(int n = 1; n < lines; ++n) {
			cut = pad->lineIndex(n);
			if(total - cut <= lowMark)
				break;
		}
		if(cut > 0) {
			pad->setSelection(0, cut);
			pad->replaceSelection(tstring(), false);
		}
	}

	if(atEnd)
		pad->scrollToBottom();
}

void PluginLogFrame::closeFromPlugin() {
	close(true);
}
