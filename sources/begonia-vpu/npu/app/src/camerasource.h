// SPDX-License-Identifier: GPL-2.0
// The cameras of PipeWire (libcamera nodes) through GStreamer: the frames
// go to a QVideoSink for the viewfinder, and the latest one is kept for
// the recognizer. The camera runs only while `active` is true.
#pragma once
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVideoSink>
#include <atomic>

typedef struct _GstDevice GstDevice;
typedef struct _GstElement GstElement;
typedef struct _GstAppSink GstAppSink;

class CameraSource : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QVideoSink *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
	Q_PROPERTY(QStringList cameras READ cameras NOTIFY camerasChanged)
	Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
	Q_PROPERTY(int rotation READ rotation NOTIFY currentChanged)
	Q_PROPERTY(bool front READ front NOTIFY currentChanged)
	Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
	Q_PROPERTY(bool running READ running NOTIFY runningChanged)
	Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
	explicit CameraSource(QObject *parent = nullptr);
	~CameraSource() override;

	QVideoSink *videoSink() const { return m_sink; }
	void setVideoSink(QVideoSink *sink);
	QStringList cameras() const { return m_names; }
	int current() const { return m_current; }
	void setCurrent(int index);
	int rotation() const;
	bool front() const;
	bool active() const { return m_active; }
	void setActive(bool active);
	bool running() const { return m_running; }
	QString error() const { return m_error; }

	Q_INVOKABLE void refresh();
	void setError(const QString &error);
	void stop();

	// thread-safe: the latest frame and its number (0: none yet)
	QImage latest(quint64 *seq) const;

Q_SIGNALS:
	void videoSinkChanged();
	void camerasChanged();
	void currentChanged();
	void activeChanged();
	void runningChanged();
	void errorChanged();

private:
	struct Camera {
		GstDevice *device;
		QString name;
		int rotation;
		bool front;
		int order;
	};
	static int onSample(GstAppSink *sink, void *self);
	void start();
	void setRunning(bool running);

	QPointer<QVideoSink> m_sink;
	QList<Camera> m_devices;
	QStringList m_names;
	int m_current = -1;
	bool m_active = false;
	bool m_running = false;
	QString m_error;
	GstElement *m_pipeline = nullptr;
	unsigned m_busWatch = 0;

	mutable QMutex m_lock;
	QImage m_latest;
	quint64 m_seq = 0;
	std::atomic<bool> m_framePending { false };
};
