// SPDX-License-Identifier: GPL-2.0
// What the radio needs from a tuner and its sound path. MtkBackend is the
// begonia one; another device (for example a V4L2 radio, /dev/radio*) would
// be a second implementation, the rest of the program stays as it is.
#pragma once
#include <QObject>
#include <QString>

class Backend : public QObject
{
	Q_OBJECT
public:
	using QObject::QObject;

	// the band, in 10 kHz units
	virtual int low() const = 0;
	virtual int high() const = 0;

	virtual bool running() const = 0;
	virtual void start(int freq) = 0;	// power up and tune: poweredUp() follows
	virtual void stop() = 0;		// sound and tuner off, no signal
	virtual void tune(int freq) = 0;
	virtual void scan() = 0;		// stationFound()..., then scanFinished()
	virtual void requestBlocks() = 0;	// blocksReceived()

	virtual void startAudio(const QString &title) = 0;
	virtual void stopAudio() = 0;
	// the PipeWire node that carries the tuner sound (for the spectrum);
	// empty while there is none
	virtual QString soundNode() const = 0;
	// false: the antenna is surely missing (begonia: no headphone cable)
	virtual bool antenna() const = 0;

Q_SIGNALS:
	void poweredUp();
	void tuned(int freq);
	void signalLevel(int dbm, bool stereo);
	void psReceived(const QString &ps);		// RDS programme service, 8 characters
	void radioTextReceived(const QString &text);	// RDS radio text
	void ptyReceived(int pty);			// RDS programme type, 0: none
	void blocksReceived(int good, int bad);		// RDS block counters
	void stationFound(int freq, int dbm);
	void scanFinished();
	void failed(const QString &why);		// the tuner stopped by itself
	void audioStarted();				// soundNode() plays
	void audioStopped();
	void antennaChanged();
};
