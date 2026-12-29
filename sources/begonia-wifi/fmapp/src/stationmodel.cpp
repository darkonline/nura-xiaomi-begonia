// SPDX-License-Identifier: GPL-2.0
#include "stationmodel.h"
#include "radio.h"

StationModel::StationModel(Radio *radio, bool saved)
	: QAbstractListModel(radio)
	, m_radio(radio)
	, m_saved(saved)
{
}

void StationModel::update(const QList<int> &freqs)
{
	for (qsizetype i = m_freqs.size() - 1; i >= 0; --i) {
		if (freqs.contains(m_freqs[i]))
			continue;
		beginRemoveRows({}, int(i), int(i));
		m_freqs.removeAt(i);
		endRemoveRows();
	}
	// what is left is in freqs, both sorted: insert the new ones in place
	for (qsizetype j = 0; j < freqs.size(); ++j) {
		if (j < m_freqs.size() && m_freqs[j] == freqs[j])
			continue;
		beginInsertRows({}, int(j), int(j));
		m_freqs.insert(j, freqs[j]);
		endInsertRows();
	}
	if (!m_freqs.isEmpty())
		Q_EMIT dataChanged(index(0), index(int(m_freqs.size()) - 1));
}

int StationModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : int(m_freqs.size());
}

QVariant StationModel::data(const QModelIndex &index, int role) const
{
	if (!checkIndex(index, CheckIndexOption::IndexIsValid))
		return {};
	const int f = m_freqs.at(index.row());
	switch (role) {
	case FreqRole:
		return f;
	case Qt::DisplayRole:
	case TitleRole:
		return m_radio->stationTitle(f);
	case SubtitleRole:
		return m_radio->stationSubtitle(f, m_saved);
	case CurrentRole:
		return f == m_radio->frequency();
	case SavedRole:
		return m_radio->isSaved(f);
	}
	return {};
}

QHash<int, QByteArray> StationModel::roleNames() const
{
	return {{FreqRole, "freq"}, {TitleRole, "title"}, {SubtitleRole, "subtitle"},
		{CurrentRole, "current"}, {SavedRole, "saved"}};
}
