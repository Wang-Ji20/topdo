// The phone app: the window in Main.qml over the same QML module as the desktop widget.
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QStandardPaths>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(io_github_wangji20_topdoPlugin)

int main(int argc, char *argv[]) {
    const QGuiApplication app(argc, argv);
    // The todo folder is ~/Documents/todo, so ~ must be the app's own storage. Qt usually sets HOME
    // to it, but not on every device (an emulator had HOME=/), which made the folder unwritable.
    qputenv("HOME", QStandardPaths::writableLocation(QStandardPaths::HomeLocation).toUtf8());
    // The panel's typefaces aren't on a phone: Android's own fonts stand in.
    QFont::insertSubstitution(QStringLiteral("Poppins"), QStringLiteral("Roboto"));
    QFont::insertSubstitution(QStringLiteral("JetBrains Mono"), QStringLiteral("Droid Sans Mono"));
    // Android's fonts lack the panel's ▾ ▸ ↻ ☾: DejaVu Sans, in the app, has them.
    const int symbols = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/DejaVuSans.ttf"));
    for (const QString &family : QFontDatabase::applicationFontFamilies(symbols)) {
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Common, family);
    }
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
