#include "fakesyncserver.h"
#include "syncclient.h"
#include "syncstate.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using topdo::SyncClient;
using topdo::SyncOutcome;
using topdo::SyncResult;
using topdo::test::FakeSyncServer;

namespace {

void writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qFatal("cannot write %s", qPrintable(path));
    }
    file.write(bytes);
}

QByteArray readFile(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// One device: its own todo file and state folder, syncing with `server`.
struct Device {
    QTemporaryDir dir;
    QString todoFile = dir.filePath("todo.txt"); // or, set by a test, ddl.txt

    SyncResult sync(const QUrl &server, const QString &token = "secret") {
        SyncClient client({
            .server = server,
            .token = token,
            .file = todoFile,
            .stateDir = dir.filePath("state"),
        });
        QSignalSpy finished(&client, &SyncClient::finished);
        client.sync();
        if (!finished.wait(5000)) {
            qFatal("the sync didn't finish");
        }
        return finished.first().first().value<SyncResult>();
    }

    [[nodiscard]] QByteArray text() const { return readFile(todoFile); }
    void edit(const QByteArray &text) const { writeFile(todoFile, text); }
};

} // namespace

class TestSync : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void initTestCase() { qRegisterMetaType<SyncResult>(); }

    // ddl.txt syncs to /ddl.txt, with a base of its own: todo.txt's base stays untouched.
    void syncsDeadlinesAsTheirOwnFile() {
        FakeSyncServer server("secret");
        server.path = "/ddl.txt";
        Device desktop;
        desktop.todoFile = desktop.dir.filePath("ddl.txt");
        desktop.edit("2026-12-08 CVPR\n");

        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);

        QCOMPARE(server.content, QByteArray("2026-12-08 CVPR\n"));
        QCOMPARE(readFile(desktop.dir.filePath("state/ddl-base.txt")),
                 QByteArray("2026-12-08 CVPR\n"));
        QVERIFY(!QFile::exists(desktop.dir.filePath("state/base.txt")));
    }

    void firstDeviceCreatesTheFile() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(server.content, QByteArray("Buy milk\n"));
    }

    void secondDeviceJoinsWithoutLosingItsTodos() {
        FakeSyncServer server("secret");
        server.store("Buy milk\n");
        Device phone;
        phone.edit("Call the bank\n");
        QCOMPARE(phone.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(phone.text(), QByteArray("Call the bank\nBuy milk\n"));
        QCOMPARE(server.content, phone.text());
    }

    void editsOnTwoDevicesMeet() {
        FakeSyncServer server("secret");
        Device desktop;
        Device phone;
        desktop.edit("Buy milk\nCall the bank\n");
        desktop.sync(server.url());
        phone.sync(server.url());
        QCOMPARE(phone.text(), QByteArray("Buy milk\nCall the bank\n"));

        desktop.edit("x 2026-11-22 Buy milk\nCall the bank\n");
        phone.edit("Buy milk\nCall the bank\nWrite report\n");
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(phone.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);

        const QByteArray both = "x 2026-11-22 Buy milk\nCall the bank\nWrite report\n";
        QCOMPARE(phone.text(), both);
        QCOMPARE(desktop.text(), both);
        QCOMPARE(server.content, both);
    }

    void nothingNewWritesNothing() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        desktop.sync(server.url());
        desktop.sync(server.url());
        QCOMPARE(server.writes, 1);
    }

    void mergesAgainWhenAnotherDeviceWritesFirst() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        desktop.sync(server.url());
        desktop.edit("Buy milk\nFrom the desktop\n");
        server.beforeWrite = [&server] { server.store("Buy milk\nFrom the phone\n"); };
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(desktop.text(), QByteArray("Buy milk\nFrom the desktop\nFrom the phone\n"));
        QCOMPARE(server.content, desktop.text());
    }

    // The retry after a refusal merges from the version the local file already took in, so a
    // later edit of the same line on the phone replaces the earlier one instead of joining it.
    void retryMergesFromWhatItAlreadyTookIn() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        server.store("x 2026-11-30 Buy milk\n");
        desktop.edit("Buy milk\nFrom the desktop\n");
        server.beforeWrite = [&server] { server.store("x 2026-11-30 Buy milk and eggs\n"); };
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(desktop.text(), QByteArray("x 2026-11-30 Buy milk and eggs\nFrom the desktop\n"));
        QCOMPARE(server.content, desktop.text());
    }

    void wrongTokenFails() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        const SyncResult result = desktop.sync(server.url(), "guess");
        QCOMPARE(result.outcome, SyncOutcome::Failed);
        QVERIFY(result.message.contains("401"));
        QCOMPARE(desktop.text(), QByteArray("Buy milk\n"));
    }

    void noServerIsOffline() {
        quint16 port = 0;
        {
            FakeSyncServer gone("secret");
            port = gone.url().port();
        }
        Device desktop;
        desktop.edit("Buy milk\n");
        const QUrl url(QStringLiteral("http://127.0.0.1:%1").arg(port));
        QCOMPARE(desktop.sync(url).outcome, SyncOutcome::Offline);
        QCOMPARE(desktop.text(), QByteArray("Buy milk\n"));
    }

    void readsTheToken() {
        const QTemporaryDir dir;
        const QString file = dir.filePath("token");
        QVERIFY(!topdo::readToken(file).has_value());
        writeFile(file, "  abc123\n");
        QCOMPARE(topdo::readToken(file).value(), "abc123");
    }
};

QTEST_GUILESS_MAIN(TestSync)
#include "tst_sync.moc"
