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

#include "StatsFrame.h"

#include "Convert.h"
#include "settings/Icons.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QTimer>

#include <dcpp/connection/ConnectionManager.h>
#include <dcpp/connection/ThrottleManager.h>
#include <dcpp/connection/socket/Socket.h>
#include <dcpp/connectivity/ConnectivityManager.h>
#include <dcpp/core/timer/TimerManager.h>
#include <dcpp/hub/Client.h>
#include <dcpp/hub/ClientManager.h>
#include <dcpp/search/SearchManager.h>
#include <dcpp/settings/SettingsManager.h>
#include <dcpp/transfer/download/DownloadManager.h>
#include <dcpp/transfer/upload/UploadManager.h>
#include <dcpp/util/Util.h>

namespace nox {

const char* const StatsFrame::id = "Stats";

namespace {

const int PIX_PER_SEC = 2;
const int AVG_SIZE = 5;
const int PANEL_PADDING = 14;
const int MIN_PANE_WIDTH = 200;
const int SPLITTER_HIT_RADIUS = 5;

QColor colorOf(int colorref) {
	return QColor(colorref & 0xFF, (colorref >> 8) & 0xFF, (colorref >> 16) & 0xFF);
}

/** The color `foreground` has over `background` at a share of it (win32/util/ColorUtil::blend). */
QColor blend(const QColor& foreground, const QColor& background, int foregroundPercent) {
	const auto mix = [foregroundPercent](int a, int b) { return (a * foregroundPercent + b * (100 - foregroundPercent)) / 100; };
	return QColor(mix(foreground.red(), background.red()), mix(foreground.green(), background.green()),
		mix(foreground.blue(), background.blue()));
}

QString formatConnectionMode(int mode) {
	switch(mode) {
	case dcpp::SettingsManager::INCOMING_ACTIVE: return StatsFrame::tr("Active");
	case dcpp::SettingsManager::INCOMING_ACTIVE_UPNP: return StatsFrame::tr("Active (mapped)");
	case dcpp::SettingsManager::INCOMING_PASSIVE: return StatsFrame::tr("Passive");
	default: return StatsFrame::tr("Disabled");
	}
}

QString formatLimit(int limit) {
	return limit > 0 ? qs(dcpp::Util::formatBytes(static_cast<int64_t>(limit) * 1024) + "/s") : StatsFrame::tr("Disabled");
}

int64_t clampByteCount(uint64_t bytes) {
	return static_cast<int64_t>(std::min<uint64_t>(bytes, static_cast<uint64_t>(std::numeric_limits<int64_t>::max())));
}

QString formatField(const std::string& value) {
	return value.empty() ? StatsFrame::tr("Not set") : qs(value);
}

QString formatSpeed(int64_t speed) {
	return qs(dcpp::Util::formatBytes(speed) + "/s");
}

QString formatTrafficPair(const QString& down, const QString& up) {
	return StatsFrame::tr("D: %1 | U: %2").arg(down, up);
}

QString formatAddressPair(const QString& v4, const QString& v6) {
	return StatsFrame::tr("v4: %1 | v6: %2").arg(v4, v6);
}

QString formatAge(long seconds) {
	if(seconds < 60) {
		return QStringLiteral("-") + StatsFrame::tr("%1 s").arg(seconds);
	}
	if(seconds % 3600 == 0) {
		return QStringLiteral("-") + StatsFrame::tr("%1 h").arg(seconds / 3600);
	}
	return QStringLiteral("-") + StatsFrame::tr("%1 min").arg(seconds / 60);
}

/** A scale a bit above the speed, as a 1, 2 or 5 times a power of ten. */
int64_t niceScale(int64_t speed) {
	if(speed <= 0) {
		return 1024;
	}
	const double target = static_cast<double>(speed) * 1.1;
	const double magnitude = std::pow(10.0, std::floor(std::log10(target)));
	const double normalized = target / magnitude;
	const double rounded = normalized <= 1.0 ? 1.0 : normalized <= 2.0 ? 2.0 : normalized <= 5.0 ? 5.0 : 10.0;
	const double result = rounded * magnitude;
	return result >= static_cast<double>(std::numeric_limits<int64_t>::max()) ? std::numeric_limits<int64_t>::max() : static_cast<int64_t>(result);
}

int right(const QRect& rect) { return rect.x() + rect.width(); }
int bottom(const QRect& rect) { return rect.y() + rect.height(); }

void drawText(QPainter& painter, const QRect& rect, int alignment, const QString& text) {
	painter.drawText(rect, alignment | Qt::AlignVCenter | Qt::TextSingleLine,
		painter.fontMetrics().elidedText(text, Qt::ElideRight, std::max(0, rect.width())));
}

} // namespace

StatsFrame::StatsFrame(QWidget* parent) :
	Frame(QString::fromLatin1(id), parent),
	ratio(dcpp::SettingsManager::getInstance()->get(dcpp::SettingsManager::STATS_PANED_POS)),
	lastTick(dcpp::GET_TICK()),
	lastUp(dcpp::Socket::getTotalUp()),
	lastDown(dcpp::Socket::getTotalDown())
{
	setTitle(tr("Network Statistics"));
	setIcon(resIcon("NetStats"));
	setHelpId("IDH_NET_STATS");
	setMouseTracking(true);
	setAutoFillBackground(true);
	setBackgroundRole(QPalette::Base);

	refreshInfo(lastDown, lastUp);
	timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, [this] {
		sample(dcpp::GET_TICK(), dcpp::Socket::getTotalDown(), dcpp::Socket::getTotalUp());
	});
	timer->start(1000);
}

