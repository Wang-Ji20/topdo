#include "sync.h"

#include "store.h"
#include "syncstate.h"

#include <QFileInfo>

#include <chrono>

namespace topdo {

namespace {

using namespace std::chrono_literals;

// Long enough for a burst of edits to end in one sync.
constexpr auto SettleTime = 3s;
constexpr auto Interval = 1min;

QString outcomeName(SyncOutcome outcome) {
    switch (outcome) {
    case SyncOutcome::Synced:
        return QStringLiteral("synced");
    case SyncOutcome::Offline:
        return QStringLiteral("offline");
    case SyncOutcome::Failed:
        return QStringLiteral("failed");
    }
    return {};
}

} // namespace

Sync::Sync(QObject *parent) : QObject(parent), m_server(configuredSyncServer(defaultConfigFile())) {
    m_settle.setSingleShot(true);
    m_settle.setInterval(SettleTime);
    m_every.setInterval(Interval);
    connect(&m_settle, &QTimer::timeout, this, &Sync::syncNow);
    connect(&m_every, &QTimer::timeout, this, &Sync::syncNow);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Sync::fileChanged);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Sync::fileChanged);
    if (m_server.isEmpty()) {
        return;
    }
    const std::expected<QString, QString> token = readToken(defaultTokenFile());
    if (!token) {
        setState(QStringLiteral("failed"), token.error());
        return;
    }
    m_token = *token;
}

void Sync::setPath(const QString &path) {
    if (path == m_path) {
        return;
    }
    m_path = path;
    Q_EMIT changed();
    start();
}

void Sync::setJournal(bool journal) {
    if (journal == m_journal) {
        return;
    }
    m_journal = journal;
    Q_EMIT changed();
    start();
}

void Sync::setPhone(bool phone) {
    if (phone == m_phone) {
        return;
    }
    m_phone = phone;
    Q_EMIT changed();
    start();
}

// A client for the file or folder, once the path is known and a server is configured.
void Sync::start() {
    m_client.reset();
    m_journalClient.reset();
    if (m_path.isEmpty() || m_server.isEmpty() || m_token.isEmpty()) {
        return;
    }
    if (m_journal || m_phone) {
        m_journalClient = std::make_unique<JournalSync>(JournalSyncSettings{
            .server = QUrl(m_server),
            .token = m_token,
            .journalDir = m_path,
            .stateDir = defaultStateDir(),
            .prefix = m_phone ? QStringLiteral("phone") : QStringLiteral("journal"),
            .extension = m_phone ? QStringLiteral(".txt") : QStringLiteral(".md"),
        });
        connect(m_journalClient.get(), &JournalSync::finished, this, &Sync::finished);
    } else {
        m_client = std::make_unique<SyncClient>(SyncSettings{
            .server = QUrl(m_server),
            .token = m_token,
            .file = m_path,
            .stateDir = defaultStateDir(),
        });
        connect(m_client.get(), &SyncClient::finished, this, &Sync::finished);
    }
    watch();
    m_every.start();
    syncNow();
}

bool Sync::running() const {
    return (m_client && m_client->running()) || (m_journalClient && m_journalClient->running());
}

void Sync::syncNow() {
    if ((!m_client && !m_journalClient) || running()) {
        return;
    }
    setState(QStringLiteral("syncing"), m_message);
    if (m_journalClient) {
        m_journalClient->sync();
    } else {
        m_client->sync();
    }
}

void Sync::finished(const SyncResult &result) {
    watch(); // the journal's folder may have only now come, with a day from another device
    setState(outcomeName(result.outcome), result.message);
}

// An atomic save replaces the file, which ends the watch on the old one; the folder's watch sees
// the new one arrive. The journal's folder is watched itself: its days are saved atomically too.
void Sync::watch() {
    if (m_journal || m_phone) {
        if (!m_watcher.directories().contains(m_path) && QFileInfo::exists(m_path)) {
            m_watcher.addPath(m_path);
        }
        return;
    }
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!m_watcher.directories().contains(dir) && QFileInfo::exists(dir)) {
        m_watcher.addPath(dir);
    }
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void Sync::fileChanged() {
    watch();
    m_settle.start();
}

void Sync::setState(const QString &state, const QString &message) {
    m_state = state;
    m_message = message;
    Q_EMIT changed();
}

} // namespace topdo
