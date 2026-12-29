// SPDX-License-Identifier: GPL-2.0
#include "radio.h"
#include "mtkbackend.h"
#include "spectrum.h"
#include "stationmodel.h"

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
// RDS programme types 1-31, the European table (IEC 62106)
const KLazyLocalizedString PTY[] = {
	kli18nc("RDS programme type", "News"),
	kli18nc("RDS programme type", "Current affairs"),
	kli18nc("RDS programme type", "Information"),
	kli18nc("RDS programme type", "Sport"),
	kli18nc("RDS programme type", "Education"),
	kli18nc("RDS programme type", "Drama"),
	kli18nc("RDS programme type", "Culture"),
	kli18nc("RDS programme type", "Science"),
	kli18nc("RDS programme type", "Varied"),
	kli18nc("RDS programme type", "Pop music"),
	kli18nc("RDS programme type", "Rock music"),
	kli18nc("RDS programme type", "Easy listening"),
	kli18nc("RDS programme type", "Light classical"),
	kli18nc("RDS programme type", "Serious classical"),
	kli18nc("RDS programme type", "Other music"),
	kli18nc("RDS programme type", "Weather"),
	kli18nc("RDS programme type", "Finance"),
	kli18nc("RDS programme type", "Children's programmes"),
	kli18nc("RDS programme type", "Social affairs"),
	kli18nc("RDS programme type", "Religion"),
	kli18nc("RDS programme type", "Phone-in"),
	kli18nc("RDS programme type", "Travel"),
	kli18nc("RDS programme type", "Leisure"),
	kli18nc("RDS programme type", "Jazz music"),
	kli18nc("RDS programme type", "Country music"),
	kli18nc("RDS programme type", "National music"),
	kli18nc("RDS programme type", "Oldies music"),
	kli18nc("RDS programme type", "Folk music"),
	kli18nc("RDS programme type", "Documentary"),
	kli18nc("RDS programme type", "Alarm test"),
	kli18nc("RDS programme type", "Alarm"),
};

QString statePath()
{
	return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
		+ u"/begonia-fm-radio.json"_s;
}

QString minus(int v)	// with a real minus sign
{
	return QString::number(v).replace(u'-', QChar(0x2212));
}

// What to show of an RDS radio text: blanks collapsed; nothing for the
// markup some playout programs send there (<?xml ... RadioBOSS).
QString radioTextOf(const QString &rt)
{
	const QString t = rt.simplified();
	return t.startsWith(u'<') || t.contains("<?xml"_L1) ? QString() : t;
}
}

Radio::Radio(QObject *parent)
	: QObject(parent)
	, m_backend(new MtkBackend(this))
	, m_spectrum(new Spectrum(this))
	, m_savedModel(new StationModel(this, true))
	, m_foundModel(new StationModel(this, false))
{
	m_clock.start();
	load();
	m_psFreq = m_freq;
	refresh();

	connect(m_backend, &Backend::poweredUp, this, &Radio::onPoweredUp);
	connect(m_backend, &Backend::tuned, this, &Radio::onTuned);
	connect(m_backend, &Backend::signalLevel, this, &Radio::onSignal);
	connect(m_backend, &Backend::blocksReceived, this, &Radio::onBlocks);
	connect(m_backend, &Backend::ptyReceived, this, [this](int pty) {
		m_pty = pty;
		Q_EMIT changed();
	});
	connect(m_backend, &Backend::psReceived, this, &Radio::onPs);
	connect(m_backend, &Backend::radioTextReceived, this, [this](const QString &t) {
		m_rt = radioTextOf(t);
		Q_EMIT changed();
	});
	connect(m_backend, &Backend::stationFound, this, &Radio::onFound);
	connect(m_backend, &Backend::scanFinished, this, &Radio::onScanned);
	connect(m_backend, &Backend::failed, this, &Radio::onFailed);
	connect(m_backend, &Backend::audioStarted, this, &Radio::updateSpectrum);
	connect(m_backend, &Backend::audioStopped, this, &Radio::updateSpectrum);
	connect(m_backend, &Backend::antennaChanged, this, &Radio::changed);
	// the screen off or another program in front: no spectrum (the radio plays on)
	connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &Radio::updateSpectrum);

	// every 2 s: the RDS block counters (reception) and the station name
	m_rdsTimer.setInterval(2000);
	connect(&m_rdsTimer, &QTimer::timeout, this, [this] {
		if (!m_backend->running() || m_scanning)
			return;
		m_backend->requestBlocks();
		storeName();
	});
	m_rdsTimer.start();
}