StatsFrame::~StatsFrame() {
	dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::STATS_PANED_POS, ratio);
}

std::deque<int64_t> StatsFrame::downloadSpeeds() const {
	std::deque<int64_t> result;
	for(const auto& stat: down) {
		result.push_back(stat.speed);
	}
	return result;
}

std::deque<int64_t> StatsFrame::uploadSpeeds() const {
	std::deque<int64_t> result;
	for(const auto& stat: up) {
		result.push_back(stat.speed);
	}
	return result;
}

int StatsFrame::splitterAt(int clientWidth) const {
	if(clientWidth <= 0) {
		return 0;
	}
	// Both sides stay usable while either may take most of a large window; in a small one the two minimums collapse evenly.
	const int minimum = std::min(MIN_PANE_WIDTH, clientWidth / 2);
	const int position = static_cast<int>(ratio * clientWidth);
	return std::max(minimum, std::min(clientWidth - minimum, position));
}

bool StatsFrame::onSplitter(int x) const {
	const int split = splitterAt(width());
	return x >= split - SPLITTER_HIT_RADIUS && x <= split + SPLITTER_HIT_RADIUS;
}

void StatsFrame::moveSplitter(int x) {
	const int clientWidth = width();
	if(clientWidth <= 0) {
		return;
	}
	const int minimum = std::min(MIN_PANE_WIDTH, clientWidth / 2);
	const int position = std::max(minimum, std::min(clientWidth - minimum, x));
	if(position == splitterAt(clientWidth)) {
		return;
	}
	ratio = static_cast<double>(position) / clientWidth;
	graphWidth = std::max(0, clientWidth - splitterAt(clientWidth) - 90);
	update();
}

void StatsFrame::resizeEvent(QResizeEvent* event) {
	Frame::resizeEvent(event);
	// Enough samples to fill the graph.
	graphWidth = std::max(0, width() - splitterAt(width()) - 90);
}

void StatsFrame::changeEvent(QEvent* event) {
	Frame::changeEvent(event);
	if(event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange) {
		update();
	}
}

void StatsFrame::mousePressEvent(QMouseEvent* event) {
	if(event->button() == Qt::LeftButton && onSplitter(static_cast<int>(event->position().x()))) {
		movingSplitter = true;
		setCursor(Qt::SplitHCursor);
		event->accept();
		return;
	}
	Frame::mousePressEvent(event);
}

