// SPDX-License-Identifier: GPL-2.0
#include "mtkbackend.h"
#include "proc.h"

#include <KLocalizedString>
#include <QDebug>
#include <QGuiApplication>
#include <QProcess>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QString FM_TOOL = u"/usr/lib/begonia-wifi/fm_tool"_s;
const QString CARD = u"mt6785mt6359"_s;
const QString PCM = u"hw:mt6785mt6359,3"_s;	// "Capture_2": UL2
const QString FM_NODE = u"begonia-fm.source"_s;
const QString LOOPBACK = u"begonia-fm"_s;		// pw-loopback: input./output.begonia-fm
const QString ICON = u"org.begonia.FmRadio"_s;

QString mhz(int f)	// for fm_tool: MHz with a dot
{
	return QString::number(f / 100.0, 'f', 1);
}
}

MtkBackend::MtkBackend(QObject *parent)
	: Backend(parent)
{
	// the jack only matters while the window is in front
	m_jack.setInterval(2000);
	connect(&m_jack, &QTimer::timeout, this, &MtkBackend::checkJack);
	auto watch = [this](Qt::ApplicationState s) {
		if (s == Qt::ApplicationActive) {
			checkJack();
			m_jack.start();
		} else {
			m_jack.stop();
		}
	};
	connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, watch);
	watch(QGuiApplication::applicationState());
}

MtkBackend::~MtkBackend()
{
	stop();
}

void MtkBackend::start(int freq)
{
	if (m_tool)
		return;
	auto *p = m_tool = new QProcess(this);
	p->setProgram(FM_TOOL);
	p->setArguments({u"daemon"_s, mhz(freq)});
	p->setStandardErrorFile(QProcess::nullDevice());
	Proc::dieWithParent(p);		// it powers FM down when it ends
	m_buf.clear();
	connect(p, &QProcess::readyReadStandardOutput, this, &MtkBackend::readTool);
	connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus st) {
		if (p == m_tool)
			toolGone(st == QProcess::NormalExit ? u"fm_tool exited (%1)"_s.arg(code)
							    : u"fm_tool crashed"_s);
	});
	connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
		if (p == m_tool && e == QProcess::FailedToStart)
			toolGone(p->errorString());
	});
	p->start();
}

void MtkBackend::toolGone(const QString &why)
{
	qWarning().noquote() << why;
	m_tool->deleteLater();
	m_tool = nullptr;
	stopAudio();
	Q_EMIT failed(why);
}

void MtkBackend::stop()
{
	stopAudio();
	if (!m_tool)
		return;
	QProcess *p = m_tool;
	m_tool = nullptr;
	p->disconnect(this);
	p->write("quit\n");
	if (!p->waitForFinished(3000)) {
		p->kill();
		p->waitForFinished(1000);
	}
	p->deleteLater();
}

void MtkBackend::send(const QByteArray &line)
{
	if (m_tool)
		m_tool->write(line + '\n');
}

void MtkBackend::tune(int freq)
{
	send("tune " + QByteArray::number(freq));
}

void MtkBackend::scan()
{
	send("scan");
}

void MtkBackend::requestBlocks()
{
	send("blocks");
}

void MtkBackend::readTool()
{
	if (!m_tool)
		return;
	m_buf += m_tool->readAllStandardOutput();
	qsizetype nl;
	while ((nl = m_buf.indexOf('\n')) >= 0) {
		const QString line = QString::fromUtf8(m_buf.constData(), nl);
		m_buf.remove(0, nl + 1);
		handle(line);
	}
}

void MtkBackend::handle(const QString &line)
{
	const qsizetype sp = line.indexOf(u' ');
	const QString cmd = sp < 0 ? line : line.left(sp);
	const QString arg = sp < 0 ? QString() : line.mid(sp + 1);
	const QStringList a = arg.split(u' ', Qt::SkipEmptyParts);
	if (cmd == "on"_L1 || cmd == "scanned"_L1 || cmd == "err"_L1)
		qInfo().noquote() << "fm_tool:" << line;
	if (cmd == "on"_L1)
		Q_EMIT poweredUp();
	else if (cmd == "freq"_L1)
		Q_EMIT tuned(arg.toInt());
	else if (cmd == "sig"_L1 && a.size() >= 2)
		Q_EMIT signalLevel(a[0].toInt(), a[1] == "1"_L1);
	else if (cmd == "blocks"_L1 && a.size() >= 2)
		Q_EMIT blocksReceived(a[0].toInt(), a[1].toInt());
	else if (cmd == "pty"_L1)
		Q_EMIT ptyReceived(arg.toInt());
	else if (cmd == "ps"_L1)
		Q_EMIT psReceived(arg);
	else if (cmd == "rt"_L1)
		Q_EMIT radioTextReceived(arg);
	else if (cmd == "found"_L1 && a.size() >= 2)
		Q_EMIT stationFound(a[0].toInt(), a[1].toInt());
	else if (cmd == "scanned"_L1)
		Q_EMIT scanFinished();
}