Radio::~Radio()
{
	shutdown();
}

int Radio::low() const
{
	return m_backend->low();
}

int Radio::high() const
{
	return m_backend->high();
}

bool Radio::antenna() const
{
	return m_backend->antenna();
}

QAbstractItemModel *Radio::savedModel() const
{
	return m_savedModel;
}

QAbstractItemModel *Radio::foundModel() const
{
	return m_foundModel;
}

QObject *Radio::spectrum() const
{
	return m_spectrum;
}

qreal Radio::scanProgress() const
{
	if (!m_scanning || m_scanAt < 0)
		return -1;
	return qreal(m_scanAt - low()) / (high() - low());
}

QString Radio::name() const
{
	const QString n = m_names.value(m_freq);
	return n.isEmpty() ? m_live : n;
}

QString Radio::status() const
{
	if (!m_note.isEmpty() && (!m_noteUntil || m_clock.elapsed() < m_noteUntil))
		return m_note;
	if (!m_on)
		return i18nc("@info:status", "Off");
	if (m_scanning)
		return i18nc("@info:status", "Scanning…");
	if (m_rssi == NO_SIGNAL)
		return i18nc("@info:status", "Starting…");
	QStringList parts{i18nc("@info:status", "Signal %1 dBm", minus(m_rssi)),
			  m_stereo ? i18nc("@info:status", "stereo") : i18nc("@info:status", "mono")};
	if (!m_rds.isEmpty())
		parts << m_rds;
	if (m_pty > 0 && m_pty <= 31)
		parts << PTY[m_pty - 1].toString();
	return parts.join(u" · "_s);
}

QString Radio::mhzText(int freq) const
{
	return i18nc("@label frequency", "%1 MHz", QLocale().toString(freq / 100.0, 'f', 1));
}

QString Radio::stationTitle(int freq) const
{
	const QString n = m_names.value(freq);
	return n.isEmpty() ? mhzText(freq) : n;
}

QString Radio::stationSubtitle(int freq, bool savedList) const
{
	QStringList sub;
	if (!m_names.value(freq).isEmpty())
		sub << mhzText(freq);
	const auto it = std::find_if(m_found.cbegin(), m_found.cend(), [freq](const auto &p) { return p.first == freq; });
	if (!savedList && it != m_found.cend())
		sub << i18nc("@info station list", "signal %1 dBm", minus(it->second));
	else if (savedList && !m_found.isEmpty() && it == m_found.cend())
		sub << i18nc("@info station list", "not found by the last scan");
	return sub.join(u" · "_s);
}

QString Radio::streamTitle() const
{
	return i18nc("@title audio stream name", "FM %1", mhzText(m_freq));
}

void Radio::setPlaying(bool on)
{
	if (on)
		start();
	else
		stop();
}

void Radio::start()
{
	if (m_backend->running())
		return;
	m_on = true;
	m_rssi = NO_SIGNAL;
	m_note.clear();
	newStation(m_freq);
	m_backend->start(m_freq);
	refresh();
}

void Radio::stop()
{
	m_backend->stop();
	updateSpectrum();
	storeName();
	m_on = m_scanning = false;
	m_live.clear();
	m_rt.clear();
	m_rds.clear();
	m_pty = 0;
	m_blocksAt = -1;
	m_rssi = NO_SIGNAL;
	m_note.clear();
	refresh();
}

