// SPDX-License-Identifier: GPL-2.0
#include "spectrum.h"
#include "proc.h"

#include <KLocalizedString>
#include <QDebug>
#include <QProcess>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr int RATE = 24000, N = 1024;
const QString NODE = u"begonia-fm-viz"_s;

void fft(std::vector<std::complex<float>> &a)
{
	const size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; ++i) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		const double ang = -2 * M_PI / double(len);
		for (size_t k = 0; k < len / 2; ++k) {
			const std::complex<float> w(std::cos(ang * k), std::sin(ang * k));
			for (size_t i = 0; i < n; i += len) {
				const auto u = a[i + k], v = a[i + k + len / 2] * w;
				a[i + k] = u + v;
				a[i + k + len / 2] = u - v;
			}
		}
	}
}
}

Spectrum::Spectrum(QObject *parent)
	: QObject(parent)
	, m_ring(N)
	, m_level(BARS, 0.0)
	, m_target(BARS, 0.0)
{
	const double binw = double(RATE) / N, lo = 80, hi = 11000;
	std::vector<double> edges;
	for (int i = 0; i <= BARS; ++i)
		edges.push_back(lo * std::pow(hi / lo, double(i) / BARS));
	int prev = 0;
	for (int i = 0; i < BARS; ++i) {
		const int a = std::max(prev, int(edges[i] / binw));
		m_starts.push_back(a);
		prev = std::max(a + 1, int(edges[i + 1] / binw));
		// +3 dB/octave around 1 kHz: music falls with frequency
		m_tilt.push_back(3.0 * std::log2(std::sqrt(edges[i] * edges[i + 1]) / 1000.0));
	}
	m_starts.push_back(prev);
	for (int i = 0; i < N; ++i)
		m_win.push_back(float(0.5 - 0.5 * std::cos(2 * M_PI * i / (N - 1))));
	m_timer.setInterval(33);	// 30 frames a second: at 60 the bars took 25 % of a core
	m_timer.setTimerType(Qt::PreciseTimer);
	connect(&m_timer, &QTimer::timeout, this, &Spectrum::tick);
	m_clock.start();
}

Spectrum::~Spectrum()
{
	stop();
}

void Spectrum::start(const QString &node)
{
	if (m_cap || node.isEmpty())
		return;
	m_node = node;
	++m_gen;
	auto *p = m_cap = new QProcess(this);
	p->setProgram(u"pw-cat"_s);
	p->setArguments({u"--record"_s, u"--raw"_s, u"--format"_s, u"s16"_s, u"--rate"_s,
			 QString::number(RATE), u"--channels"_s, u"1"_s, u"--latency"_s, u"40ms"_s, u"-P"_s,
			 u"{ node.name=%1 node.autoconnect=false node.description=\"%2\" media.name=\"%3\" "
			 "application.name=\"%4\" application.icon-name=org.begonia.FmRadio }"_s
				 .arg(NODE, i18n("FM radio: spectrum"), i18n("Spectrum"), i18n("FM radio")),
			 u"-"_s});
	p->setStandardErrorFile(QProcess::nullDevice());
	Proc::dieWithParent(p);
	connect(p, &QProcess::readyReadStandardOutput, this, &Spectrum::read);
	connect(p, &QProcess::finished, this, [this, p] {
		if (p != m_cap)
			return;
		m_cap = nullptr;
		p->deleteLater();
		m_timer.start();	// the bars fall
	});
	m_pending.clear();
	m_pos = m_have = 0;
	p->start();
	link(0);
}

