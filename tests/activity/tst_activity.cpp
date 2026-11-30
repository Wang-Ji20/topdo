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

QString queryOf(const QByteArray &request) {
    const QJsonObject object = QJsonDocument::fromJson(request).object();
    return object.value("query").toArray().first().toString();
}

QByteArray reply(const QJsonArray &events) { return QJsonDocument(QJsonArray{events}).toJson(); }

// A line of UsageReader.java's text: the record's time, its kind and the app's name.
QString usageRow(const QDateTime &time, const QString &kind, const QString &app = {}) {
    const QString millis = QString::number(time.toMSecsSinceEpoch());
    return app.isEmpty() ? QStringLiteral("%1\t%2\n").arg(millis, kind)
                         : QStringLiteral("%1\t%2\t%3\n").arg(millis, kind, app);
}

// A random phone day as UsageReader.java writes it: apps to the front and back, the screen off,
// in time order, up to now.
QString randomUsage(QRandomGenerator &random, const QDateTime &now) {
    const QStringList kinds{"front", "back", "off"};
    const QStringList apps{"WeChat", "Chrome", "Booking.com"};
    QString rows;
    QDateTime time = at(0).addSecs(-3600);
    const int count = random.bounded(100);
    for (int i = 0; i < count; ++i) {
        time = time.addSecs(random.bounded(0, 1800));
        if (time > now) {
            break;
        }
        const QString &kind = kinds.at(random.bounded(kinds.size()));
        const QString &app = apps.at(random.bounded(apps.size()));
        rows += usageRow(time, kind, kind == u"off" ? QString() : app);
    }
    return rows;
}

} // namespace

class TestActivity : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void asksForTheDayInLocalTime() {
        const QJsonObject request =
            QJsonDocument::fromJson(topdo::dayQuery(testDay(), 1, {})).object();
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

    void asksForSeveralDays() {
        const QJsonObject request =
            QJsonDocument::fromJson(topdo::dayQuery(testDay(), 7, {})).object();
        const QString period = request.value("timeperiods").toArray().first().toString();
        QCOMPARE(QDateTime::fromString(period.split(u'/').at(1), Qt::ISODate), at(0).addDays(7));
    }

    // Watching a video is time at the computer, though the keyboard and mouse rest.
    void countsAVideoAsPresent() {
        const QString query = queryOf(topdo::dayQuery(testDay(), 1, {"aw-watcher-web-chrome_h"}));
        QVERIFY(query.contains("filter_keyvals(win, \"app\", [\"vlc\", "));
        QVERIFY(
            query.contains("query_bucket(\"aw-watcher-web-chrome_h\")), \"audible\", [true]))"));
        QVERIFY(query.contains("filter_period_intersect(win, active)"));
    }

    // Without a browser extension the query names no browser bucket: the server fails a query
    // that names a bucket it doesn't have.
    void asksNoBrowserWithoutOne() {
        const QString query = queryOf(topdo::dayQuery(testDay(), 1, {}));
        QVERIFY(!query.contains("audible"));
        QVERIFY(query.contains("filter_period_intersect(win, active)"));
    }

    void picksTheBrowserBucketsOfThisComputer() {
        const QJsonObject buckets{
            {"aw-watcher-afk_h", QJsonObject{{"hostname", "h"}}},
            {"aw-watcher-window_h", QJsonObject{{"hostname", "h"}}},
            {"aw-watcher-web-chrome_h", QJsonObject{{"hostname", "h"}}},
            {"aw-watcher-web-firefox_h", QJsonObject{{"hostname", "h"}}},
            {"aw-watcher-web-chrome", QJsonObject{{"hostname", "unknown"}}},
            {"aw-watcher-web-chrome_other", QJsonObject{{"hostname", "other"}}},
            {"aw-watcher-web-\"x", QJsonObject{{"hostname", "h"}}}, // would break the query
        };
        const auto web = topdo::webBuckets(QJsonDocument(buckets).toJson());
        QVERIFY(web.has_value());
        QCOMPARE(*web, QStringList({"aw-watcher-web-chrome_h", "aw-watcher-web-firefox_h"}));
    }

    void rejectsABucketListThatIsNone() {
        QVERIFY(!topdo::webBuckets("[]").has_value());
        QVERIFY(!topdo::webBuckets("not json").has_value());
    }

