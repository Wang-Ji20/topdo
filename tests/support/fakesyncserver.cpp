#include "fakesyncserver.h"

#include <QRegularExpression>
#include <QTcpSocket>

namespace topdo::test {

namespace {

QByteArray response(int status, const QByteArray &body, const QByteArray &etag = {}) {
    QByteArray head = "HTTP/1.1 " + QByteArray::number(status) + " X\r\n";
    head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    if (!etag.isEmpty()) {
        head += "ETag: " + etag + "\r\n";
    }
    return head + "Connection: close\r\n\r\n" + body;
}

QByteArray header(const QList<QByteArray> &lines, const QByteArray &name) {
    for (const QByteArray &line : lines) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0 && line.left(colon).trimmed().toLower() == name.toLower()) {
            return line.mid(colon + 1).trimmed();
        }
    }
    return {};
}

// The whole request once it has arrived: the head, a blank line, and Content-Length bytes.
std::optional<QByteArray> complete(const QByteArray &buffer) {
    const qsizetype end = buffer.indexOf("\r\n\r\n");
    if (end < 0) {
        return std::nullopt;
    }
    const QList<QByteArray> lines = buffer.left(end).split('\n');
    const qsizetype length = header(lines, "Content-Length").toLongLong();
    if (buffer.size() < end + 4 + length) {
        return std::nullopt;
    }
    return buffer.left(end + 4 + length);
}

bool isJournalDay(const QByteArray &target) {
    static const QRegularExpression day(QStringLiteral(R"(^/journal/\d{4}-\d{2}-\d{2}\.md$)"));
    return day.match(QString::fromUtf8(target)).hasMatch();
}

} // namespace

FakeSyncServer::FakeSyncServer(QByteArray token, QObject *parent)
    : QObject(parent), m_token(std::move(token)) {
    m_server.listen(QHostAddress::LocalHost);
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        QTcpSocket *socket = m_server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            socket->setProperty("buffer",
                                socket->property("buffer").toByteArray() + socket->readAll());
            const std::optional<QByteArray> request =
                complete(socket->property("buffer").toByteArray());
            if (request) {
                answer(socket, *request);
            }
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    });
}

QUrl FakeSyncServer::url() const {
    return {QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort())};
}

std::optional<QByteArray> FakeSyncServer::fileAt(const QByteArray &path) const {
    const auto found = m_others.constFind(path);
    return found == m_others.cend() ? std::nullopt : found->content;
}

void FakeSyncServer::store(const QByteArray &text) {
    content = text;
    ++m_version;
}

QByteArray FakeSyncServer::answerFile(const QList<QByteArray> &lines,
                                      const QByteArray &method,
                                      const QByteArray &body,
                                      std::optional<QByteArray> &file,
                                      int &version) {
    const QByteArray etag = '"' + QByteArray::number(version) + '"';
    if (method == "GET") {
        return file ? response(200, *file, etag) : response(404, "no file yet");
    }
    if (method != "PUT") {
        return response(405, "GET or PUT");
    }
    if (beforeWrite) {
        std::exchange(beforeWrite, nullptr)();
    }
    const QByteArray ifMatch = header(lines, "If-Match");
    const bool creates = header(lines, "If-None-Match") == "*";
    const QByteArray current = '"' + QByteArray::number(version) + '"';
    if ((creates && file) || (!creates && (!file || ifMatch != current))) {
        return response(412, "the file has changed since that version");
    }
    file = body;
    ++version;
    ++writes;
    return response(200, "saved", '"' + QByteArray::number(version) + '"');
}

void FakeSyncServer::answer(QTcpSocket *socket, const QByteArray &request) {
    const qsizetype end = request.indexOf("\r\n\r\n");
    const QList<QByteArray> lines = request.left(end).split('\n');
    const QList<QByteArray> requestLine = lines.first().split(' ');
    const QByteArray &method = requestLine.first();
    const QByteArray target = requestLine.value(1);
    const QByteArray body = request.mid(end + 4);
    QByteArray reply;
    if (header(lines, "Authorization") != "Bearer " + m_token) {
        reply = response(401, "wrong or missing token");
    } else if (target == path) {
        reply = answerFile(lines, method, body, content, m_version);
    } else if (servesJournal && target == "/journal/" && method == "GET") {
        ++lists;
        QByteArray list;
        for (auto file = m_others.cbegin(); file != m_others.cend(); ++file) {
            if (isJournalDay(file.key()) && file->content) {
                list += file.key().mid(9) + " \"" + QByteArray::number(file->version) + "\"\n";
            }
        }
        reply = response(200, list);
    } else if (alsoServes.contains(target) || (servesJournal && isJournalDay(target))) {
        Other &other = m_others[target];
        reply = answerFile(lines, method, body, other.content, other.version);
    } else {
        reply = response(404, "no such file");
    }
    socket->write(reply);
    socket->disconnectFromHost();
}

} // namespace topdo::test