void Spectrum::link(int tries)
{
	const int gen = m_gen;
	QTimer::singleShot(200, this, [this, gen, tries] {
		if (gen != m_gen || !m_cap)
			return;
		Proc::run(this, u"pw-link"_s, {u"-i"_s}, [this, gen, tries](int, const QByteArray &out) {
			if (gen != m_gen || !m_cap)
				return;
			QString port;
			for (const QByteArray &w : out.split('\n')) {
				const QString s = QString::fromUtf8(w).trimmed();
				if (s.startsWith(NODE + u':'))
					port = s;
			}
			if (port.isEmpty()) {
				if (tries < 15)
					link(tries + 1);
				else
					qWarning("link FM source -> spectrum: FAILED (no port)");
				return;
			}
			// both channels into the one mono input
			Proc::run(this, u"pw-link"_s, {m_node + u":capture_FL"_s, port});
			Proc::run(this, u"pw-link"_s, {m_node + u":capture_FR"_s, port});
		});
	});
}

void Spectrum::stop()
{
	++m_gen;
	if (!m_cap)
		return;
	QProcess *p = m_cap;
	m_cap = nullptr;
	p->disconnect(this);
	Proc::finish(p);
	p->deleteLater();
	m_timer.start();	// the bars fall
}

void Spectrum::read()
{
	if (!m_cap)
		return;
	const QByteArray d = m_pending + m_cap->readAllStandardOutput();
	const qsizetype n = d.size() / 2;
	for (qsizetype i = 0; i < n; ++i) {
		qint16 s;
		std::memcpy(&s, d.constData() + 2 * i, 2);
		m_ring[m_pos] = s;
		m_pos = (m_pos + 1) % N;
	}
	m_pending = d.size() % 2 ? d.right(1) : QByteArray();
	m_have = std::min<size_t>(N, m_have + n);
	if (m_have == N && n)
		m_fresh = true;
	if (!m_timer.isActive())
		m_timer.start();
}

void Spectrum::analyse()
{
	std::vector<std::complex<float>> a(N);
	for (int i = 0; i < N; ++i)
		a[i] = m_ring[(m_pos + i) % N] * m_win[i];
	fft(a);
	const double scale = 4.0 / (N * 32768.0);	// a full scale sine -> 1
	double db[BARS], peak = -200;
	for (int b = 0; b < BARS; ++b) {
		float m = 0;
		for (int k = m_starts[b]; k < m_starts[b + 1]; ++k)
			m = std::max(m, std::abs(a[k]));
		db[b] = 20.0 * std::log10(m * scale + 1e-9) + m_tilt[b];
		peak = std::max(peak, db[b]);
	}
	// the top follows the loudest band (falling 4 dB/s, not below -36 dB):
	// the bars move with the music whatever the loudness of the station
	const qint64 t = m_clock.elapsed();
	const double dt = m_refAt ? (t - m_refAt) / 1000.0 : 0;
	m_refAt = t;
	m_ref = std::max({peak, m_ref - 4.0 * dt, -36.0});
	constexpr double RANGE = 42;	// dB from the bottom of the bars to the top
	for (int b = 0; b < BARS; ++b)
		m_target[b] = std::clamp(0.95 * (db[b] - m_ref + RANGE) / RANGE, 0.0, 1.0);
}

void Spectrum::tick()
{
	const qint64 now = m_clock.elapsed();
	const double dt = m_last ? std::min(0.1, (now - m_last) / 1000.0) : 1.0 / 60;
	m_last = now;
	if (m_fresh) {
		m_fresh = false;
		analyse();
	}
	if (!m_cap)
		std::fill(m_target.begin(), m_target.end(), 0.0);
	bool moving = false;
	for (int i = 0; i < BARS; ++i) {
		const double tg = m_target[i];
		double lv = m_level[i];
		lv = tg > lv ? lv + (tg - lv) * std::min(1.0, dt * 25) : std::max(tg, lv - dt * 1.4);
		m_level[i] = lv;
		moving = moving || lv > 0.002;
	}
	if (!m_cap && !moving) {
		std::fill(m_level.begin(), m_level.end(), 0.0);
		m_timer.stop();
		m_last = 0;
	}
	Q_EMIT levelsChanged();
}
