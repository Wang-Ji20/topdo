#include "syncclient.h"
#include "merge.h"
#include "store.h"
#include "syncstate.h"

#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

// A server that changes this often between our fetch and our write is busier than any todo list.
constexpr int MaxAttempts = 3;
constexpr auto Timeout = 15s;

int statusOf(const QNetworkReply *reply) {
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

// Whether the request never got an HTTP answer: no network, no server, a timeout.
bool unanswered(const QNetworkReply *reply) { return statusOf(reply) == 0; }

// A file on the server, under its name: <server>/todo.txt.
QUrl fileUrl(QUrl server, const QString &name) {
    QString path = server.path();
    if (!path.endsWith(u'/')) {
        path += u'/';
    }
    server.setPath(path + name);
    return server;
}

// The file's name on the server.
QString nameOf(const SyncSettings &settings) {
    return settings.name.isEmpty() ? QFileInfo(settings.file).fileName() : settings.name;
}

QString refusal(QNetworkReply *reply) {
    const QString body = QString::fromUtf8(reply->readAll()).trimmed();
    return QStringLiteral("the sync server answered %1: %2").arg(statusOf(reply)).arg(body);
}

} // namespace

SyncClient::SyncClient(SyncSettings settings, QObject *parent)
    : QObject(parent), m_settings(std::move(settings)) {}

void SyncClient::sync() {
    if (m_running) {
        return;
    }
    m_running = true;
    m_attempt = 0;
    fetch();
}

QNetworkRequest SyncClient::request() const {
    QNetworkRequest request(fileUrl(m_settings.server, nameOf(m_settings)));
    request.setRawHeader("Authorization", "Bearer " + m_settings.token.toUtf8());
    request.setTransferTimeout(Timeout);
    return request;
}

void SyncClient::fetch() {
    ++m_attempt;
    QNetworkReply *reply = m_network.get(request());
    connect(reply, &QNetworkReply::finished, this, [this, reply] { received(reply); });
}

void SyncClient::received(QNetworkReply *reply) {
    reply->deleteLater();
    if (unanswered(reply)) {
        finish(SyncOutcome::Offline, reply->errorString());
        return;
    }
    const int status = statusOf(reply);
    if (status == 404) { // the first device to sync creates the file
        merge(Document(), std::nullopt);
        return;
    }
    if (status != 200) {
        finish(SyncOutcome::Failed, refusal(reply));
        return;
    }
    const QByteArray version = reply->rawHeader("ETag");
    merge(parse(reply->readAll()), version);
}

void SyncClient::merge(const Document &remote, const std::optional<QByteArray> &version) {
    const std::expected<SyncBase, QString> base =
        loadBase(m_settings.stateDir, nameOf(m_settings));
    if (!base) {
        finish(SyncOutcome::Failed, base.error());
        return;
    }
    const Document &from = base->document;
    const auto withRemote = [&](const Document &local) -> std::expected<Document, QString> {
        return merge3(from, local, remote);
    };
    const std::expected<Document, QString> merged = update(m_settings.file, withRemote);
    if (!merged) {
        finish(SyncOutcome::Failed, merged.error());
        return;
    }
    // The local file now holds the server's version, so that version is what both sides share,
    // even if the write below is refused or never arrives. A retry or the next sync that merged
    // from the older base would see the server's later edits of a line as a conflict with the
    // earlier ones the file took in, and keep both.
    const std::expected<void, QString> saved = saveBase(
        m_settings.stateDir, nameOf(m_settings), {.document = remote, .version = version});
    if (!saved) {
        finish(SyncOutcome::Failed, saved.error());
        return;
    }
    if (version && *merged == remote) {
        finish(SyncOutcome::Synced);
        return;
    }
    send(*merged, version);
}

void SyncClient::send(const Document &merged, const std::optional<QByteArray> &version) {
    QNetworkRequest put = request();
    put.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/plain; charset=utf-8"));
    if (version) {
        put.setRawHeader("If-Match", *version);
    } else {
        put.setRawHeader("If-None-Match", "*");
    }
    QNetworkReply *reply = m_network.put(put, render(merged));
    connect(reply, &QNetworkReply::finished, this, [this, reply, merged] { sent(reply, merged); });
}

void SyncClient::sent(QNetworkReply *reply, const Document &merged) {
    reply->deleteLater();
    if (unanswered(reply)) {
        finish(SyncOutcome::Offline, reply->errorString());
        return;
    }
    const int status = statusOf(reply);
    if (status == 412 && m_attempt < MaxAttempts) { // another device wrote first: merge again
        fetch();
        return;
    }
    if (status != 200) {
        finish(SyncOutcome::Failed, refusal(reply));
        return;
    }
    const QByteArray version = reply->rawHeader("ETag");
    const std::expected<void, QString> saved = saveBase(
        m_settings.stateDir, nameOf(m_settings), {.document = merged, .version = version});
    saved ? finish(SyncOutcome::Synced) : finish(SyncOutcome::Failed, saved.error());
}

void SyncClient::finish(SyncOutcome outcome, const QString &message) {
    m_running = false;
    Q_EMIT finished({.outcome = outcome, .message = message});
}

} // namespace topdo
