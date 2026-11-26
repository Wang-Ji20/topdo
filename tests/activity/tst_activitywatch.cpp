#include "activitywatch.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using topdo::ActivityWatch;

namespace {

// An ActivityWatch server on a local port that keeps each request until the test answers it.
struct FakeServer {
    FakeServer() {
        server.listen(QHostAddress::LocalHost);
        QObject::connect(&server, &QTcpServer::newConnection, [this] {
            QTcpSocket *socket = server.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::readyRead, [this, socket] {
                requests.append(socket->readAll());
                sockets.append(socket);
            });
        });
    }

    [[nodiscard]] QUrl url() const {
        return QUrl{QStringLiteral("http://127.0.0.1:%1/api/0/query/").arg(server.serverPort())};
    }

    // Answers the last request with no records.
    void answerLast() const {
        const QByteArray body = "[[]]";
        sockets.last()->write(
            "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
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
        QVERIFY(server.requests.last().contains("2026-11-20T00:00:00"));

        server.answerLast();
        QTRY_COMPARE(changed.size(), 1);
        QVERIFY(watch.reachable());
        QCOMPARE(watch.day(), QDate(2026, 11, 20));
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
