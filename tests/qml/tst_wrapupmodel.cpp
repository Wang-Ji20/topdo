#include "wrapupmodel.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using topdo::WrapUpModel;

namespace {

QDateTime at(int day, int hour, int minute = 0) {
    return {QDate(2026, 11, day), QTime(hour, minute)};
}

struct Fixture {
    Fixture() {
        const QString config = dir.filePath("topdo.conf");
        QFile file(config);
        if (!file.open(QIODevice::WriteOnly)) {
            qFatal("cannot write %s", qPrintable(config));
        }
        file.write("wrapup=21:30\n");
        file.close();
        model.setConfigFile(config);
        model.setWrappedPath(dir.filePath("state/wrapup"));
    }

    QTemporaryDir dir;
    WrapUpModel model;
};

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

    void anEarlierDayLeavesTheLaterOneWrappedUp() {
        Fixture fixture;
        fixture.model.markWrappedUp("2026-11-28");

        fixture.model.markWrappedUp("2026-11-26");

        QVERIFY(fixture.model.isWrappedUp("2026-11-28"));
    }
};

QTEST_GUILESS_MAIN(TestWrapUpModel)
#include "tst_wrapupmodel.moc"
