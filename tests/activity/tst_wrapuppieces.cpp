#include "wrapuppieces.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::ActivityBlock;
using topdo::EventSpan;
using topdo::Piece;
using topdo::WrapUpInput;
using topdo::WrapUpPiece;

namespace {

QDate testDay() { return {2026, 11, 28}; }

QDateTime at(int hour, int minute = 0) { return {testDay(), QTime(hour, minute)}; }

constexpr int minute(int hour, int minute = 0) { return (hour * 60) + minute; }

ActivityBlock block(const QString &app, const QDateTime &start, const QDateTime &end) {
    return {.start = start, .end = end, .app = app, .title = app + " window"};
}

Piece session(qsizetype index, int start, int end) {
    return {.session = index, .date = testDay(), .start = start, .end = end, .running = false};
}

using Kind = WrapUpPiece::Kind;

// The kinds and times of the pieces, for short comparisons: "A 09:00-10:30".
QStringList shapes(const QList<WrapUpPiece> &pieces) {
    QStringList shapes;
    for (const WrapUpPiece &piece : pieces) {
        QString kind;
        switch (piece.kind) {
        case Kind::Active:
            kind = "A";
            break;
        case Kind::Phone:
            kind = "P";
            break;
        case Kind::Away:
            kind = "W";
            break;
        case Kind::Session:
            kind = "S";
            break;
        }
        const QTime start = QTime(0, 0).addSecs(piece.start * 60LL);
        const QTime end = QTime(0, 0).addSecs(piece.end * 60LL);
        const QString endText = piece.end == topdo::MinutesPerDay ? "24:00" : end.toString("HH:mm");
        shapes.append(kind + " " + start.toString("HH:mm") + "-" + endText);
    }
    return shapes;
}

quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

} // namespace

