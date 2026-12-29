// SPDX-License-Identifier: GPL-2.0
// The saved or the found stations, by frequency, for a list view.
#pragma once
#include <QAbstractListModel>
#include <QList>

class Radio;

class StationModel : public QAbstractListModel
{
	Q_OBJECT
public:
	enum Role { FreqRole = Qt::UserRole + 1, TitleRole, SubtitleRole, CurrentRole, SavedRole };

	StationModel(Radio *radio, bool saved);
	// the rows (sorted) change in place, so the view keeps its position
	void update(const QList<int> &freqs);

	int rowCount(const QModelIndex &parent = {}) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

private:
	Radio *m_radio;
	bool m_saved;
	QList<int> m_freqs;
};
