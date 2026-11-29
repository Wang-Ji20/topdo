#pragma once

#include "document.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

#include <optional>

class QNetworkReply;

namespace topdo {

// Where a device syncs: the server, its token, the file (todo.txt or ddl.txt), and the folder that
// keeps the last version the device and the server agreed on. The server keeps each file under
// its name: todo.txt at <server>/todo.txt, ddl.txt at <server>/ddl.txt.
struct SyncSettings {
    QUrl server;
    QString token;
    QString file;
    QString stateDir;
    // The file's name on the server, if not its own: "journal/2026-11-28.md" for a journal.
    QString name = {};
};

enum class SyncOutcome {
    Synced,  // the todo file and the server hold the same list
    Offline, // the server can't be reached; try again later
    Failed,  // the server refused, or a file couldn't be read or written; see the message
};

struct SyncResult {
    SyncOutcome outcome = SyncOutcome::Synced;
    QString message;
};

// Syncs the todo file with the server, as docs/design/sync.md, "A sync, step by step" describes:
// fetch the server's file, merge3() it with the local file and the last agreed version, save the
// merge locally through update(), and send it back over the version it fetched. A server that
// changed in between makes it start again, a few times at most.
class SyncClient : public QObject {
    Q_OBJECT

  public:
    explicit SyncClient(SyncSettings settings, QObject *parent = nullptr);

    // Starts a sync, unless one is running; finished() reports how it went.
    void sync();
    [[nodiscard]] bool running() const { return m_running; }

  Q_SIGNALS:
    void finished(const topdo::SyncResult &result);

  private:
    void fetch();
    void received(QNetworkReply *reply);
    void merge(const Document &remote, const std::optional<QByteArray> &version);
    void send(const Document &merged, const std::optional<QByteArray> &version);
    void sent(QNetworkReply *reply, const Document &merged);
    void finish(SyncOutcome outcome, const QString &message = {});
    [[nodiscard]] QNetworkRequest request() const;

    SyncSettings m_settings;
    QNetworkAccessManager m_network;
    bool m_running = false;
    int m_attempt = 0;
};

} // namespace topdo

Q_DECLARE_METATYPE(topdo::SyncResult)