void StatsFrame::mouseMoveEvent(QMouseEvent* event) {
	const int x = static_cast<int>(event->position().x());
	if(movingSplitter) {
		if(!(event->buttons() & Qt::LeftButton)) {
			movingSplitter = false;
		} else {
			moveSplitter(x);
		}
	}
	if(movingSplitter || onSplitter(x)) {
		setCursor(Qt::SplitHCursor);
	} else {
		unsetCursor();
	}
	Frame::mouseMoveEvent(event);
}

void StatsFrame::mouseReleaseEvent(QMouseEvent* event) {
	if(movingSplitter) {
		movingSplitter = false;
		dcpp::SettingsManager::getInstance()->set(dcpp::SettingsManager::STATS_PANED_POS, ratio);
		event->accept();
		return;
	}
	Frame::mouseReleaseEvent(event);
}

void StatsFrame::sample(uint64_t tick, uint64_t totalDown, uint64_t totalUp) {
	const uint64_t elapsed = tick - lastTick;
	if(elapsed == 0) {
		return;
	}
	const uint64_t scrollMs = (elapsed + scrollTick) * PIX_PER_SEC;
	const uint64_t scroll = scrollMs / 1000;
	if(scroll == 0) {
		return;
	}
	scrollTick = scrollMs - (scroll * 1000);

	const uint64_t downDiff = totalDown >= lastDown ? totalDown - lastDown : 0;
	const uint64_t upDiff = totalUp >= lastUp ? totalUp - lastUp : 0;
	addTick(clampByteCount(downDiff), static_cast<int64_t>(elapsed), down, downAvg, static_cast<uint32_t>(scroll));
	addTick(clampByteCount(upDiff), static_cast<int64_t>(elapsed), up, upAvg, static_cast<uint32_t>(scroll));

	currentDown = down.empty() ? 0 : down.front().speed;
	currentUp = up.empty() ? 0 : up.front().speed;
	peakDown = std::max(peakDown, currentDown);
	peakUp = std::max(peakUp, currentUp);

	int64_t fastest = 0;
	for(const auto& stat: down) {
		fastest = std::max(fastest, stat.speed);
	}
	for(const auto& stat: up) {
		fastest = std::max(fastest, stat.speed);
	}
	const auto target = niceScale(fastest);
	if(target > top || target < (top * 3 / 4)) {
		top = target;
	}

	lastTick = tick;
	lastUp = totalUp;
	lastDown = totalDown;
	refreshInfo(totalDown, totalUp);
	update();
}

void StatsFrame::addTick(int64_t bytes, int64_t milliseconds, StatList& list, AvgList& average, uint32_t scroll) {
	while(static_cast<int>(list.size()) > (graphWidth / PIX_PER_SEC) + 1) {
		list.pop_back();
	}
	while(static_cast<int>(average.size()) >= AVG_SIZE) {
		average.pop_back();
	}
	int64_t speed = bytes * 1000 / milliseconds;
	average.push_front(speed);

	speed = 0;
	for(const auto value: average) {
		speed += value;
	}
	speed /= static_cast<int64_t>(average.size());
	Stat stat;
	stat.scroll = scroll;
	stat.speed = speed;
	list.push_front(stat);
}

