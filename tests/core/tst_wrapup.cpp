#include "wrapup.h"

#include <QTest>

namespace {

QDateTime at(int day, int hour, int minute = 0) {
    return {QDate(2026, 11, day), QTime(hour, minute)};
}

QTime ten() { return {22, 0}; }

} // namespace

class TestWrapUp : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void aNightRunsFromTheWrapUpTimeToFive() {
        QVERIFY(!topdo::isNight(at(28, 21, 59), ten()));
        QVERIFY(topdo::isNight(at(28, 22, 0), ten()));
        QVERIFY(topdo::isNight(at(29, 1, 0), ten()));
        QVERIFY(topdo::isNight(at(29, 4, 59), ten()));
        QVERIFY(!topdo::isNight(at(29, 5, 0), ten()));
        QVERIFY(topdo::isNight(at(28, 20, 30), QTime(20, 30)));
    }

    void aNightBelongsToTheDayItBeganOn() {
        QCOMPARE(topdo::wrapUpDay(at(28, 23, 0)), QDate(2026, 11, 28));
        QCOMPARE(topdo::wrapUpDay(at(29, 1, 0)), QDate(2026, 11, 28));
        QCOMPARE(topdo::wrapUpDay(at(29, 5, 0)), QDate(2026, 11, 29));
        QCOMPARE(topdo::wrapUpDay(at(29, 14, 0)), QDate(2026, 11, 29));
    }

    void aDayKeepsItsQuestion() {
        const QStringList questions{"one", "two", "three"};
        // 2026-11-28 is day 20785 since 1970-01-01; 20785 % 3 == 1.
        QCOMPARE(topdo::questionOf(QDate(2026, 11, 28), questions), QString("two"));
        QCOMPARE(topdo::questionOf(QDate(2026, 11, 29), questions), QString("three"));
        QCOMPARE(topdo::questionOf(QDate(1969, 12, 31), questions), QString("three"));
        QCOMPARE(topdo::questionOf(QDate(2026, 11, 28), {}), QString());
    }
};

QTEST_GUILESS_MAIN(TestWrapUp)
#include "tst_wrapup.moc"