void MtkBackend::mixer(bool on)
{
	for (const auto ch : {"1"_L1, "2"_L1})
		QProcess::execute(u"amixer"_s, {u"-q"_s, u"-c"_s, CARD, u"cset"_s,
						 u"name=UL2_CH%1 CONNSYS_I2S_CH%1"_s.arg(ch),
						 on ? u"on"_s : u"off"_s});
}

void MtkBackend::startAudio(const QString &title)
{
	if (m_src || m_play || m_rec)
		return;
	m_title = title;
	const int gen = ++m_gen;
	mixer(true);
	// A PipeWire ALSA source on Capture_2 that lives as long as pw-cli:
	// PipeWire matches its clock to the output (adaptive resampling;
	// arecord | pacat drifted: slow sound, then noise). Not a UCM device:
	// an always available FM source made WirePlumber pick headset profiles
	// with no microphone in the jack (27.12.2026).
	m_src = new QProcess(this);
	m_src->setProgram(u"pw-cli"_s);
	m_src->setStandardOutputFile(QProcess::nullDevice());
	m_src->setStandardErrorFile(QProcess::nullDevice());
	Proc::dieWithParent(m_src);
	m_src->start();
	m_src->write(u"create-node adapter { factory.name=api.alsa.pcm.source node.name=%1 "
		     "node.description=\"%2\" media.class=Audio/Source api.alsa.path=\"%3\" "
		     "audio.channels=2 audio.position=[ FL FR ] priority.session=1 priority.driver=1 "
		     "object.linger=false }\n"_s.arg(FM_NODE, i18n("FM radio (tuner)"), PCM).toUtf8());
	waitSource(gen, 0);
}

void MtkBackend::waitSource(int gen, int tries)
{
	QTimer::singleShot(100, this, [this, gen, tries] {
		if (gen != m_gen || !m_src)
			return;
		Proc::run(this, u"pw-link"_s, {u"-o"_s}, [this, gen, tries](int, const QByteArray &out) {
			if (gen != m_gen || !m_src)
				return;
			const QByteArray node = FM_NODE.toUtf8();
			if (out.contains(node + ":capture_FL") && out.contains(node + ":capture_FR")) {
				qInfo("FM source up");
				startLoopback(gen);
			} else if (tries < 30) {
				waitSource(gen, tries + 1);
			} else {
				qWarning("FM source missing: arecord | pacat");
				dropSource();
				startPacat();
			}
		});
	});
}

void MtkBackend::startLoopback(int gen)
{
	auto *p = m_play = new QProcess(this);
	p->setProgram(u"pw-loopback"_s);
	// WirePlumber does not resolve target.object to a node made by pw-cli
	// (it took the microphone): the capture side is linked by hand. The
	// name stays ASCII: with a non-ASCII --name pw-loopback 1.6.12 drops
	// all the properties (node.autoconnect too: the microphone got linked)
	p->setArguments({u"--name"_s, LOOPBACK,
			 u"--capture-props"_s,
			 u"node.autoconnect=false stream.dont-remix=true audio.position=[FL,FR]"_s,
			 u"--playback-props"_s,
			 u"media.role=Music application.icon-name=%1 media.name=\"%2\" "
			 "node.description=\"%3\" audio.position=[FL,FR]"_s.arg(ICON, m_title, i18n("FM radio"))});
	Proc::dieWithParent(p);
	connect(p, &QProcess::finished, this, [this, p, gen](int code) {
		if (p != m_play || gen != m_gen)
			return;
		// pw-loopback exits at once on bad properties: play the old way
		qWarning() << "pw-loopback exited" << code;
		const bool was = !soundNode().isEmpty();
		m_play = nullptr;
		p->deleteLater();
		m_linkFL = m_linkFR = false;
		if (was)
			Q_EMIT audioStopped();
		dropSource();
		startPacat();
	});
	m_linkFL = m_linkFR = false;
	p->start();
	linkLoopback(gen, 0);
}