void StatsFrame::refreshInfo(uint64_t totalDown, uint64_t totalUp) {
	auto* settings = dcpp::SettingsManager::getInstance();
	auto* connectivity = dcpp::ConnectivityManager::getInstance();
	const auto connection4 = formatConnectionMode(connectivity->get(dcpp::SettingsManager::INCOMING_CONNECTIONS));
	const auto connection6 = formatConnectionMode(connectivity->get(dcpp::SettingsManager::INCOMING_CONNECTIONS6));
	const double upDownRatio = totalDown > 0 ? static_cast<double>(totalUp) / static_cast<double>(totalDown) : 0;
	auto* downloads = dcpp::DownloadManager::getInstance();
	auto* uploads = dcpp::UploadManager::getInstance();
	const auto downloadCount = downloads->getDownloadCount();
	const auto uploadCount = uploads->getUploadCount();
	const int freeSlots = uploads->getFreeSlots();
	const int totalSlots = settings->get(dcpp::SettingsManager::SLOTS);
	const auto waiting = uploads->getWaitingUsers().size();

	const auto sessionTraffic = formatTrafficPair(qs(dcpp::Util::formatBytes(clampByteCount(totalDown))),
		qs(dcpp::Util::formatBytes(clampByteCount(totalUp))));
	const auto lifetimeTraffic = formatTrafficPair(qs(dcpp::Util::formatBytes(settings->get(dcpp::SettingsManager::TOTAL_DOWNLOAD))),
		qs(dcpp::Util::formatBytes(settings->get(dcpp::SettingsManager::TOTAL_UPLOAD))));
	const auto transferSpeed = formatTrafficPair(formatSpeed(downloads->getRunningAverage()), formatSpeed(uploads->getRunningAverage()));
	const auto peakSpeed = formatTrafficPair(formatSpeed(peakDown), formatSpeed(peakUp));
	const auto limits = formatTrafficPair(formatLimit(dcpp::ThrottleManager::getDownLimit()), formatLimit(dcpp::ThrottleManager::getUpLimit()));
	const auto externalAddresses = formatAddressPair(formatField(connectivity->get(dcpp::SettingsManager::EXTERNAL_IP)),
		formatField(connectivity->get(dcpp::SettingsManager::EXTERNAL_IP6)));
	const auto boundInterfaces = formatAddressPair(formatField(connectivity->get(dcpp::SettingsManager::BIND_ADDRESS)),
		formatField(connectivity->get(dcpp::SettingsManager::BIND_ADDRESS6)));
	const auto ports = tr("TCP: %1 | TLS: %2 | UDP: %3").arg(
		formatField(dcpp::ConnectionManager::getInstance()->getPort()),
		formatField(dcpp::ConnectionManager::getInstance()->getSecurePort()),
		formatField(dcpp::SearchManager::getInstance()->getPort()));

	infoSections = {
		{ tr("Traffic"), {
			{ tr("Download (all sockets)"), formatSpeed(currentDown) },
			{ tr("Upload (all sockets)"), formatSpeed(currentUp) },
			{ tr("Transfer payload"), transferSpeed },
			{ tr("Peak while open"), peakSpeed },
			{ tr("Session total"), sessionTraffic },
			{ tr("Lifetime total"), lifetimeTraffic },
			{ tr("Ratio (up/down)"), QString::number(upDownRatio, 'f', 2) }
		} },
		{ tr("Connectivity"), {
			{ tr("Hubs (normal/reg/op)"), qs(dcpp::Client::getCounts()) },
			{ tr("Online users"), QString::number(dcpp::ClientManager::getInstance()->getUserCount()) },
			{ tr("IPv4 mode"), connection4 },
			{ tr("IPv6 mode"), connection6 },
			{ tr("External addresses"), externalAddresses },
			{ tr("Bound interfaces"), boundInterfaces },
			{ tr("Listening ports"), ports }
		} },
		{ tr("Transfers"), {
			{ tr("Active transfers"), formatTrafficPair(QString::number(downloadCount), QString::number(uploadCount)) },
			{ tr("Upload slots"), tr("%1 free of %2").arg(freeSlots).arg(totalSlots) },
			{ tr("Users waiting"), QString::number(waiting) },
			{ tr("Bandwidth limits"), limits }
		} }
	};
}

void StatsFrame::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const auto background = palette().color(QPalette::Base);
	painter.fillRect(rect(), background);

	const int split = splitterAt(width());
	paintInfo(painter, QRect(0, 0, split, height()));
	paintGraph(painter, QRect(split, 0, width() - split, height()));

	painter.setPen(blend(palette().color(QPalette::Text), background, 24));
	painter.drawLine(split, PANEL_PADDING, split, height() - PANEL_PADDING);
}

