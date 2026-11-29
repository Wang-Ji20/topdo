#include "fakesyncserver.h"
#include "sync.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using topdo::Sync;
using topdo::test::FakeSyncServer;

namespace {

void writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qFatal("cannot write %s", qPrintable(path));
    }
    file.write(bytes);
}

// Waits until the sync object reaches `state`.
bool reaches(const Sync &sync, const QString &state) {
    return QTest::qWaitFor([&] { return sync.state() == state; }, 10000);
}

} // namespace

// The widget's sync: it follows topdo.conf, syncs at start and again after the file changes.
class TestSyncObject : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void init() {
        qputenv("XDG_CONFIG_HOME", m_home.filePath("config").toUtf8());
        qputenv("XDG_STATE_HOME", m_home.filePath("state").toUtf8());
        QDir().mkpath(m_home.filePath("config/topdo"));
    }

    void doesNothingWithoutAServer() {
        writeFile(m_home.filePath("config/topdo/topdo.conf"), "theme=paper\n");
        Sync sync;
        sync.setPath(m_home.filePath("todo.txt"));
        QCOMPARE(sync.state(), "off");
    }

    void syncsAtStartAndAfterEdits() {
        FakeSyncServer server("secret");
        writeFile(m_home.filePath("config/topdo/topdo.conf"),
                  "sync=" + server.url().toEncoded() + "\n");
        writeFile(m_home.filePath("config/topdo/token"), "secret\n");
        const QString todoFile = m_home.filePath("todo/todo.txt");
        QDir().mkpath(m_home.filePath("todo"));
        writeFile(todoFile, "Buy milk\n");

        Sync sync;
        sync.setPath(todoFile);
        QVERIFY(reaches(sync, "synced"));
        QCOMPARE(server.content, QByteArray("Buy milk\n"));

        writeFile(todoFile, "Buy milk\nCall the bank\n");
        QVERIFY(
            QTest::qWaitFor([&] { return server.content == "Buy milk\nCall the bank\n"; }, 10000));
    }

    void syncsTheJournalFolderAtStartAndAfterAnEdit() {
        FakeSyncServer server("secret");
        writeFile(m_home.filePath("config/topdo/topdo.conf"),
                  "sync=" + server.url().toEncoded() + "\n");
        writeFile(m_home.filePath("config/topdo/token"), "secret\n");
        const QString journal = m_home.filePath("todo/journal");
        QDir().mkpath(journal);
        writeFile(journal + "/2026-11-27.md", "# 27\n");

        Sync sync;
        sync.setJournal(true);
        sync.setPath(journal);
        QVERIFY(reaches(sync, "synced"));
        QCOMPARE(server.fileAt("/journal/2026-11-27.md"), QByteArray("# 27\n"));

        writeFile(journal + "/2026-11-28.md", "# 28\n");
        QVERIFY(QTest::qWaitFor(
            [&] { return server.fileAt("/journal/2026-11-28.md") == QByteArray("# 28\n"); },
            10000));
    }

    void reportsAnUnreachableServer() {
        writeFile(m_home.filePath("config/topdo/topdo.conf"), "sync=http://127.0.0.1:1\n");
        writeFile(m_home.filePath("config/topdo/token"), "secret\n");
        Sync sync;
        sync.setPath(m_home.filePath("todo.txt"));
        QVERIFY(reaches(sync, "offline"));
        QVERIFY(!sync.message().isEmpty());
    }

  private:
    QTemporaryDir m_home;
};

QTEST_GUILESS_MAIN(TestSyncObject)
#include "tst_syncobject.moc"
