#include "syncstate.h"

#include "store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace topdo {

namespace {

// "" for todo.txt, whose base files kept their names from before deadlines; "ddl-" for ddl.txt.
QString prefixOf(const QString &name) {
    return name == u"todo.txt" ? QString() : name.section(u'.', 0, 0) + u'-';
}

QString versionFile(const QString &stateDir, const QString &name) {
    return stateDir + u'/' + prefixOf(name) + u"version";
}

QString baseFile(const QString &stateDir, const QString &name) {
    return stateDir + u'/' + prefixOf(name) + u"base.txt";
}

std::expected<void, QString> writeAtomically(const QString &path, const QByteArray &bytes) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return std::unexpected(QStringLiteral("cannot write %1: %2").arg(path, file.errorString()));
    }
    return {};
}

} // namespace

std::expected<SyncBase, QString> loadBase(const QString &stateDir, const QString &name) {
    std::expected<Document, QString> document = load(baseFile(stateDir, name));
    if (!document) {
        return std::unexpected(document.error());
    }
    QFile version(versionFile(stateDir, name));
    if (!version.open(QIODevice::ReadOnly)) {
        return SyncBase{.document = Document(), .version = std::nullopt};
    }
    return SyncBase{.document = *std::move(document), .version = version.readAll().trimmed()};
}

std::expected<void, QString>
saveBase(const QString &stateDir, const QString &name, const SyncBase &base) {
    // A journal's base sits in a folder of its own: journal/2026-11-28-base.txt.
    const QString folder = QFileInfo(baseFile(stateDir, name)).absolutePath();
    if (!QDir().mkpath(folder)) {
        return std::unexpected(QStringLiteral("cannot create %1").arg(folder));
    }
    // The text first: a version without its text would merge from the wrong base.
    const std::expected<void, QString> text =
        writeAtomically(baseFile(stateDir, name), render(base.document));
    if (!text) {
        return text;
    }
    return writeAtomically(versionFile(stateDir, name), base.version.value_or(QByteArray()));
}

QString defaultStateDir() {
    const QString stateHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return stateHome + u"/topdo";
}

std::expected<QString, QString> readToken(const QString &tokenFile) {
    QFile file(tokenFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected(
            QStringLiteral("cannot read the sync token %1: %2").arg(tokenFile, file.errorString()));
    }
    QString token = QString::fromUtf8(file.readAll()).trimmed();
    if (token.isEmpty()) {
        return std::unexpected(QStringLiteral("the sync token %1 is empty").arg(tokenFile));
    }
    return token;
}

} // namespace topdo
