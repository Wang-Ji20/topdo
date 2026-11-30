#include "completion.h"
#include "document.h"
#include "randomfile.h"
#include "todos.h"

#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QTest>

using namespace topdo;
using namespace Qt::StringLiterals;

namespace {

// Monday 30 November 2026.
QDate today() { return {2026, 11, 30}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

QStringList openTexts() {
    return {
        "Book hotel +Holiday @phone",
        "Pack +Holiday",
        "Fix the tap +Home @home",
        "Write abstract +AidWalk",
        "Call mum @phone",
    };
}

QStringList doneTexts() { return {"Pay rent +Home", "Old thing +Hobby @Phone"}; }

} // namespace

class TestCompletion : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // docs/design/completion.md, rules 1 to 4.
    void suggests_data() {
        QTest::addColumn<QString>("word");
        QTest::addColumn<QStringList>("suggestions");
        QTest::newRow("most open todos first, then by name")
            << "+Ho" << QStringList{"+Holiday", "+Home", "+Hobby"};
        QTest::newRow("case ignored") << "+ho" << QStringList{"+Holiday", "+Home", "+Hobby"};
        QTest::newRow("the sigil alone")
            << "+" << QStringList{"+Holiday", "+AidWalk", "+Home", "+Hobby"};
        QTest::newRow("contexts") << "@ph" << QStringList{"@phone", "@Phone"};
        QTest::newRow("only the word's kind") << "@h" << QStringList{"@home"};
        QTest::newRow("a word that starts others") << "+Hob" << QStringList{"+Hobby"};
        QTest::newRow("not a +project or @context word") << "Ho" << QStringList{};
        QTest::newRow("empty") << "" << QStringList{};
        QTest::newRow("nothing matches") << "+Work" << QStringList{};
    }
    void suggests() {
        QFETCH(QString, word);
        QFETCH(QStringList, suggestions);
        QCOMPARE(completions(openTexts(), doneTexts(), word), suggestions);
    }

    // Rule 5: a word that equals its only suggestion is complete.
    void aCompleteWordHasNone() {
        QCOMPARE(completions(openTexts(), doneTexts(), "+AidWalk"), QStringList{});
        QCOMPARE(completions(openTexts(), doneTexts(), "+Hol"), QStringList{"+Holiday"});
    }

    void countsAWordOncePerTodo() {
        const QStringList open{"a +B +B +B", "c +Bb", "d +Bb"};
        QCOMPARE(completions(open, {}, "+B"), (QStringList{"+Bb", "+B"}));
    }

    // Every suggestion is a word of the texts, of the typed kind, that starts with the typed word.
    void suggestionsStartWithTheWord() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int round = 0; round < 200; ++round) {
            const QString file = QString::fromUtf8(test::randomTodoFile(random));
            const QStringList texts = file.split(u'\n');
            const QStringList words = file.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            const QString word =
                words.isEmpty() ? QString() : words.at(random.bounded(words.size()));
            const QString typed = word.first(std::min<qsizetype>(word.size(), 2));
            const QStringList found = completions(texts, {}, typed);
            QCOMPARE(QSet<QString>(found.begin(), found.end()).size(), found.size());
            for (const QString &suggestion : found) {
                QVERIFY2(suggestion.startsWith(typed, Qt::CaseInsensitive),
                         qPrintable(typed + " -> " + suggestion));
                QVERIFY(words.contains(suggestion));
            }
        }
    }

    // Rules 9 to 11.
    void readsALine() {
        const Reading expected{
            .title = "Book hotel",
            .group = "Holiday",
            .tags = {"@phone", "+Home"},
            .priority = u'B',
            .due = QDate(2026, 12, 4),
            .start = QDate(2026, 12, 3),
            .planned = std::nullopt,
            .followUp = std::nullopt,
            .repeat = parseRepeat("1w"),
            .notDates = {},
        };
        const QString text = "(B) Book hotel +Holiday +Home @phone due:fri t:+3d rec:1w";
        QCOMPARE(readInput(text, today(), {}), expected);
    }

    void plainWordsReadNothing() {
        QCOMPARE(readInput("Buy milk", today(), {}), std::nullopt);
        QCOMPARE(readInput("see https://example.org", today(), {}), std::nullopt);
        QCOMPARE(readInput("   ", today(), {}), std::nullopt);
    }

    void aDateThatIsntOne() {
        Reading expected;
        expected.title = "Book hotel due:frii DUE:2026-12-04";
        expected.notDates = {"due:frii", "DUE:2026-12-04"};
        QCOMPARE(readInput("Book hotel due:frii DUE:fri", today(), {}), expected);
    }

    // Rule 12: a subtask goes into its parent's group.
    void aSubtaskTakesItsParentsGroup() {
        Reading expected;
        expected.title = "Call";
        expected.group = "Holiday";
        expected.tags = {"+Home"};
        QCOMPARE(readInput("Call +Home", today(), u"Holiday"_s), expected);
    }

    void repeatsInWords_data() {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("words");
        QTest::newRow("on the schedule") << "+1w" << "every week";
        QTest::newRow("after done") << "2d" << "every 2 days after done";
        QTest::newRow("months") << "+3m" << "every 3 months";
        QTest::newRow("a year") << "1y" << "every year after done";
    }
    void repeatsInWords() {
        QFETCH(QString, value);
        QFETCH(QString, words);
        const std::optional<Repeat> repeat = parseRepeat(value);
        QVERIFY(repeat);
        if (repeat) {
            QCOMPARE(repeatInWords(*repeat), words);
        }
    }

    // readInput() of a line that is already written, as Enter writes it, gives back the parts its
    // todo has.
    void readsAsTheFileDoes() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int round = 0; round < 200; ++round) {
            const QByteArray file = test::randomTodoFile(random);
            const Document document = parse(file);
            for (const Todo &todo : findTodos(document).todos) {
                const QString line = document.lines.at(todo.line);
                if (line != line.simplified()) {
                    continue; // Enter writes it simplified, so it reads as another line
                }
                const std::optional<Reading> read = readInput(line, today(), {});
                if (!read) {
                    QVERIFY2(todo.projects.isEmpty() && todo.contexts.isEmpty() && !todo.due,
                             qPrintable(line));
                    continue;
                }
                QVERIFY2(read->title == todo.title, qPrintable(line));
                QCOMPARE(read->group, todo.projects.value(0));
                QCOMPARE(read->due, todo.due);
                QCOMPARE(read->planned, todo.planned);
                QCOMPARE(read->repeat, todo.repeat);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestCompletion)
#include "tst_completion.moc"
