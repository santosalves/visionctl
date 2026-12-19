// visionctl — controls the HyperX webcam's knobs (brightness, exposure,
// pan/tilt/zoom framing), keeps them in a profile, and can re-apply them at
// login or on demand from the command line.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include <QCommandLineParser>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include "backend.h"
#include "theme.h"
#include "translator.h"
#include "v4l2device.h"

// The displayless commands. `apply` pushes the saved profile onto the camera
// (what the autostart entry runs); it never needs a window, so it answers
// before QGuiApplication can abort on a machine without a display.
static int cli(const QStringList &args) {
    if (args.contains("--version")) {
        QTextStream out(stdout);
        out << "visionctl 0.1.0\n";
        return 0;
    }
    if (args.contains("--help") || args.value(1).isEmpty()) {
        QTextStream out(stdout);
        out << "Usage: visionctl [open] [--device PATH]   open the control window\n"
               "       visionctl apply [--json] [--device PATH]   apply the saved profile\n"
               "       visionctl --help | --version\n";
        return 0;
    }
    return -1;
}

int main(int argc, char *argv[]) {
    const QStringList args = QCoreApplication::arguments().isEmpty()
        ? QStringList()
        : QStringList();
    Q_UNUSED(args);

    const QStringList cliArgs = QStringList(argv, argv + argc);
    const bool apply = cliArgs.value(1) == "apply";

    if (apply) {
        QCoreApplication app(argc, argv);
        Q_UNUSED(app);
        QString devicePath;
        const int index = cliArgs.indexOf("--device");
        if (index >= 0 && index + 1 < cliArgs.size())
            devicePath = cliArgs.value(index + 1);
        V4l2Device device(devicePath);
        QString error;
        const bool ok = Backend::applySavedProfile(&device, &error);
        QTextStream out(stdout);
        QTextStream err(stderr);
        if (cliArgs.contains("--json")) {
            QJsonObject result;
            result.insert("ok", ok);
            result.insert("error", error);
            out << QJsonDocument(result).toJson(QJsonDocument::Compact) << "\n";
        } else if (!ok) {
            err << "visionctl: " << error << "\n";
        } else {
            out << "profile applied\n";
        }
        return ok ? 0 : 1;
    }

    if (cliArgs.contains("--help") || cliArgs.contains("--version"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName("visionctl");
    app.setApplicationVersion("0.1.0");

    if (cliArgs.contains("--help") || cliArgs.contains("--version"))
        return cli(cliArgs) < 0 ? 0 : cli(cliArgs);

    // Matches the window to visionctl.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("visionctl");
    app.setWindowIcon(QIcon::fromTheme("visionctl", QIcon(":/visionctl.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;

    QString devicePath;
    const int deviceIndex = cliArgs.indexOf("--device");
    if (deviceIndex >= 0 && deviceIndex + 1 < cliArgs.size())
        devicePath = cliArgs.value(deviceIndex + 1);
    Backend backend(new V4l2Device(devicePath));

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
