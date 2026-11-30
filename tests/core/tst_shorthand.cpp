#include "randomfile.h"
#include "shorthand.h"

#include <QRandomGenerator>
#include <QStringList>
#include <QTest>

#include <array>

namespace {

// Monday 30 November 2026.
QDate today() { return {2026, 11, 30}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// A random line: a line of a random todo file, with shorthand words, broken ones and other
// words added at random places.
QString randomLine(QRandomGenerator &random) {
    static const QStringList extras{
        "due:fri",   "t:+3d",       "wait:tom", "today:today", "DUE:Mon",  "due:12-08",
        "due:02-29", "due:02-30",   "due:+0d",  "due:+1000d",  "due:soon", "t:sunday",
        "due:",      "+Project",    "@home",    "x",           "",         "due:2026-12-01",
        "rec:+1w",   "overdue:fri", "due:+1m",  "t:01-01",
    };
    const QString file = QString::fromUtf8(topdo::test::randomTodoFile(random));
    const QStringList lines = file.split(u'\n');
    QStringList words = lines.at(random.bounded(lines.size())).split(u' ');
    const int added = random.bounded(4);
    for (int i = 0; i < added; ++i) {
        const QString &extra = extras.at(random.bounded(extras.size()));
        words.insert(random.bounded(words.size() + 1), extra);
    }
    return words.join(u' ');
}

} // namespace

class TestShorthand : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // docs/design/input-line.md, rule 1.
    void readsShorthands_data() {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QDate>("date");
        QTest::newRow("today") << "today" << QDate(2026, 11, 30);
        QTest::newRow("tomorrow") << "tomorrow" << QDate(2026, 12, 1);
        QTest::newRow("tom") << "tom" << QDate(2026, 12, 1);
        QTest::newRow("a later weekday") << "fri" << QDate(2026, 12, 4);
        QTest::newRow("in full") << "friday" << QDate(2026, 12, 4);
        QTest::newRow("today's weekday is a week on") << "mon" << QDate(2026, 12, 7);
        QTest::newRow("sunday") << "sun" << QDate(2026, 12, 6);
        QTest::newRow("a day to come this year") << "12-08" << QDate(2026, 12, 8);
        QTest::newRow("today as a day of the year") << "11-30" << QDate(2026, 11, 30);
        QTest::newRow("a day passed is next year's") << "01-15" << QDate(2027, 1, 15);
        QTest::newRow("29 February waits for a leap year") << "02-29" << QDate(2028, 2, 29);
        QTest::newRow("days") << "+3d" << QDate(2026, 12, 3);
        QTest::newRow("weeks") << "+2w" << QDate(2026, 12, 14);
        QTest::newRow("a month keeps the last day") << "+1m" << QDate(2026, 12, 31);
        QTest::newRow("years") << "+1y" << QDate(2027, 11, 30);
        QTest::newRow("case doesn't count") << "FrI" << QDate(2026, 12, 4);
    }

    void readsShorthands() {
        QFETCH(QString, value);
        QFETCH(QDate, date);
        QCOMPARE(topdo::shorthandDate(value, today()), date);
    }

    // Rule 3.
    void leavesOtherValues_data() {
        QTest::addColumn<QString>("value");
        const std::array values{
            "",
            "2026-12-01",
            "02-30",
            "13-01",
            "1-5",
            "+0d",
            "+1000d",
            "3d",
            "+3x",
            "soon",
            "fr",
            "fridays",
            "next friday",
        };
        for (const char *value : values) {
            QTest::newRow(value) << QString::fromLatin1(value);
        }
    }

    void leavesOtherValues() {
        QFETCH(QString, value);
        QVERIFY(!topdo::shorthandDate(value, today()).isValid());
    }

    void expandsTheDateTags() {
        QCOMPARE(topdo::expandDates("Call the bank due:fri t:+3d", today()),
                 QStringLiteral("Call the bank due:2026-12-04 t:2026-12-03"));
        QCOMPARE(topdo::expandDates("Ask Ana @waiting wait:tom today:today", today()),
                 QStringLiteral("Ask Ana @waiting wait:2026-12-01 today:2026-11-30"));
    }

    // Rule 2: the tag keeps its case.
    void keepsTheTagAsTyped() {
        QCOMPARE(topdo::expandDates("Pay DUE:Fri", today()), QStringLiteral("Pay DUE:2026-12-04"));
    }

    void leavesOtherWords() {
        QCOMPARE(topdo::expandDates("fri overdue:fri rec:+1w due:soon", today()),
                 QStringLiteral("fri overdue:fri rec:+1w due:soon"));
        QCOMPARE(topdo::expandDates("  two  spaces due:tom ", today()),
                 QStringLiteral("  two  spaces due:2026-12-01 "));
    }

    // Expanding twice changes nothing more; only date tags change, each to a date from today on.
    void expandsOnlyDateTags() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 500; ++i) {
            const QString line = randomLine(random);
            const QString expanded = topdo::expandDates(line, today());
            const QByteArray where =
                QStringLiteral("seed %1, line %2: %3").arg(seed).arg(i).arg(line).toUtf8();
            QVERIFY2(topdo::expandDates(expanded, today()) == expanded, where);
            const QStringList before = line.split(u' ');
            const QStringList after = expanded.split(u' ');
            QVERIFY2(before.size() == after.size(), where);
            for (qsizetype w = 0; w < before.size(); ++w) {
                if (before.at(w) == after.at(w)) {
                    continue;
                }
                const qsizetype colon = before.at(w).indexOf(u':');
                QVERIFY2(after.at(w).first(colon + 1) == before.at(w).first(colon + 1), where);
                const QDate date = QDate::fromString(after.at(w).sliced(colon + 1), Qt::ISODate);
                QVERIFY2(date.isValid() && date >= today(), where);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestShorthand)
#include "tst_shorthand.moc"
