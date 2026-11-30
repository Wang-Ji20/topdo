#include "wrapupmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using topdo::WrapUpModel;

namespace {

QDateTime at(int day, int hour, int minute = 0) {
    return {QDate(2026, 11, day), QTime(hour, minute)};
}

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

QVariantMap block(const QString &app, const QDateTime &start, const QDateTime &end) {
    return {{"app", app}, {"title", app + " window"}, {"start", start}, {"end", end}};
}

struct Fixture {
    explicit Fixture(const QByteArray &time = {}) {
        const QString config = dir.filePath("topdo.conf");
        writeFile(config,
                  "wrapup=21:30\nareas=body rest drift\nquestions=Best?|Surprise?\n"
                  "tomorrow=Tomorrow\n");
        timePath = dir.filePath("time.txt");
        writeFile(timePath, time);
        model.setConfigFile(config);
        model.setWrappedPath(dir.filePath("state/wrapup"));
        model.setNow(at(28, 23, 0));
        model.setTimePath(timePath);
        model.setShown("2026-11-28");
        model.setProjects({"AidWalk", "topdo"});
        model.setJournalDir(dir.filePath("journal"));
    }

    [[nodiscard]] QString journalFile() const {
        return QString::fromUtf8(readFile(dir.filePath("journal/2026-11-28.md")));
    }

    [[nodiscard]] QString time() const { return QString::fromUtf8(readFile(timePath)); }

    [[nodiscard]] QVariantMap piece(int index) const { return model.pieces().at(index).toMap(); }

    QTemporaryDir dir;
    QString timePath;
    WrapUpModel model;
};

// A day at the computer from 9 to 11 (overlapping Edge and VSCode), away until 12, and Okular
// until 12:30. Waking day 08:00-23:00 adds away 8-9 and 12:30-23.
QVariantList aDay() {
    return {
        block("Edge", at(28, 9), at(28, 10, 15)),
        block("VSCode", at(28, 10), at(28, 11)),
        block("Okular", at(28, 12), at(28, 12, 30)),
    };
}

} // namespace

class TestWrapUpModel : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void offersWrapUpFromTheConfiguredTime() {
        Fixture fixture;
        fixture.model.setNow(at(28, 21, 29));
        QVERIFY(!fixture.model.night());
        QVERIFY(!fixture.model.offered());

        fixture.model.setNow(at(28, 21, 30));

