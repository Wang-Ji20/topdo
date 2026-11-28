#include "document.h"
#include "edits.h"
#include "randomfile.h"
#include "recurring.h"
#include "todos.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Document;
using topdo::Repeat;

namespace {

// Thursday 26 November 2026; the next Sunday is the 29th, the next Monday the 30th.
QDate today() { return {2026, 11, 26}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

Repeat repeat(bool strict, int count, Repeat::Unit unit) {
    return {.strict = strict, .count = count, .unit = unit};
}

} // namespace

class TestRecurring : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // format.md, rule 22.
    void parsesRepeats() {
        using Unit = Repeat::Unit;
        QCOMPARE(topdo::parseRepeat("+1w"), repeat(true, 1, Unit::Week));
        QCOMPARE(topdo::parseRepeat("2w"), repeat(false, 2, Unit::Week));
        QCOMPARE(topdo::parseRepeat("+1m"), repeat(true, 1, Unit::Month));
        QCOMPARE(topdo::parseRepeat("10d"), repeat(false, 10, Unit::Day));
        QCOMPARE(topdo::parseRepeat("999y"), repeat(false, 999, Unit::Year));
        for (const char *bad : {"", "w", "+w", "0d", "01d", "1000d", "1x", "1W", "-1d", "1d "}) {
            QVERIFY2(!topdo::parseRepeat(bad), bad);
        }
    }

    void readsTheRepeatOfATodo() {
        const QStringList lines{"Mop rec:+1w t:2026-11-29", "Odd rec:often rec:2d", "Plain"};
        const topdo::TodoList list = topdo::findTodos(Document{.lines = lines});

        QCOMPARE(list.todos.at(0).title, "Mop");
        QCOMPARE(list.todos.at(0).repeat, repeat(true, 1, Repeat::Unit::Week));
        QCOMPARE(list.todos.at(1).title, "Odd rec:often"); // not a repeat: plain text
        QCOMPARE(list.todos.at(1).repeat, repeat(false, 2, Repeat::Unit::Day));
        QVERIFY(!list.todos.at(2).repeat);
    }

    void stepsDates_data() {
        QTest::addColumn<QDate>("from");
        QTest::addColumn<QString>("value");
        QTest::addColumn<QDate>("next");

        QTest::newRow("a week") << QDate(2026, 11, 29) << "+1w" << QDate(2026, 12, 6);
        QTest::newRow("a month's last day") << QDate(2026, 11, 30) << "+1m" << QDate(2026, 12, 31);
        QTest::newRow("into February") << QDate(2027, 1, 31) << "+1m" << QDate(2027, 2, 28);
        QTest::newRow("out of February") << QDate(2027, 2, 28) << "+1m" << QDate(2027, 3, 31);
        QTest::newRow("a day cut to February") << QDate(2027, 1, 30) << "+1m" << QDate(2027, 2, 28);
        QTest::newRow("the middle of a month")
            << QDate(2026, 11, 15) << "+1m" << QDate(2026, 12, 15);
        QTest::newRow("29 February") << QDate(2028, 2, 29) << "+1y" << QDate(2029, 2, 28);
    }

    void stepsDates() {
        QFETCH(QDate, from);
        QFETCH(QString, value);
        QFETCH(QDate, next);

        const std::optional<Repeat> parsed = topdo::parseRepeat(value);
        if (!parsed) {
            QFAIL("not a repeat");
        }
        QCOMPARE(topdo::stepped(from, *parsed), next);
    }

    // The examples of docs/design/recurring.md and format.md, rule 23.
    void writesTheCopy_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QDate>("ticked");
        QTest::addColumn<QString>("copy"); // empty: none

