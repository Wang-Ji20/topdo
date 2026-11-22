#pragma once

#include <QByteArray>
#include <QTcpServer>
#include <QUrl>

#include <functional>
#include <optional>

namespace topdo::test {

// The sync server's rules (worker/src/index.js) on a local port, for tests of the sync client:
// one todo.txt behind a token, written only over the version in If-Match or, with
// If-None-Match: *, only when there is none. One request per connection.
class FakeSyncServer : public QObject {
    Q_OBJECT

  public:
    explicit FakeSyncServer(QByteArray token, QObject *parent = nullptr);

    [[nodiscard]] QUrl url() const;
    // The file, or nothing before the first write.
    std::optional<QByteArray> content;
    // Called before a write is checked, as if another device wrote just then.
    std::function<void()> beforeWrite;
    int writes = 0;

    // Stores `text` as a new version, as a write from another device would.
    void store(const QByteArray &text);

  private:
    void answer(QTcpSocket *socket, const QByteArray &request);

    QTcpServer m_server;
    QByteArray m_token;
    int m_version = 0;
};

} // namespace topdo::test
