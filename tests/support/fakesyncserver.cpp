#include "fakesyncserver.h"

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

void FakeSyncServer::store(const QByteArray &text) {
    content = text;
    ++m_version;
}

void FakeSyncServer::answer(QTcpSocket *socket, const QByteArray &request) {
    const qsizetype end = request.indexOf("\r\n\r\n");
    const QList<QByteArray> lines = request.left(end).split('\n');
    const QByteArray method = lines.first().split(' ').first();
    const QByteArray body = request.mid(end + 4);
    const QByteArray etag = '"' + QByteArray::number(m_version) + '"';
    QByteArray reply;
    if (header(lines, "Authorization") != "Bearer " + m_token) {
        reply = response(401, "wrong or missing token");
    } else if (method == "GET") {
        reply = content ? response(200, *content, etag) : response(404, "no todo.txt yet");
    } else if (method == "PUT") {
        if (beforeWrite) {
            std::exchange(beforeWrite, nullptr)();
        }
        const QByteArray ifMatch = header(lines, "If-Match");
        const bool creates = header(lines, "If-None-Match") == "*";
        const QByteArray current = '"' + QByteArray::number(m_version) + '"';
        if ((creates && content) || (!creates && (!content || ifMatch != current))) {
            reply = response(412, "todo.txt has changed since that version");
        } else {
            store(body);
            ++writes;
            reply = response(200, "saved", '"' + QByteArray::number(m_version) + '"');
        }
    } else {
        reply = response(405, "GET or PUT");
    }
    socket->write(reply);
    socket->disconnectFromHost();
}

} // namespace topdo::test
