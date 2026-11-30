#include "document.h"
#include "merge.h"
#include "randomfile.h"

#include <QSet>
#include <QTest>

using topdo::Document;
using topdo::merge3;

namespace {

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

Document lines(const QStringList &lines) { return Document{.lines = lines}; }

// A copy of `document` with a few random edits: lines removed, changed and added.
Document randomEdit(const Document &document, QRandomGenerator &random) {
    QStringList lines = document.lines;
    const int edits = random.bounded(4);
    for (int i = 0; i < edits; ++i) {
        const auto at = static_cast<qsizetype>(random.bounded(static_cast<int>(lines.size()) + 1));
        const int kind = random.bounded(3);
        const QString fresh = QStringLiteral("edit %1").arg(random.generate());
        if (kind == 0 && at < lines.size()) {
            lines.removeAt(at);
        } else if (kind == 1 && at < lines.size()) {
            lines[at] = fresh;
        } else {
            lines.insert(at, fresh);
        }
    }
    return Document{.lines = lines};
}

// The lines of `edited` that `base` doesn't have: what one side added or changed.
QStringList newLines(const Document &base, const Document &edited) {
    const QSet<QString> old(base.lines.begin(), base.lines.end());
    QStringList added;
    for (const QString &line : edited.lines) {
        if (!old.contains(line)) {
            added.append(line);
        }
    }
    return added;
}

} // namespace

class TestMerge : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void mergesEditsToDifferentLines() {
        const Document base = lines({"Buy milk", "Call the bank", "Write report"});
        const Document local = lines({"x 2026-11-22 Buy milk", "Call the bank", "Write report"});
        const Document remote = lines({"Buy milk", "Call the bank", "Write report due:2026-11-25"});
        const Document expected =
            lines({"x 2026-11-22 Buy milk", "Call the bank", "Write report due:2026-11-25"});
        QCOMPARE(merge3(base, local, remote), expected);
    }

    void keepsLinesAddedOnBothSides() {
        const Document base = lines({"Buy milk"});
        const Document local = lines({"Buy milk", "From the desktop"});
        const Document remote = lines({"Buy milk", "From the phone"});
        QCOMPARE(merge3(base, local, remote),
                 lines({"Buy milk", "From the desktop", "From the phone"}));
    }

    void takesTheSameChangeOnce() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document both = lines({"x 2026-11-22 Buy milk", "Call the bank"});
        QCOMPARE(merge3(base, both, both), both);
    }

    void keepsBothVersionsOfALineChangedTwice() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document local = lines({"Buy oat milk", "Call the bank"});
        const Document remote = lines({"Buy milk +Shop", "Call the bank"});
        QCOMPARE(merge3(base, local, remote),
                 lines({"Buy oat milk", "Buy milk +Shop", "Call the bank"}));
    }

    // The phone ticks the last todo while the desktop appends one: no second, open copy.
    void takesAChangeNextToLinesAddedAfterIt() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document phone = lines({"Buy milk", "x 2026-11-29 Call the bank"});
        const Document desktop = lines({"Buy milk", "Call the bank", "Write report"});
        const Document expected = lines({"Buy milk", "x 2026-11-29 Call the bank", "Write report"});
        QCOMPARE(merge3(base, phone, desktop), expected);
        QCOMPARE(merge3(base, desktop, phone), expected);
    }

    void takesAChangeNextToLinesAddedBeforeIt() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document local = lines({"x 2026-11-29 Buy milk", "Call the bank"});
        const Document remote = lines({"Write report", "Buy milk", "Call the bank"});
        const Document expected = lines({"Write report", "x 2026-11-29 Buy milk", "Call the bank"});
        QCOMPARE(merge3(base, local, remote), expected);
    }

    // Each side changed a different line, and each kept the line the other changed: no common
    // line marks where the edits stop. Neither line comes back in its old version.
    void takesChangesToNeighboursWithoutTheirOldVersions() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document phone = lines({"x 2026-11-30 Buy milk", "Call the bank"});
        const Document desktop = lines({"Buy milk", "Call the bank +Money"});
        const Document expected = lines({"x 2026-11-30 Buy milk", "Call the bank +Money"});
        QCOMPARE(merge3(base, phone, desktop), expected);
        QCOMPARE(merge3(base, desktop, phone), expected);
    }

    // Lines changed on both sides keep their order: no line moves, so a later edit of it on a
    // third device can't leave a copy behind.
    void keepsTheOrderOfLinesChangedOnBothSides() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document local = lines({"Write report", "Call the bank +Money"});
        const Document remote = lines({"Pay rent", "Call the bank +Money"});
        QCOMPARE(merge3(base, local, remote),
                 lines({"Write report", "Pay rent", "Call the bank +Money"}));
    }

    void keepsAChangeOverARemoval() {
        const Document base = lines({"Buy milk", "Call the bank"});
        const Document local = lines({"Call the bank"});
        const Document remote = lines({"Buy milk +Shop", "Call the bank"});
        QCOMPARE(merge3(base, local, remote), lines({"Buy milk +Shop", "Call the bank"}));
    }

    void removesWhatOneSideRemoved() {
        const Document base = lines({"Buy milk", "Call the bank", "Write report"});
        const Document shorter = lines({"Buy milk", "Write report"});
        const Document &same = base;
        QCOMPARE(merge3(base, shorter, same), shorter);
        QCOMPARE(merge3(base, same, shorter), shorter);
    }

    void startsFromNothing() {
        const Document remote = lines({"Buy milk"});
        QCOMPARE(merge3({}, {}, remote), remote);
        QCOMPARE(merge3({}, remote, {}), remote);
    }

    // A side that changed nothing takes the other side; both sides alike take that version; and
    // no line that either side added or changed goes missing.
    void neverLosesAnEdit() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 300; ++i) {
            const Document base = topdo::parse(topdo::test::randomTodoFile(random));
            const Document local = randomEdit(base, random);
            const Document remote = randomEdit(base, random);
            const QByteArray where = QStringLiteral("seed %1, file %2").arg(seed).arg(i).toUtf8();

            QVERIFY2(merge3(base, base, remote) == remote, where);
            QVERIFY2(merge3(base, local, base) == local, where);
            QVERIFY2(merge3(base, local, local) == local, where);
            const Document merged = merge3(base, local, remote);
            for (const QString &line : newLines(base, local) + newLines(base, remote)) {
                QVERIFY2(merged.lines.contains(line), where + " lost: " + line.toUtf8());
            }
        }
    }

    // `topdo add` appends; whatever the other side did, the merge is that side's file with the
    // appended lines at its end.
    void appendsWhatTheOtherSideAppended() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 300; ++i) {
            const Document base = topdo::parse(topdo::test::randomTodoFile(random));
            const Document local = randomEdit(base, random);
            const QStringList appended{QStringLiteral("added %1").arg(random.generate())};
            const Document remote = lines(base.lines + appended);
            const QByteArray where = QStringLiteral("seed %1, file %2").arg(seed).arg(i).toUtf8();

            QVERIFY2(merge3(base, local, remote) == lines(local.lines + appended), where);
        }
    }
};

QTEST_GUILESS_MAIN(TestMerge)
#include "tst_merge.moc"