        QTest::newRow("on its Sunday")
            << "Mop the floor t:2026-11-29 rec:+1w" << QDate(2026, 11, 29)
            << "Mop the floor t:2026-12-06 rec:+1w";
        QTest::newRow("a day late keeps the schedule")
            << "Mop the floor t:2026-11-29 rec:+1w" << QDate(2026, 11, 30)
            << "Mop the floor t:2026-12-06 rec:+1w";
        QTest::newRow("a day early: the next Sunday")
            << "Mop the floor t:2026-11-29 rec:+1w" << QDate(2026, 11, 28)
            << "Mop the floor t:2026-12-06 rec:+1w";
        QTest::newRow("skipped three weeks: once")
            << "Mop the floor t:2026-11-29 rec:+1w" << QDate(2026, 12, 20)
            << "Mop the floor t:2026-12-27 rec:+1w";
        QTest::newRow("every other Monday")
            << "Do the laundry t:2026-11-30 rec:+2w" << QDate(2026, 11, 30)
            << "Do the laundry t:2026-12-14 rec:+2w";
        QTest::newRow("the month's end") << "Pay rent t:2026-11-30 rec:+1m" << QDate(2026, 12, 1)
                                         << "Pay rent t:2026-12-31 rec:+1m";
        QTest::newRow("from the tick")
            << "Water the plants t:2026-11-20 rec:1w" << QDate(2026, 11, 26)
            << "Water the plants t:2026-12-03 rec:1w";
        QTest::newRow("no date: from the tick, with a start date")
            << "Back up rec:+1m" << QDate(2026, 11, 26) << "Back up rec:+1m t:2026-12-26";
        QTest::newRow("a due date moves with the start")
            << "Taxes t:2026-11-01 due:2026-11-10 rec:+1m" << QDate(2026, 11, 26)
            << "Taxes t:2026-12-01 due:2026-12-10 rec:+1m";
        QTest::newRow("a due date alone is the anchor")
            << "Report due:2026-11-27 rec:+1w" << QDate(2026, 11, 26)
            << "Report due:2026-12-04 rec:+1w";
        QTest::newRow("priority and creation date stay; ids go")
            << "(B) 2026-11-01 Clean id:4 rec:+1w t:2026-11-26" << QDate(2026, 11, 26)
            << "(B) 2026-11-01 Clean rec:+1w t:2026-12-03";
        QTest::newRow("no repeat") << "Buy milk t:2026-11-26" << QDate(2026, 11, 26) << "";
        QTest::newRow("done already") << "x 2026-11-26 Mop rec:+1w" << QDate(2026, 11, 26) << "";
    }

    void writesTheCopy() {
        QFETCH(QString, line);
        QFETCH(QDate, ticked);
        QFETCH(QString, copy);

        QCOMPARE(topdo::repeatedLine(line, ticked).value_or(QString()), copy);
    }

    // Ticking puts the copy right after the todo's block; unticking takes nothing away.
    void ticksARepeatingTodo() {
        const QStringList lines{
            "Clean +Home id:1 t:2026-11-26 rec:+1w",
            "Kitchen +Home p:1",
            "Buy milk",
        };
        const Document document{.lines = lines};

        const Document ticked = topdo::setDone(document, 0, true, today());

        QCOMPARE(ticked.lines,
                 (QStringList{
                     "x 2026-11-26 Clean +Home id:1 t:2026-11-26 rec:+1w",
                     "Kitchen +Home p:1",
                     "Clean +Home t:2026-12-03 rec:+1w",
                     "Buy milk",
                 }));
        const Document unticked = topdo::setDone(ticked, 0, false, today());
        QCOMPARE(unticked.lines.size(), 4);
        QCOMPARE(unticked.lines.at(2), "Clean +Home t:2026-12-03 rec:+1w");
    }

    // On random dates and repeats: the next date is after today and at least one step on.
    void nextDateIsAfterToday() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 5000; ++i) {
            const QDate from = today().addDays(random.bounded(-800, 800));
            const QDate day = today().addDays(random.bounded(-800, 800));
            const Repeat each{
                .strict = random.bounded(2) == 1,
                .count = random.bounded(1, 40),
                .unit = static_cast<Repeat::Unit>(random.bounded(4)),
            };
            const QDate next = topdo::nextDate(from, each, day);
            const QByteArray where = QStringLiteral("seed %1, case %2").arg(seed).arg(i).toUtf8();
            QVERIFY2(next > day && next >= topdo::stepped(from, each), where);
        }
    }

    // On random files: the copy of a repeating todo is open, repeats the same way, and is later
    // than the tick, by its start date or, without one, its due date.
    void copiesAreLater() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const Document document = topdo::parse(topdo::test::randomTodoFile(random));
            const QByteArray where = QStringLiteral("seed %1, file %2").arg(seed).arg(i).toUtf8();
            for (const QString &line : document.lines) {
                const std::optional<QString> copy = topdo::repeatedLine(line, today());
                if (!copy) {
                    continue;
                }
                const topdo::TodoList list = topdo::findTodos(Document{.lines = {line, *copy}});
                const topdo::Todo &original = list.todos.at(0);
                const topdo::Todo &repeated = list.todos.at(1);
                QVERIFY2(!repeated.done && repeated.repeat == original.repeat, where);
                const std::optional<QDate> anchor = repeated.start ? repeated.start : repeated.due;
                QVERIFY2(anchor && *anchor > today(), where + ": " + copy->toUtf8());
                QVERIFY2(repeated.id.isEmpty(), where);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestRecurring)
#include "tst_recurring.moc"
