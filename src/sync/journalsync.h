#pragma once

#include "syncclient.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QUrl>

#include <memory>

class QNetworkReply;

namespace topdo {

// Where the journal syncs: the server, its token, the journal's folder on this device, and the
// folder of the last agreed versions (each day's under journal/ in it).
struct JournalSyncSettings {
    QUrl server = {};
    QString token = {};
    QString journalDir = {};
    QString stateDir = {};
    QString prefix = QStringLiteral("journal");
    QString extension = QStringLiteral(".md");
};

// Syncs the journal, one file a day, as docs/design/wrapup.md, "Sync" describes: it asks the
// server for its list of days and versions, then syncs, one after the other with a SyncClient,
// every day that is on either side, unless the server's version and the local text both still
// equal the day's base.
class JournalSync : public QObject {
    Q_OBJECT

  public:
    explicit JournalSync(JournalSyncSettings settings, QObject *parent = nullptr);

    // Starts a sync, unless one is running; finished() reports how it went: the first day that
    // didn't sync, or Synced.
    void sync();
    [[nodiscard]] bool running() const { return m_running; }

  Q_SIGNALS:
    void finished(const topdo::SyncResult &result);

  private:
    void listed(QNetworkReply *reply);
    [[nodiscard]] bool unchanged(const QString &day, const QByteArray &version) const;
    void next();
    void finish(SyncOutcome outcome, const QString &message = {});

    JournalSyncSettings m_settings;
    QNetworkAccessManager m_network;
    bool m_running = false;
    QStringList m_days; // left to sync: "2026-11-28.md"
    std::unique_ptr<SyncClient> m_client;
};

} // namespace topdo
