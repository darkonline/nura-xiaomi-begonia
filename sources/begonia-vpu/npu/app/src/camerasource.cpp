// SPDX-License-Identifier: GPL-2.0
#include "camerasource.h"

#include <KLocalizedString>
#include <QSettings>
#include <QVideoFrame>
#include <algorithm>
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

// The viewfinder size: 4:3, small enough for the copy at 30 frames/s
static constexpr int frameWidth = 1024;
static constexpr int frameHeight = 768;

CameraSource::CameraSource(QObject *parent)
	: QObject(parent)
{
	gst_init(nullptr, nullptr);
	refresh();
}

CameraSource::~CameraSource()
{
	stop();
	for (const auto &c : std::as_const(m_devices))
		gst_object_unref(c.device);
}

void CameraSource::setVideoSink(QVideoSink *sink)
{
	if (m_sink == sink)
		return;
	m_sink = sink;
	Q_EMIT videoSinkChanged();
}

void CameraSource::refresh()
{
	const bool wasRunning = m_pipeline != nullptr;
	const QString was = m_current >= 0 && m_current < m_names.size() ? m_names[m_current] : QString();
	stop();
	for (const auto &c : std::as_const(m_devices))
		gst_object_unref(c.device);
	m_devices.clear();

	GstDeviceMonitor *mon = gst_device_monitor_new();
	gst_device_monitor_add_filter(mon, "Video/Source", nullptr);
	gst_device_monitor_start(mon);
	GList *list = gst_device_monitor_get_devices(mon);
	for (GList *l = list; l; l = l->next) {
		GstDevice *d = GST_DEVICE(l->data);
		GstStructure *p = gst_device_get_properties(d);
		const gchar *node = p ? gst_structure_get_string(p, "node.name") : nullptr;
		// only the cameras of libcamera (the raw V4L2 nodes give Bayer data)
		const gchar *rot = p ? gst_structure_get_string(p, "api.libcamera.rotation") : nullptr;
		const gchar *loc = p ? gst_structure_get_string(p, "api.libcamera.location") : nullptr;
		const gchar *product = p ? gst_structure_get_string(p, "device.product.name") : nullptr;
		if (node && g_str_has_prefix(node, "libcamera_input")) {
			gchar *name = gst_device_get_display_name(d);
			const bool front = loc && !strcmp(loc, "front");
			// the list: rear cameras first, front ones last; the main
			// camera of the begonia (S5KGW1) first of all (it opens with it)
			int order = front ? 3 : product && !strcmp(product, "s5kgw1") ? 0 : 1;
			Camera c { GST_DEVICE(gst_object_ref(d)), QString::fromUtf8(name), rot ? atoi(rot) : 0, front, order };
			g_free(name);
			auto it = std::find_if(m_devices.begin(), m_devices.end(), [&](const Camera &o) { return o.order > order; });
			m_devices.insert(it, c);
		}
		if (p)
			gst_structure_free(p);
	}
	g_list_free_full(list, gst_object_unref);
	gst_device_monitor_stop(mon);
	gst_object_unref(mon);

	m_names.clear();
	for (const auto &c : std::as_const(m_devices))
		m_names << c.name;
	m_current = m_names.indexOf(was.isEmpty() ? QSettings().value(QStringLiteral("camera")).toString() : was);
	if (m_current < 0 && !m_names.isEmpty())
		m_current = 0;	// the first rear camera
	Q_EMIT camerasChanged();
	Q_EMIT currentChanged();
	if (m_devices.isEmpty())
		setError(i18n("No cameras: PipeWire does not show any."));
	else
		setError(QString());
	if (wasRunning || m_active)
		start();
}

void CameraSource::setCurrent(int index)
{
	if (index == m_current || index < 0 || index >= m_devices.size())
		return;
	stop();
	m_current = index;
	QSettings().setValue(QStringLiteral("camera"), m_names[index]);
	Q_EMIT currentChanged();
	{
		QMutexLocker l(&m_lock);
		m_latest = QImage();
	}
	if (m_active)
		start();
}

int CameraSource::rotation() const
{
	return m_current >= 0 ? m_devices[m_current].rotation : 0;
}

bool CameraSource::front() const
{
	return m_current >= 0 && m_devices[m_current].front;
}

void CameraSource::setActive(bool active)
{
	if (active == m_active)
		return;
	m_active = active;
	Q_EMIT activeChanged();
	if (active)
		start();
	else
		stop();
}

QImage CameraSource::latest(quint64 *seq) const
{
	QMutexLocker l(&m_lock);
	*seq = m_seq;
	return m_latest;
}

