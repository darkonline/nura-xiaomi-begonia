// SPDX-License-Identifier: GPL-2.0
// Bars of the radio sound, as CAVA draws them: FFT of the last 1024 samples
// (24 kHz mono: a second capture of the tuner's PipeWire node by pw-cat,
// linked by hand) in log-spaced bands, a fast rise and a slow fall.
#pragma once
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>
#include <vector>

class QProcess;

class Spectrum : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int bars READ bars CONSTANT)
	Q_PROPERTY(QList<qreal> levels READ levels NOTIFY levelsChanged)
public:
	static constexpr int BARS = 20;
	explicit Spectrum(QObject *parent = nullptr);
	~Spectrum() override;

	int bars() const { return BARS; }
	QList<qreal> levels() const { return m_level; }
	void start(const QString &node);	// show the sound of this node
	void stop();				// the bars fall to rest

Q_SIGNALS:
	void levelsChanged();

private:
	void read();
	void link(int tries);
	void analyse();
	void tick();

	QProcess *m_cap = nullptr;	// pw-cat
	QString m_node;
	int m_gen = 0;
	QByteArray m_pending;		// half a sample
	std::vector<float> m_ring;	// the last samples
	size_t m_pos = 0, m_have = 0;
	bool m_fresh = false;
	QList<qreal> m_level, m_target;
	QTimer m_timer;
	QElapsedTimer m_clock;
	qint64 m_last = 0;
	double m_ref = -36;		// dB: the top of the bars, follows the loudest band
	qint64 m_refAt = 0;
	std::vector<int> m_starts;	// FFT bins of each bar
	std::vector<double> m_tilt;
	std::vector<float> m_win;
};
