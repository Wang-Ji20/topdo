#include "journalsync.h"
#include "store.h"
#include "syncstate.h"

#include <QDir>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <chrono>

namespace topdo {

using namespace Qt::StringLiterals;

namespace {

using namespace std::chrono_literals;

constexpr auto Timeout = 15s;

int statusOf(const QNetworkReply *reply) {
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

bool isDay(const QString &name, const QString &extension) {
    if (!name.endsWith(extension)) {
        return false;
    }
    const QString stem = name.left(name.size() - extension.size());
    static const QRegularExpression date(QStringLiteral(R"(^\d{4}-\d{2}-\d{2}$)"));
    return date.match(stem).hasMatch();
}

QString serverName(const QString &prefix, const QString &day) { return prefix + u'/' + day; }

// "2026-11-28.md "v1"" lines: the server's days and their versions.
QHash<QString, QByteArray> parseList(const QByteArray &body, const QString &extension) {
    QHash<QString, QByteArray> days;
    for (const QByteArray &line : body.split('\n')) {
        const qsizetype space = line.indexOf(' ');
        const QString name = QString::fromUtf8(line.left(space));
        if (space > 0 && isDay(name, extension)) {
            days.insert(name, line.mid(space + 1).trimmed());
        }
    }
    return days;
}

QStringList localDays(const QString &dir, const QString &extension) {
    QStringList days;
    for (const QString &name : QDir(dir).entryList({u"*"_s + extension}, QDir::Files)) {
        if (isDay(name, extension)) {
            days.append(name);
        }
    }
    return days;
}

} // namespace

JournalSync::JournalSync(JournalSyncSettings settings, QObject *parent)
    : QObject(parent), m_settings(std::move(settings)) {}

void JournalSync::sync() {
    if (m_running) {
        return;
    }
    m_running = true;
    QUrl url = m_settings.server;
    QString path = url.path();
    if (!path.endsWith(u'/')) {
        path += u'/';
    }
    url.setPath(path + m_settings.prefix + u'/');
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + m_settings.token.toUtf8());
    request.setTransferTimeout(Timeout);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { listed(reply); });
}

// Whether a day needs no sync: its base has the server's version, and the file its base's text.
bool JournalSync::unchanged(const QString &day, const QByteArray &version) const {
    const std::expected<SyncBase, QString> base =
        loadBase(m_settings.stateDir, serverName(m_settings.prefix, day));
    if (!base || !base->version || *base->version != version) {
        return false;
    }
    const std::expected<Document, QString> local = load(m_settings.journalDir + u'/' + day);
    return local && *local == base->document;
}

void JournalSync::listed(QNetworkReply *reply) {
    reply->deleteLater();
    const int status = statusOf(reply);
    if (status == 0) {
        finish(SyncOutcome::Offline, reply->errorString());
        return;
    }
    if (status != 200) {
        finish(SyncOutcome::Failed,
               QStringLiteral("the sync server answered %1 for %2; deploy the Worker again")
                   .arg(status)
                   .arg(m_settings.prefix));
        return;
    }
    const QHash<QString, QByteArray> remote = parseList(reply->readAll(), m_settings.extension);
    QStringList days = localDays(m_settings.journalDir, m_settings.extension);
    for (const QString &day : remote.keys()) {
        if (!days.contains(day)) {
            days.append(day);
        }
    }
    days.sort();
    m_days.clear();
    for (const QString &day : days) {
        if (!remote.contains(day) || !unchanged(day, remote.value(day))) {
            m_days.append(day);
        }
    }
    next();
}

void JournalSync::next() {
    if (m_days.isEmpty()) {
        finish(SyncOutcome::Synced);
        return;
    }
    const QString day = m_days.takeFirst();
    m_client = std::make_unique<SyncClient>(SyncSettings{
        .server = m_settings.server,
        .token = m_settings.token,
        .file = m_settings.journalDir + u'/' + day,
        .stateDir = m_settings.stateDir,
        .name = serverName(m_settings.prefix, day),
    });
    connect(m_client.get(), &SyncClient::finished, this, [this](const SyncResult &result) {
        if (result.outcome != SyncOutcome::Synced) {
            finish(result.outcome, result.message);
            return;
        }
        next();
    });
    m_client->sync();
}

void JournalSync::finish(SyncOutcome outcome, const QString &message) {
    m_running = false;
    m_days.clear();
    Q_EMIT finished({.outcome = outcome, .message = message});
}

} // namespace topdo
