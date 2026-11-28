#include "wrapuppieces.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::ActivityBlock;
using topdo::Piece;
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
        const QString kind = piece.kind == Kind::Active ? "A"
                             : piece.kind == Kind::Away ? "W"
                                                        : "S";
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
    void neighbouringBlocksAreOnePiece() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(9), at(10)),
            block("VSCode", at(9, 45), at(10, 30)),
        };

        const QList<WrapUpPiece> pieces =
            topdo::wrapUpPieces(blocks, {}, testDay(), minute(10, 30), {});

        QCOMPARE(shapes(pieces), QStringList{"A 09:00-10:30"});
        QCOMPARE(pieces.at(0).apps, (QStringList{"Edge", "VSCode"}));
        QCOMPARE(pieces.at(0).title, QString("Edge window"));
        QCOMPARE(pieces.at(0).blockStarts, QList<int>{minute(9, 45)});
    }

    void aLongGapIsAwayUpToNow() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(9), at(10)),
            block("Edge", at(10, 15), at(11)), // 15 minutes off: no away piece
            block("Okular", at(12), at(12, 30)),
        };

        const QList<WrapUpPiece> pieces =
            topdo::wrapUpPieces(blocks, {}, testDay(), minute(23), {});

        QCOMPARE(shapes(pieces),
                 (QStringList{"A 09:00-10:00",
                              "A 10:15-11:00",
                              "W 11:00-12:00",
                              "A 12:00-12:30",
                              "W 12:30-23:00"}));
    }

    void sessionsAreSortedAlready() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(10, 30))};
        const QList<Piece> sessions{
            session(0, minute(9, 30), minute(10)),
            session(1, minute(7), minute(8)), // before any block
        };

        const QList<WrapUpPiece> pieces =
            topdo::wrapUpPieces(blocks, sessions, testDay(), minute(10, 30), {});

        QCOMPARE(shapes(pieces),
                 (QStringList{"S 07:00-08:00", "A 09:00-09:30", "S 09:30-10:00", "A 10:00-10:30"}));
        QCOMPARE(pieces.at(2).session, 0);
        QCOMPARE(pieces.at(0).session, 1);
    }

    void aSessionsSliverIsDropped() {
        const QList<ActivityBlock> blocks{block("Edge", at(9), at(10, 30))};
        const QList<Piece> sessions{session(0, minute(9), minute(10, 27))};

        QCOMPARE(shapes(topdo::wrapUpPieces(blocks, sessions, testDay(), minute(10, 30), {})),
                 QStringList{"S 09:00-10:27"});
    }

    void cutsSplitAPiece() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(9), at(10)),
            block("VSCode", at(10), at(11)),
        };

        const QList<WrapUpPiece> pieces =
            topdo::wrapUpPieces(blocks, {}, testDay(), minute(11), {minute(10)});

        QCOMPARE(shapes(pieces), (QStringList{"A 09:00-10:00", "A 10:00-11:00"}));
        QVERIFY(pieces.at(1).blockStarts.isEmpty());
    }

    void otherDaysDontCount() {
        const QList<ActivityBlock> blocks{
            block("Edge", at(23), QDateTime(testDay().addDays(1), QTime(0, 30)))};
        const QList<Piece> sessions{
            {.session = 0, .date = testDay().addDays(-1), .start = 0, .end = 60, .running = false}};

        QCOMPARE(shapes(topdo::wrapUpPieces(blocks, sessions, testDay(), topdo::MinutesPerDay, {})),
                 QStringList{"A 23:00-24:00"});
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
            QList<Piece> sessions;
            for (int s = random.bounded(3); s > 0; --s) {
                const int start = random.bounded(topdo::MinutesPerDay - 1);
                const int end = start + 1 + random.bounded(topdo::MinutesPerDay - start);
                sessions.append(session(sessions.size(), start, end));
            }
            const QList<int> cuts{random.bounded(topdo::MinutesPerDay)};

            const QList<WrapUpPiece> pieces =
                topdo::wrapUpPieces(blocks, sessions, testDay(), topdo::MinutesPerDay, cuts);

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
