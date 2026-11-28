#include "edits.h"
#include "outcomes.h"
#include "randomfile.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Document;
using topdo::Outcome;

namespace {

// The example in docs/design/project-page.md, with a line of each unreadable kind.
Document example() {
    const QStringList lines{
        "+AidWalk Paper accepted at CVPR 2027, code public",
        "+topdo A todo.txt list in the Plasma top bar, synced to the phone",
        "",
        "+AidWalk a second line for the same project",
        "no project here",
        "+lonely",
    };
    return {.lines = lines};
}

quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// The lines of `after` differ from those of `before` by one line replaced, added or removed.
bool differsInOneLine(const QStringList &before, const QStringList &after) {
    const qsizetype common = std::min(before.size(), after.size());
    qsizetype first = 0;
    while (first < common && before.at(first) == after.at(first)) {
        ++first;
    }
    const qsizetype skipBefore = before.size() >= after.size() ? 1 : 0;
    const qsizetype skipAfter = after.size() >= before.size() ? 1 : 0;
    if (std::abs(before.size() - after.size()) > 1) {
        return false;
    }
    return before.sliced(std::min(first + skipBefore, before.size())) ==
           after.sliced(std::min(first + skipAfter, after.size()));
}

} // namespace

class TestOutcomes : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void readsTheExample() {
        const QList<Outcome> outcomes = topdo::findOutcomes(example());

        QCOMPARE(outcomes.size(), 2);
        QCOMPARE(outcomes.at(0).project, QString("AidWalk"));
        QCOMPARE(outcomes.at(0).text, QString("Paper accepted at CVPR 2027, code public"));
        QCOMPARE(outcomes.at(1).project, QString("topdo"));
        QCOMPARE(outcomes.at(1).line, 1);
        QCOMPARE(topdo::outcomeOf(outcomes, "topdo"),
                 QString("A todo.txt list in the Plasma top bar, synced to the phone"));
        QCOMPARE(topdo::outcomeOf(outcomes, "Other"), std::nullopt);
    }

    void listsUnreadableLines() {
        QCOMPARE(topdo::unreadableOutcomeLines(example()), (QList<qsizetype>{3, 4, 5}));
    }

    void replacesAnOutcome() {
        const Document edited = topdo::setOutcome(example(), "topdo", "  On the phone too ");

        QCOMPARE(edited.lines.at(1), QString("+topdo On the phone too"));
        QCOMPARE(edited.lines.size(), example().lines.size());
    }

    void addsAfterTheLastText() {
        const Document document{.lines = {"+AidWalk Paper", "", ""}};

        const Document edited = topdo::setOutcome(document, "topdo", "Synced");

        QCOMPARE(edited.lines, (QStringList{"+AidWalk Paper", "+topdo Synced", "", ""}));
    }

    void removesWithEmptyText() {
        const Document edited = topdo::setOutcome(example(), "AidWalk", " ");

        QCOMPARE(edited.lines.at(0), example().lines.at(1));
        QCOMPARE(edited.lines.size(), example().lines.size() - 1);
        // The second AidWalk line was unreadable; now it is the outcome.
        QCOMPARE(topdo::outcomeOf(topdo::findOutcomes(edited), "AidWalk"),
                 QString("a second line for the same project"));
    }

    void emptyTextWithoutAnOutcomeChangesNothing() {
        QCOMPARE(topdo::setOutcome(example(), "Other", ""), example());
    }

    void renameReachesTheOutcome() {
        const Document renamed = topdo::renameProject(example(), "AidWalk", "Walk");

        QCOMPARE(topdo::outcomeOf(topdo::findOutcomes(renamed), "Walk"),
                 QString("Paper accepted at CVPR 2027, code public"));
    }

    // Property: setting an outcome changes one line at most, whatever the file holds.
    void anEditChangesOneLine() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        const QStringList projects{"Work", "Holiday", "AidWalk", "New"};
        const QStringList texts{"", "Done well", "  spaced  "};
        for (int i = 0; i < 2000; ++i) {
            const Document document = topdo::parse(topdo::test::randomTodoFile(random));
            const QString &project = projects.at(random.bounded(projects.size()));
            const QString &text = texts.at(random.bounded(texts.size()));

            const Document edited = topdo::setOutcome(document, project, text);

            QVERIFY2(differsInOneLine(document.lines, edited.lines),
                     qPrintable(QStringLiteral("seed %1, file %2").arg(seed).arg(i)));
        }
    }
};

QTEST_GUILESS_MAIN(TestOutcomes)
#include "tst_outcomes.moc"
