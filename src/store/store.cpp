#include "store.h"
#include "merge.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace topdo {

using namespace Qt::StringLiterals;

namespace {

QString expandHome(const QString &path) {
    if (path == u"~" || path.startsWith(u"~/")) {
        return QDir::homePath() + path.sliced(1);
    }
    return path;
}

// Writes the manual next to a new todo file, unless the folder has a README.md already. A manual
// that can't be written is no reason to fail the save.
void writeManual(const QString &dir) {
    const QString path = dir + u"/README.md";
    if (QFile::exists(path)) {
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.write(manualText().toUtf8());
    file.commit();
}

} // namespace

QString defaultConfigFile() {
    const QString configHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return configHome + u"/topdo/topdo.conf";
}

QString configuredDir(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    const QString dir = settings.value("dir", "~/Documents/todo").toString();
    return expandHome(dir);
}

QString configuredSyncServer(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    return settings.value("sync").toString();
}

QTime configuredWrapUpTime(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    const QTime time = QTime::fromString(settings.value("wrapup").toString(), u"HH:mm");
    return time.isValid() ? time : QTime(22, 0);
}

namespace {

std::optional<int> parseClockMinute(const QString &text) {
    const QString trimmed = text.trimmed();
    if (trimmed == u"24:00") {
        return 24 * 60;
    }
    const QTime time = QTime::fromString(trimmed, u"HH:mm");
    if (!time.isValid()) {
        return std::nullopt;
    }
    return (time.hour() * 60) + time.minute();
}

} // namespace

DayWindow configuredDayWindow(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    const QString raw = settings.value("day").toString().trimmed();
    const QStringList parts = raw.split(u'-');
    if (parts.size() != 2) {
        return {};
    }
    const std::optional<int> start = parseClockMinute(parts.at(0));
    const std::optional<int> end = parseClockMinute(parts.at(1));
    if (!start || !end || *start >= *end) {
        return {};
    }
    return {.start = *start, .end = *end};
}

namespace {

// A value as written: QSettings splits one at its commas into a list, which a question may have.
QString textOf(const QSettings &settings, const QString &key) {
    const QVariant value = settings.value(key);
    return value.typeId() == QMetaType::QStringList ? value.toStringList().join(u", ")
                                                    : value.toString();
}

} // namespace

QStringList configuredAreas(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    if (!settings.contains("areas")) {
        return {u"chores"_s, u"learning"_s, u"people"_s, u"body"_s, u"rest"_s, u"drift"_s};
    }
    return textOf(settings, u"areas"_s).split(u' ', Qt::SkipEmptyParts);
}

QStringList configuredQuestions(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    if (!settings.contains("questions")) {
        return {u"What was the best moment today?"_s,
                u"What surprised you?"_s,
                u"What would you do differently?"_s};
    }
    QStringList questions;
    for (const QString &question : textOf(settings, u"questions"_s).split(u'|')) {
        if (!question.trimmed().isEmpty()) {
            questions.append(question.trimmed());
        }
    }
    return questions;
}

QString configuredTomorrowPrompt(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    const QString prompt = textOf(settings, u"tomorrow"_s).trimmed();
    return prompt.isEmpty() ? u"The one thing for tomorrow"_s : prompt;
}

QString defaultTokenFile() {
    const QString configHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return configHome + u"/topdo/token";
}

std::expected<void, QString> setSyncServer(const QString &configFile, const QString &server) {
    QDir().mkpath(QFileInfo(configFile).absolutePath());
    QSettings settings(configFile, QSettings::IniFormat);
    settings.setValue("sync", server);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        return std::unexpected(QStringLiteral("cannot write %1").arg(configFile));
    }
    return {};
}

QString defaultFoldsFile() {
    const QString stateHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return stateHome + u"/topdo/folds";
}

std::expected<Folds, QString> loadFolds(const QString &path) {
    QFile file(path);
    if (!file.exists()) {
        return Folds{};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected(QStringLiteral("cannot read %1").arg(path));
    }
    return parseFolds(QString::fromUtf8(file.readAll()));
}

std::expected<void, QString> saveFolds(const QString &path, const Folds &folds) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return std::unexpected(QStringLiteral("cannot write %1").arg(path));
    }
    file.write(renderFolds(folds).toUtf8());
    if (!file.commit()) {
        return std::unexpected(QStringLiteral("cannot write %1").arg(path));
    }
    return {};
}

