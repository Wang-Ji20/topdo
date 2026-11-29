#include "fakesyncserver.h"
#include "journalsync.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using topdo::JournalSync;
using topdo::SyncOutcome;
using topdo::SyncResult;
using topdo::test::FakeSyncServer;

namespace {

void writeFile(const QString &path, const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(path).absolutePath());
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

// One device: its own journal folder and state folder.
struct Device {
    QTemporaryDir dir;

    SyncResult sync(const QUrl &server) const {
        JournalSync journal({
            .server = server,
            .token = "secret",
            .journalDir = dir.filePath("journal"),
            .stateDir = dir.filePath("state"),
        });
        QSignalSpy finished(&journal, &JournalSync::finished);
        journal.sync();
        if (!finished.wait(5000)) {
            qFatal("the sync didn't finish");
        }
        return finished.first().first().value<SyncResult>();
    }

    [[nodiscard]] QByteArray day(const QString &name) const {
        return readFile(dir.filePath("journal/" + name));
    }
    void write(const QString &name, const QByteArray &text) const {
        writeFile(dir.filePath("journal/" + name), text);
    }
};

} // namespace

class TestJournalSync : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void initTestCase() { qRegisterMetaType<SyncResult>(); }

    void aDayWrittenOnOneDeviceReachesTheOther() {
        FakeSyncServer server("secret");
        Device desktop;
        Device phone;
        desktop.write("2026-11-28.md", "# 2026-11-28 Saturday\n\nThe ablation ran.\n");
        desktop.write("notes.md", "not a day\n");

        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(phone.sync(server.url()).outcome, SyncOutcome::Synced);

        QCOMPARE(phone.day("2026-11-28.md"), desktop.day("2026-11-28.md"));
        QVERIFY(!QFile::exists(phone.dir.filePath("journal/notes.md")));
        QVERIFY(QFile::exists(desktop.dir.filePath("state/journal/2026-11-28-base.txt")));
    }

    void bothEditsOfADayStay() {
        FakeSyncServer server("secret");
        Device desktop;
        Device phone;
        desktop.write("2026-11-28.md", "# day\n");
        desktop.sync(server.url());
        phone.sync(server.url());

        desktop.write("2026-11-28.md", "# day\nfrom the desktop\n");
        phone.write("2026-11-28.md", "# day\nfrom the phone\n");
        desktop.sync(server.url());
        phone.sync(server.url());
        desktop.sync(server.url());

        QVERIFY(desktop.day("2026-11-28.md").contains("from the desktop\n"));
        QVERIFY(desktop.day("2026-11-28.md").contains("from the phone\n"));
        QCOMPARE(phone.day("2026-11-28.md"), desktop.day("2026-11-28.md"));
    }

    void anUnchangedJournalWritesNothing() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.write("2026-11-27.md", "# one\n");
        desktop.write("2026-11-28.md", "# two\n");
        desktop.sync(server.url());
        const int writes = server.writes;

        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);

        QCOMPARE(server.writes, writes);
        QCOMPARE(server.lists, 2);
    }

    void anOlderWorkerSaysToDeployAgain() {
        FakeSyncServer server("secret");
        server.servesJournal = false;
        Device desktop;
        desktop.write("2026-11-28.md", "# day\n");

        const SyncResult result = desktop.sync(server.url());

        QCOMPARE(result.outcome, SyncOutcome::Failed);
        QVERIFY(result.message.contains("deploy the Worker"));
    }
};

QTEST_GUILESS_MAIN(TestJournalSync)
#include "tst_journalsync.moc"
