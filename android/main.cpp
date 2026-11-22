// The phone app: the window in Main.qml over the same QML module as the desktop widget.
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(io_github_wangji20_topdoPlugin)

int main(int argc, char *argv[]) {
    const QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("topdo.app", "Main");
    return QGuiApplication::exec();
}
