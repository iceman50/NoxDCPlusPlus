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

#include "ListFilter.h"

#include "Convert.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>

#include <dcpp/util/Util.h>

namespace nox {

ListFilter::ListFilter(const QStringList& columns, const QVector<bool>& numerical, QWidget* parent) :
	QWidget(parent), columnCount(static_cast<int>(columns.size())), numerical(numerical)
{
	auto* layout = new QHBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	edit = new QLineEdit(this);
	edit->setClearButtonEnabled(true);
	edit->setPlaceholderText(tr("Filter"));
	column = new QComboBox(this);
	column->addItems(columns);
	column->addItem(tr("Any"));
	column->setCurrentIndex(columnCount);
	method = new QComboBox(this);
	method->addItems({ tr("Partial match"), tr("Exact match"), tr("Regular Expression") });
	layout->addWidget(edit, 1);
	layout->addWidget(column);
	layout->addWidget(method);

	connect(edit, &QLineEdit::textChanged, this, [this](const QString& text) {
		const auto newText = ss(text);
		if(newText != matcher.pattern) {
			matcher.pattern = newText;
			Q_EMIT changed();
		}
	});
	connect(column, &QComboBox::currentIndexChanged, this, [this] { columnChanged(); });
	connect(method, &QComboBox::currentIndexChanged, this, [this] { Q_EMIT changed(); });
}

bool ListFilter::isEmpty() const {
	return matcher.pattern.empty();
}

void ListFilter::clear() {
	edit->clear();
}

ListFilter::Preparation ListFilter::prepare() {
	Preparation prep;
	if(isEmpty()) {
		return prep;
	}
	prep.column = column->currentIndex();
	prep.method = method->currentIndex();
	if(prep.method < dcpp::StringMatch::METHOD_LAST) {
		matcher.setMethod(static_cast<dcpp::StringMatch::Method>(prep.method));
		matcher.prepare();
	} else {
		prep.size = prepareSize();
	}
	return prep;
}

bool ListFilter::match(const Preparation& prep, const std::function<QString (int)>& text) const {
	if(isEmpty()) {
		return true;
	}
	if(prep.method < dcpp::StringMatch::METHOD_LAST) {
		if(prep.column >= columnCount) {
			for(int i = 0; i < columnCount; ++i) {
				if(matcher.match(ss(text(i)))) {
					return true;
				}
			}
			return false;
		}
		return matcher.match(ss(text(prep.column)));
	}
	const double size = text(prep.column).toDouble();
	switch(prep.method - dcpp::StringMatch::METHOD_LAST) {
	case 0: return size == prep.size;
	case 1: return size >= prep.size;
	case 2: return size <= prep.size;
	case 3: return size > prep.size;
	case 4: return size < prep.size;
	case 5: return size != prep.size;
	}
	return false;
}

void ListFilter::columnChanged() {
	const int n = method->count();
	const int col = column->currentIndex();
	if(col >= 0 && col < columnCount && numerical.value(col)) {
		if(n <= dcpp::StringMatch::METHOD_LAST) {
			method->addItems({ QStringLiteral("="), QStringLiteral(">="), QStringLiteral("<="), QStringLiteral(">"), QStringLiteral("<"), QStringLiteral("!=") });
		}
	} else if(n > dcpp::StringMatch::METHOD_LAST) {
		for(int i = n - 1; i >= dcpp::StringMatch::METHOD_LAST; --i) {
			method->removeItem(i);
		}
		if(method->currentIndex() < 0) {
			method->setCurrentIndex(dcpp::StringMatch::PARTIAL);
		}
	}
	Q_EMIT changed();
}

double ListFilter::prepareSize() const {
	struct Unit { const char* name; double multiplier; };
	static const Unit units[] = {
		{ "TiB", 1099511627776.0 }, { "GiB", 1073741824.0 }, { "MiB", 1048576.0 }, { "KiB", 1024.0 },
		{ "TB", 1e12 }, { "GB", 1e9 }, { "MB", 1e6 }, { "KB", 1e3 },
	};
	const auto& pattern = matcher.pattern;
	size_t end = std::string::npos;
	double multiplier = 1;
	for(const auto& unit : units) {
		end = dcpp::Util::findSubString(pattern, unit.name);
		if(end != std::string::npos) {
			multiplier = unit.multiplier;
			break;
		}
	}
	return dcpp::Util::toDouble(pattern.substr(0, end)) * multiplier;
}

} // namespace nox
