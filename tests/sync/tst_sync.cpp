#include "fakesyncserver.h"
#include "syncclient.h"
#include "syncstate.h"

#include <QFile>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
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

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// One device: its own todo file and state folder, syncing with `server`.
struct Device {
    QTemporaryDir dir;
    QString todoFile = dir.filePath("todo.txt"); // or, set by a test, ddl.txt

    [[nodiscard]] topdo::SyncSettings settings(const QUrl &server,
                                               const QString &token = "secret") const {
        return {
            .server = server,
            .token = token,
            .file = todoFile,
            .stateDir = dir.filePath("state"),
        };
    }

    [[nodiscard]] SyncResult sync(const QUrl &server, const QString &token = "secret") const {
        SyncClient client(settings(server, token));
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

// The todos of the concurrency test are "task 1", "task 2", ...; ticking and editing keep the name.
QString taskOf(const QString &line) {
    static const QRegularExpression task(QStringLiteral(R"(task \d+)"));
    return task.match(line).captured();
}

// What the devices did to the todos, to check the merged list against.
struct History {
    int created = 0;
    QSet<QString> removed;
    QHash<QString, QSet<int>> touchedBy; // the devices that created, ticked or edited a todo
};

// One random edit of a device's file: add, tick, edit or remove a todo.
void editRandomly(Device &device, int index, History &history, QRandomGenerator &random) {
    QStringList lines = QString::fromUtf8(device.text()).split(u'\n', Qt::SkipEmptyParts);
    const int kind = lines.isEmpty() ? 0 : random.bounded(4);
    if (kind == 0) {
        const QString task = QStringLiteral("task %1").arg(++history.created);
        lines.insert(random.bounded(static_cast<int>(lines.size()) + 1), task);
        history.touchedBy[task].insert(index);
    } else {
        const int at = random.bounded(static_cast<int>(lines.size()));
        const QString task = taskOf(lines.at(at));
        if (kind == 1 && !lines.at(at).startsWith(u"x ")) {
            lines[at] = u"x 2026-11-30 " + lines.at(at);
        } else if (kind == 2) {
            lines[at] += u" more";
        } else {
            lines.removeAt(at);
            history.removed.insert(task);
        }
        history.touchedBy[task].insert(index);
    }
    device.edit(lines.isEmpty() ? QByteArray() : (lines.join(u'\n') + u'\n').toUtf8());
}

// Starts a sync on every client at once and waits for all of them.
QList<SyncResult> syncAtOnce(const QList<SyncClient *> &clients) {
    QList<SyncResult> results;
    for (SyncClient *client : clients) {
        QObject::connect(client,
                         &SyncClient::finished,
                         client,
                         [&results](const SyncResult &result) { results.append(result); });
    }
    for (SyncClient *client : clients) {
        client->sync();
    }
    if (!QTest::qWaitFor([&] { return results.size() == clients.size(); }, 10000)) {
        qFatal("the syncs didn't finish");
    }
    return results;
}

// Checks the converged list against what the devices did: every todo that nobody removed is
// there, and a todo that one device alone created and changed is there exactly once.
void checkNothingLost(const QByteArray &text, const History &history, const QByteArray &where) {
    QHash<QString, int> count;
    for (const QString &line : QString::fromUtf8(text).split(u'\n', Qt::SkipEmptyParts)) {
        ++count[taskOf(line)];
    }
    for (int i = 1; i <= history.created; ++i) {
        const QString task = QStringLiteral("task %1").arg(i);
        const QByteArray what = where + ", " + task.toUtf8() + " in\n" + text;
        if (history.removed.contains(task)) {
            continue; // a removal may lose to an edit on another device, as merge3() decides
        }
        QVERIFY2(count.value(task) >= 1, what.constData());
        if (history.touchedBy.value(task).size() == 1) {
            QVERIFY2(count.value(task) == 1, what.constData());
        }
    }
}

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
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(phone.sync(server.url()).outcome, SyncOutcome::Synced);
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
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(server.writes, 1);
    }

    void mergesAgainWhenAnotherDeviceWritesFirst() {
        FakeSyncServer server("secret");
        Device desktop;
        desktop.edit("Buy milk\n");
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        desktop.edit("Buy milk\nFrom the desktop\n");
        server.beforeWrite = [&server] { server.store("Buy milk\nFrom the phone\n"); };
        QCOMPARE(desktop.sync(server.url()).outcome, SyncOutcome::Synced);
        QCOMPARE(desktop.text(), QByteArray("Buy milk\nFrom the desktop\nFrom the phone\n"));
        QCOMPARE(server.content, desktop.text());
    }

    // Three devices edit and sync at once, round after round; one of them sometimes runs two syncs
    // at once (the widget and `topdo sync`), and a device sometimes edits while a write is on its
    // way. Once they sync in turn, all hold the same list, and no todo is lost or doubled.
    void concurrentEditsLoseNothing() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int run = 0; run < 10; ++run) {
            const QByteArray where = QStringLiteral("seed %1, run %2").arg(seed).arg(run).toUtf8();
            FakeSyncServer server("secret");
            std::array<Device, 3> devices;
            History history;
            for (int round = 0; round < 8; ++round) {
                for (int index = 0; index < 3; ++index) {
                    for (int edits = random.bounded(3); edits > 0; --edits) {
                        editRandomly(devices.at(index), index, history, random);
                    }
                }
                if (random.bounded(2) == 0) {
                    const int index = random.bounded(3);
                    server.beforeWrite = [&, index] {
                        editRandomly(devices.at(index), index, history, random);
                    };
                }
                std::vector<std::unique_ptr<SyncClient>> owned;
                QList<SyncClient *> clients;
                const int widgetAndCli = random.bounded(2) == 0 ? 2 : 1;
                for (int index = 0; index < 3; ++index) {
                    for (int twice = index == 0 ? widgetAndCli : 1; twice > 0; --twice) {
                        owned.push_back(
                            std::make_unique<SyncClient>(devices.at(index).settings(server.url())));
                        clients.append(owned.back().get());
                    }
                }
                for (const SyncResult &result : syncAtOnce(clients)) {
                    // Three refusals in a row are possible with four syncs at once; the next
                    // round tries again.
                    QVERIFY2(result.outcome == SyncOutcome::Synced ||
                                 result.message.contains("412"),
                             qPrintable(where + ": " + result.message.toUtf8()));
                }
                server.beforeWrite = nullptr;
            }
            for (int pass = 0; pass < 2; ++pass) {
                for (Device &device : devices) {
                    QCOMPARE(device.sync(server.url()).outcome, SyncOutcome::Synced);
                }
            }
            for (const Device &device : devices) {
                QCOMPARE(device.text(), server.content.value_or(QByteArray()));
            }
            checkNothingLost(server.content.value_or(QByteArray()), history, where);
            if (QTest::currentTestFailed()) {
                return;
            }
        }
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