void StatsFrame::paintInfo(QPainter& painter, const QRect& rect) {
	if(rect.width() <= PANEL_PADDING * 2 || rect.height() <= PANEL_PADDING * 2) {
		return;
	}
	const auto text = palette().color(QPalette::Text);
	const auto background = palette().color(QPalette::Base);
	const auto secondary = blend(text, background, 62);
	const auto cardColor = blend(text, background, 4);
	const auto border = blend(text, background, 24);
	QFont heading = font();
	heading.setBold(true);

	painter.setFont(font());
	const int fontHeight = painter.fontMetrics().height();
	int y = rect.top() + PANEL_PADDING;

	painter.setFont(heading);
	painter.setPen(text);
	drawText(painter, QRect(rect.left() + PANEL_PADDING, y, rect.width() - PANEL_PADDING * 2, fontHeight + 4), Qt::AlignLeft, tr("Network overview"));
	painter.setFont(font());
	y += fontHeight + 5;
	painter.setPen(secondary);
	drawText(painter, QRect(rect.left() + PANEL_PADDING, y, rect.width() - PANEL_PADDING * 2, fontHeight + 3), Qt::AlignLeft,
		tr("Live activity, connectivity and transfer state"));
	y += fontHeight + 10;

	int totalRows = 0;
	for(const auto& section: infoSections) {
		totalRows += static_cast<int>(section.rows.size());
	}
	const int sectionHeaderHeight = fontHeight + 10;
	const int sectionGap = 8;
	int rowHeight = fontHeight + 5;
	const int available = std::max(0, bottom(rect) - PANEL_PADDING - y);
	const int fixedHeight = static_cast<int>(infoSections.size()) * (sectionHeaderHeight + sectionGap) - sectionGap;
	if(totalRows > 0 && fixedHeight + rowHeight * totalRows > available) {
		rowHeight = std::max(fontHeight + 1, (available - fixedHeight) / totalRows);
	}

	for(const auto& section: infoSections) {
		const int sectionHeight = sectionHeaderHeight + rowHeight * static_cast<int>(section.rows.size());
		const QRect card(rect.left() + PANEL_PADDING, y, rect.width() - PANEL_PADDING * 2, sectionHeight);
		if(card.top() >= bottom(rect) - PANEL_PADDING) {
			break;
		}
		painter.setPen(border);
		painter.setBrush(cardColor);
		painter.drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
		painter.setBrush(Qt::NoBrush);

		const int textLeft = card.left() + 10;
		const int textRight = right(card) - 10;
		const int valueLeft = card.left() + card.width() * 43 / 100;
		painter.setFont(heading);
		painter.setPen(text);
		drawText(painter, QRect(textLeft, card.top() + 5, textRight - textLeft, fontHeight + 2), Qt::AlignLeft, section.title);
		painter.setFont(font());

		int rowY = card.top() + sectionHeaderHeight;
		for(const auto& row: section.rows) {
			painter.setPen(secondary);
			drawText(painter, QRect(textLeft, rowY, valueLeft - textLeft - 8, rowHeight), Qt::AlignLeft, row.first);
			painter.setPen(text);
			drawText(painter, QRect(valueLeft, rowY, textRight - valueLeft, rowHeight), Qt::AlignRight, row.second);
			rowY += rowHeight;
		}
		y += sectionHeight + sectionGap;
	}
}