void Radio::shutdown()
{
	stop();
	save();
}

void Radio::newStation(int freq)
{
	storeName();		// what the old station sent
	m_ps = PsName();
	m_psFreq = freq;
	m_nameSeen.clear();
	m_live.clear();
	m_rt.clear();
	m_rds.clear();
	m_pty = 0;
	m_blocksAt = -1;
}

void Radio::tune(int freq)
{
	freq = std::clamp(freq, low(), high());
	newStation(freq);
	m_freq = freq;
	save();
	refresh();
	if (m_backend->running())
		m_backend->tune(freq);
	else
		start();
}

void Radio::jump(int dir)
{
	QList<int> fs = m_saved;
	for (const auto &p : m_found)
		if (!fs.contains(p.first))
			fs << p.first;
	std::sort(fs.begin(), fs.end());
	if (fs.isEmpty())
		return step(10 * dir);
	if (dir > 0) {
		const auto it = std::upper_bound(fs.cbegin(), fs.cend(), m_freq);
		tune(it != fs.cend() ? *it : fs.first());
	} else {
		const auto it = std::lower_bound(fs.cbegin(), fs.cend(), m_freq);
		tune(it != fs.cbegin() ? *(it - 1) : fs.last());
	}
}

void Radio::scan()
{
	if (m_scanning)
		return;
	m_scanning = true;
	m_scanFound.clear();
	m_scanAt = -1;
	// no sound while scanning: the headphone output playing degrades the
	// cable antenna (27.12.2026: 6 stations found instead of 17)
	m_backend->stopAudio();
	if (!m_backend->running())
		start();
	m_note.clear();
	m_backend->scan();
	Q_EMIT changed();
}

void Radio::setSaved(int freq, bool on)
{
	if (on == isSaved(freq))
		return;
	if (on) {
		m_saved << freq;
		std::sort(m_saved.begin(), m_saved.end());
	} else {
		m_saved.removeAll(freq);
	}
	save();
	refresh();
}

void Radio::note(const QString &text, int ms)
{
	m_note = text;
	m_noteUntil = ms ? m_clock.elapsed() + ms : 0;
	Q_EMIT changed();
}

void Radio::refresh()
{
	m_savedModel->update(m_saved);
	QList<int> fs;
	for (const auto &p : m_found)
		fs << p.first;
	m_foundModel->update(fs);
	Q_EMIT changed();
}

void Radio::updateSpectrum()
{
	// BEGONIA_FM_SPECTRUM=always: also with the window in the background (tests)
	static const bool always = qEnvironmentVariable("BEGONIA_FM_SPECTRUM") == "always"_L1;
	const QString node = m_backend->soundNode();
	if (!node.isEmpty() && (always || QGuiApplication::applicationState() == Qt::ApplicationActive))
		m_spectrum->start(node);
	else
		m_spectrum->stop();
}

void Radio::storeName()
{
	if (m_psFreq < 0)
		return;
	const QString n = QString::fromStdU32String(m_ps.name(now()));
	if (n != m_nameSeen) {
		m_nameSeen = n;
		m_nameSeenAt = now();
	}
	// the same answer for 4 s, not a moment between two texts of the station
	if (n.isEmpty() || now() - m_nameSeenAt < 4 || m_names.value(m_psFreq) == n)
		return;
	m_names[m_psFreq] = n;
	save();
	refresh();
}

void Radio::onPoweredUp()
{
	if (!m_scanning)
		m_backend->startAudio(streamTitle());
}

void Radio::onTuned(int freq)
{
	if (freq == m_freq)
		return;
	newStation(freq);
	m_freq = freq;
	refresh();
}

void Radio::onSignal(int dbm, bool stereo)
{
	if (m_scanning)
		return;
	m_rssi = dbm;
	m_stereo = stereo;
	Q_EMIT changed();
}

