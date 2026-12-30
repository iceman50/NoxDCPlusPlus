/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "Core.h"

#include "PluginLogFrame.h"

#include "Convert.h"
#include "PluginUiQt.h"
#include "settings/Icons.h"
#include "settings/SettingsPage.h"

#include <QPlainTextEdit>
#include <QScrollBar>
#include <QVBoxLayout>

namespace nox {

PluginLogFrame::PluginLogFrame(quint64 viewId, const dcpp::PluginLogs::Log& log, QWidget* parent) :
	Frame(QStringLiteral("PluginLog:%1").arg(viewId), parent), id(viewId)
{
	setTitle(qs(log.ownerName) + QStringLiteral(": ") + qs(log.title));
	setIcon(resIcon("Plugins"));
	setHelpId("IDH_TEXT_VIEWER");

	auto* outer = new QVBoxLayout(this);
	outer->setContentsMargins(4, 4, 4, 4);

	pad = new QPlainTextEdit(this);
	pad->setAccessibleName(tr("Plugin log"));
	pad->setObjectName(QStringLiteral("pluginLog"));
	pad->setReadOnly(true);
	pad->setUndoRedoEnabled(false);
	pad->setMaximumBlockCount(maxLines);
	pad->setLineWrapMode(QPlainTextEdit::WidgetWidth);
	setHelp(pad, "IDH_TEXT_VIEWER");
	outer->addWidget(pad, 1);

	for(const auto& line : log.lines) {
		append(qs(line));
	}
}

PluginLogFrame::~PluginLogFrame() {
	PluginUiQt::logFrameGone(id);
}

void PluginLogFrame::append(const QString& line) {
	// Stay at the end while the reader is at the end; leave the view alone for someone who scrolled up.
	auto* bar = pad->verticalScrollBar();
	const bool atEnd = bar->value() >= bar->maximum() - 2;

	pad->appendPlainText(line);

	if(atEnd) {
		bar->setValue(bar->maximum());
	}
}

QString PluginLogFrame::text() const {
	return pad->toPlainText();
}

} // namespace nox