void CameraSource::setError(const QString &error)
{
	if (error == m_error)
		return;
	m_error = error;
	Q_EMIT errorChanged();
}

void CameraSource::setRunning(bool running)
{
	if (running == m_running)
		return;
	m_running = running;
	Q_EMIT runningChanged();
}

int CameraSource::onSample(GstAppSink *appsink, void *data)
{
	auto *self = static_cast<CameraSource *>(data);
	GstSample *sample = gst_app_sink_pull_sample(appsink);
	if (!sample)
		return GST_FLOW_OK;
	GstVideoInfo info;
	GstBuffer *buf = gst_sample_get_buffer(sample);
	GstMapInfo map;
	if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) && gst_buffer_map(buf, &map, GST_MAP_READ)) {
		const int w = GST_VIDEO_INFO_WIDTH(&info), h = GST_VIDEO_INFO_HEIGHT(&info);
		const int stride = GST_VIDEO_INFO_PLANE_STRIDE(&info, 0);
		QImage img(w, h, QImage::Format_RGBX8888);
		for (int y = 0; y < h; y++)
			memcpy(img.scanLine(y), map.data + size_t(y) * stride, size_t(w) * 4);
		gst_buffer_unmap(buf, &map);
		{
			QMutexLocker l(&self->m_lock);
			self->m_latest = img;
			self->m_seq++;
		}
		// the viewfinder: at most one frame on its way to the GUI thread
		if (!self->m_framePending.exchange(true)) {
			QVideoFrame frame(img);
			QMetaObject::invokeMethod(self, [self, frame]() {
				self->m_framePending = false;
				if (self->m_sink)
					self->m_sink->setVideoFrame(frame);
				self->setRunning(true);
			}, Qt::QueuedConnection);
		}
	}
	gst_sample_unref(sample);
	return GST_FLOW_OK;
}

static gboolean busCall(GstBus *, GstMessage *msg, gpointer data)
{
	auto *self = static_cast<CameraSource *>(data);
	if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
		GError *err = nullptr;
		gst_message_parse_error(msg, &err, nullptr);
		const QString text = QString::fromUtf8(err ? err->message : "?");
		g_clear_error(&err);
		QMetaObject::invokeMethod(self, [self, text]() {
			self->stop();
			self->setError(i18n("Camera error: %1", text));
		}, Qt::QueuedConnection);
	}
	return TRUE;
}

void CameraSource::start()
{
	if (m_pipeline || m_current < 0)
		return;
	setError(QString());
	GstElement *src = gst_device_create_element(m_devices[m_current].device, "src");
	if (!src) {
		setError(i18n("The camera cannot be opened."));
		return;
	}
	m_pipeline = gst_pipeline_new("camera");
	GstElement *conv = gst_element_factory_make("videoconvert", nullptr);
	GstElement *scale = gst_element_factory_make("videoscale", nullptr);
	GstElement *caps = gst_element_factory_make("capsfilter", nullptr);
	GstElement *sink = gst_element_factory_make("appsink", "sink");
	GstCaps *c = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "RGBx",
					 "width", G_TYPE_INT, frameWidth, "height", G_TYPE_INT, frameHeight, nullptr);
	g_object_set(caps, "caps", c, nullptr);
	gst_caps_unref(c);
	g_object_set(sink, "max-buffers", 1, "drop", TRUE, "sync", FALSE, nullptr);
	gst_bin_add_many(GST_BIN(m_pipeline), src, conv, scale, caps, sink, nullptr);
	gst_element_link_many(src, conv, scale, caps, sink, nullptr);
	GstAppSinkCallbacks cb = {};
	cb.new_sample = [](GstAppSink *s, gpointer d) { return GstFlowReturn(onSample(s, d)); };
	gst_app_sink_set_callbacks(GST_APP_SINK(sink), &cb, this, nullptr);
	GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(m_pipeline));
	m_busWatch = gst_bus_add_watch(bus, busCall, this);
	gst_object_unref(bus);
	if (gst_element_set_state(m_pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
		stop();
		setError(i18n("The camera does not start (it may be busy in another application)."));
	}
}

void CameraSource::stop()
{
	if (!m_pipeline)
		return;
	if (m_busWatch)
		g_source_remove(m_busWatch);
	m_busWatch = 0;
	gst_element_set_state(m_pipeline, GST_STATE_NULL);
	gst_object_unref(m_pipeline);
	m_pipeline = nullptr;
	setRunning(false);
}
