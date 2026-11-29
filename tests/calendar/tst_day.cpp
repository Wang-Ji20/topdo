#include "day.h"

#include <QRandomGenerator>
#include <QTest>
#include <QTimeZone>

using topdo::Busy;
using topdo::Event;
using topdo::Stretch;

namespace {

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

Busy busy(double from, double to) { return {.from = from, .to = to}; }

Stretch shown(int from, int to) { return {.from = from, .to = to, .free = false}; }

Stretch freeBand(int from, int to) { return {.from = from, .to = to, .free = true}; }

// Up to 6 random intervals of the day, some of no length.
QList<Busy> randomBusy(QRandomGenerator &random) {
    QList<Busy> intervals;
    const int count = random.bounded(7);
    for (int i = 0; i < count; ++i) {
        const double from = random.bounded(24.0);
        const double length = random.bounded(4) == 0 ? 0 : random.bounded(5.0);
        intervals.append(busy(from, std::min(24.0, from + length)));
    }
    return intervals;
}

// Why the stretches break a rule of foldedTimeline() for `busy`, or empty.
QString brokenRule(const QList<Stretch> &stretches, const QList<Busy> &busy) {
    if (stretches.isEmpty() || stretches.first().from > 8 || stretches.last().to < 22) {
        return QStringLiteral("doesn't cover 08 to 22");
    }
    for (qsizetype i = 0; i < stretches.size(); ++i) {
        const Stretch &stretch = stretches.at(i);
        if (i > 0 &&
            (stretch.from != stretches.at(i - 1).to || stretch.free == stretches.at(i - 1).free)) {
            return QStringLiteral("stretch %1 doesn't follow on from a different kind").arg(i);
        }
        if (stretch.free && stretch.to - stretch.from < 2) {
            return QStringLiteral("free stretch %1 is shorter than 2 hours").arg(i);
        }
        for (const Busy &interval : busy) {
            // An interval of no length is a point: it lies in the stretch whose hours hold it.
            const bool point = interval.to <= interval.from;
            const bool inside = point ? stretch.from <= interval.from && interval.from < stretch.to
                                      : interval.from < stretch.to && interval.to > stretch.from;
            if (inside && stretch.free) {
                return QStringLiteral("free stretch %1 holds a busy interval").arg(i);
            }
            if (interval.from < stretches.first().from || interval.to > stretches.last().to) {
                return QStringLiteral("a busy interval is outside the timeline");
            }
        }
    }
    return {};
}

QDateTime at(int hour, int minute = 0) { return {QDate(2026, 11, 21), QTime(hour, minute)}; }

Event makeEvent(const QString &title, const QDateTime &start, const QDateTime &end, bool allDay) {
    Event event;
    event.title = title;
    event.start = start;
    event.end = end;
    event.allDay = allDay;
    return event;
}

Event timed(const QString &title, int fromHour, int fromMinute, int toHour, int toMinute) {
    return makeEvent(title, at(fromHour, fromMinute), at(toHour, toMinute), false);
}

Event allDay(const QString &title) { return makeEvent(title, at(0), at(0).addDays(1), true); }

} // namespace

class TestDay : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void knowsWhichDayAnEventHappensOn_data() {
        QTest::addColumn<QDateTime>("start");
        QTest::addColumn<QDateTime>("end");
        QTest::addColumn<bool>("allDay");
        QTest::addColumn<bool>("today");

