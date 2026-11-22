#include "syncstate.h"

#include "store.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace topdo {

namespace {

QString versionFile(const QString &stateDir) { return stateDir + u"/version"; }

QString baseFile(const QString &stateDir) { return stateDir + u"/base.txt"; }

std::expected<void, QString> writeAtomically(const QString &path, const QByteArray &bytes) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return std::unexpected(QStringLiteral("cannot write %1: %2").arg(path, file.errorString()));
    }
    return {};
}

} // namespace

std::expected<SyncBase, QString> loadBase(const QString &stateDir) {
    std::expected<Document, QString> document = load(baseFile(stateDir));
    if (!document) {
        return std::unexpected(document.error());
    }
    QFile version(versionFile(stateDir));
    if (!version.open(QIODevice::ReadOnly)) {
        return SyncBase{.document = Document(), .version = std::nullopt};
    }
    return SyncBase{.document = *std::move(document), .version = version.readAll().trimmed()};
}

std::expected<void, QString> saveBase(const QString &stateDir, const SyncBase &base) {
    if (!QDir().mkpath(stateDir)) {
        return std::unexpected(QStringLiteral("cannot create %1").arg(stateDir));
    }
    // The text first: a version without its text would merge from the wrong base.
    const std::expected<void, QString> text =
        writeAtomically(baseFile(stateDir), render(base.document));
    if (!text) {
        return text;
    }
    return writeAtomically(versionFile(stateDir), base.version.value_or(QByteArray()));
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
