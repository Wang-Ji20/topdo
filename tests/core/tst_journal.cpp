#include "journal.h"

#include <QTest>

using topdo::Document;

namespace {

QDate day() { return {2026, 11, 28}; }

} // namespace

class TestJournal : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void aDayStartsWithItsHeading() {
        QCOMPARE(topdo::journalHeading(day()), QString("# 2026-11-28 Saturday"));

        const Document started = topdo::withSection({}, day(), "Best moment");

        QCOMPARE(started.lines, (QStringList{"# 2026-11-28 Saturday", "", "## Best moment", ""}));
    }

    void aSectionThatIsThereStaysOnce() {
        const Document started = topdo::withSection({}, day(), "Best moment");

        QCOMPARE(topdo::withSection(started, day(), "Best moment"), started);
    }

    void aNewSectionGoesAtTheEnd() {
        const Document journal{.lines = {"# 2026-11-28 Saturday", "", "my own words", "", ""}};

        const Document edited = topdo::withSection(journal, day(), "Tomorrow", {"Write"});

        QCOMPARE(
            edited.lines,
            (QStringList{
                "# 2026-11-28 Saturday", "", "my own words", "", "## Tomorrow", "", "Write", ""}));
    }

    void aBodyGoesAtTheEndOfItsSection() {
        const Document journal{
            .lines = {"# d", "", "## Tomorrow", "", "Write", "", "## Best", "", "tea"}};

        const Document edited = topdo::withSection(journal, day(), "Tomorrow", {"Read"});

        QCOMPARE(
            edited.lines,
            (QStringList{"# d", "", "## Tomorrow", "", "Write", "Read", "", "## Best", "", "tea"}));
    }
};

QTEST_GUILESS_MAIN(TestJournal)
#include "tst_journal.moc"
