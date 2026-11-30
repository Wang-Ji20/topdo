#pragma once

#include "journalsync.h"
#include "syncclient.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

#include <memory>

namespace topdo {

// Keeps one of the widget's files in sync with the server in topdo.conf, or with `journal` the
// journal's folder: at start, a few seconds after a file changes, and every minute. Without
// `sync=` in topdo.conf it does nothing. See docs/design/sync.md, "When a device syncs", and
// docs/design/wrapup.md, "Sync".
class Sync : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // The file to sync, or with `journal` the journal's folder; the widget binds it to its models'.
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    // Whether `path` is the journal's folder, synced a file a day (JournalSync).
    Q_PROPERTY(bool journal READ journal WRITE setJournal NOTIFY changed)
    // Whether `path` is the phone activity folder (phone/YYYY-MM-DD.txt).
    Q_PROPERTY(bool phone READ phone WRITE setPhone NOTIFY changed)
    // "off" (no server configured), "syncing", "synced", "offline" or "failed".
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Why the last sync was offline or failed.
    Q_PROPERTY(QString message READ message NOTIFY changed)

  public:
    explicit Sync(QObject *parent = nullptr);

    [[nodiscard]] QString path() const { return m_path; }
    void setPath(const QString &path);
    [[nodiscard]] bool journal() const { return m_journal; }
    void setJournal(bool journal);
    [[nodiscard]] bool phone() const { return m_phone; }
    void setPhone(bool phone);
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString message() const { return m_message; }

    Q_INVOKABLE void syncNow();

  Q_SIGNALS:
    void changed();

  private:
    void start();
    [[nodiscard]] bool running() const;
    void finished(const SyncResult &result);
    void watch();
    void fileChanged();
    void setState(const QString &state, const QString &message = {});

    QString m_server;
    QString m_token;
    QString m_path;
    QString m_state = QStringLiteral("off");
    QString m_message;
    bool m_journal = false;
    bool m_phone = false;
    std::unique_ptr<SyncClient> m_client;
    std::unique_ptr<JournalSync> m_journalClient;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    QTimer m_every;
};

} // namespace topdo
