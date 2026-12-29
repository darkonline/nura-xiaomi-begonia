// SPDX-License-Identifier: GPL-2.0
// The radio as the window sees it: tuner state, RDS (station name, radio
// text, programme type, reception), the station lists and the settings in
// ~/.config/begonia-fm-radio.json. A scan fills "found" (the next scan
// replaces it); the star puts a station into "saved", which only the user
// empties: a saved station that a later scan misses stays.
#pragma once
#include "psname.h"

#include <QAbstractItemModel>
#include <QElapsedTimer>
#include <QList>
#include <QMap>
#include <QObject>
#include <QPair>
#include <QTimer>

#include <climits>

class Backend;
class Spectrum;
class StationModel;

class Radio : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int frequency READ frequency NOTIFY changed)
	Q_PROPERTY(QString frequencyText READ frequencyText NOTIFY changed)
	Q_PROPERTY(int low READ low CONSTANT)
	Q_PROPERTY(int high READ high CONSTANT)
	Q_PROPERTY(bool playing READ playing NOTIFY changed)
	Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
	Q_PROPERTY(qreal scanProgress READ scanProgress NOTIFY changed)	// -1: not known yet
	Q_PROPERTY(QString name READ name NOTIFY changed)
	Q_PROPERTY(bool nameLive READ nameLive NOTIFY changed)
	Q_PROPERTY(QString radioText READ radioText NOTIFY changed)
	Q_PROPERTY(QString status READ status NOTIFY changed)
	Q_PROPERTY(bool antenna READ antenna NOTIFY changed)
	Q_PROPERTY(bool saved READ saved NOTIFY changed)
	Q_PROPERTY(int savedCount READ savedCount NOTIFY changed)
	Q_PROPERTY(int foundCount READ foundCount NOTIFY changed)
	Q_PROPERTY(bool didScan READ didScan NOTIFY changed)
	Q_PROPERTY(QAbstractItemModel *savedModel READ savedModel CONSTANT)
	Q_PROPERTY(QAbstractItemModel *foundModel READ foundModel CONSTANT)
	Q_PROPERTY(QObject *spectrum READ spectrum CONSTANT)
public:
	explicit Radio(QObject *parent = nullptr);
	~Radio() override;

	int frequency() const { return m_freq; }
	QString frequencyText() const { return mhzText(m_freq); }
	int low() const;
	int high() const;
	bool playing() const { return m_on; }
	bool scanning() const { return m_scanning; }
	qreal scanProgress() const;
	QString name() const;
	bool nameLive() const { return m_on && !m_live.isEmpty(); }
	QString radioText() const { return m_rt; }
	QString status() const;
	bool antenna() const;
	bool saved() const { return isSaved(m_freq); }
	int savedCount() const { return int(m_saved.size()); }
	int foundCount() const { return int(m_found.size()); }
	bool didScan() const { return m_didScan; }
	QAbstractItemModel *savedModel() const;
	QAbstractItemModel *foundModel() const;
	QObject *spectrum() const;

	Q_INVOKABLE void setPlaying(bool on);
	Q_INVOKABLE void togglePlaying() { setPlaying(!m_on); }
	Q_INVOKABLE void tune(int freq);
	Q_INVOKABLE void step(int delta) { tune(m_freq + delta); }
	Q_INVOKABLE void jump(int dir);
	Q_INVOKABLE void scan();
	Q_INVOKABLE void setSaved(int freq, bool on);
	Q_INVOKABLE bool isSaved(int freq) const { return m_saved.contains(freq); }
	Q_INVOKABLE QString stationTitle(int freq) const;
	Q_INVOKABLE QString mhzText(int freq) const;
	QString stationSubtitle(int freq, bool savedList) const;
	void shutdown();

Q_SIGNALS:
	void changed();
	void scanDone();

private:
	void start();
	void stop();
	void newStation(int freq);
	void storeName();
	void note(const QString &text, int ms = 0);
	void refresh();
	void updateSpectrum();
	void load();
	void save() const;
	double now() const { return m_clock.elapsed() / 1000.0; }
	QString streamTitle() const;

	void onPoweredUp();
	void onTuned(int freq);
	void onSignal(int dbm, bool stereo);
	void onBlocks(int good, int bad);
	void onPs(const QString &ps);
	void onFound(int freq, int dbm);
	void onScanned();
	void onFailed(const QString &why);

	Backend *m_backend;
	Spectrum *m_spectrum;
	StationModel *m_savedModel, *m_foundModel;
	QTimer m_rdsTimer;
	QElapsedTimer m_clock;

	int m_freq = 9630;
	QList<int> m_saved;			// sorted
	QList<QPair<int, int>> m_found;		// (frequency, dBm), sorted
	QList<QPair<int, int>> m_scanFound;
	QMap<int, QString> m_names;		// station names from RDS, by frequency
	bool m_on = false, m_scanning = false, m_didScan = false;
	int m_scanAt = -1;

	PsName m_ps;
	int m_psFreq = -1;
	QString m_nameSeen;			// the last answer of m_ps.name()
	double m_nameSeenAt = 0;
	QString m_live;				// RDS PS as received
	QString m_rt;
	int m_pty = 0;
	static constexpr int NO_SIGNAL = INT_MIN;
	int m_rssi = NO_SIGNAL;
	bool m_stereo = false;
	QString m_rds;				// reception, from the block counters
	qint64 m_blocksAt = -1;
	int m_blocksGood = 0;
	QString m_note;				// shown instead of the signal line
	qint64 m_noteUntil = 0;			// 0: until the next note or a stop
};