void MtkBackend::linkLoopback(int gen, int tries)
{
	QTimer::singleShot(200, this, [this, gen, tries] {
		if (gen != m_gen || !m_play)
			return;
		const QString pre = u"input."_s + LOOPBACK + u':';	// pw-loopback's capture node
		Proc::run(this, u"pw-link"_s, {u"-i"_s}, [this, gen, tries, pre](int, const QByteArray &out) {
			if (gen != m_gen || !m_play)
				return;
			QString fl, fr;
			for (const QByteArray &w : out.split('\n')) {
				const QString port = QString::fromUtf8(w).trimmed();
				if (!port.startsWith(pre) || !port.contains(":input_"_L1))
					continue;
				if (port.endsWith("_FL"_L1))
					fl = port;
				else if (port.endsWith("_FR"_L1))
					fr = port;
			}
			auto retry = [this, gen, tries](const char *what) {
				if (tries < 15)
					linkLoopback(gen, tries + 1);
				else
					qWarning("link FM source -> loopback: FAILED (%s)", what);
			};
			if (fl.isEmpty() || fr.isEmpty())
				return retry("no ports");
			auto link = [this, gen](const QString &ch, const QString &port, bool *done,
						std::function<void()> next) {
				if (*done)
					return next();
				Proc::run(this, u"pw-link"_s, {FM_NODE + u":capture_"_s + ch, port},
					  [this, gen, done, next](int code, const QByteArray &) {
						  if (gen != m_gen || !m_play)
							  return;
						  *done = code == 0;
						  next();
					  });
			};
			link(u"FL"_s, fl, &m_linkFL, [this, gen, link, fr, retry] {
				link(u"FR"_s, fr, &m_linkFR, [this, gen, retry] {
					if (gen != m_gen || !m_play)
						return;
					if (!m_linkFL || !m_linkFR)
						return retry("pw-link");
					qInfo("link FM source -> loopback: ok");
					Q_EMIT audioStarted();
				});
			});
		});
	});
}

void MtkBackend::startPacat()
{
	m_rec = new QProcess(this);
	m_rec->setProgram(u"arecord"_s);
	m_rec->setArguments({u"-q"_s, u"-D"_s, PCM, u"-f"_s, u"S16_LE"_s, u"-r"_s, u"48000"_s,
			     u"-c"_s, u"2"_s, u"-t"_s, u"raw"_s});
	m_play = new QProcess(this);
	m_play->setProgram(u"pacat"_s);
	m_play->setArguments({u"--playback"_s, u"--format=s16le"_s, u"--rate=48000"_s, u"--channels=2"_s,
			      u"--latency-msec=100"_s, u"--client-name=%1"_s.arg(i18n("FM radio")),
			      u"--property=media.role=music"_s,
			      u"--property=application.icon_name=%1"_s.arg(ICON),
			      u"--stream-name=%1"_s.arg(m_title)});
	m_rec->setStandardOutputProcess(m_play);
	Proc::dieWithParent(m_rec);
	Proc::dieWithParent(m_play);
	m_rec->start();
	m_play->start();
}

void MtkBackend::stopAudio()
{
	const bool was = !soundNode().isEmpty();
	++m_gen;
	m_linkFL = m_linkFR = false;
	if (was)
		Q_EMIT audioStopped();
	for (QProcess *p : {m_play, m_rec}) {
		if (!p)
			continue;
		p->disconnect(this);
		Proc::finish(p);
		p->deleteLater();
	}
	m_play = m_rec = nullptr;
	dropSource();
	mixer(false);
}

void MtkBackend::dropSource()
{
	if (!m_src)
		return;
	m_src->kill();
	m_src->waitForFinished(1000);
	m_src->deleteLater();
	m_src = nullptr;
}

QString MtkBackend::soundNode() const
{
	return m_src && m_play && m_linkFL && m_linkFR ? FM_NODE : QString();
}

void MtkBackend::checkJack()
{
	Proc::run(this, u"amixer"_s, {u"-c"_s, CARD, u"cget"_s, u"iface=CARD,name=Headphone Jack"_s},
		  [this](int code, const QByteArray &out) {
			  if (code != 0)
				  return;	// keep the last state
			  const bool on = out.contains(": values=on");
			  if (on != m_antenna) {
				  m_antenna = on;
				  Q_EMIT antennaChanged();
			  }
		  });
}
