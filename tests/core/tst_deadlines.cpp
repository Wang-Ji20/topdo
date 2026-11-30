#include "deadlines.h"
#include "randomfile.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Deadline;
using topdo::DeadlineInput;
using topdo::Document;
using topdo::Repeat;

namespace {

QDate today() { return {2026, 11, 25}; }

// The example in docs/design/deadlines.md.
Document example() {
    const QStringList lines{
        "2026-12-08 CVPR 2027 submission +AidWalk @paper",
        "2026-12-20 TOEFL @exam",
        "2027-02-17 Spring Festival rec:yearly",
        "x 2026-11-20 Visa documents @application",
    };
    return {.lines = lines};
}

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// Random files with at least one line that isn't blank, and a deadline picked at random.
template <typename Check>
void forRandomDeadlines(Check check) {
    const quint32 seed = propertySeed();
    qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
    QRandomGenerator random(seed);
    for (int i = 0; i < 2000; ++i) {
        const Document document = topdo::parse(topdo::test::randomTodoFile(random));
        const QList<Deadline> deadlines = topdo::findDeadlines(document);
        if (deadlines.isEmpty()) {
            continue;
        }
        const auto deadline = random.bounded(static_cast<int>(deadlines.size()));
        check(document,
              deadlines,
              deadline,
              random,
              QStringLiteral("seed %1, file %2").arg(seed).arg(i));
        if (QTest::currentTestFailed()) {
            return;
        }
    }
}

// The rule of docs/design/deadlines.md, rule 4, step by step: the date plus n steps, for the
// first n that reaches today.
QDate firstFromToday(QDate date, int count, char unit) {
    for (int n = 0;; ++n) {
        QDate candidate;
        switch (unit) {
        case 'd':
            candidate = date.addDays(qint64{n} * count);
            break;
        case 'w':
            candidate = date.addDays(qint64{7} * n * count);
            break;
        case 'm':
            candidate = date.addMonths(n * count);
            break;
        default:
            candidate = date.addMonths(12 * n * count);
            break;
        }
        if (candidate >= today()) {
            return candidate;
        }
    }
}

} // namespace

class TestDeadlines : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void readsTheExample() {
        const QList<Deadline> deadlines = topdo::findDeadlines(example());

