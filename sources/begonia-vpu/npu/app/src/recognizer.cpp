// SPDX-License-Identifier: GPL-2.0
#include "recognizer.h"
#include "camerasource.h"

#include <KLocalizedString>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QTransform>
#include <algorithm>
#include <deque>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

static const char socketPath[] = "/run/begonia-npu/npu.sock";
static const char labelsPath[] = "/var/lib/begonia-npu/models/labels_mobilenet_quant_v1_224.txt";
static constexpr uint32_t magic = 0x3155504e;	// "NPU1", see tflite_serve.c
static constexpr int side = 224;

static bool fullRead(int fd, void *buf, size_t n)
{
	char *p = static_cast<char *>(buf);
	while (n) {
		ssize_t r = read(fd, p, n);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return false;
		p += r;
		n -= r;
	}
	return true;
}

static bool fullWrite(int fd, const void *buf, size_t n)
{
	const char *p = static_cast<const char *>(buf);
	while (n) {
		ssize_t r = send(fd, p, n, MSG_NOSIGNAL);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return false;
		p += r;
		n -= r;
	}
	return true;
}

Recognizer::Recognizer(QObject *parent)
	: QObject(parent)
{
	QFile f(QString::fromLatin1(labelsPath));
	if (f.open(QIODevice::ReadOnly))
		m_labels = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
	m_thread = std::thread([this] { loop(); });
}

Recognizer::~Recognizer()
{
	m_quit = true;
	m_cv.notify_all();
	m_thread.join();
}

void Recognizer::setSource(CameraSource *source)
{
	if (source == m_source)
		return;
	std::lock_guard l(m_mx);
	m_source = source;
	Q_EMIT sourceChanged();
}

void Recognizer::setEnabled(bool enabled)
{
	if (enabled == m_enabled)
		return;
	m_enabled = enabled;
	m_cv.notify_all();
	Q_EMIT enabledChanged();
}

void Recognizer::setUseVpu(bool vpu)
{
	if (vpu == m_vpu)
		return;
	m_vpu = vpu;
	Q_EMIT useVpuChanged();
}

int Recognizer::connectService(QString *why)
{
	int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path, socketPath, sizeof(socketPath));
	if (s < 0 || ::connect(s, reinterpret_cast<sockaddr *>(&a), sizeof(a))) {
		*why = errno == EACCES ? i18n("No access to the neural network service (the user must be in the video group).")
				       : i18n("The neural network service is not available (begonia-npud.socket).");
		if (s >= 0)
			close(s);
		return -1;
	}
	uint32_t h[3] = { magic, 0, 0 }, r[3];
	if (!fullWrite(s, h, sizeof(h)) || !fullRead(s, r, sizeof(r)) || r[0] || r[1] != side * side * 3) {
		*why = i18n("The neural network service does not answer: the NeuroPilot files or the model may be missing.");
		close(s);
		return -1;
	}
	return s;
}