void Radio::onBlocks(int good, int)
{
	const qint64 t = m_clock.elapsed();
	const qint64 lastAt = m_blocksAt;
	const int lastGood = m_blocksGood;
	m_blocksAt = t;
	m_blocksGood = good;
	if (lastAt < 0 || good < lastGood || t - lastAt < 1000)
		return;		// the counters restart on a tune
	const double rate = (good - lastGood) * 1000.0 / double(t - lastAt);
	m_rds = rate >= 15 ? u"RDS"_s
		: rate >= 1 ? i18nc("@info:status", "weak RDS")
			    : i18nc("@info:status", "no RDS");
	Q_EMIT changed();
}

void Radio::onPs(const QString &ps)
{
	const QString n = ps.trimmed();
	m_live = n;
	if (!m_scanning && m_psFreq == m_freq) {
		m_ps.add(n.toStdU32String(), now());
		storeName();
	}
	Q_EMIT changed();
}

void Radio::onFound(int freq, int dbm)
{
	m_scanFound.append({freq, dbm});
	m_scanAt = freq;
	note(i18nc("@info:status", "Scanning… found %1 (%2)", int(m_scanFound.size()), mhzText(freq)));
}

void Radio::onScanned()
{
	m_scanning = false;
	m_didScan = true;
	m_found = m_scanFound;
	std::sort(m_found.begin(), m_found.end());
	save();
	refresh();
	note(i18ncp("@info:status", "Found %1 station", "Found %1 stations", int(m_found.size())), 5000);
	Q_EMIT scanDone();
	if (m_backend->running())
		m_backend->startAudio(streamTitle());
}

void Radio::onFailed(const QString &why)
{
	qWarning().noquote() << "tuner:" << why;
	stop();
	note(i18nc("@info:status", "FM stopped (tuner error)"));
}

void Radio::load()
{
	QFile f(statePath());
	if (!f.open(QIODevice::ReadOnly))
		return;
	const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
	m_freq = std::clamp(o.value("freq"_L1).toInt(m_freq), low(), high());
	// until 29.12.2026: "stations", the last scan, signal in chip units
	const QJsonArray found = (o.contains("found"_L1) ? o.value("found"_L1) : o.value("stations"_L1)).toArray();
	for (const QJsonValue &v : found) {
		const QJsonArray a = v.toArray();
		if (a.size() < 2)
			continue;
		const int fr = a[0].toInt();
		int r = a[1].toInt();
		if (r < -130)
			r = (r * 6) >> 4;
		if (fr >= low() && fr <= high()
		    && std::none_of(m_found.cbegin(), m_found.cend(), [fr](const auto &p) { return p.first == fr; }))
			m_found.append({fr, r});
	}
	std::sort(m_found.begin(), m_found.end());
	for (const QJsonValue &v : o.value("saved"_L1).toArray()) {
		const int fr = v.toInt();
		if (fr >= low() && fr <= high() && !m_saved.contains(fr))
			m_saved << fr;
	}
	std::sort(m_saved.begin(), m_saved.end());
	const QJsonObject names = o.value("names"_L1).toObject();
	for (auto it = names.begin(); it != names.end(); ++it) {
		const QString n = it.value().toString();
		if (!n.isEmpty())
			m_names.insert(it.key().toInt(), n);
	}
}

void Radio::save() const
{
	QJsonArray saved, found;
	for (int f : m_saved)
		saved.append(f);
	for (const auto &p : m_found)
		found.append(QJsonArray{p.first, p.second});
	QJsonObject names;
	for (auto it = m_names.cbegin(); it != m_names.cend(); ++it)
		names.insert(QString::number(it.key()), it.value());
	const QJsonObject o{{u"freq"_s, m_freq}, {u"saved"_s, saved}, {u"found"_s, found}, {u"names"_s, names}};
	QDir().mkpath(QFileInfo(statePath()).absolutePath());
	QSaveFile f(statePath());
	if (f.open(QIODevice::WriteOnly)) {
		f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
		f.commit();
	}
}
