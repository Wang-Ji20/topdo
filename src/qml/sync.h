#pragma once

#include "syncclient.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

#include <memory>

namespace topdo {

// Keeps the widget's todo file in sync with the server in topdo.conf: at start, a few seconds
// after the file changes, and every minute. Without `sync=` in topdo.conf it does nothing. See
// docs/design/sync.md, "When a device syncs".
class Sync : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // The todo file to sync; the widget binds it to its TodoModel's.
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    // "off" (no server configured), "syncing", "synced", "offline" or "failed".
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Why the last sync was offline or failed.
    Q_PROPERTY(QString message READ message NOTIFY changed)

  public:
    explicit Sync(QObject *parent = nullptr);

    [[nodiscard]] QString path() const { return m_path; }
    void setPath(const QString &path);
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString message() const { return m_message; }

    Q_INVOKABLE void syncNow();

  Q_SIGNALS:
    void changed();

  private:
    void finished(const SyncResult &result);
    void watch();
    void fileChanged();
    void setState(const QString &state, const QString &message = {});

    QString m_server;
    QString m_token;
    QString m_path;
    QString m_state = QStringLiteral("off");
    QString m_message;
    std::unique_ptr<SyncClient> m_client;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    QTimer m_every;
};

} // namespace topdo