        QVERIFY(fixture.model.night());
        QVERIFY(fixture.model.offered());
        QCOMPARE(fixture.model.day(), QString("2026-11-28"));
    }

    void afterMidnightItLooksBackOnTheEvening() {
        Fixture fixture;
        fixture.model.setNow(at(29, 1, 0));

        QVERIFY(fixture.model.night());
        QCOMPARE(fixture.model.day(), QString("2026-11-28"));
    }

    void aWrappedUpDayIsNoLongerOffered() {
        Fixture fixture;
        fixture.model.setNow(at(29, 1, 0));

        fixture.model.markWrappedUp("2026-11-28");

        QVERIFY(fixture.model.wrappedUp());
        QVERIFY(!fixture.model.offered());
        QVERIFY(fixture.model.isWrappedUp("2026-11-27"));
        QVERIFY(!fixture.model.isWrappedUp("2026-11-29"));
        WrapUpModel again;
        again.setWrappedPath(fixture.dir.filePath("state/wrapup"));
        QVERIFY(again.isWrappedUp("2026-11-28"));
    }

    void theTraysAreTheProjectsThenTheAreas() {
        Fixture fixture;
        const QVariantList trays = fixture.model.trays();

        QCOMPARE(trays.size(), 5);
        QCOMPARE(trays.at(0).toMap().value("key"), QString("1"));
        QCOMPARE(trays.at(2).toMap().value("name"), QString("body"));
        QCOMPARE(trays.at(2).toMap().value("key"), QString("A"));
        QCOMPARE(trays.at(4).toMap().value("key"), QString("D"));
    }

    void sortingAPieceWritesASession() {
        Fixture fixture;
        fixture.model.setBlocks(aDay());
        QCOMPARE(fixture.model.pieces().size(), 5); // away 8-9, 9-11, away 11-12, 12-12:30, away 23

        QVERIFY(fixture.model.sort({1}, 0));
        QVERIFY(fixture.model.sort({2}, 2));

        QCOMPARE(fixture.time(),
                 QString("2026-11-28 09:00-11:00 +AidWalk\n2026-11-28 11:00-12:00 @body\n"));
        QCOMPARE(fixture.piece(1).value("kind"), QString("session"));
        QCOMPARE(fixture.piece(1).value("tray"), QString("AidWalk"));
        QCOMPARE(fixture.piece(2).value("area"), true);
        QCOMPARE(fixture.model.sortedMinutes(), 180);
        QCOMPARE(fixture.model.dayMinutes(), 15 * 60);
        QCOMPARE(fixture.model.longest().value("name"), QString("AidWalk"));
        const QVariantMap aidWalk = fixture.model.trays().at(0).toMap();
        QCOMPARE(aidWalk.value("minutes"), 120);
        QCOMPARE(aidWalk.value("fill").toDouble(), 120.0 / (15 * 60));
        QCOMPARE(fixture.model.trays().at(1).toMap().value("fill").toDouble(), 0.0);
    }

    void shiftSortsSeveralPiecesAtOnce() {
        Fixture fixture;
        fixture.model.setBlocks(aDay());

        QVERIFY(fixture.model.sort({2, 3}, 4));

        QCOMPARE(fixture.time(), QString("2026-11-28 11:00-12:30 @drift\n"));
        QVERIFY(fixture.model.undo());
        QCOMPARE(fixture.time(), QString());
    }

    void sortingASessionAgainChangesOnlyItsTray() {
        Fixture fixture("2026-11-28 09:00-11:00 +AidWalk reading\n");
        fixture.model.setBlocks(aDay());

        QVERIFY(fixture.model.sort({1}, 3));

        QCOMPARE(fixture.time(), QString("2026-11-28 09:00-11:00 @rest reading\n"));
        QVERIFY(fixture.model.undo());
        QCOMPARE(fixture.time(), QString("2026-11-28 09:00-11:00 +AidWalk reading\n"));
    }

    void unsortingRemovesTheSessionAndUndoBringsItBack() {
        Fixture fixture("2026-11-28 07:00-08:00 +topdo\n2026-11-28 09:00-11:00 +AidWalk\n");
        fixture.model.setBlocks(aDay());

        QVERIFY(fixture.model.unsort(2));
        QVERIFY(!fixture.model.unsort(2)); // now an active piece: nothing to remove

        QCOMPARE(fixture.time(), QString("2026-11-28 07:00-08:00 +topdo\n"));
        QVERIFY(fixture.model.undo());
        QCOMPARE(fixture.time(),
                 QString("2026-11-28 07:00-08:00 +topdo\n2026-11-28 09:00-11:00 +AidWalk\n"));
        QVERIFY(!fixture.model.undo());
    }

    void splitCutsAPieceWhereItsBlocksStart() {
        Fixture fixture;
        fixture.model.setBlocks(aDay());

        QVERIFY(fixture.model.split(1));

        QCOMPARE(fixture.piece(1).value("end"), 10 * 60);
        QCOMPARE(fixture.piece(2).value("start"), 10 * 60);
        QCOMPARE(fixture.piece(2).value("apps"), (QStringList{"Edge", "VSCode"}));
        QVERIFY(fixture.model.undo());
        QCOMPARE(fixture.piece(1).value("end"), 11 * 60);
    }

    void splitHalvesAwayPiecesAndSplitsSortedSessions() {
        Fixture fixture("2026-11-28 09:00-11:00 +AidWalk notes\n");
        fixture.model.setBlocks(aDay());

        // Piece 0 is away 08:00-09:00: X cuts it at 08:30.
        QVERIFY(fixture.model.split(0));
        QCOMPARE(fixture.piece(0).value("end"), (8 * 60) + 30);
        QCOMPARE(fixture.piece(1).value("start"), (8 * 60) + 30);

        // Split the sorted 09:00-11:00 session at 10:15.
        QVERIFY(fixture.model.splitAt((10 * 60) + 15));
        QCOMPARE(fixture.time(),
                 QString("2026-11-28 09:00-10:15 +AidWalk notes\n"
                         "2026-11-28 10:15-11:00 +AidWalk notes\n"));
        QVERIFY(fixture.model.undo());
        QCOMPARE(fixture.time(), QString("2026-11-28 09:00-11:00 +AidWalk notes\n"));
    }

    void sumsCompareWithTheWeekBefore() {
        Fixture fixture("2026-11-21 09:00-16:00 +AidWalk\n2026-11-28 09:00-10:00 +AidWalk\n"
                        "2026-11-28 19:00-20:00 @body\n");

        const QVariantList sums = fixture.model.sums();

        QCOMPARE(sums.size(), 2);
        QCOMPARE(sums.at(0).toMap().value("name"), QString("AidWalk"));
        QCOMPARE(sums.at(0).toMap().value("minutes"), 60);
        QCOMPARE(sums.at(0).toMap().value("average"), 60); // 7 hours over the 7 days before
        QCOMPARE(sums.at(1).toMap().value("area"), true);
    }

    void anEditElsewhereShowsUp() {
        Fixture fixture;
        fixture.model.setBlocks(aDay());

        writeFile(fixture.timePath, "2026-11-28 09:00-11:00 +topdo\n");

        QTRY_COMPARE(fixture.piece(1).value("tray"), QString("topdo"));
    }

    void theJournalOffersTheDaysQuestion() {
        Fixture fixture;

        // 2026-11-28 is day 20785: an odd day takes the second question.
        QCOMPARE(fixture.model.question(), QString("Surprise?"));
        QCOMPARE(fixture.model.journal(), QString("# 2026-11-28 Saturday\n\n## Surprise?\n\n"));
        QVERIFY(fixture.model.saveJournal(fixture.model.journal()));
        QVERIFY2(!QFile::exists(fixture.dir.filePath("journal/2026-11-28.md")), "nothing typed");
    }

    void writesTheJournalAndTheThingForTomorrow() {
        Fixture fixture;
        const QString typed = fixture.model.journal() + "The ablation ran.\n";

        QVERIFY(fixture.model.saveJournal(typed));
        QVERIFY(fixture.model.addTomorrow(" Write the discussion ", typed));

        QCOMPARE(fixture.journalFile(),
                 QString("# 2026-11-28 Saturday\n\n## Surprise?\n\nThe ablation ran.\n\n"
                         "## Tomorrow\n\nWrite the discussion\n\n"));
        QCOMPARE(fixture.model.journal(), fixture.journalFile());
    }

    void aJournalEditedInAnEditorMeanwhileKeepsBoth() {
        Fixture fixture;
        writeFile(fixture.dir.filePath("journal/2026-11-28.md"), "# mine\n");
        fixture.model.setShown("2026-11-27");
        fixture.model.setShown("2026-11-28"); // reads it
        const QString typed = fixture.model.journal() + "from the panel\n";
        writeFile(fixture.dir.filePath("journal/2026-11-28.md"), "# mine\nfrom the editor\n");

        QVERIFY(fixture.model.saveJournal(typed));

        QVERIFY(fixture.journalFile().contains("from the panel"));
        QVERIFY(fixture.journalFile().contains("from the editor"));
    }

    void anEarlierDayLeavesTheLaterOneWrappedUp() {
        Fixture fixture;
        fixture.model.markWrappedUp("2026-11-28");

        fixture.model.markWrappedUp("2026-11-26");

        QVERIFY(fixture.model.isWrappedUp("2026-11-28"));
    }
};

QTEST_GUILESS_MAIN(TestWrapUpModel)
#include "tst_wrapupmodel.moc"
