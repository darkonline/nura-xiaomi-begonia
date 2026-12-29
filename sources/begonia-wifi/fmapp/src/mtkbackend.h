// SPDX-License-Identifier: GPL-2.0
// The begonia tuner: MediaTek MT6631 behind /dev/fm (fmradio_drv), driven by
// `fm_tool daemon` of begonia-support (commands on its stdin, state on its
// stdout, one per line). Its sound comes over I2S into the sound card: the
// mixer connects CONNSYS_I2S to UL2, a PipeWire ALSA source of ours captures
// PCM "Capture_2" and pw-loopback, linked to it by hand, plays it, so volume
// and output work as for any program. The headphone cable is the antenna.
#pragma once
#include "backend.h"

#include <QTimer>

class QProcess;

class MtkBackend : public Backend
{
	Q_OBJECT
public:
	explicit MtkBackend(QObject *parent = nullptr);
	~MtkBackend() override;

	int low() const override { return 8750; }
	int high() const override { return 10800; }
	bool running() const override { return m_tool != nullptr; }
	void start(int freq) override;
	void stop() override;
	void tune(int freq) override;
	void scan() override;
	void requestBlocks() override;
	void startAudio(const QString &title) override;
	void stopAudio() override;
	QString soundNode() const override;
	bool antenna() const override { return m_antenna; }

private:
	void send(const QByteArray &line);
	void readTool();
	void handle(const QString &line);
	void toolGone(const QString &why);
	void mixer(bool on);
	void waitSource(int gen, int tries);
	void startLoopback(int gen);
	void linkLoopback(int gen, int tries);
	void startPacat();
	void dropSource();
	void checkJack();

	QProcess *m_tool = nullptr;	// fm_tool daemon
	QByteArray m_buf;
	QProcess *m_src = nullptr;	// pw-cli holding the FM source node
	QProcess *m_play = nullptr;	// pw-loopback, or pacat
	QProcess *m_rec = nullptr;	// arecord for pacat
	bool m_linkFL = false, m_linkFR = false;
	int m_gen = 0;			// audio starts: callbacks of an old one see another value
	QString m_title;
	QTimer m_jack;
	bool m_antenna = true;		// until the first look at the jack
};