class TestWrapUpPieces : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void overlappingBlocksAreOnePieceButAbuttingStaySeparate() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(9), at(10)),
            block("VSCode", at(9, 45), at(10, 30)),
            block("Konsole", at(10, 30), at(11, 15)),
        };

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = blocks,
            .day = testDay(),
            .until = minute(11, 15),
            .dayStart = minute(9),
            .dayEnd = minute(23),
        });

        QCOMPARE(shapes(pieces), (QStringList{"A 09:00-10:30", "A 10:30-11:15"}));
        QCOMPARE(pieces.at(0).apps, (QStringList{"Edge", "VSCode"}));
        QCOMPARE(pieces.at(0).title, QString("Edge window"));
        QCOMPARE(pieces.at(0).blockStarts, QList<int>{minute(9, 45)});
        QCOMPARE(pieces.at(1).apps, (QStringList{"Konsole"}));
    }

    void wakingDayCoversMorningAndFifteenMinuteGaps() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(9), at(10)),
            block("Edge", at(10, 15), at(11)), // 15-minute gap: becomes away
            block("Okular", at(12), at(12, 30)),
        };

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = blocks,
            .day = testDay(),
            .until = minute(23),
        });

        QCOMPARE(shapes(pieces),
                 (QStringList{"W 08:00-09:00",
                              "A 09:00-10:00",
                              "W 10:00-10:15",
                              "A 10:15-11:00",
                              "W 11:00-12:00",
                              "A 12:00-12:30",
                              "W 12:30-23:00"}));
    }

    void laptopFreeDayStillOffersWakingHours() {
        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .day = testDay(),
            .until = minute(22),
        });

        QCOMPARE(shapes(pieces), QStringList{"W 08:00-22:00"});
    }

    void phoneBlocksFillAwayTimeWithoutDuplicatingPcTime() {
        const QList<ActivityBlock> pc{block("VSCode", at(9), at(11))};
        const QList<ActivityBlock> phone{
            block("WeChat", at(10), at(10, 30)), // overlaps PC: recorded on PC piece, no extra
            block("Bilibili", at(12), at(13)),   // outside PC: becomes a Phone piece
        };

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = pc,
            .phoneBlocks = phone,
            .day = testDay(),
            .until = minute(14),
        });

        QCOMPARE(shapes(pieces),
                 (QStringList{"W 08:00-09:00",
                              "A 09:00-11:00",
                              "W 11:00-12:00",
                              "P 12:00-13:00",
                              "W 13:00-14:00"}));
        QCOMPARE(pieces.at(1).phoneApps, QStringList{"WeChat"});
        QCOMPARE(pieces.at(3).apps, QStringList{"Bilibili"});
    }

    void calendarEventsCutPiecesAtTheirEdges() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(12))};
        const QList<EventSpan> events{{.start = minute(10), .end = minute(11)}};

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = blocks,
            .events = events,
            .day = testDay(),
            .until = minute(12),
            .dayStart = minute(9),
        });

        QCOMPARE(shapes(pieces), (QStringList{"A 09:00-10:00", "A 10:00-11:00", "A 11:00-12:00"}));
    }

    void sessionsAreSortedAlready() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(10, 30))};
        const QList<Piece> sessions{
            session(0, minute(9, 30), minute(10)),
            session(1, minute(7), minute(8)), // before waking day: still shown
        };

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = blocks,
            .sessions = sessions,
            .day = testDay(),
            .until = minute(10, 30),
        });

        QCOMPARE(shapes(pieces),
                 (QStringList{"S 07:00-08:00",
                              "W 08:00-09:00",
                              "A 09:00-09:30",
                              "S 09:30-10:00",
                              "A 10:00-10:30"}));
        QCOMPARE(pieces.at(3).session, 0);
        QCOMPARE(pieces.at(0).session, 1);
    }

    void aSessionsSliverIsDropped() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(10, 30))};
        const QList<Piece> sessions{session(0, minute(9), minute(10, 27))};

        QCOMPARE(shapes(topdo::wrapUpPieces({
                     .blocks = blocks,
                     .sessions = sessions,
                     .day = testDay(),
                     .until = minute(10, 30),
                     .dayStart = minute(9),
                 })),
                 QStringList{"S 09:00-10:27"});
    }

    void cutsSplitActiveAndAwayPieces() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(11))};

        const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
            .blocks = blocks,
            .day = testDay(),
            .until = minute(13),
            .dayStart = minute(9),
            .cuts = {minute(10), minute(12)},
        });

        QCOMPARE(shapes(pieces),
                 (QStringList{"A 09:00-10:00", "A 10:00-11:00", "W 11:00-12:00", "W 12:00-13:00"}));
    }

    void otherDaysDontCountAndLateActiveShowsWithoutSleepAway() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(23), QDateTime(testDay().addDays(1), QTime(0, 30)))};
        const QList<Piece> sessions{
            {.session = 0, .date = testDay().addDays(-1), .start = 0, .end = 60, .running = false}};

        QCOMPARE(shapes(topdo::wrapUpPieces({
                     .blocks = blocks,
                     .sessions = sessions,
                     .day = testDay(),
                     .until = topdo::MinutesPerDay,
                     .dayStart = minute(23),
                     .dayEnd = minute(23),
                 })),
                 QStringList{"A 23:00-24:00"});
    }

    void midpointCutSnapsCleanly() {
        QCOMPARE(topdo::midpointCut(minute(8), minute(11)), std::optional<int>(minute(9, 30)));
        QCOMPARE(topdo::midpointCut(minute(8), minute(8, 20)), std::optional<int>(minute(8, 10)));
        QCOMPARE(topdo::midpointCut(minute(8), minute(8, 8)), std::nullopt);
    }

    // Property: the unsorted pieces never lie over each other or over a session, and every piece
    // is long enough.
    void unsortedPiecesNeverOverlap() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            QList<ActivityBlock> blocks;
            for (int b = random.bounded(6); b > 0; --b) {
                const int start = random.bounded(96) * 15;
                const int length = (1 + random.bounded(8)) * 15;
                const QDateTime from = at(0).addSecs(start * 60LL);
                blocks.append(block("App", from, from.addSecs(length * 60LL)));
            }
            QList<ActivityBlock> phoneBlocks;
            for (int b = random.bounded(4); b > 0; --b) {
                const int start = random.bounded(96) * 15;
                const int length = (1 + random.bounded(4)) * 15;
                const QDateTime from = at(0).addSecs(start * 60LL);
                phoneBlocks.append(block("PhoneApp", from, from.addSecs(length * 60LL)));
            }
            QList<Piece> sessions;
            for (int s = random.bounded(3); s > 0; --s) {
                const int start = random.bounded(topdo::MinutesPerDay - 1);
                const int end = start + 1 + random.bounded(topdo::MinutesPerDay - start);
                sessions.append(session(sessions.size(), start, end));
            }
            QList<EventSpan> events;
            for (int e = random.bounded(3); e > 0; --e) {
                const int start = random.bounded(topdo::MinutesPerDay - 15);
                const int end =
                    start + 15 + random.bounded(std::min(180, topdo::MinutesPerDay - start - 14));
                events.append({.start = start, .end = end});
            }
            const QList<int> cuts{random.bounded(topdo::MinutesPerDay)};

            const QList<WrapUpPiece> pieces = topdo::wrapUpPieces({
                .blocks = blocks,
                .phoneBlocks = phoneBlocks,
                .sessions = sessions,
                .events = events,
                .day = testDay(),
                .until = topdo::MinutesPerDay,
                .cuts = cuts,
            });

            const QString where = QStringLiteral("seed %1, case %2").arg(seed).arg(i);
            for (qsizetype a = 0; a < pieces.size(); ++a) {
                const WrapUpPiece &first = pieces.at(a);
                QVERIFY2(first.kind == Kind::Session || first.end - first.start >= 5,
                         qPrintable(where));
                for (qsizetype b = a + 1; b < pieces.size(); ++b) {
                    const WrapUpPiece &second = pieces.at(b);
                    const bool bothSessions =
                        first.kind == Kind::Session && second.kind == Kind::Session;
                    const bool over = first.start < second.end && second.start < first.end;
                    QVERIFY2(bothSessions || !over, qPrintable(where));
                }
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestWrapUpPieces)
#include "tst_wrapuppieces.moc"
