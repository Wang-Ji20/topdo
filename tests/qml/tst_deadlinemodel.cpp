#include "deadlinemodel.h"

#include <QAbstractItemModelTester>
#include <QDate>
#include <QFile>
#include <QLocale>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using topdo::DeadlineModel;

namespace {

QString day(int fromToday) { return QDate::currentDate().addDays(fromToday).toString(Qt::ISODate); }

QByteArray readFile(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

struct Fixture {
    explicit Fixture(const QString &text) {
        path = dir.filePath("ddl.txt");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            qFatal("cannot write %s", qPrintable(path));
        }
        file.write(text.toUtf8());
        file.close();
        model.setPath(path);
    }

    [[nodiscard]] QVariant role(int row, DeadlineModel::Role role) const {
        return model.data(model.index(row), role);
    }

    QTemporaryDir dir;
    QString path;
    DeadlineModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
};

} // namespace

class TestDeadlineModel : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // The model falls back on the user's todo folder; in tests that goes to a folder of Qt's.
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void listsNearestFirst() {
        const Fixture fixture(day(30) + " later @exam\n" + "someday\n" + day(2) +
                              " soon +Thesis\n" + "x " + day(1) + " done\n");

        QCOMPARE(fixture.model.rowCount(), 4);
        QCOMPARE(fixture.role(0, DeadlineModel::TitleRole).toString(), QString("soon"));
        QCOMPARE(fixture.role(0, DeadlineModel::DaysRole).toInt(), 2);
        QCOMPARE(fixture.role(1, DeadlineModel::KindsRole).toStringList(), QStringList{"@exam"});
        QVERIFY(!fixture.role(2, DeadlineModel::UpcomingRole).toBool()); // done
        QCOMPARE(fixture.role(3, DeadlineModel::TitleRole).toString(), QString("someday"));
        const QVariantList nearest = fixture.model.nearest();
        QCOMPARE(nearest.size(), 2);
        QCOMPARE(nearest.first().toMap().value("title").toString(), QString("soon"));
        QCOMPARE(nearest.first().toMap().value("projects").toStringList(), QStringList{"Thesis"});
    }

    void listsEveryUpcomingWithItsDay() {
        const Fixture fixture(day(30) + " later +Thesis\n" + day(2) + " soon\n" + "x " + day(1) +
                              " done\n");

        const QVariantList upcoming = fixture.model.upcoming();
        QCOMPARE(upcoming.size(), 2);
        const QVariantMap later = upcoming.last().toMap();
        QCOMPARE(later.value("key").toString(), day(30));
        QCOMPARE(later.value("projects").toStringList(), QStringList{"Thesis"});
    }

    void addsWhatIsTyped() {
        Fixture fixture("");

        QVERIFY(!fixture.model.add("CVPR"));
        QVERIFY(fixture.model.add("2027-01-05 Thesis @paper"));

        QCOMPARE(readFile(fixture.path), QByteArray("2027-01-05 Thesis @paper\n"));
        QCOMPARE(fixture.role(0, DeadlineModel::LineRole).toString(),
                 QString("2027-01-05 Thesis @paper"));
    }

    // docs/design/completion.md, rule 15.
    void previewsWhatIsTyped() {
        Fixture fixture("2027-01-05 Thesis @paper\n");
        QCOMPARE(fixture.model.texts(), QStringList{"Thesis @paper"});
        QCOMPARE(fixture.model.preview("  "), QVariantMap());
        QVERIFY(!fixture.model.preview("CVPR").contains("title"));

        const QDate today = QDate::currentDate();
        const QVariantMap read = fixture.model.preview("+3d Group slides +Lab rec:weekly");
        QCOMPARE(read.value("title"), "Group slides");
        QCOMPARE(read.value("date"), today.addDays(3));
        QCOMPARE(read.value("days"), 3);
        QCOMPARE(read.value("repeat"), "every week");
        const QString day = QLocale().toString(today.addDays(3), QStringLiteral("ddd MM-dd"));
        QCOMPARE(read.value("parts"), (QStringList{day, "in 3 days", "every week"}));
    }

    void editsByNumber() {
        Fixture fixture("2027-01-05 a\n2027-01-06 b\n");

        fixture.model.setDone(2, true);
        QVERIFY(fixture.model.change(1, "2027-02-01 a, later"));
        QCOMPARE(readFile(fixture.path), QByteArray("2027-02-01 a, later\nx 2027-01-06 b\n"));

        fixture.model.remove(1);
        QCOMPARE(readFile(fixture.path), QByteArray("x 2027-01-06 b\n"));
        fixture.model.remove(9); // no such deadline: nothing changes
        QCOMPARE(readFile(fixture.path), QByteArray("x 2027-01-06 b\n"));
    }
};

QTEST_GUILESS_MAIN(TestDeadlineModel)
#include "tst_deadlinemodel.moc"
