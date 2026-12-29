// SPDX-License-Identifier: GPL-2.0
// FM radio for the Xiaomi Redmi Note 8 Pro (begonia): a Kirigami window over
// the begonia tuner (MtkBackend).
#include "radio.h"

#include <KDBusService>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char *argv[])
{
	QApplication app(argc, argv);
	KLocalizedString::setApplicationDomain("begonia-fm-radio");
	QApplication::setApplicationName(u"FmRadio"_s);
	QApplication::setOrganizationDomain(u"begonia.org"_s);
	QApplication::setApplicationDisplayName(i18n("FM Radio"));
	QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
	QApplication::setDesktopFileName(u"org.begonia.FmRadio"_s);
	QApplication::setWindowIcon(QIcon::fromTheme(u"org.begonia.FmRadio"_s));
	if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
		QQuickStyle::setStyle(u"org.kde.desktop"_s);

	// one tuner, one window: a second start shows the first one
	KDBusService service(KDBusService::Unique);

	Radio radio;
	QQmlApplicationEngine engine;
	KLocalization::setupLocalizedContext(&engine);
	qmlRegisterSingletonInstance("org.begonia.fmradio", 1, 0, "Radio", &radio);
	// BEGONIA_FM_QML=<directory>: the QML files from there (trying changes without a build)
	const QString dir = qEnvironmentVariable("BEGONIA_FM_QML");
	engine.load(dir.isEmpty() ? QUrl(u"qrc:/qml/Main.qml"_s) : QUrl::fromLocalFile(dir + u"/Main.qml"_s));
	if (engine.rootObjects().isEmpty())
		return 1;
	auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
	if (!win)
		return 1;
	QObject::connect(&service, &KDBusService::activateRequested, win, [win] {
		win->show();
		win->raise();
		win->requestActivate();
	});
	QObject::connect(&app, &QCoreApplication::aboutToQuit, &radio, &Radio::shutdown);

	if (qEnvironmentVariableIsSet("BEGONIA_FM_AUTOSTART"))	// tests without hands
		radio.setPlaying(true);
	// BEGONIA_FM_SHOT=<file.png>: a picture of the window after
	// BEGONIA_FM_SHOT_MS (4000) ms, for tests
	const QString shot = qEnvironmentVariable("BEGONIA_FM_SHOT");
	if (!shot.isEmpty()) {
		const int ms = qEnvironmentVariableIsSet("BEGONIA_FM_SHOT_MS") ? qEnvironmentVariableIntValue("BEGONIA_FM_SHOT_MS") : 4000;
		QTimer::singleShot(ms, win, [win, shot] { win->grabWindow().save(shot); });
	}
	return app.exec();
}