QString defaultReviewFile() {
    const QString stateHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return stateHome + u"/topdo/review";
}

QString defaultWrapUpFile() {
    const QString stateHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return stateHome + u"/topdo/wrapup";
}

QString defaultPhoneDir() {
    const QString stateHome =
        QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    return stateHome + u"/topdo/phone";
}

QString phoneFilePath(const QString &phoneDir, QDate day) {
    return phoneDir + u'/' + day.toString(Qt::ISODate) + u".txt";
}

std::optional<QDate> loadReviewDate(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    const QString text = QString::fromUtf8(file.readAll()).trimmed();
    const QDate day = QDate::fromString(text, Qt::ISODate);
    return day.isValid() ? std::optional(day) : std::nullopt;
}

std::expected<void, QString> saveReviewDate(const QString &path, QDate day) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    const QByteArray bytes = day.toString(Qt::ISODate).toUtf8() + '\n';
    const bool written =
        file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
    if (!written) {
        return std::unexpected(QStringLiteral("cannot write %1").arg(path));
    }
    return {};
}

std::expected<void, QString> saveToken(const QString &tokenFile, const QString &token) {
    QDir().mkpath(QFileInfo(tokenFile).absolutePath());
    QSaveFile file(tokenFile);
    const QByteArray bytes = token.trimmed().toUtf8() + '\n';
    const bool written = file.open(QIODevice::WriteOnly) &&
                         file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
                         file.write(bytes) == bytes.size() && file.commit();
    if (!written) {
        return std::unexpected(
            QStringLiteral("cannot write %1: %2").arg(tokenFile, file.errorString()));
    }
    return {};
}

QString configuredTheme(const QString &configFile) {
    const QSettings settings(configFile, QSettings::IniFormat);
    const QString theme = settings.value("theme").toString();
    return theme == u"paper" ? theme : QStringLiteral("plasma");
}

QString todoFilePath(const QString &dir) { return dir + u"/todo.txt"; }

std::expected<Document, QString> load(const QString &path) {
    QFile file(path);
    if (!file.exists()) {
        return Document{};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected(QStringLiteral("cannot read %1: %2").arg(path, file.errorString()));
    }
    return parse(file.readAll());
}

QString deadlineFilePath(const QString &dir) { return dir + u"/ddl.txt"; }

QString timeFilePath(const QString &dir) { return dir + u"/time.txt"; }

QString projectsFilePath(const QString &dir) { return dir + u"/projects.txt"; }

QString journalDirPath(const QString &dir) { return dir + u"/journal"; }

QString journalFilePath(const QString &journalDir, QDate day) {
    return journalDir + u'/' + day.toString(Qt::ISODate) + u".md";
}

std::expected<void, QString> save(const QString &path, const Document &document) {
    const QString dir = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(dir)) {
        return std::unexpected(QStringLiteral("cannot create folder %1").arg(dir));
    }
    const bool creating = !QFile::exists(path);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return std::unexpected(QStringLiteral("cannot write %1: %2").arg(path, file.errorString()));
    }
    file.write(render(document));
    if (!file.commit()) {
        return std::unexpected(QStringLiteral("cannot write %1: %2").arg(path, file.errorString()));
    }
    if (creating && QFileInfo(path).fileName() == u"todo.txt") {
        writeManual(dir);
    }
    return {};
}

std::expected<Document, QString> update(const QString &path, const Change &change) {
    const std::expected<Document, QString> loaded = load(path);
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const std::expected<Document, QString> changed = change(*loaded);
    if (!changed || *changed == *loaded) {
        return changed;
    }
    const std::expected<void, QString> saved = save(path, *changed);
    if (!saved) {
        return std::unexpected(saved.error());
    }
    return changed;
}

std::expected<Document, QString>
saveJournal(const QString &path, const Document &base, const Document &edited) {
    const std::expected<Document, QString> onDisk = load(path);
    if (!onDisk) {
        return onDisk;
    }
    const Document merged = merge3(base, edited, *onDisk);
    if (merged == *onDisk) {
        return merged;
    }
    const std::expected<void, QString> saved = save(path, merged);
    if (!saved) {
        return std::unexpected(saved.error());
    }
    return merged;
}

} // namespace topdo
