#include "timermodel.h"

#include <QAbstractItemModelTester>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using topdo::TimerModel;

namespace {

QDateTime at(int hour, int minute) { return {QDate(2026, 11, 28), QTime(hour, minute)}; }

QByteArray readFile(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

struct Fixture {
    explicit Fixture(const QByteArray &text, const QDateTime &now = at(15, 34)) {
        path = dir.filePath("time.txt");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            qFatal("cannot write %s", qPrintable(path));
        }
        file.write(text);
        file.close();
        model.setNow(now);
        model.setPath(path);
        model.setDay("2026-11-28");
    }

    [[nodiscard]] QVariant role(int row, TimerModel::Role role) const {
        return model.data(model.index(row), role);
    }

    QTemporaryDir dir;
    QString path;
    TimerModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
};

// The example in docs/design/timer.md.
QByteArray example() {
    return "2026-11-28 09:30-11:05 +AidWalk\n"
           "2026-11-28 11:20-12:00 +topdo sync bug\n"
           "2026-11-28 13:00-13:45 +AidWalk reading group\n"
           "2026-11-28 14:10- +AidWalk\n";
}

} // namespace

class TestTimerModel : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // The model falls back on the user's todo folder; in tests that goes to a folder of Qt's.
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void showsTheRunningSession() {
        const Fixture fixture(example());

        QVERIFY(fixture.model.running());
        QCOMPARE(fixture.model.runningProject(), QString("AidWalk"));
        QCOMPARE(fixture.model.runningSince(), QString("14:10"));
        QCOMPARE(fixture.model.runningMinutes(), 84);
        QVERIFY(!fixture.model.overdue());
        QVERIFY(fixture.model.runs("AidWalk"));
        QVERIFY(!fixture.model.runs("AidWalk", "other note"));
    }

    void offersToStopWhereTheUserLeft() {
        Fixture fixture("2026-11-28 09:00- +AidWalk\n", at(12, 40));
        QCOMPARE(fixture.model.awaySince(), QString()); // without ActivityWatch, no offer

        fixture.model.setActivity(QVariantList{QVariantMap{{"end", at(12, 10)}}});
        QCOMPARE(fixture.model.awaySince(), QString("12:10"));
        fixture.model.stopAtAway();

        QCOMPARE(readFile(fixture.path), QByteArray("2026-11-28 09:00-12:10 +AidWalk\n"));
        QCOMPARE(fixture.model.awaySince(), QString());
    }

    void isOverdueAfterFourHours() {
        const Fixture fixture("2026-11-28 11:34- +AidWalk\n");

        QCOMPARE(fixture.model.runningMinutes(), 240);
        QVERIFY(fixture.model.overdue());
    }

    void listsTheShownDay() {
        Fixture fixture(example() + "2026-11-27 23:00-24:00 +Yesterday\n");

        QCOMPARE(fixture.model.rowCount(), 4);
        QCOMPARE(fixture.role(1, TimerModel::ProjectRole).toString(), QString("topdo"));
        QCOMPARE(fixture.role(1, TimerModel::NoteRole).toString(), QString("sync bug"));
        QCOMPARE(fixture.role(1, TimerModel::StartRole).toInt(), 680);
        QCOMPARE(fixture.role(1, TimerModel::MinutesRole).toInt(), 40);
        QCOMPARE(fixture.role(1, TimerModel::LineRole).toString(),
                 QString("11:20-12:00 +topdo sync bug"));
        QCOMPARE(fixture.role(3, TimerModel::EndRole).toInt(), 934);
        QVERIFY(fixture.role(3, TimerModel::RunningRole).toBool());
        QCOMPARE(fixture.model.dayMinutes(), 95 + 40 + 45 + 84);

        fixture.model.setDay("2026-11-27");

        QCOMPARE(fixture.model.rowCount(), 1);
        QCOMPARE(fixture.role(0, TimerModel::NumberRole).toInt(), 5);
    }

    void sumsTheDayPerProject() {
        const Fixture fixture(example());

        const QVariantList projects = fixture.model.dayProjects();

        QCOMPARE(projects.size(), 2);
        QCOMPARE(projects.at(0).toMap().value("project").toString(), QString("AidWalk"));
        QCOMPARE(projects.at(0).toMap().value("minutes").toInt(), 95 + 45 + 84);
    }

    void sumsEachProject() {
        const Fixture fixture(example() + "2026-11-23 10:00-12:00 +topdo\n" // Monday
                              + "2026-11-20 10:00-11:00 +topdo last week\n");

        const QVariantMap topdo = fixture.model.projectTimes().value("topdo").toMap();

        QCOMPARE(topdo.value("today").toInt(), 40);
        QCOMPARE(topdo.value("week").toInt(), 160);
        QCOMPARE(topdo.value("all").toInt(), 220);
        const QVariantList weeks = topdo.value("weeks").toList();
        QCOMPARE(weeks.size(), 8);
        QCOMPARE(weeks.at(7).toInt(), 160);
        QCOMPARE(weeks.at(6).toInt(), 60);
        const QVariantList recent = topdo.value("recent").toList();
        QCOMPARE(recent.size(), 3);
        QCOMPARE(recent.at(0).toMap().value("note").toString(), QString("sync bug"));
        QCOMPARE(recent.at(2).toMap().value("start").toString(), QString("10:00"));
        QCOMPARE(recent.at(2).toMap().value("minutes").toInt(), 60);
        const QVariantMap aidWalk = fixture.model.projectTimes().value("AidWalk").toMap();
        QCOMPARE(aidWalk.value("recent").toList().at(0).toMap().value("end").toString(), QString());
        QVERIFY(!fixture.model.projectTimes().contains("Other"));
    }

    // Regression: an area that shares a project's name counted among its sessions.
    void anAreaOfTheSameNameIsNotTheProjects() {
        const Fixture fixture("2026-11-25 10:00-11:00 +rest\n2026-11-26 10:00-11:00 +rest\n"
                              "2026-11-27 10:00-11:00 +rest\n2026-11-28 09:00-09:30 +rest\n"
                              "2026-11-28 13:00-14:00 @rest nap\n");

        const QVariantMap rest = fixture.model.projectTimes().value("rest").toMap();

        QCOMPARE(rest.value("today").toInt(), 30);
        const QVariantList recent = rest.value("recent").toList();
        QCOMPARE(recent.size(), 3);
        QCOMPARE(recent.at(0).toMap().value("start").toString(), QString("09:00"));
    }

    void startsAndStops() {
        Fixture fixture(example());

        fixture.model.toggle("topdo", "review");
        QCOMPARE(fixture.model.runningProject(), QString("topdo"));
        QVERIFY(readFile(fixture.path)
                    .contains("2026-11-28 14:10-15:34 +AidWalk\n"
                              "2026-11-28 15:34- +topdo review\n"));

        fixture.model.setNow(at(16, 0));
        fixture.model.toggle("topdo", "review");
        QVERIFY(!fixture.model.running());
        QVERIFY(readFile(fixture.path).endsWith("2026-11-28 15:34-16:00 +topdo review\n"));
    }

    void addsChangesRemovesAndUndoes() {
        Fixture fixture("2026-11-28 09:30-11:05 +AidWalk\n");

        QVERIFY(fixture.model.add("13:00-13:45 +topdo"));
        QVERIFY(!fixture.model.add("13:00 +topdo"));
        QVERIFY(fixture.model.change(1, "9:00-11:05 +AidWalk reading"));
        fixture.model.remove(2);
        QCOMPARE(readFile(fixture.path), QByteArray("2026-11-28 09:00-11:05 +AidWalk reading\n"));
        fixture.model.undo();

        QCOMPARE(readFile(fixture.path),
                 QByteArray("2026-11-28 09:00-11:05 +AidWalk reading\n"
                            "2026-11-28 13:00-13:45 +topdo\n"));
    }

    void marksSessionsOverEachOther() {
        const Fixture fixture("2026-11-28 09:00-10:00 +A\n"
                              "2026-11-28 09:30-10:30 +B\n"
                              "2026-11-28 11:00-12:00 +C\n");

        QVERIFY(fixture.role(0, TimerModel::OverlapsRole).toBool());
        QVERIFY(fixture.role(1, TimerModel::OverlapsRole).toBool());
        QVERIFY(!fixture.role(2, TimerModel::OverlapsRole).toBool());
    }

    void listsUnreadableLines() {
        const Fixture fixture("notes\n2026-11-28 09:00-10:00 +A\n");

        QCOMPARE(fixture.model.unreadable(), QStringList{"notes"});
    }
};

QTEST_GUILESS_MAIN(TestTimerModel)
#include "tst_timermodel.moc"
