#include "activity.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTest>

using topdo::ActivityBlock;
using topdo::AppTime;
using topdo::Span;

namespace {

QDate testDay() { return {2026, 11, 21}; }

QDateTime at(int hour, int minute = 0, int second = 0) {
    return {testDay(), QTime(hour, minute, second)};
}

Span span(const QString &app, const QString &title, const QDateTime &start, int minutes) {
    return {.start = start, .end = start.addSecs(minutes * 60LL), .app = app, .title = title};
}

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// A random day of records: a few apps, spans of a few seconds to half an hour, some overlapping,
// some reaching into the days before and after.
QList<Span> randomSpans(QRandomGenerator &random) {
    const QStringList apps{"org.kde.konsole", "microsoft-edge", "com.microsoft.VSCode"};
    QList<Span> spans;
    const int count = random.bounded(200);
    for (int i = 0; i < count; ++i) {
        const QDateTime start = at(0).addSecs(random.bounded(-3600, 25 * 3600));
        const QString &app = apps.at(random.bounded(apps.size()));
        const QString title = QStringLiteral("window %1").arg(random.bounded(4));
        spans.append({
            .start = start,
            .end = start.addSecs(random.bounded(1, 1800)),
            .app = app,
            .title = title,
        });
    }
    return spans;
}

qint64 secondsWithin(const QList<Span> &spans) {
    qint64 total = 0;
    for (const Span &each : spans) {
        const QDateTime start = std::max(each.start, at(0));
        const QDateTime end = std::min(each.end, at(0).addDays(1));
        total += start < end ? start.secsTo(end) : 0;
    }
    return total;
}

QByteArray reply(const QJsonArray &events) { return QJsonDocument(QJsonArray{events}).toJson(); }

} // namespace

