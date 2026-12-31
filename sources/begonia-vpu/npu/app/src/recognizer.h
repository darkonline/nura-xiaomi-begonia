// SPDX-License-Identifier: GPL-2.0
// Recognition of the latest camera frame by MobileNet v1 (quant8, 1000
// ImageNet classes) in begonia-npud: on the VPU or, to compare, on the CPU.
// A worker thread sends a frame as soon as the previous answer is in.
#pragma once
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantList>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class CameraSource;

class Recognizer : public QObject
{
	Q_OBJECT
	Q_PROPERTY(CameraSource *source READ source WRITE setSource NOTIFY sourceChanged)
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
	Q_PROPERTY(bool useVpu READ useVpu WRITE setUseVpu NOTIFY useVpuChanged)
	Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
	Q_PROPERTY(double inferenceMs READ inferenceMs NOTIFY statsChanged)
	Q_PROPERTY(double rate READ rate NOTIFY statsChanged)
	Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
	Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
	explicit Recognizer(QObject *parent = nullptr);
	~Recognizer() override;

	CameraSource *source() const { return m_source; }
	void setSource(CameraSource *source);
	bool enabled() const { return m_enabled; }
	void setEnabled(bool enabled);
	bool useVpu() const { return m_vpu; }
	void setUseVpu(bool vpu);
	QVariantList results() const { return m_results; }
	double inferenceMs() const { return m_ms; }
	double rate() const { return m_rate; }
	bool connected() const { return m_connected; }
	QString error() const { return m_error; }

Q_SIGNALS:
	void sourceChanged();
	void enabledChanged();
	void useVpuChanged();
	void resultsChanged();
	void statsChanged();
	void connectedChanged();
	void errorChanged();

private:
	void loop();
	int connectService(QString *why);

	QPointer<CameraSource> m_source;
	std::atomic<bool> m_enabled { false };
	std::atomic<bool> m_vpu { true };
	std::atomic<bool> m_quit { false };
	std::mutex m_mx;
	std::condition_variable m_cv;
	std::thread m_thread;
	QStringList m_labels;

	// GUI thread
	QVariantList m_results;
	double m_ms = 0;
	double m_rate = 0;
	bool m_connected = false;
	QString m_error;
};