    void addsUpTheTimeNamingAProject() {
        const QList<Span> spans = {
            {.start = at(9), .end = at(10), .app = "edge", .title = "CVPR2027_AidWalk - Overleaf"},
            {.start = at(10), .end = at(10, 30), .app = "konsole", .title = "aidwalk: make"},
            {.start = at(11), .end = at(12), .app = "edge", .title = "Mail"},
            {.start = at(23), .end = at(23).addSecs(7200), .app = "x", .title = "AidWalk"},
        };

        QCOMPARE(topdo::secondsNaming(spans, "AidWalk", at(0), at(0).addDays(1)),
                 qint64{150} * 60); // 1 h, 30 min and the last one, cut at midnight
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
                .activeSeconds = 22LL * 60, // its own time: the glance at Konsole isn't Edge's
                .lane = 0,
                .shared = false,
            },
            {
                .start = at(10, 50),
                .end = at(11, 10),
                .app = "Konsole",
                .title = "fish",
                .activeSeconds = 20LL * 60,
                .lane = 0,
                .shared = false,
            },
        };
        QCOMPARE(topdo::activityBlocks(spans, testDay()), expected);
    }

    void showsTwoAppsSideBySide() {
        const QList<Span> spans{
            span("com.microsoft.VSCode", "main.cpp - topdo", at(9, 0), 8),
            span("microsoft-edge", "docs - Qt", at(9, 8), 6),
            span("com.microsoft.VSCode", "main.cpp - topdo", at(9, 15), 15),
            span("org.kde.konsole", "fish", at(9, 30), 15),
        };

        const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());

        QCOMPARE(blocks.size(), 3);
        QCOMPARE(blocks.at(0).app, QString("VSCode"));
        QCOMPARE(blocks.at(0).end, at(9, 30));
        QCOMPARE(blocks.at(0).lane, 0);
        QCOMPARE(blocks.at(1).app, QString("Microsoft-edge"));
        QCOMPARE(blocks.at(1).end, at(9, 14));
        QCOMPARE(blocks.at(1).lane, 1);
        QVERIFY(blocks.at(0).shared && blocks.at(1).shared);
        QCOMPARE(blocks.at(2).app, QString("Konsole"));
        QCOMPARE(blocks.at(2).lane, 0);
        QVERIFY(!blocks.at(2).shared);
    }

    void needsFiveMinutesForASecondApp() {
        const QList<Span> spans{
            span("com.microsoft.VSCode", "main.cpp", at(9, 0), 11),
            span("microsoft-edge", "docs", at(9, 11), 4),
        };

        const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());

        QCOMPARE(blocks.size(), 1);
        QCOMPARE(blocks.first().app, QString("VSCode"));
    }

    void ordersAppsByTheirFirstBlock() {
        const QList<Span> spans{
            span("org.kde.konsole", "a", at(11), 20),
            span("microsoft-edge", "b", at(9), 20),
            span("org.kde.konsole", "a", at(13), 20),
        };

        const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());

        QCOMPARE(topdo::appsInOrder(blocks), (QStringList{"Microsoft-edge", "Konsole"}));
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

    // Blocks are sorted, stay within the day, and hold no more time than their length or than
    // the records do. At most two cover any moment; blocks of one lane never overlap, and a block
    // is shared exactly when it overlaps another.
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
                QVERIFY2(b == 0 || blocks.at(b - 1).start <= block.start, where);
                int covering = 0; // the blocks that cover the moment this one starts
                bool overlapsAnother = false;
                for (qsizetype o = 0; o < blocks.size(); ++o) {
                    const ActivityBlock &other = blocks.at(o);
                    const bool overlap = other.start < block.end && block.start < other.end;
                    covering += other.start <= block.start && block.start < other.end ? 1 : 0;
                    overlapsAnother = overlapsAnother || (o != b && overlap);
                    QVERIFY2(o == b || !overlap || other.lane != block.lane, where);
                }
                QVERIFY2(covering <= 2, where);
                QVERIFY2(block.shared == overlapsAnother, where);
                active += block.activeSeconds;
            }
            QVERIFY2(active <= secondsWithin(spans), where);
        }
    }
    // Phone: an app is in front from its "front" to the next "front", "off", or its own "back".
    void readsThePhonesUsage() {
        const QString rows =
            usageRow(at(9), "front", "WeChat") + usageRow(at(9, 10), "front", "Chrome") +
            // Android may write the last app's "back" after the next "front".
            usageRow(at(9, 10, 1), "back", "WeChat") + usageRow(at(9, 30), "back", "Chrome") +
            usageRow(at(10), "front", "WeChat") + usageRow(at(10, 5), "off");
        const QList<Span> expected{
            span("WeChat", {}, at(9), 10),
            span("Chrome", {}, at(9, 10), 20),
            span("WeChat", {}, at(10), 5),
        };
        QCOMPARE(topdo::usageSpans(rows, at(12)), expected);
    }

    void endsTheAppInFrontAtNow() {
        const QString rows = usageRow(at(9), "front", "WeChat");
        QCOMPARE(topdo::usageSpans(rows, at(9, 20)), QList<Span>{span("WeChat", {}, at(9), 20)});
    }

    // appName() reads dots as the parts of an id; a dot leader looks the same.
    void keepsANameWithDotsWhole() {
        const QString rows = usageRow(at(9), "front", "Booking.com") + usageRow(at(9, 10), "off");
        const QList<Span> spans = topdo::usageSpans(rows, at(12));
        QCOMPARE(spans.size(), 1);
        QCOMPARE(topdo::appName(spans.first().app), QStringLiteral("Booking\u2024com"));
    }

    void skipsLinesItCantRead() {
        const QString rows = QStringLiteral("soon\tfront\tWeChat\n") +
                             usageRow(at(9), "front", "WeChat") + QStringLiteral("garbage\n") +
                             usageRow(at(9, 10), "sideways", "WeChat") + usageRow(at(9, 20), "off");
        QCOMPARE(topdo::usageSpans(rows, at(12)), QList<Span>{span("WeChat", {}, at(9), 20)});
    }

    // Spans are in order, never overlap, have a length and end by now.
    void phoneSpansFollowOneAnother() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 300; ++i) {
            const QDateTime now = at(0).addSecs(random.bounded(0, 24 * 3600));
            const QList<Span> spans = topdo::usageSpans(randomUsage(random, now), now);
            const QByteArray where = QStringLiteral("seed %1, day %2").arg(seed).arg(i).toUtf8();
            for (qsizetype s = 0; s < spans.size(); ++s) {
                QVERIFY2(spans.at(s).start < spans.at(s).end, where);
                QVERIFY2(spans.at(s).end <= now, where);
                QVERIFY2(s == 0 || spans.at(s - 1).end <= spans.at(s).start, where);
            }
        }
    }

    void splitsSameAppWhenDominantTitleChanges() {
        const QList<Span> spans{
            span("microsoft-edge", "CVPR2027 - Overleaf", at(9, 0), 30),
            span("microsoft-edge", "Bilibili - Edge", at(9, 30), 30),
        };
        const QList<ActivityBlock> blocks = topdo::activityBlocks(spans, testDay());
        QCOMPARE(blocks.size(), 2);
        QCOMPARE(blocks.at(0).title, QString("CVPR2027"));
        QCOMPARE(blocks.at(0).end, at(9, 30));
        QCOMPARE(blocks.at(1).title, QString("Bilibili"));
        QCOMPARE(blocks.at(1).start, at(9, 30));
    }

    void rendersAndParsesPhoneDay() {
        const QList<Span> spans{
            span("WeChat", {}, at(8, 15), 10),
            {.start = at(8, 25, 30), .end = at(8, 32), .app = "WeChat", .title = {}},
            {.start = at(9, 0), .end = at(9, 0).addSecs(15), .app = "Clock", .title = {}}, // < 30s
            span("Bilibili", {}, at(12, 10), 35),
        };
        const QString text = topdo::renderPhoneDay(spans, testDay());
        QCOMPARE(text, QStringLiteral("08:15-08:32 WeChat\n12:10-12:45 Bilibili\n"));
        const QList<Span> parsed = topdo::parsePhoneDay(text, testDay());
        QCOMPARE(parsed.size(), 2);
        QCOMPARE(parsed.at(0).start, at(8, 15));
        QCOMPARE(parsed.at(0).end, at(8, 32));
        QCOMPARE(parsed.at(0).app, QString("WeChat"));
        QCOMPARE(parsed.at(1).app, QString("Bilibili"));
        QCOMPARE(topdo::renderPhoneDay(parsed, testDay()), text);
    }
};

QTEST_GUILESS_MAIN(TestActivity)
#include "tst_activity.moc"