        QTest::newRow("during the day") << at(9) << at(10) << false << true;
        QTest::newRow("ends at midnight before") << at(20).addDays(-1) << at(0) << false << false;
        QTest::newRow("starts at midnight after")
            << at(0).addDays(1) << at(1).addDays(1) << false << false;
        QTest::newRow("over midnight") << at(23).addDays(-1) << at(1) << false << true;
        QTest::newRow("no length") << at(9) << at(9) << false << true;
        QTest::newRow("all day today") << at(0) << at(0) << true << true;
        QTest::newRow("all day yesterday")
            << at(0).addDays(-1) << at(0).addDays(-1) << true << false;
        QTest::newRow("all day, several") << at(0).addDays(-1) << at(0).addDays(1) << true << true;
    }

    void knowsWhichDayAnEventHappensOn() {
        QFETCH(QDateTime, start);
        QFETCH(QDateTime, end);
        QFETCH(bool, allDay);
        QFETCH(bool, today);
        QCOMPARE(topdo::happensOn(makeEvent("x", start, end, allDay), QDate(2026, 11, 21)), today);
    }

    void sortsAllDayFirstThenByStart() {
        const QList<Event> sorted = topdo::sortedDay({
            timed("Review", 15, 0, 15, 30),
            allDay("Holiday"),
            timed("Standup", 9, 30, 10, 0),
            timed("Short", 9, 30, 9, 45),
        });

        QStringList titles;
        for (const Event &event : sorted) {
            titles.append(event.title);
        }
        QCOMPARE(titles, (QStringList{"Holiday", "Short", "Standup", "Review"}));
    }

    void picksTheNextEvent_data() {
        QTest::addColumn<QDateTime>("now");
        QTest::addColumn<int>("next"); // -1: none

        QTest::newRow("before all") << at(8) << 1;
        QTest::newRow("during one") << at(9, 45) << 1;
        QTest::newRow("at its end, the next") << at(10) << 2;
        QTest::newRow("after all") << at(16) << -1;
    }

    void picksTheNextEvent() {
        QFETCH(QDateTime, now);
        QFETCH(int, next);
        const QList<Event> events = {
            allDay("Holiday"),
            timed("Standup", 9, 30, 10, 0),
            timed("Review", 15, 0, 15, 30),
        };

        QCOMPARE(topdo::nextEvent(events, now).value_or(-1), static_cast<qsizetype>(next));
    }

    void isNearWithinThreeHours_data() {
        QTest::addColumn<QDateTime>("now");
        QTest::addColumn<bool>("near");

        QTest::newRow("3 h 1 min before") << at(11, 59) << false;
        QTest::newRow("2 h 59 min before") << at(12, 1) << true;
        QTest::newRow("exactly 3 h before") << at(12) << true;
        QTest::newRow("under way") << at(15, 10) << true;
        QTest::newRow("at its end") << at(15, 30) << false;
    }

    void isNearWithinThreeHours() {
        QFETCH(QDateTime, now);
        QFETCH(bool, near);

        QCOMPARE(topdo::isNear(timed("Review", 15, 0, 15, 30), now), near);
    }

    void countsDown_data() {
        QTest::addColumn<QDateTime>("now");
        QTest::addColumn<QString>("text");

        QTest::newRow("minutes") << at(14, 32) << "in 28 min";
        QTest::newRow("seconds round up") << at(14, 59).addSecs(30) << "in 1 min";
        QTest::newRow("hours") << at(13) << "in 2 h";
        QTest::newRow("hours and minutes") << at(12, 55) << "in 2 h 5 min";
        QTest::newRow("started") << at(15, 10) << "now, until 15:30";
    }

    void countsDown() {
        QFETCH(QDateTime, now);
        QFETCH(QString, text);

        QCOMPARE(topdo::countdown(timed("Review", 15, 0, 15, 30), now), text);
    }

    void foldsEmptyHours_data() {
        QTest::addColumn<QList<Busy>>("busy");
        QTest::addColumn<QList<Stretch>>("stretches");

        QTest::newRow("nothing: one free band") << QList<Busy>{} << QList{freeBand(8, 22)};
        QTest::newRow("the design's example")
            << QList{busy(8, 10), busy(13, 15), busy(16, 17)}
            << QList{shown(8, 10), freeBand(10, 13), shown(13, 17), freeBand(17, 22)};
        QTest::newRow("widens to an early start and now late")
            << QList{busy(6.5, 7.5), busy(23.2, 23.2)}
            << QList{shown(6, 8), freeBand(8, 23), shown(23, 24)};
        QTest::newRow("an event ending on the hour leaves the next hour empty")
            << QList{busy(9, 10), busy(11, 12)} << QList{shown(8, 12), freeBand(12, 22)};
    }

    void foldsEmptyHours() {
        QFETCH(QList<Busy>, busy);
        QFETCH(QList<Stretch>, stretches);

        QCOMPARE(topdo::foldedTimeline(busy), stretches);
    }

    void foldedTimelineKeepsItsRules() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const QList<Busy> busy = randomBusy(random);
            const QString broken = brokenRule(topdo::foldedTimeline(busy), busy);
            QVERIFY2(
                broken.isEmpty(),
                qPrintable(QStringLiteral("seed %1, case %2: %3").arg(seed).arg(i).arg(broken)));
        }
    }

    void laysOutTheMonthFromMonday() {
        const QList<QDate> days = topdo::monthGrid(QDate(2026, 11, 26));
        QCOMPARE(days.size(), 42);
        QCOMPARE(days.first(), QDate(2026, 10, 26)); // 1 November 2026 is a Sunday
        QCOMPARE(days.at(6), QDate(2026, 11, 1));
        QCOMPARE(days.last(), QDate(2026, 12, 6));
    }

    void cutsAnIntervalToTheDay() {
        const Busy busy = topdo::busyOn(at(22).addDays(-1), at(1, 30), QDate(2026, 11, 21));
        QCOMPARE(busy.from, 0.0);
        QCOMPARE(busy.to, 1.5);
    }

    // The phone's calendar (CalendarReader.java): a line per event, fields split by tabs.
    void readsTheRowsOfAndroidsCalendar() {
        const QDateTime start(QDate(2026, 12, 3), QTime(10, 0));
        const QDateTime end(QDate(2026, 12, 3), QTime(11, 30));
        const QString rows = QStringLiteral("Dentist\t%1\t%2\t0\tMain St 4\tPersonal\t#3366cc\n")
                                 .arg(start.toMSecsSinceEpoch())
                                 .arg(end.toMSecsSinceEpoch());
        const QList<Event> events = topdo::calendarRows(rows);
        QCOMPARE(events.size(), 1);
        QCOMPARE(events.first(),
                 (Event{.title = "Dentist",
                        .start = start,
                        .end = end,
                        .allDay = false,
                        .location = "Main St 4",
                        .calendar = "Personal",
                        .colour = "#3366cc"}));
    }

    // Android keeps an all-day event at UTC midnights; it is the same dates in any time zone.
    void readsAllDayEventsAsDates() {
        const QDateTime begin(QDate(2026, 12, 24), QTime(0, 0), QTimeZone::UTC);
        const QDateTime end(QDate(2026, 12, 25), QTime(0, 0), QTimeZone::UTC);
        const QString rows = QStringLiteral("Christmas Eve\t%1\t%2\t1\t\tHolidays\t\n")
                                 .arg(begin.toMSecsSinceEpoch())
                                 .arg(end.toMSecsSinceEpoch());
        const Event event = topdo::calendarRows(rows).value(0);
        QVERIFY(event.allDay);
        QCOMPARE(event.start, QDateTime(QDate(2026, 12, 24), QTime(0, 0)));
        QCOMPARE(event.end, QDateTime(QDate(2026, 12, 25), QTime(0, 0)));
        QCOMPARE(event.location, QString());
        QCOMPARE(event.colour, QString());
    }

    void skipsRowsItCannotRead() {
        QCOMPARE(topdo::calendarRows(QStringLiteral("\nonly a title\nA\tx\ty\t0\t\t\t\n")).size(),
                 0);
    }
};

QTEST_GUILESS_MAIN(TestDay)
#include "tst_day.moc"