        QCOMPARE(deadlines.size(), 4);
        const Deadline &cvpr = deadlines.at(0);
        QCOMPARE(cvpr.date, QDate(2026, 12, 8));
        QCOMPARE(cvpr.title, QString("CVPR 2027 submission"));
        QCOMPARE(cvpr.kinds, QStringList{"paper"});
        QCOMPARE(cvpr.projects, QStringList{"AidWalk"});
        QCOMPARE(deadlines.at(2).repeat, (Repeat{.count = 1, .unit = Repeat::Unit::Year}));
        QCOMPARE(deadlines.at(2).title, QString("Spring Festival"));
        QVERIFY(deadlines.at(3).done);
        QCOMPARE(deadlines.at(3).date, QDate(2026, 11, 20));
    }

    void keepsLinesWithoutADate() {
        const QList<Deadline> deadlines =
            topdo::findDeadlines({.lines = {"someday", "", "x 2026-13-01 odd", "  "}});

        QCOMPARE(deadlines.size(), 2);
        QVERIFY(!deadlines.at(0).date);
        QCOMPARE(deadlines.at(0).text, QString("someday"));
        QVERIFY(deadlines.at(1).done && !deadlines.at(1).date);
    }

    void repeats_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QDate>("next");

        QTest::newRow("once") << "2026-12-08 a" << QDate(2026, 12, 8);
        QTest::newRow("once, past") << "2026-11-01 a" << QDate(2026, 11, 1);
        QTest::newRow("yearly, later this year")
            << "2020-12-24 Christmas Eve rec:yearly" << QDate(2026, 12, 24);
        QTest::newRow("yearly, passed this year")
            << "2025-02-17 Spring Festival rec:yearly" << QDate(2027, 2, 17);
        QTest::newRow("yearly, today") << "2001-11-25 a rec:yearly" << QDate(2026, 11, 25);
        QTest::newRow("29 February") << "2024-02-29 leap rec:yearly" << QDate(2027, 2, 28);
        // Wednesday 25 November: the weekly Friday is the 27th.
        QTest::newRow("weekly") << "2026-10-02 slides rec:1w" << QDate(2026, 11, 27);
        QTest::newRow("weekly, today") << "2026-11-18 slides rec:weekly" << QDate(2026, 11, 25);
        QTest::newRow("every two weeks") << "2026-11-13 pay rec:2w" << QDate(2026, 11, 27);
        QTest::newRow("every two weeks, not this week")
            << "2026-11-06 pay rec:2w" << QDate(2026, 12, 4);
        QTest::newRow("a todo's +") << "2026-11-13 pay rec:+2w" << QDate(2026, 11, 27);
        QTest::newRow("every 10 days") << "2026-11-01 water rec:10d" << QDate(2026, 12, 1);
        QTest::newRow("monthly") << "2026-01-15 rent rec:monthly" << QDate(2026, 12, 15);
        QTest::newRow("monthly, cut to the month")
            << "2026-01-31 bill rec:1m" << QDate(2026, 11, 30);
        QTest::newRow("quarterly") << "2026-02-10 tax rec:3m" << QDate(2027, 2, 10);
        QTest::newRow("before its date") << "2026-12-03 first rec:1w" << QDate(2026, 12, 3);
        QTest::newRow("the first valid rec: counts")
            << "2026-11-20 a rec:often rec:1w rec:1d" << QDate(2026, 11, 27);
        QTest::newRow("not a repeat") << "2026-11-20 a rec:often" << QDate(2026, 11, 20);
    }

    void repeats() {
        QFETCH(QString, line);
        QFETCH(QDate, next);

        const Deadline deadline = topdo::findDeadlines({.lines = {line}}).first();

        QCOMPARE(topdo::nextDate(deadline, today()), next);
    }

    void sortsForThePanel() {
        const QStringList lines{
            "someday",                     // 0: no date
            "2026-12-20 b",                // 1
            "2026-11-20 late, 5 days ago", // 2: still counts
            "2026-11-01 long past",        // 3
            "x 2026-12-01 done",           // 4
            "2026-12-08 a",                // 5
        };
        const Document document{.lines = lines};
        const QList<Deadline> deadlines = topdo::findDeadlines(document);

        QCOMPARE(topdo::sortedDeadlines(deadlines, today()), (QList<qsizetype>{2, 5, 1, 4, 3, 0}));
        QVERIFY(topdo::isUpcoming(deadlines.at(2), today()));
        QVERIFY(!topdo::isUpcoming(deadlines.at(3), today()));
        QVERIFY(!topdo::isUpcoming(deadlines.at(4), today()));
    }

    void readsWhatIsTyped_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QDate>("date"); // invalid: nothing
        QTest::addColumn<QString>("title");

        QTest::newRow("full date") << "2027-01-05 Thesis" << QDate(2027, 1, 5) << "Thesis";
        QTest::newRow("month-day ahead")
            << "12-08 CVPR deadline" << QDate(2026, 12, 8) << "CVPR deadline";
        QTest::newRow("month-day passed: next year") << "3/1 Taxes" << QDate(2027, 3, 1) << "Taxes";
        QTest::newRow("today") << "11-25 Now" << QDate(2026, 11, 25) << "Now";
        QTest::newRow("29 February") << "2-29 Leap" << QDate(2027, 2, 28) << "Leap";
        QTest::newRow("spaces") << "  12-08   a  b " << QDate(2026, 12, 8) << "a b";
        QTest::newRow("no title") << "12-08" << QDate() << "";
        QTest::newRow("not a day") << "2-30 x" << QDate() << "";
        QTest::newRow("no date") << "CVPR" << QDate() << "";
        // docs/design/input-line.md: the date shorthands; Wednesday 25 November.
        QTest::newRow("a weekday") << "fri Slides rec:1w" << QDate(2026, 11, 27) << "Slides rec:1w";
        QTest::newRow("tomorrow") << "tom Visa" << QDate(2026, 11, 26) << "Visa";
        QTest::newRow("days on") << "+3d Visa" << QDate(2026, 11, 28) << "Visa";
    }

    void readsWhatIsTyped() {
        QFETCH(QString, text);
        QFETCH(QDate, date);
        QFETCH(QString, title);

        const std::optional<DeadlineInput> input = topdo::parseDeadlineInput(text, today());

        QCOMPARE(input.has_value(), date.isValid());
        if (input) {
            QCOMPARE(*input, (DeadlineInput{.date = date, .title = title}));
        }
    }

    void edits() {
        const DeadlineInput thesis{.date = QDate(2027, 1, 5), .title = "Thesis"};
        const Document added = topdo::addDeadline({.lines = {"2026-12-08 a", "", ""}}, thesis);
        QCOMPARE(added.lines, (QStringList{"2026-12-08 a", "2027-01-05 Thesis", "", ""}));

        const Document done = topdo::setDeadlineDone(added, 1, true);
        QCOMPARE(done.lines.at(1), QString("x 2027-01-05 Thesis"));
        QCOMPARE(topdo::setDeadlineDone(done, 1, false), added);

        const DeadlineInput moved{.date = QDate(2027, 1, 9), .title = "Thesis, final"};
        QCOMPARE(topdo::setDeadline(done, 1, moved).lines.at(1),
                 QString("x 2027-01-09 Thesis, final"));
        QCOMPARE(topdo::removeDeadline(added, 0).lines, (QStringList{"2027-01-05 Thesis", "", ""}));
    }

    // Ticking or unticking changes only that line; every deadline is still there.
    void setDoneTouchesOneLine() {
        forRandomDeadlines([](const Document &document,
                              const QList<Deadline> &deadlines,
                              qsizetype deadline,
                              QRandomGenerator &random,
                              const QString &where) {
            const bool done = random.bounded(2) == 1;
            const Document edited = topdo::setDeadlineDone(document, deadline, done);
            QVERIFY2(edited.lines.size() == document.lines.size(), qPrintable(where));
            for (qsizetype i = 0; i < document.lines.size(); ++i) {
                const bool same = edited.lines.at(i) == document.lines.at(i);
                QVERIFY2(same || i == deadlines.at(deadline).line, qPrintable(where));
            }
            const QList<Deadline> after = topdo::findDeadlines(edited);
            QVERIFY2(after.size() == deadlines.size(), qPrintable(where));
            QVERIFY2(after.at(deadline).done == done || edited == document, qPrintable(where));
        });
    }

    // Removing deletes that line alone; adding inserts one line that reads back as given.
    void removeAndAddTouchOneLine() {
        forRandomDeadlines([](const Document &document,
                              const QList<Deadline> &deadlines,
                              qsizetype deadline,
                              QRandomGenerator &,
                              const QString &where) {
            QStringList kept = document.lines;
            kept.remove(deadlines.at(deadline).line);
            QVERIFY2(topdo::removeDeadline(document, deadline).lines == kept, qPrintable(where));

            const DeadlineInput input{.date = QDate(2027, 1, 5), .title = "new +P @k"};
            const Document added = topdo::addDeadline(document, input);
            const QList<Deadline> after = topdo::findDeadlines(added);
            QVERIFY2(after.size() == deadlines.size() + 1, qPrintable(where));
            const auto found = std::ranges::find(after, QString("new +P @k"), &Deadline::text);
            QVERIFY2(found != after.end() && found->date == input.date, qPrintable(where));
        });
    }

    // A repeating deadline counts down to one of its dates: the first on or after today.
    void repeatsReachTheFirstDateFromToday() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        const QList<char> units{'d', 'w', 'm', 'y'};
        for (int i = 0; i < 2000; ++i) {
            const QDate date = today().addDays(random.bounded(-3000, 400));
            const int count = random.bounded(1, 13);
            const char unit = units.at(random.bounded(units.size()));
            const QString line = QStringLiteral("%1 a rec:%2%3")
                                     .arg(date.toString(Qt::ISODate))
                                     .arg(count)
                                     .arg(unit);
            const Deadline deadline = topdo::findDeadlines({.lines = {line}}).first();
            const QDate next = topdo::nextDate(deadline, today()).value_or(QDate());
            const QByteArray where = QStringLiteral("seed %1: %2").arg(seed).arg(line).toUtf8();
            QVERIFY2(next == firstFromToday(date, count, unit), where);
        }
    }
};

QTEST_GUILESS_MAIN(TestDeadlines)
#include "tst_deadlines.moc"
