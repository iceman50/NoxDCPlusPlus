/*
 * Copyright (C) 2026 iceman50
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

// The network statistics (win32/frames/stats/StatsFrame): cards with the traffic, the connectivity and the transfers
// on the left, a graph of the traffic of the last minutes on the right, a splitter between them. Painted by hand like
// the Windows window; one sample a second.

#pragma once

#include "Frame.h"

#include <cstdint>
#include <deque>
#include <utility>

#include <QList>
#include <QPair>

class QColor;
class QPainter;
class QRect;
class QTimer;

namespace nox {

class StatsFrame : public Frame {
	Q_OBJECT

public:
	static const char* const id;

	explicit StatsFrame(QWidget* parent = nullptr);
	~StatsFrame() override;

	/** One card of the left side: its title and its rows (label, value). */
	struct Section {
		QString title;
		QList<QPair<QString, QString>> rows;
	};
	QList<Section> sections() const { return infoSections; }

	/** Takes one sample: `tick` is the clock in milliseconds, the totals are the bytes all sockets received and sent so far. */
	void sample(uint64_t tick, uint64_t totalDown, uint64_t totalUp);
	/** The samples (newest first) of the download and of the upload graph, as speeds in bytes per second. */
	std::deque<int64_t> downloadSpeeds() const;
	std::deque<int64_t> uploadSpeeds() const;
	/** The speed the top of the graph stands for. */
	int64_t scale() const { return top; }
	/** The share of the width the left side takes. */
	double splitRatio() const { return ratio; }
	/** Moves the splitter to a position (in pixels of the window), as dragging it does. */
	void moveSplitter(int x);
	int splitterPosition() const { return splitterAt(width()); }

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void resizeEvent(QResizeEvent* event) override;
	void changeEvent(QEvent* event) override;

private:
	struct Stat {
		uint32_t scroll = 0;
		int64_t speed = 0;
	};
	typedef std::deque<Stat> StatList;
	typedef std::deque<int64_t> AvgList;

	int splitterAt(int clientWidth) const;
	bool onSplitter(int x) const;
	void addTick(int64_t bytes, int64_t milliseconds, StatList& list, AvgList& average, uint32_t scroll);
	void refreshInfo(uint64_t totalDown, uint64_t totalUp);
	void paintInfo(QPainter& painter, const QRect& rect);
	void paintGraph(QPainter& painter, const QRect& rect);
	void paintSeries(QPainter& painter, const StatList& stats, const QRect& plot, const QColor& color, int64_t current);

	StatList up;
	StatList down;
	AvgList upAvg;
	AvgList downAvg;
	QList<Section> infoSections;
	double ratio;
	bool movingSplitter = false;
	int graphWidth = 0;
	uint64_t lastTick;
	uint64_t scrollTick = 0;
	uint64_t lastUp;
	uint64_t lastDown;
	int64_t currentUp = 0;
	int64_t currentDown = 0;
	int64_t peakUp = 0;
	int64_t peakDown = 0;
	int64_t top = 1024;
	QTimer* timer;
};

} // namespace nox