class TestActivity : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void asksForTheDayInLocalTime() {
        const QJsonObject request = QJsonDocument::fromJson(topdo::dayQuery(testDay())).object();
        const QString period = request.value("timeperiods").toArray().first().toString();
        const QStringList ends = period.split(u'/');
        QCOMPARE(ends.size(), 2);
        // The server rejects times without an offset from UTC.
        const QDateTime from = QDateTime::fromString(ends.at(0), Qt::ISODate);
        QCOMPARE_NE(from.timeSpec(), Qt::LocalTime);
        QCOMPARE(QDateTime::fromString(ends.at(0), Qt::ISODate), at(0));
        QCOMPARE(QDateTime::fromString(ends.at(1), Qt::ISODate), at(0).addDays(1));
        const QString query = request.value("query").toArray().first().toString();
        QVERIFY(query.contains("aw-watcher-window_"));
        QVERIFY(query.contains("not-afk"));
    }

    void readsTheServersAnswer() {
        const QJsonObject event{
            {"timestamp", "2026-11-21T09:00:00.831081685Z"}, // ActivityWatch writes nanoseconds
            {"duration", 29.5},
            {"data", QJsonObject{{"app", "org.kde.konsole"}, {"title", "topdo — Konsole"}}},
        };
        const auto spans = topdo::parseReply(reply({event}));
        QVERIFY(spans.has_value());
        QCOMPARE(spans->size(), 1);
        const QDateTime start(testDay(), QTime(9, 0, 0, 831), QTimeZone::UTC);
        QCOMPARE(spans->first().start, start);
        QCOMPARE(spans->first().end, start.addMSecs(29500));
        QCOMPARE(spans->first().app, "org.kde.konsole");
        QCOMPARE(spans->first().title, "topdo — Konsole");
    }

    void rejectsWhatIsNotAnAnswer_data() {
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("not JSON") << QByteArray("<html>");
        QTest::newRow("an error") << QByteArray(R"({"message": "no such bucket"})");
        QTest::newRow("no timestamp") << reply({QJsonObject{{"duration", 1}}});
    }

    void rejectsWhatIsNotAnAnswer() {
        QFETCH(QByteArray, body);
        QVERIFY(!topdo::parseReply(body).has_value());
    }

    void namesApps_data() {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("name");
        QTest::newRow("reverse domain") << "org.kde.konsole" << "Konsole";
        QTest::newRow("mixed case") << "com.microsoft.VSCode" << "VSCode";
        QTest::newRow("plain") << "microsoft-edge" << "Microsoft-edge";
        QTest::newRow("ends in app") << "org.kde.kdeconnect.app" << "Kdeconnect";
        QTest::newRow("empty") << "" << "";
    }

    void namesApps() {
        QFETCH(QString, id);
        QFETCH(QString, name);
        QCOMPARE(topdo::appName(id), name);
    }

    void shortensTitles_data() {
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("expected");
        QTest::newRow("hyphen") << "paper.tex - Overleaf - Edge" << "paper.tex";
        QTest::newRow("dash") << "topdo : claude — Konsole" << "topdo : claude";
        QTest::newRow("dash first") << "a — b - c" << "a";
        QTest::newRow("none") << "plasmashell" << "plasmashell";
        QTest::newRow("hyphen in a word") << "aw-watcher" << "aw-watcher";
    }

    void shortensTitles() {
        QFETCH(QString, title);
        QFETCH(QString, expected);
        QCOMPARE(topdo::shortTitle(title), expected);
    }

    void mergesSlotsOfOneApp() {
        const QList<Span> spans{
            span("microsoft-edge", "paper - Overleaf", at(10, 2), 10),
            span("org.kde.konsole", "fish — Konsole", at(10, 12), 1), // a glance: noise
            span("microsoft-edge", "mail - Outlook", at(10, 13), 4),
            span("microsoft-edge", "paper - Overleaf", at(10, 17), 8),
            span("org.kde.konsole", "fish — Konsole", at(10, 50), 20),
        };
        const QList<ActivityBlock> expected{
            {
                .start = at(10, 2),
                .end = at(10, 25),
                .app = "Microsoft-edge",
                .title = "paper",
                .activeSeconds = 23LL * 60,
            },
            {
                .start = at(10, 50),
                .end = at(11, 10),
                .app = "Konsole",
                .title = "fish",
                .activeSeconds = 20LL * 60,
            },
        };
        QCOMPARE(topdo::activityBlocks(spans, testDay()), expected);
    }

    void skipsSlotsWithLittleTime() {
        const QList<Span> spans{span("org.kde.konsole", "fish", at(9, 0), 4)};
        QVERIFY(topdo::activityBlocks(spans, testDay()).isEmpty());
    }

    void splitsAtAnIdleSlot() {
        const QList<Span> spans{
            span("org.kde.konsole", "fish", at(9, 0), 15),
            span("org.kde.konsole", "fish", at(9, 30), 15),
        };
        QCOMPARE(topdo::activityBlocks(spans, testDay()).size(), 2);
    }

    void keepsToTheDay() {
        const QList<Span> spans{span("org.kde.konsole", "fish", at(23, 50), 30)};
        const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());
        QCOMPARE(blocks.size(), 1);
        QCOMPARE(blocks.first().end, at(0).addDays(1));
        QCOMPARE(topdo::appTimes(spans, testDay()),
                 (QList<AppTime>{{.app = "Konsole", .seconds = 10LL * 60}}));
    }

    void ranksApps() {
        const QList<Span> spans{
            span("org.kde.konsole", "a", at(9), 10),
            span("microsoft-edge", "b", at(10), 30),
            span("org.kde.kate", "c", at(11), 10),
        };
        const QList<AppTime> expected{
            {.app = "Microsoft-edge", .seconds = 1800},
            {.app = "Kate", .seconds = 600},
            {.app = "Konsole", .seconds = 600},
        };
        QCOMPARE(topdo::appTimes(spans, testDay()), expected);
    }

    // Blocks are sorted, never overlap, stay within the day, and hold no more time than their
    // length or than the records do.
    void blocksAreOrderedAndHonest() {
        // Overlapping records can fill the first and the last slot beyond the block's length.
        constexpr qint64 Overlap = 2LL * 15 * 60;
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 300; ++i) {
            const QList<Span> spans = randomSpans(random);
            const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());
            const QByteArray where = QStringLiteral("seed %1, day %2").arg(seed).arg(i).toUtf8();
            qint64 active = 0;
            for (qsizetype b = 0; b < blocks.size(); ++b) {
                const ActivityBlock &block = blocks.at(b);
                QVERIFY2(at(0) <= block.start && block.start < block.end, where);
                QVERIFY2(block.end <= at(0).addDays(1), where);
                QVERIFY2(block.activeSeconds <= block.start.secsTo(block.end) + Overlap, where);
                QVERIFY2(b == 0 || blocks.at(b - 1).end <= block.start, where);
                active += block.activeSeconds;
            }
            QVERIFY2(active <= secondsWithin(spans), where);
        }
    }
};

QTEST_GUILESS_MAIN(TestActivity)
#include "tst_activity.moc"
