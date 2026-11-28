#include "activitywatch.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using topdo::ActivityWatch;

namespace {

// The bucket list of a computer "h" with a browser extension.
constexpr auto Buckets = R"({"aw-watcher-afk_h": {"hostname": "h"},
                             "aw-watcher-window_h": {"hostname": "h"},
                             "aw-watcher-web-chrome_h": {"hostname": "h"}})";

// An ActivityWatch server on a local port that keeps each request until the test answers it.
struct FakeServer {
    FakeServer() {
        server.listen(QHostAddress::LocalHost);
        QObject::connect(&server, &QTcpServer::newConnection, [this] {
            QTcpSocket *socket = server.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::readyRead, [this, socket] { read(socket); });
        });
    }

    // A request can arrive in several pieces.
    void read(QTcpSocket *socket) {
        const QByteArray piece = socket->readAll();
        if (!sockets.isEmpty() && sockets.last() == socket) {
            requests.last() += piece;
            return;
        }
        requests.append(piece);
        sockets.append(socket);
    }

    [[nodiscard]] QUrl url() const {
        return QUrl{QStringLiteral("http://127.0.0.1:%1/api/0/").arg(server.serverPort())};
    }

    void answerLast(const QByteArray &body, const QByteArray &status = "200 OK") const {
        sockets.last()->write(
            "HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " +
            QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        sockets.last()->flush();
    }

    QTcpServer server;
    QList<QByteArray> requests;
    QList<QTcpSocket *> sockets;
};

} // namespace

class TestActivityWatch : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // Asking for another day while an answer is on its way asks again for that day; the answer
    // belongs to the day asked for last.
    void asksForTheLatestDay() {
        FakeServer server;
        ActivityWatch watch(nullptr, server.url());
        QSignalSpy changed(&watch, &ActivityWatch::changed);

        watch.fetch(QDate(2026, 11, 26));
        QTRY_COMPARE(server.requests.size(), 1);
        watch.fetch(QDate(2026, 11, 20));
        QTRY_COMPARE(server.requests.size(), 2);
        QVERIFY(server.requests.last().startsWith("GET /api/0/buckets/"));

        server.answerLast(Buckets);
        QTRY_COMPARE(server.requests.size(), 3);
        QTRY_VERIFY(server.requests.last().contains("aw-watcher-web-chrome_h"));
        QVERIFY(server.requests.last().startsWith("POST /api/0/query/"));
        QVERIFY(server.requests.last().contains("2026-11-20T00:00:00"));

        server.answerLast("[[]]");
        QTRY_COMPARE(changed.size(), 1);
        QVERIFY(watch.reachable());
        QCOMPARE(watch.day(), QDate(2026, 11, 20));
    }

    // A server that can't list its buckets can't be asked for records.
    void isUnreachableWithoutBuckets() {
        FakeServer server;
        ActivityWatch watch(nullptr, server.url());
        QSignalSpy changed(&watch, &ActivityWatch::changed);

        watch.fetch(QDate(2026, 11, 26));
        QTRY_COMPARE(server.requests.size(), 1);
        server.answerLast("{}", "500 Internal Server Error");
        QTRY_COMPARE(changed.size(), 1);
        QVERIFY(!watch.reachable());
        QCOMPARE(server.requests.size(), 1);
    }

    // The same day again while its answer is on its way doesn't ask twice.
    void asksOnceForTheSameDay() {
        FakeServer server;
        ActivityWatch watch(nullptr, server.url());

        watch.fetch(QDate(2026, 11, 26));
        watch.fetch(QDate(2026, 11, 26));
        QTRY_COMPARE(server.requests.size(), 1);
        QTest::qWait(50);
        QCOMPARE(server.requests.size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestActivityWatch)
#include "tst_activitywatch.moc"