void StatsFrame::paintGraph(QPainter& painter, const QRect& rect) {
	if(rect.width() <= PANEL_PADDING * 2 || rect.height() <= PANEL_PADDING * 2) {
		return;
	}
	auto* settings = dcpp::SettingsManager::getInstance();
	const auto downloadColor = colorOf(settings->get(dcpp::SettingsManager::DOWNLOAD_BG_COLOR));
	const auto uploadColor = colorOf(settings->get(dcpp::SettingsManager::UPLOAD_BG_COLOR));
	const auto text = palette().color(QPalette::Text);
	const auto background = palette().color(QPalette::Base);
	const auto secondary = blend(text, background, 62);
	QFont heading = font();
	heading.setBold(true);

	painter.setFont(font());
	const QFontMetrics metrics = painter.fontMetrics();
	const int fontHeight = metrics.height();
	const int titleY = rect.top() + PANEL_PADDING;

	painter.setFont(heading);
	painter.setPen(text);
	drawText(painter, QRect(rect.left() + PANEL_PADDING, titleY, rect.width() - PANEL_PADDING * 2, fontHeight + 4), Qt::AlignLeft, tr("Traffic history"));
	painter.setFont(font());

	const int subtitleY = titleY + fontHeight + 5;
	painter.setPen(secondary);
	drawText(painter, QRect(rect.left() + PANEL_PADDING, subtitleY, rect.width() - PANEL_PADDING * 2, fontHeight + 3), Qt::AlignLeft,
		tr("All socket traffic, %1-second moving average").arg(AVG_SIZE));

	int legendY = subtitleY + fontHeight + 7;
	const auto downloadLegend = tr("Download %1").arg(formatSpeed(currentDown));
	const auto uploadLegend = tr("Upload %1").arg(formatSpeed(currentUp));
	const int downloadLegendWidth = metrics.horizontalAdvance(downloadLegend);
	const int uploadLegendWidth = metrics.horizontalAdvance(uploadLegend);
	int legendX = rect.left() + PANEL_PADDING;
	painter.setPen(QPen(downloadColor, 2));
	painter.drawLine(legendX, legendY + fontHeight / 2, legendX + 20, legendY + fontHeight / 2);
	painter.setPen(downloadColor);
	drawText(painter, QRect(legendX + 26, legendY, downloadLegendWidth, fontHeight + 2), Qt::AlignLeft, downloadLegend);

	legendX += 34 + downloadLegendWidth;
	if(legendX + 26 + uploadLegendWidth >= right(rect) - PANEL_PADDING) {
		legendX = rect.left() + PANEL_PADDING;
		legendY += fontHeight + 4;
	}
	painter.setPen(QPen(uploadColor, 2));
	painter.drawLine(legendX, legendY + fontHeight / 2, legendX + 20, legendY + fontHeight / 2);
	painter.setPen(uploadColor);
	drawText(painter, QRect(legendX + 26, legendY, uploadLegendWidth, fontHeight + 2), Qt::AlignLeft, uploadLegend);

	const int divisions = 4;
	int scaleLabelWidth = 0;
	for(int i = 0; i <= divisions; ++i) {
		scaleLabelWidth = std::max(scaleLabelWidth, metrics.horizontalAdvance(formatSpeed(top * i / divisions)));
	}
	scaleLabelWidth += 6;
	const int plotLeft = rect.left() + PANEL_PADDING + scaleLabelWidth + 12;
	const int plotTop = legendY + fontHeight + 12;
	const int plotRight = right(rect) - PANEL_PADDING;
	const int plotBottom = bottom(rect) - fontHeight - PANEL_PADDING - 5;
	if(plotRight - plotLeft < 40 || plotBottom - plotTop < 40) {
		return;
	}
	const QRect plot(plotLeft, plotTop, plotRight - plotLeft, plotBottom - plotTop);

	painter.setPen(secondary);
	for(int i = 0; i <= divisions; ++i) {
		const int y = bottom(plot) - (plot.height() * i / divisions);
		drawText(painter, QRect(rect.left() + PANEL_PADDING, y - fontHeight / 2, scaleLabelWidth, fontHeight + 2), Qt::AlignRight,
			formatSpeed(top * i / divisions));
	}

	const long visibleSeconds = plot.width() / PIX_PER_SEC;
	static const int timeSteps[] = { 15, 30, 60, 120, 300, 600, 900, 1800, 3600 };
	int timeStep = timeSteps[0];
	for(const int candidate: timeSteps) {
		timeStep = candidate;
		if(candidate * PIX_PER_SEC >= 80) {
			break;
		}
	}

	// The plot: the area, the grid, the two curves with a soft glow, a dot on the newest sample, the border.
	painter.fillRect(plot, blend(text, background, 3));
	const auto grid = blend(text, background, 18);
	painter.setPen(grid);
	for(int i = 0; i <= divisions; ++i) {
		const int y = bottom(plot) - (plot.height() * i / divisions);
		painter.drawLine(plot.left(), y, right(plot), y);
	}
	for(long age = timeStep; age < visibleSeconds; age += timeStep) {
		const int x = right(plot) - static_cast<int>(age * PIX_PER_SEC);
		painter.drawLine(x, plot.top(), x, bottom(plot));
	}
	painter.save();
	painter.setClipRect(plot.adjusted(1, 1, -1, -1));
	paintSeries(painter, down, plot, downloadColor, currentDown);
	paintSeries(painter, up, plot, uploadColor, currentUp);
	painter.restore();
	painter.setPen(blend(text, background, 24));
	painter.setBrush(Qt::NoBrush);
	painter.drawRect(plot);

	painter.setPen(secondary);
	for(long age = timeStep; age < visibleSeconds; age += timeStep) {
		const int x = right(plot) - static_cast<int>(age * PIX_PER_SEC);
		drawText(painter, QRect(x - 45, bottom(plot) + 4, 90, fontHeight + 2), Qt::AlignHCenter, formatAge(age));
	}
	drawText(painter, QRect(right(plot) - 45, bottom(plot) + 4, 45, fontHeight + 2), Qt::AlignRight, tr("Now"));
}