void Recognizer::loop()
{
	int s = -1;
	quint64 lastSeq = 0;
	uint32_t outBytes = 0;
	std::vector<float> smooth;
	std::deque<qint64> done;
	std::deque<double> times;
	QElapsedTimer clock;
	clock.start();

	while (!m_quit) {
		CameraSource *src;
		{
			std::unique_lock l(m_mx);
			m_cv.wait_for(l, std::chrono::milliseconds(m_enabled ? 5 : 200),
				      [this] { return m_quit.load(); });
			src = m_source;
		}
		if (m_quit)
			break;
		if (!m_enabled || !src) {
			if (s >= 0) {	// let the service go idle and exit
				close(s);
				s = -1;
				QMetaObject::invokeMethod(this, [this] { m_connected = false; Q_EMIT connectedChanged(); });
			}
			continue;
		}
		quint64 seq;
		QImage frame = src->latest(&seq);
		if (frame.isNull() || seq == lastSeq)
			continue;
		lastSeq = seq;
		if (s < 0) {
			QString why;
			s = connectService(&why);
			if (s < 0) {
				QMetaObject::invokeMethod(this, [this, why] {
					m_error = why;
					Q_EMIT errorChanged();
				});
				std::unique_lock l(m_mx);
				m_cv.wait_for(l, std::chrono::seconds(2), [this] { return m_quit.load(); });
				continue;
			}
			uint32_t h[3] = { magic, 0, 0 }, r[3];
			fullWrite(s, h, sizeof(h));
			fullRead(s, r, sizeof(r));
			outBytes = r[2];
			smooth.assign(outBytes, 0);
			QMetaObject::invokeMethod(this, [this] {
				m_connected = true;
				m_error.clear();
				Q_EMIT connectedChanged();
				Q_EMIT errorChanged();
			});
		}
		// the centre square, upright, 224x224 RGB
		const int sq = std::min(frame.width(), frame.height());
		QImage in = frame.copy((frame.width() - sq) / 2, (frame.height() - sq) / 2, sq, sq)
				    .scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
				    .convertToFormat(QImage::Format_RGB888);
		// upright for the network: the image is rotated by the sensor's
		// mounting angle clockwise (libcamera Rotation, as the viewfinder)
		if (const int rot = src->rotation())
			in = in.transformed(QTransform().rotate(rot));
		static const QByteArray dump = qgetenv("BEGONIA_NC_DUMP");
		static bool dumped = false;
		if (!dump.isEmpty() && !dumped)
			dumped = in.save(QString::fromLocal8Bit(dump));
		std::vector<uint8_t> req(12 + side * side * 3);
		uint32_t h[3] = { magic, m_vpu ? 1u : 2u, uint32_t(side * side * 3) };
		memcpy(req.data(), h, 12);
		for (int y = 0; y < side; y++)
			memcpy(req.data() + 12 + y * side * 3, in.constScanLine(y), side * 3);
		uint32_t rep[3];
		std::vector<uint8_t> out(outBytes);
		if (!fullWrite(s, req.data(), req.size()) || !fullRead(s, rep, sizeof(rep)) || rep[0] || rep[2] != outBytes
		    || !fullRead(s, out.data(), outBytes)) {
			close(s);
			s = -1;
			QMetaObject::invokeMethod(this, [this] {
				m_connected = false;
				m_error = i18n("The neural network service stopped answering; reconnecting…");
				Q_EMIT connectedChanged();
				Q_EMIT errorChanged();
			});
			continue;
		}
		float ms;
		memcpy(&ms, &rep[1], sizeof(ms));
		// smoothing over a few frames, or the answer flickers
		for (uint32_t i = 0; i < outBytes; i++)
			smooth[i] = 0.6f * smooth[i] + 0.4f * out[i] / 255.0f;
		std::vector<int> idx(outBytes);
		for (uint32_t i = 0; i < outBytes; i++)
			idx[i] = i;
		std::partial_sort(idx.begin(), idx.begin() + 3, idx.end(), [&](int a, int b) { return smooth[a] > smooth[b]; });
		QVariantList res;
		for (int k = 0; k < 3; k++) {
			const int i = idx[k];
			QVariantMap m;
			m[QStringLiteral("label")] = i < m_labels.size() ? m_labels[i] : QString::number(i);
			m[QStringLiteral("score")] = smooth[i];
			res << m;
		}
		const qint64 now = clock.elapsed();
		done.push_back(now);
		while (done.size() > 1 && now - done.front() > 2000)
			done.pop_front();
		times.push_back(ms);
		if (times.size() > 15)
			times.pop_front();
		double avg = 0;
		for (double t : times)
			avg += t;
		avg /= times.size();
		const double rate = done.size() > 1 ? (done.size() - 1) * 1000.0 / std::max<qint64>(1, now - done.front()) : 0;
		QMetaObject::invokeMethod(this, [this, res, avg, rate] {
			m_results = res;
			m_ms = avg;
			m_rate = rate;
			Q_EMIT resultsChanged();
			Q_EMIT statsChanged();
		});
	}
	if (s >= 0)
		close(s);
}
