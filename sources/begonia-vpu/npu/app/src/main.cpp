// SPDX-License-Identifier: GPL-2.0
// Neural Camera (begonia): a neural network on the VPU, seen through the camera.
#include <KAboutData>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "camerasource.h"
#include "recognizer.h"
#include "theme.h"

int main(int argc, char *argv[])
{
	QApplication app(argc, argv);
	KLocalizedString::setApplicationDomain(TRANSLATION_DOMAIN);
	if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
		QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));

	KAboutData about(QStringLiteral("begonia-neural-camera"), i18n("Neural Camera"), QStringLiteral(APP_VERSION),
			 i18n("What the camera sees, recognised by a neural network on the phone's AI processor (VPU) "
			      "or, to compare, on the CPU."),
			 KAboutLicense::GPL_V2, i18n("© 2026 Kreata Media"));
	about.addAuthor(QStringLiteral("Kreata Media"), i18n("Development"));
	about.setHomepage(QStringLiteral("https://github.com/darkonline/nura-xiaomi-begonia"));
	about.setBugAddress("https://github.com/darkonline/nura-xiaomi-begonia/issues");
	about.setDesktopFileName(QStringLiteral("org.begonia.NeuralCamera"));
	about.addComponent(i18n("MobileNet v1 (quantized)"), i18n("Image classification model, 1000 ImageNet classes"),
			   QString(), QStringLiteral("https://www.tensorflow.org/lite"), KAboutLicense::Unknown);
	KAboutData::setApplicationData(about);
	QApplication::setOrganizationDomain(QStringLiteral("begonia.org"));	// QSettings: the chosen camera
	QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("org.begonia.NeuralCamera")));

	qmlRegisterType<CameraSource>("org.begonia.neuralcamera", 1, 0, "CameraSource");
	qmlRegisterType<Recognizer>("org.begonia.neuralcamera", 1, 0, "Recognizer");
	qmlRegisterSingletonType<Theme>("org.begonia.neuralcamera", 1, 0, "Theme",
					[](QQmlEngine *, QJSEngine *) -> QObject * { return new Theme; });
	qmlRegisterSingletonType("org.begonia.neuralcamera", 1, 0, "About",
				 [](QQmlEngine *, QJSEngine *engine) -> QJSValue {
					 return engine->toScriptValue(KAboutData::applicationData());
				 });

	QQmlApplicationEngine engine;
	KLocalization::setupLocalizedContext(&engine);
	engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
	if (engine.rootObjects().isEmpty())
		return 1;
	return app.exec();
}
