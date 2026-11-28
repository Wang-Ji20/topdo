#include "randomfile.h"
#include "timelog.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Document;
using topdo::Piece;
using topdo::Session;
using topdo::SessionInput;

namespace {

QDate today() { return {2026, 11, 28}; }

QDateTime at(int hour, int minute, int daysFromToday = 0) {
    return {today().addDays(daysFromToday), QTime(hour, minute)};
}

// The example in docs/design/timer.md.
Document example() {
    const QStringList lines{
        "2026-11-28 09:30-11:05 +AidWalk",
        "2026-11-28 11:20-12:00 +topdo sync bug",
        "2026-11-28 13:00-13:45 +AidWalk reading group",
        "2026-11-28 14:10- +AidWalk",
    };
    return {.lines = lines};
}

int totalMinutes(const Document &document, const QDateTime &now) {
    const QList<Piece> pieces = topdo::sessionPieces(topdo::findSessions(document), now);
    return topdo::minutesIn(pieces, QDate(2000, 1, 1), QDate(2100, 1, 1));
}

// The lines that aren't running sessions, in order: what stopping the timer must leave alone.
QStringList linesBesideRunning(const Document &document) {
    QStringList lines = document.lines;
    const QList<Session> sessions = topdo::findSessions(document);
    for (qsizetype i = sessions.size() - 1; i >= 0; --i) {
        if (!sessions.at(i).end) {
            lines.removeAt(sessions.at(i).line);
        }
    }
    return lines;
}

// Whether `part` is `whole` with some lines left out.
bool isSubsequence(const QStringList &part, const QStringList &whole) {
    qsizetype next = 0;
    for (const QString &line : whole) {
        if (next < part.size() && part.at(next) == line) {
            ++next;
        }
    }
    return next == part.size();
}

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

template <typename Check>
void forRandomFiles(Check check) {
    const quint32 seed = propertySeed();
    qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
    QRandomGenerator random(seed);
    for (int i = 0; i < 2000; ++i) {
        const Document document = topdo::parse(topdo::test::randomTimeFile(random));
        check(document, random, QStringLiteral("seed %1, file %2").arg(seed).arg(i));
        if (QTest::currentTestFailed()) {
            return;
        }
    }
}

} // namespace

class TestTimelog : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void readsTheExample() {
        const QList<Session> sessions = topdo::findSessions(example());