void StatsFrame::paintSeries(QPainter& painter, const StatList& stats, const QRect& plot, const QColor& color, int64_t current) {
	if(stats.empty()) {
		return;
	}
	const auto background = palette().color(QPalette::Base);
	const double graphTop = plot.top() + 1;
	const double graphBottom = bottom(plot) - 1;
	const double graphHeight = std::max(0.0, graphBottom - graphTop);
	const auto place = [&](int64_t speed) {
		const double y = graphBottom - (top > 0 ? static_cast<double>(speed) * graphHeight / static_cast<double>(top) : 0.0);
		return std::max(graphTop, std::min(graphBottom, y));
	};

	QList<QPointF> samples;
	double x = right(plot) - 5;
	for(const auto& stat: stats) {
		samples.push_back(QPointF(x, place(stat.speed)));
		if(x < plot.left()) {
			break;
		}
		x -= stat.scroll;
	}

	if(samples.size() >= 2) {
		// Catmull-Rom tangents as cubic Bezier controls keep every real sample; each control is held inside its segment,
		// so the curve makes no peaks of its own.
		QPainterPath path(samples.front());
		for(int i = 0; i + 1 < samples.size(); ++i) {
			const auto& p0 = samples[i == 0 ? i : i - 1];
			const auto& p1 = samples[i];
			const auto& p2 = samples[i + 1];
			const auto& p3 = samples[i + 2 < samples.size() ? i + 2 : i + 1];
			QPointF control1(p1.x() + (p2.x() - p0.x()) / 6, p1.y() + (p2.y() - p0.y()) / 6);
			QPointF control2(p2.x() - (p3.x() - p1.x()) / 6, p2.y() - (p3.y() - p1.y()) / 6);
			const double minX = std::min(p1.x(), p2.x()), maxX = std::max(p1.x(), p2.x());
			const double minY = std::min(p1.y(), p2.y()), maxY = std::max(p1.y(), p2.y());
			control1 = QPointF(std::max(minX, std::min(maxX, control1.x())), std::max(minY, std::min(maxY, control1.y())));
			control2 = QPointF(std::max(minX, std::min(maxX, control2.x())), std::max(minY, std::min(maxY, control2.y())));
			path.cubicTo(control1, control2, p2);
		}
		painter.setBrush(Qt::NoBrush);
		painter.setPen(QPen(blend(color, background, 38), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.drawPath(path);
		painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.drawPath(path);
	}

	// The newest sample gets a dot, placed like the curve.
	const double radius = 4;
	painter.setPen(QPen(color, 2));
	painter.setBrush(color);
	painter.drawEllipse(QPointF(right(plot) - radius - 1, place(current)), radius, radius);
	painter.setBrush(Qt::NoBrush);
}

} // namespace nox
