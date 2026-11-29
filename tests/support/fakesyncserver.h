#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QTcpServer>
#include <QUrl>

#include <functional>
#include <optional>

namespace topdo::test {

// The sync server's rules (worker/src/index.js) on a local port, for tests of the sync client:
// one file behind a token, at `path`, written only over the version in If-Match or, with
// If-None-Match: *, only when there is none. One request per connection.
class FakeSyncServer : public QObject {
    Q_OBJECT

  public:
    explicit FakeSyncServer(QByteArray token, QObject *parent = nullptr);

    [[nodiscard]] QUrl url() const;
    // Where the file is that `content` holds. The server also keeps the files at `alsoServes`,
    // each with its own version, as the Worker keeps todo.txt, ddl.txt, time.txt and projects.txt;
    // other paths answer 404.
    QByteArray path = "/todo.txt";
    QList<QByteArray> alsoServes{"/ddl.txt", "/time.txt", "/projects.txt"};
    // Whether it also keeps the journal's days, /journal/2026-11-28.md, and lists them at
    // /journal/, as the Worker does since wrap-up; off, as an older Worker, it answers 404.
    bool servesJournal = true;
    int lists = 0;
    // The file, or nothing before the first write.
    std::optional<QByteArray> content;
    // Called before a write is checked, as if another device wrote just then.
    std::function<void()> beforeWrite;
    int writes = 0;

    // Stores `text` as a new version, as a write from another device would.
    void store(const QByteArray &text);
    // A file at one of the other paths, such as "/journal/2026-11-28.md", or nothing.
    [[nodiscard]] std::optional<QByteArray> fileAt(const QByteArray &path) const;

  private:
    void answer(QTcpSocket *socket, const QByteArray &request);
    // The answer to a GET or PUT of one file, given its content and version.
    QByteArray answerFile(const QList<QByteArray> &lines,
                          const QByteArray &method,
                          const QByteArray &body,
                          std::optional<QByteArray> &file,
                          int &version);

    struct Other {
        std::optional<QByteArray> content;
        int version = 0;
    };
    QHash<QByteArray, Other> m_others; // the files at alsoServes

    QTcpServer m_server;
    QByteArray m_token;
    int m_version = 0;
};

} // namespace topdo::test