        QCOMPARE(sessions.size(), 4);
        QCOMPARE(sessions.at(0).date, today());
        QCOMPARE(sessions.at(0).start, (9 * 60) + 30);
        QCOMPARE(sessions.at(0).end, (11 * 60) + 5);
        QCOMPARE(sessions.at(0).project, QString("AidWalk"));
        QCOMPARE(sessions.at(1).note, QString("sync bug"));
        QCOMPARE(sessions.at(3).end, std::nullopt);
        QCOMPARE(topdo::runningSession(sessions), 3);
    }

    void theFirstProjectWordIsTheProject() {
        const QList<Session> sessions = topdo::findSessions(
            {.lines = {"2026-11-28 09:00-10:00 reading +AidWalk +Other @desk"}});

        QCOMPARE(sessions.at(0).project, QString("AidWalk"));
        QCOMPARE(sessions.at(0).note, QString("reading +Other @desk"));
    }

    // docs/design/wrapup.md: an @word before any +word makes the session an area's.
    void theFirstAtWordIsAnArea() {
        const QList<Session> sessions =
            topdo::findSessions({.lines = {
                                     "2026-11-28 19:00-20:10 @body walk",
                                     "2026-11-28 20:10-21:00 call @people +Work",
                                 }});

        QCOMPARE(sessions.size(), 2);
        QCOMPARE(sessions.at(0).project, QString("body"));
        QVERIFY(sessions.at(0).area);
        QCOMPARE(sessions.at(0).note, QString("walk"));
        QCOMPARE(sessions.at(1).project, QString("people"));
        QVERIFY(sessions.at(1).area);
        QCOMPARE(sessions.at(1).note, QString("call +Work"));
    }

    void writesAnAreasLine() {
        const SessionInput input{.date = today(),
                                 .start = 19 * 60,
                                 .end = 20 * 60,
                                 .project = "body",
                                 .area = true,
                                 .note = ""};

        QCOMPARE(topdo::sessionLine(input), QString("2026-11-28 19:00-20:00 @body"));
        QCOMPARE(topdo::parseSessionInput("19:00-20:00 @body", today()), input);
    }

    // Areas count after the projects, and never for a project of the same name.
    void sumsAreasAfterProjects() {
        const Document document{.lines = {
                                    "2026-11-28 09:00-09:30 +rest",
                                    "2026-11-28 12:00-15:00 @rest",
                                    "2026-11-28 16:00-17:00 +AidWalk",
                                }};
        const QList<Session> sessions = topdo::findSessions(document);
        const QList<Piece> pieces = topdo::sessionPieces(sessions, at(23, 0));

        const QList<topdo::ProjectTime> times =
            topdo::timePerProject(sessions, pieces, today(), today());

        QCOMPARE(times.size(), 3);
        QCOMPARE(times.at(0), (topdo::ProjectTime{.project = "AidWalk", .minutes = 60}));
        QCOMPARE(times.at(1), (topdo::ProjectTime{.project = "rest", .minutes = 30}));
        QCOMPARE(times.at(2),
                 (topdo::ProjectTime{.project = "rest", .area = true, .minutes = 180}));
        QCOMPARE(topdo::minutesIn(topdo::piecesOf(sessions, pieces, "rest"), today(), today()), 30);
    }

    void sortsASessionIntoAnotherTray() {
        const Document document{.lines = {
                                    "2026-11-28 09:30-11:05 reading +AidWalk notes",
                                    "2026-11-28 19:00-20:00  @body walk +Work",
                                }};

        const Document toArea = topdo::setSessionTray(document, 0, "learning", true);
        const Document toProject = topdo::setSessionTray(document, 1, "topdo", false);

        QCOMPARE(toArea.lines.at(0), QString("2026-11-28 09:30-11:05 reading @learning notes"));
        QCOMPARE(toArea.lines.at(1), document.lines.at(1));
        QCOMPARE(toProject.lines.at(1), QString("2026-11-28 19:00-20:00  +topdo walk +Work"));
    }

    // Property: a new tray changes only the session's own line, and reads back as that tray.
    void aNewTrayChangesOnlyItsLine() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const Document document = topdo::parse(topdo::test::randomTimeFile(random));
            const QList<Session> sessions = topdo::findSessions(document);
            if (sessions.isEmpty()) {
                continue;
            }
            const auto session = random.bounded(static_cast<int>(sessions.size()));
            const bool area = random.bounded(2) == 0;

            const Document edited = topdo::setSessionTray(document, session, "Tray", area);

            const QString where = QStringLiteral("seed %1, file %2").arg(seed).arg(i);
            const qsizetype line = sessions.at(session).line;
            QStringList others = edited.lines;
            QStringList before = document.lines;
            others.removeAt(line);
            before.removeAt(line);
            QVERIFY2(others == before, qPrintable(where));
            const Session read = topdo::findSessions(edited).at(session);
            QVERIFY2(read.project == "Tray" && read.area == area, qPrintable(where));
            QVERIFY2(read.note == sessions.at(session).note, qPrintable(where));
        }
    }

    void startsATimerOnAnArea() {
        const Document started = topdo::startTimer(
            example(), {.project = "rest", .area = true, .note = "tea"}, at(16, 0));

        QCOMPARE(started.lines.last(), QString("2026-11-28 16:00- @rest tea"));
    }

    void keepsLinesThatBreakTheRules() {
        const Document document{
            .lines =
                {
                    "notes",
                    "",
                    "2026-11-28 9:30-10:00 +OneDigit",
                    "2026-11-28 11:00-10:00 +Backwards",
                    "2026-11-28 10:00-10:00 +Empty",
                    "2026-11-28 23:00-24:30 +PastMidnight",
                    "2026-11-28 24:00- +AtMidnight",
                    "2026-11-28 10:00-11:00 no project",
                    "2026-13-01 10:00-11:00 +BadDate",
                    " 2026-11-28 10:00-11:00 +Indented",
                    "2026-11-28 23:00-24:00 +Late",
                },
        };

        QCOMPARE(topdo::findSessions(document).size(), 1);
        QCOMPARE(topdo::findSessions(document).at(0).end, 24 * 60);
        QCOMPARE(topdo::unreadableLines(document), (QList<qsizetype>{0, 2, 3, 4, 5, 6, 7, 8, 9}));
    }

    void theLatestRunningSessionRuns() {
        const QList<Session> sessions = topdo::findSessions({
            .lines =
                {
                    "2026-11-28 14:00- +Later",
                    "2026-11-28 09:00- +Earlier",
                    "2026-11-28 15:00-16:00 +Done",
                },
        });

        QCOMPARE(topdo::runningSession(sessions), 0);
        QCOMPARE(topdo::runningSession(topdo::findSessions({.lines = {"x"}})), std::nullopt);
    }

    void aRunningSessionEndsNowOrWhereTheNextOneStarts() {
        const QList<Session> sessions = topdo::findSessions({
            .lines =
                {
                    "2026-11-28 09:00- +Earlier",
                    "2026-11-28 14:00- +Later",
                    "2026-11-28 18:00- +NotYet",
                },
        });

        const QList<Piece> pieces = topdo::sessionPieces(sessions, at(15, 34));

        QCOMPARE(pieces.size(), 2);
        QCOMPARE(pieces.at(0),
                 (Piece{.session = 0, .date = today(), .start = 540, .end = 840, .running = true}));
        QCOMPARE(pieces.at(1),
                 (Piece{.session = 1, .date = today(), .start = 840, .end = 934, .running = true}));
    }

    void aRunningSessionIsCutAtMidnight() {
        const QList<Session> sessions =
            topdo::findSessions({.lines = {"2026-11-27 23:10- +AidWalk"}});

        const QList<Piece> pieces = topdo::sessionPieces(sessions, at(0, 40));

        QCOMPARE(pieces.size(), 2);
        QCOMPARE(pieces.at(0).date, today().addDays(-1));
        QCOMPARE(pieces.at(0).start, (23 * 60) + 10);
        QCOMPARE(pieces.at(0).end, 24 * 60);
        QCOMPARE(pieces.at(1).date, today());
        QCOMPARE(pieces.at(1).end, 40);
    }

    void sumsTheTimePerProject() {
        const QList<Session> sessions = topdo::findSessions(example());
        const QList<Piece> pieces = topdo::sessionPieces(sessions, at(15, 34));

        const QList<topdo::ProjectTime> times =
            topdo::timePerProject(sessions, pieces, today(), today());

        QCOMPARE(times.size(), 2);
        QCOMPARE(times.at(0), (topdo::ProjectTime{.project = "AidWalk", .minutes = 95 + 45 + 84}));
        QCOMPARE(times.at(1), (topdo::ProjectTime{.project = "topdo", .minutes = 40}));
        QCOMPARE(topdo::minutesIn(topdo::piecesOf(sessions, pieces, "topdo"), today(), today()),
                 40);
        QVERIFY(topdo::timePerProject(sessions, pieces, today().addDays(1), today().addDays(7))
                    .isEmpty());
    }

    void findsSessionsOverEachOther() {
        const QList<Session> sessions = topdo::findSessions({
            .lines =
                {
                    "2026-11-28 09:00-10:00 +A",
                    "2026-11-28 10:00-11:00 +B",
                    "2026-11-28 10:30-10:45 +C",
                    "2026-11-27 10:30-10:45 +D",
                },
        });

        const QSet<qsizetype> found =
            topdo::overlappingSessions(topdo::sessionPieces(sessions, at(12, 0)));

        QCOMPARE(found, (QSet<qsizetype>{1, 2}));
    }

    void readsATypedSession() {
        const SessionInput expected{
            .date = today(),
            .start = 570,
            .end = 665,
            .project = "AidWalk",
            .note = "reading",
        };
        const std::optional<QDate> dated =
            topdo::parseSessionInput("2026-11-20 9:30-11:05 +AidWalk", today())
                .transform([](const SessionInput &input) { return input.date; });

        QCOMPARE(topdo::parseSessionInput("  9:30-11:05  +AidWalk reading ", today()), expected);
        QCOMPARE(topdo::sessionLine(expected), QString("2026-11-28 09:30-11:05 +AidWalk reading"));
        QCOMPARE(dated, QDate(2026, 11, 20));
        QCOMPARE(topdo::parseSessionInput("9:30- +AidWalk", today()),
                 (SessionInput{.date = today(),
                               .start = 570,
                               .end = std::nullopt,
                               .project = "AidWalk",
                               .note = ""}));
        QCOMPARE(topdo::parseSessionInput("9:30-11:05", today()), std::nullopt);
        QCOMPARE(topdo::parseSessionInput("11:05-9:30 +AidWalk", today()), std::nullopt);
        QCOMPARE(topdo::parseSessionInput("", today()), std::nullopt);
    }

    void findsWhereTheUserLeft() {
        const Session running = topdo::findSessions({.lines = {"2026-11-28 09:00- +A"}}).at(0);
        const QList<QDateTime> ends{at(8, 30), at(11, 15), at(12, 10)};

        QCOMPARE(topdo::awaySince(running, ends, at(12, 39)), std::nullopt);
        QCOMPARE(topdo::awaySince(running, ends, at(12, 40)), at(12, 10));
        QCOMPARE(topdo::awaySince(running, {}, at(9, 45)), at(9, 0)); // no block: its start
        QCOMPARE(topdo::awaySince(running, {at(13, 0)}, at(12, 50)), std::nullopt); // a block runs
    }

    void aProjectKeepsItsHue() {
        QCOMPARE(topdo::projectHue("AidWalk"), topdo::projectHue("AidWalk"));
        QVERIFY(topdo::projectHue("AidWalk") != topdo::projectHue("topdo"));
        QVERIFY(topdo::projectHue("中文") >= 0 && topdo::projectHue("中文") < 1);
    }

    void writesLengths() {
        QCOMPARE(topdo::clockLength(84), QString("1:24"));
        QCOMPARE(topdo::clockLength(5), QString("0:05"));
        QCOMPARE(topdo::length(40), QString("40 min"));
        QCOMPARE(topdo::length(182), QString("3 h 02"));
    }

    void stopsTheTimer() {
        const Document stopped = topdo::stopTimer(example(), at(15, 34));

        QCOMPARE(stopped.lines.at(3), QString("2026-11-28 14:10-15:34 +AidWalk"));
        QCOMPARE(stopped.lines.first(3), example().lines.first(3));
    }

    void stoppingAfterMidnightWritesALinePerDay() {
        const Document document{.lines = {"2026-11-26 23:10- +AidWalk note", "after"}};

        const Document stopped = topdo::stopTimer(document, at(0, 40));

        QCOMPARE(stopped.lines,
                 (QStringList{
                     "2026-11-26 23:10-24:00 +AidWalk note",
                     "2026-11-27 00:00-24:00 +AidWalk note",
                     "2026-11-28 00:00-00:40 +AidWalk note",
                     "after",
                 }));
    }

    void stoppingAtTheStartRemovesTheSession() {
        const Document document{.lines = {"2026-11-28 14:10- +AidWalk", "after"}};

        QCOMPARE(topdo::stopTimer(document, at(14, 10)).lines, QStringList{"after"});
        QCOMPARE(topdo::stopTimer(document, at(12, 0)).lines, QStringList{"after"});
    }

    void startingStopsTheRunningTimer() {
        const Document document{.lines = {"2026-11-28 14:10- +AidWalk", ""}};

        const Document started = topdo::startTimer(
            document, {.project = "topdo", .area = false, .note = "sync bug"}, at(15, 0));

        QCOMPARE(started.lines,
                 (QStringList{
                     "2026-11-28 14:10-15:00 +AidWalk",
                     "2026-11-28 15:00- +topdo sync bug",
                     "",
                 }));
    }

    void editsAndRemovesASession() {
        const SessionInput input{
            .date = today(),
            .start = 600,
            .end = 660,
            .project = "X",
            .note = "",
        };

        const Document edited = topdo::setSession(example(), 1, input);
        const Document removed = topdo::removeSession(example(), 1);

        QCOMPARE(edited.lines.at(1), QString("2026-11-28 10:00-11:00 +X"));
        QCOMPARE(removed.lines.size(), 3);
        QCOMPARE(removed.lines.at(1), example().lines.at(2));
    }

    // Properties over random files; see AGENTS.md, "Testing".

    void aWrittenSessionReadsBack() {
        forRandomFiles(
            [](const Document &document, QRandomGenerator &random, const QString &where) {
                const SessionInput input{
                    .date = today(),
                    .start = random.bounded(600),
                    .end = 600 + random.bounded(840),
                    .project = "P",
                    .note = random.bounded(2) == 0 ? QString() : "a note",
                };
                const Document added = topdo::addSession(document, input);
                const QList<Session> sessions = topdo::findSessions(added);
                const auto found = std::ranges::find(
                    sessions, topdo::sessionLine(input), [&added](const Session &s) {
                        return added.lines.at(s.line);
                    });
                QVERIFY2(found != sessions.end(), qPrintable(where));
                QCOMPARE(found->start, input.start);
                QCOMPARE(found->end, input.end);
                QCOMPARE(found->note, input.note);
            });
    }

    void anEditChangesOnlyItsOwnLine() {
        forRandomFiles(
            [](const Document &document, QRandomGenerator &random, const QString &where) {
                const QList<Session> sessions = topdo::findSessions(document);
                if (sessions.isEmpty()) {
                    return;
                }
                const auto picked = random.bounded(static_cast<int>(sessions.size()));
                const SessionInput input{
                    .date = today(),
                    .start = 60,
                    .end = 120,
                    .project = "Q",
                    .note = "",
                };
                const Document edited = topdo::setSession(document, picked, input);
                const Document removed = topdo::removeSession(document, picked);
                const qsizetype line = sessions.at(picked).line;
                for (qsizetype i = 0; i < document.lines.size(); ++i) {
                    if (i != line) {
                        QVERIFY2(edited.lines.at(i) == document.lines.at(i), qPrintable(where));
                    }
                }
                QStringList expected = document.lines;
                expected.removeAt(line);
                QVERIFY2(removed.lines == expected, qPrintable(where));
            });
    }

    void stoppingKeepsTheOtherLinesAndTheTime() {
        forRandomFiles([](const Document &document,
                          QRandomGenerator &random,
                          const QString &where) {
            const QDateTime now = at(random.bounded(24), random.bounded(60), random.bounded(2));
            const Document stopped = topdo::stopTimer(document, now);

            QVERIFY2(!topdo::runningSession(topdo::findSessions(stopped)), qPrintable(where));
            QVERIFY2(isSubsequence(linesBesideRunning(document), stopped.lines), qPrintable(where));
            QVERIFY2(totalMinutes(stopped, now) == totalMinutes(document, now), qPrintable(where));
            QVERIFY2(topdo::unreadableLines(stopped).size() ==
                         topdo::unreadableLines(document).size(),
                     qPrintable(where));
        });
    }

    void startingLeavesOneRunningSession() {
        forRandomFiles(
            [](const Document &document, QRandomGenerator &random, const QString &where) {
                const QDateTime now = at(random.bounded(24), random.bounded(60), 1);
                const Document started =
                    topdo::startTimer(document, {.project = "New", .area = false, .note = ""}, now);
                const QList<Session> sessions = topdo::findSessions(started);
                const auto running =
                    std::ranges::count_if(sessions, [](const Session &s) { return !s.end; });

                QVERIFY2(running == 1, qPrintable(where));
                QVERIFY2(sessions.at(topdo::runningSession(sessions).value()).project == "New",
                         qPrintable(where));
            });
    }

    void theProjectsAddUpToTheDay() {
        forRandomFiles([](const Document &document, QRandomGenerator &, const QString &where) {
            const QList<Session> sessions = topdo::findSessions(document);
            const QList<Piece> pieces = topdo::sessionPieces(sessions, at(18, 0));
            int sum = 0;
            for (const topdo::ProjectTime &time :
                 topdo::timePerProject(sessions, pieces, today(), today())) {
                sum += time.minutes;
            }
            QVERIFY2(sum == topdo::minutesIn(pieces, today(), today()), qPrintable(where));
        });
    }
};

QTEST_GUILESS_MAIN(TestTimelog)
#include "tst_timelog.moc"
