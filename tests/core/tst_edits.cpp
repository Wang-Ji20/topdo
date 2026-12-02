#include "edits.h"
#include "randomfile.h"
#include "recurring.h"
#include "todoline.h"
#include "todos.h"

#include <QSet>
#include <QTest>

#include <ranges>

using topdo::Document;
using topdo::Todo;
using topdo::TodoList;

namespace {

// The example in docs/design/format.md.
QStringList example() {
    return {
        "(A) Call the bank @phone due:2026-11-21", // 0
        "Buy milk",                                // 1
        "Plan trip +Holiday id:1",                 // 2
        "x 2026-11-20 Book flight +Holiday p:1",   // 3
        "Book hotel +Holiday p:1",                 // 4
        "2026-11-18 Write report +Work",           // 5
        "x 2026-11-19 Renew passport pri:B",       // 6
    };
}

QDate today() { return {2026, 11, 21}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// The lines that differ between two documents of the same length.
QList<qsizetype> changedLines(const Document &before, const Document &after) {
    QList<qsizetype> changed;
    for (qsizetype i = 0; i < before.lines.size(); ++i) {
        if (before.lines.at(i) != after.lines.at(i)) {
            changed.append(i);
        }
    }
    return changed;
}

// The todos inside todo `index`'s subtree: its subtasks, their subtasks, and so on.
qsizetype descendantCount(const TodoList &list, qsizetype index) {
    qsizetype count = 0;
    for (const Todo &todo : list.todos) {
        for (qsizetype up = todo.parent; up >= 0; up = list.todos.at(up).parent) {
            if (up == index) {
                ++count;
                break;
            }
        }
    }
    return count;
}

// Whether two todos share an id: then the first is the parent (rule 6), and a move, which changes
// the order, may change which one that is.
bool hasRepeatedIds(const TodoList &list) {
    QSet<QString> seen;
    for (const Todo &todo : list.todos) {
        if (!todo.id.isEmpty() && seen.contains(todo.id)) {
            return true;
        }
        seen.insert(todo.id);
    }
    return false;
}

// Whether a todo has a p: tag naming an existing id but no parent: it is on a circle (rule 6), and
// a move under a todo of that circle can leave it on one.
bool hasCircles(const TodoList &list) {
    QSet<QString> ids;
    for (const Todo &todo : list.todos) {
        ids.insert(todo.id);
    }
    return std::ranges::any_of(list.todos, [&ids](const Todo &todo) {
        const QStringList words = todo.text.split(u' ', Qt::SkipEmptyParts);
        const auto tag = std::ranges::find_if(
            words, [](const QString &word) { return word.size() > 2 && word.startsWith(u"p:"); });
        return todo.parent < 0 && tag != words.end() && ids.contains(tag->sliced(2));
    });
}

// Whether a line appears twice: then the run of a moved block can be ambiguous.
bool hasRepeatedLines(const Document &document) {
    const QSet<QString> unique(document.lines.begin(), document.lines.end());
    return unique.size() < document.lines.size();
}

// Indexes of the todos in a subtree, the todo first; descendantCount() without the count.
QList<qsizetype> subtreeOf(const TodoList &list, qsizetype index) {
    QList<qsizetype> members{index};
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        for (qsizetype up = list.todos.at(i).parent; up >= 0; up = list.todos.at(up).parent) {
            if (up == index) {
                members.append(i);
                break;
            }
        }
    }
    return members;
}

// A random place for a todo: a parent outside its subtree or the top level of a random group,
// and a random todo of that level to go before or after, or none.
topdo::Place randomPlace(const TodoList &list, qsizetype todo, QRandomGenerator &random) {
    const QList<qsizetype> block = subtreeOf(list, todo);
    QList<qsizetype> parents{-1};
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        if (!block.contains(i)) {
            parents.append(i);
        }
    }
    topdo::Place place;
    place.parent = parents.at(random.bounded(static_cast<int>(parents.size())));
    place.section = random.bounded(static_cast<int>(list.sections.size()));
    QList<qsizetype> level;
    for (qsizetype i = 0; i < list.todos.size(); ++i) {
        const Todo &other = list.todos.at(i);
        const bool sameLevel =
            other.parent == place.parent && (place.parent >= 0 || other.section == place.section);
        if (sameLevel && !block.contains(i)) {
            level.append(i);
        }
    }
    const auto pick = random.bounded(static_cast<int>(level.size()) + 1);
    if (pick < level.size()) {
        // Before or after it, at random.
        (random.bounded(2) == 0 ? place.before : place.after) = level.at(pick);
    }
    return place;
}

// Random files that have at least one todo, with one todo picked at random.
template <typename Check>
void forRandomTodos(Check check) {
    const quint32 seed = propertySeed();
    qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
    QRandomGenerator random(seed);
    for (int i = 0; i < 2000; ++i) {
        const QByteArray bytes = topdo::test::randomTodoFile(random);
        const Document document = topdo::parse(bytes);
        const TodoList list = topdo::findTodos(document);
        if (list.todos.isEmpty()) {
            continue;
        }
        const auto todo = random.bounded(static_cast<int>(list.todos.size()));
        const QString where =
            QStringLiteral("seed %1, file %2, todo %3").arg(seed).arg(i).arg(todo);
        check(document, list, todo, random, where);
        if (QTest::currentTestFailed()) {
            return;
        }
    }
}

} // namespace

class TestEdits : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void ticks_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("ticked");

        QTest::newRow("plain") << "Call" << "x 2026-11-21 Call";
        QTest::newRow("keeps the creation date")
            << "2026-11-18 Call" << "x 2026-11-21 2026-11-18 Call";
        QTest::newRow("priority becomes pri:")
            << "(A) 2026-11-18 Call +Work" << "x 2026-11-21 2026-11-18 Call +Work pri:A";
        QTest::newRow("already done") << "x 2026-11-20 Call" << "x 2026-11-20 Call";
    }

    void ticks() {
        QFETCH(QString, line);
        QFETCH(QString, ticked);

        const Document edited = topdo::setDone({.lines = {line}}, 0, true, today());

        QCOMPARE(edited.lines, QStringList{ticked});
    }

    void unticks_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("unticked");

        QTest::newRow("plain") << "x 2026-11-21 Call" << "Call";
        QTest::newRow("no date") << "x Call" << "Call";
        QTest::newRow("keeps the creation date")
            << "x 2026-11-21 2026-11-18 Call" << "2026-11-18 Call";
        QTest::newRow("pri: becomes the priority")
            << "x 2026-11-21 2026-11-18 Call pri:A +Work" << "(A) 2026-11-18 Call +Work";
        QTest::newRow("not a priority") << "x Call pri:a" << "Call pri:a";
        QTest::newRow("already open") << "(B) Call" << "(B) Call";
        QTest::newRow("no text stays done") << "x 2026-11-21 " << "x 2026-11-21 ";
        QTest::newRow("text starting with x stays done") << "x x y" << "x x y";
    }

    void unticks() {
        QFETCH(QString, line);
        QFETCH(QString, unticked);

        const Document edited = topdo::setDone({.lines = {line}}, 0, false, today());

        QCOMPARE(edited.lines, QStringList{unticked});
    }

    void replacesOnlyTheText() {
        const Document document{.lines = {"x 2026-11-21 2026-11-18 old due:2026-11-21", "(A) a"}};

        QCOMPARE(topdo::setText(document, 0, "new").lines.at(0),
                 QString("x 2026-11-21 2026-11-18 new"));
        QCOMPARE(topdo::setText(document, 1, "b").lines.at(1), QString("(A) b"));
    }

    // format.md, rule 12: a priority goes in front of an open todo, or comes off it.
    void setsThePriority_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("priority"); // empty: clear
        QTest::addColumn<QString>("expected");
        QTest::newRow("set") << "Call the bank" << "A" << "(A) Call the bank";
        QTest::newRow("replace") << "(B) Call the bank" << "A" << "(A) Call the bank";
        QTest::newRow("before the date") << "2026-11-20 Call" << "C" << "(C) 2026-11-20 Call";
        QTest::newRow("clear") << "(A) 2026-11-20 Call" << "" << "2026-11-20 Call";
        QTest::newRow("done stays")
            << "x 2026-11-21 Call pri:B" << "A" << "x 2026-11-21 Call pri:B";
    }

    void setsThePriority() {
        QFETCH(QString, line);
        QFETCH(QString, priority);
        QFETCH(QString, expected);
        const std::optional<QChar> letter =
            priority.isEmpty() ? std::nullopt : std::optional<QChar>(priority.at(0));

        QCOMPARE(topdo::setPriority({.lines = {line}}, 0, letter).lines, QStringList{expected});
    }

    // format.md, rule 12: an edit keeps the id:, p: and today: tags it doesn't write itself.
    void keepsTheTagsThatTieTodos_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        QTest::newRow("kept") << "Draft +AidWalk id:1 today:2026-12-02.2" << "Draft the rebuttal"
                              << "Draft the rebuttal id:1 today:2026-12-02.2";
        QTest::newRow("subtask") << "Collect p:1" << "Collect comments" << "Collect comments p:1";
        QTest::newRow("written") << "a id:1 today:2026-12-02" << "b id:1 today:2026-12-03"
                                 << "b id:1 today:2026-12-03";
        QTest::newRow("the same key only") << "a p:1 today:2026-12-02" << "b p:2"
                                           << "b p:2 today:2026-12-02";
        QTest::newRow("other tags go") << "a due:2026-12-08 @phone" << "b" << "b";
    }

    void keepsTheTagsThatTieTodos() {
        QFETCH(QString, line);
        QFETCH(QString, text);
        QFETCH(QString, expected);

        QCOMPARE(topdo::setText({.lines = {line}}, 0, text).lines, QStringList{expected});
    }

    // What an edit box shows: the text without the tags setText() keeps.
    void editableTextLeavesOutTheKeptTags() {
        QCOMPARE(topdo::editableText("Draft +AidWalk id:1 today:2026-12-02.2 due:2026-12-08"),
                 QString("Draft +AidWalk due:2026-12-08"));
        QCOMPARE(topdo::editableText("Collect p:1"), QString("Collect"));
        QCOMPARE(topdo::editableText("id: alone"), QString("id: alone"));
    }

    void plans_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<bool>("plan"); // false: unplan
        QTest::addColumn<QString>("expected");

        QTest::newRow("plan") << "(A) Call @phone" << true << "(A) Call @phone today:2026-11-21";
        QTest::newRow("plan again moves the date")
            << "Call today:2026-11-20 Bob" << true << "Call today:2026-11-21 Bob";
        QTest::newRow("planned already")
            << "Call  today:2026-11-21" << true << "Call  today:2026-11-21";
        QTest::newRow("unplan") << "Call today:2026-11-20 Bob today:2026-11-21" << false
                                << "Call Bob";
        QTest::newRow("unplan keeps plain text") << "Call today:soon" << false << "Call today:soon";
        QTest::newRow("never blanks a line") << "today:2026-11-21" << false << "today:2026-11-21";
        QTest::newRow("never ticks a todo") << "x" << true << "x";
        QTest::newRow("a done todo keeps its plan")
            << "x 2026-11-21 Call" << true << "x 2026-11-21 Call today:2026-11-21";
    }

    void plans() {
        QFETCH(QString, line);
        QFETCH(bool, plan);
        QFETCH(QString, expected);
        const std::optional<QDate> day = plan ? std::optional(today()) : std::nullopt;

        const Document edited = topdo::setPlanned({.lines = {"a", line}}, 1, day);

        QCOMPARE(edited.lines, (QStringList{"a", expected}));
    }

    void setsContexts_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<bool>("on");
        QTest::addColumn<QString>("expected");

        QTest::newRow("add") << "(A) Reply +AidWalk" << true << "(A) Reply +AidWalk @waiting";
        QTest::newRow("has it already") << "Reply @waiting" << true << "Reply @waiting";
        QTest::newRow("remove every one")
            << "Reply @waiting wait:2026-12-01 @waiting" << false << "Reply wait:2026-12-01";
        QTest::newRow("not there") << "Reply @waitingroom" << false << "Reply @waitingroom";
        QTest::newRow("never blanks a line") << "@waiting" << false << "@waiting";
        QTest::newRow("never ticks a todo") << "x" << true << "x";
    }

    void setsContexts() {
        QFETCH(QString, line);
        QFETCH(bool, on);
        QFETCH(QString, expected);

        const Document edited = topdo::setContext({.lines = {"a", line}}, 1, "waiting", on);

        QCOMPARE(edited.lines, (QStringList{"a", expected}));
    }

    void renamesAProject() {
        const Document document{
            .lines =
                {
                    "a +AidWalk",
                    "x 2026-11-20 b +AidWalk +AidWalk p:1",
                    "c +AidWalk2",
                    "d+AidWalk",
                    "",
                    "e +Other",
                },
        };

        const Document renamed = topdo::renameProject(document, "AidWalk", "Walk");

        QCOMPARE(renamed.lines,
                 (QStringList{"a +Walk",
                              "x 2026-11-20 b +Walk +Walk p:1",
                              "c +AidWalk2",
                              "d+AidWalk",
                              "",
                              "e +Other"}));
    }

    void removesSubtasks() {
        QStringList lines = example();
        lines.insert(5, "Pack p:1 id:2");
        lines.append("Passport photo p:2");

        const Document edited = topdo::removeTodo({.lines = lines}, 2); // "Plan trip"

        QCOMPARE(edited.lines,
                 (QStringList{example().at(0), example().at(1), example().at(5), example().at(6)}));
    }

    void addsTodos_data() {
        QTest::addColumn<QStringList>("lines");
        QTest::addColumn<QString>("project"); // empty: none
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("at the end") << QStringList{"a", "b"} << "" << QStringList{"a", "b", "new"};
        QTest::newRow("before trailing blank lines")
            << QStringList{"a", "", " "} << "" << QStringList{"a", "new", "", " "};
        QTest::newRow("empty file") << QStringList{} << "" << QStringList{"new"};
        QTest::newRow("blank file") << QStringList{""} << "" << QStringList{"new", ""};
        QTest::newRow("to a project")
            << QStringList{"a"} << "Home" << QStringList{"a", "new +Home"};
    }

    void addsTodos() {
        QFETCH(QStringList, lines);
        QFETCH(QString, project);
        QFETCH(QStringList, expected);
        const std::optional<QString> to = project.isEmpty() ? std::nullopt : std::optional(project);

        const Document edited = topdo::addTodo({.lines = lines}, "new", to);

        QCOMPARE(edited.lines, expected);
    }

    void addsToAProjectOnce() {
        const Document empty;
        const QString project = "Home";

        const Document edited = topdo::addTodo(empty, "Paint +Home", project);

        QCOMPARE(edited.lines, QStringList{"Paint +Home"});
    }

    void addsSubtasks_data() {
        QTest::addColumn<QStringList>("lines");
        QTest::addColumn<int>("todo");
        QTest::addColumn<QStringList>("expected");

        QStringList afterLast = example();
        afterLast.insert(5, "new p:1");
        QTest::newRow("after the last subtask") << example() << 2 << afterLast;
        QTest::newRow("gives the parent an id") << QStringList{"a id:1", "b", "c"} << 1
                                                << QStringList{"a id:1", "b id:2", "new p:2", "c"};
        QTest::newRow("after nested subtasks")
            << QStringList{"a id:1", "b id:2 p:1", "c p:2", "d"} << 0
            << QStringList{"a id:1", "b id:2 p:1", "c p:2", "new p:1", "d"};
    }

    void addsSubtasks() {
        QFETCH(QStringList, lines);
        QFETCH(int, todo);
        QFETCH(QStringList, expected);

        const Document edited = topdo::addSubtask({.lines = lines}, todo, "new");

        QCOMPARE(edited.lines, expected);
    }

    // Numbers refer to the document as given, apply once each, and a bad one changes nothing.
    // Regression: the new id was 1, and the orphan "b p:1" became a subtask of "a" too.
    void newIdsSkipDanglingParentTags() {
        const Document document{.lines = {"a", "b p:1"}};

        const Document edited = topdo::addSubtask(document, 0, "c");

        QCOMPARE(edited.lines, (QStringList{"a id:2", "c p:2", "b p:1"}));
    }

    // Regression: "x" with " id:1" reads as a done todo, so a subtask ticked its parent.
    void neverTicksTheParent() {
        const Document document{.lines = {"x"}};

        QCOMPARE(topdo::addSubtask(document, 0, "c"), document);
        QCOMPARE(topdo::addSubtask({.lines = {"a"}}, 0, "x"), Document{.lines = {"a"}});
    }

    void editsTodosByNumber() {
        const Document document{.lines = {"a", "b", "c"}};

        const auto removed = topdo::editTodos(document, {1, 3, 1}, topdo::removeTodo);
        const auto wrong = topdo::editTodos(document, {2, 4}, topdo::removeTodo);
        const auto zero = topdo::editTodos(document, {0}, topdo::removeTodo);

        QCOMPARE(removed.value().lines, QStringList{"b"});
        QCOMPARE(wrong.error(), QString("no todo 4"));
        QCOMPARE(zero.error(), QString("no todo 0"));
    }

    void restoresAtTheEndOfAShorterFile() {
        const topdo::Block block{{.line = 5, .text = "a"}, {.line = 7, .text = "b"}};

        const Document restored = topdo::restoreBlock({.lines = {"x"}}, block);

        QCOMPARE(restored.lines, (QStringList{"x", "a", "b"}));
    }

    void movesUnderAParent() {
        const QStringList lines{
            "Plan trip +Holiday id:1",
            "Book hotel +Holiday p:1",
            "Buy milk",
            "Pack +Holiday",
        };
        const Document document{.lines = lines};

        const Document moved =
            topdo::moveTodo(document, 3, {.parent = 0, .section = 0, .before = 1, .after = {}});

        QCOMPARE(moved.lines,
                 (QStringList{"Plan trip +Holiday id:1",
                              "Pack +Holiday p:1",
                              "Book hotel +Holiday p:1",
                              "Buy milk"}));
    }

    void movesRightAfterABlock() {
        // "Buy milk" right after "Plan trip" and its subtasks, before "Write report" of Work.
        const Document moved = topdo::moveTodo(
            {.lines = example()}, 1, {.parent = -1, .section = 1, .before = {}, .after = 2});

        QCOMPARE(moved.lines,
                 (QStringList{example().at(0),
                              example().at(2),
                              example().at(3),
                              example().at(4),
                              "Buy milk +Holiday",
                              example().at(5),
                              example().at(6)}));
    }

    void givesTheNewParentAnId() {
        const Document document{.lines = {"a", "b id:1", "c p:1", "d"}};

        const Document moved =
            topdo::moveTodo(document, 3, {.parent = 0, .section = 0, .before = {}, .after = {}});

        QCOMPARE(moved.lines, (QStringList{"a id:2", "d p:2", "b id:1", "c p:1"}));
    }

    void takesItsSubtasksAlong() {
        QStringList lines = example();
        lines.append("Passport photo p:1");

        // "Plan trip" before "Call the bank", into the group without a project.
        const Document moved = topdo::moveTodo(
            {.lines = lines}, 2, {.parent = -1, .section = 0, .before = 0, .after = {}});

        QCOMPARE(moved.lines,
                 (QStringList{"Plan trip id:1",
                              "x 2026-11-20 Book flight +Holiday p:1",
                              "Book hotel +Holiday p:1",
                              "Passport photo p:1",
                              example().at(0),
                              example().at(1),
                              example().at(5),
                              example().at(6)}));
    }

    void movesOutToTheTopLevel() {
        // "Book hotel" out of "Plan trip": after it, the last block of the Holiday group.
        const Document moved = topdo::moveTodo(
            {.lines = example()}, 4, {.parent = -1, .section = 1, .before = {}, .after = {}});

        QCOMPARE(moved.lines.at(4), QString("Book hotel +Holiday"));
        QCOMPARE(moved.lines.size(), example().size());
    }

    void takesTheGroupsProject_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("expected"); // in the "Home" group

        QTest::newRow("none") << "Fix sink" << "Fix sink +Home";
        QTest::newRow("another") << "Fix sink +Work @tools" << "Fix sink +Home @tools";
        QTest::newRow("later") << "Fix +Work sink +Home" << "Fix +Home sink";
        QTest::newRow("already") << "(A) Fix  sink +Home" << "(A) Fix  sink +Home";
    }

    void takesTheGroupsProject() {
        QFETCH(QString, line);
        QFETCH(QString, expected);
        const Document document{.lines = {"Clean +Home", line}};

        const Document moved =
            topdo::moveTodo(document, 1, {.parent = -1, .section = 1, .before = 0, .after = {}});

        QCOMPARE(moved.lines, (QStringList{expected, "Clean +Home"}));
    }

    void neverBlanksALine() {
        const Document document{.lines = {"Buy milk", "x 2026-11-20 +Work"}};

        QCOMPARE(
            topdo::moveTodo(document, 1, {.parent = -1, .section = 0, .before = 0, .after = {}}),
            document);
    }

    void neverTicksATodo() {
        const Document document{.lines = {"Clean +Home", "x"}};

        QCOMPARE(
            topdo::moveTodo(document, 1, {.parent = -1, .section = 1, .before = 0, .after = {}}),
            document);
    }

    void dropsProjectsInTheGroupWithout() {
        const Document document{.lines = {"Buy milk", "Write +Work +Home report"}};

        const Document moved =
            topdo::moveTodo(document, 1, {.parent = -1, .section = 0, .before = {}, .after = {}});

        QCOMPARE(moved.lines, (QStringList{"Buy milk", "Write report"}));
    }

    // Ticking or unticking changes only that todo's line, and only its done state. Ticking a
    // repeating todo also writes its copy right after the todo's block.
    void setDoneTouchesOneLine() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &random,
                          const QString &where) {
            const bool done = random.bounded(2) == 1;
            Document edited = topdo::setDone(document, todo, done, today());
            if (edited.lines.size() == document.lines.size() + 1) {
                qsizetype last = 0;
                for (const qsizetype member : subtreeOf(list, todo)) {
                    last = std::max(last, list.todos.at(member).line);
                }
                const QString line = document.lines.at(list.todos.at(todo).line);
                const std::optional<QString> copy = topdo::repeatedLine(line, today());
                QVERIFY2(done && copy, qPrintable(where));
                QVERIFY2(edited.lines.takeAt(last + 1) == *copy, qPrintable(where));
            }
            const QList<qsizetype> changed = changedLines(document, edited);
            const bool onlyItsLine =
                changed.isEmpty() || changed == QList{list.todos.at(todo).line};
            QVERIFY2(onlyItsLine, qPrintable(where));
            const TodoList after = topdo::findTodos(edited);
            QVERIFY2(after.todos.size() == list.todos.size(), qPrintable(where));
            const bool unchanged = edited == document;
            QVERIFY2(after.todos.at(todo).done == done || unchanged, qPrintable(where));
        });
    }

    // Planning or unplanning changes only that todo's line, and reads back as planned or not.
    void setPlannedTouchesOneLine() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &random,
                          const QString &where) {
            const bool plan = random.bounded(2) == 1;
            const std::optional<QDate> day = plan ? std::optional(today()) : std::nullopt;
            const Document edited = topdo::setPlanned(document, todo, day);
            const QList<qsizetype> changed = changedLines(document, edited);
            const bool onlyItsLine =
                changed.isEmpty() || changed == QList{list.todos.at(todo).line};
            QVERIFY2(onlyItsLine, qPrintable(where));
            const TodoList after = topdo::findTodos(edited);
            QVERIFY2(after.todos.size() == list.todos.size(), qPrintable(where));
            QVERIFY2(after.todos.at(todo).done == list.todos.at(todo).done, qPrintable(where));
            const bool asAsked = after.todos.at(todo).planned == day;
            QVERIFY2(asAsked || edited == document, qPrintable(where));
        });
    }

    void setContextTouchesOneLine() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &random,
                          const QString &where) {
            const bool on = random.bounded(2) == 1;
            const QString context = random.bounded(2) == 1 ? "waiting" : "someday";
            const Document edited = topdo::setContext(document, todo, context, on);
            const QList<qsizetype> changed = changedLines(document, edited);
            const bool onlyItsLine =
                changed.isEmpty() || changed == QList{list.todos.at(todo).line};
            QVERIFY2(onlyItsLine, qPrintable(where));
            const TodoList after = topdo::findTodos(edited);
            QVERIFY2(after.todos.size() == list.todos.size(), qPrintable(where));
            QVERIFY2(after.todos.at(todo).done == list.todos.at(todo).done, qPrintable(where));
            const bool asAsked = after.todos.at(todo).contexts.contains(context) == on;
            QVERIFY2(asAsked || edited == document, qPrintable(where));
        });
    }

    // Renaming changes only the lines with the old project word, and renaming back to a name no
    // line had gives the file back.
    void renameTouchesOnlyItsLines() {
        forRandomTodos([](const Document &document,
                          const TodoList &,
                          qsizetype,
                          QRandomGenerator &,
                          const QString &where) {
            const Document renamed = topdo::renameProject(document, "Work", "Job");
            for (const qsizetype line : changedLines(document, renamed)) {
                QVERIFY2(topdo::wordsOf(document.lines.at(line)).contains("+Work"),
                         qPrintable(where));
            }
            QVERIFY2(topdo::renameProject(renamed, "Job", "Work") == document, qPrintable(where));
        });
    }

    // Removing deletes the todo's line and its subtasks' lines; every other line stays.
    void removeTakesTheSubtree() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &,
                          const QString &where) {
            const Document edited = topdo::removeTodo(document, todo);
            const qsizetype removed = document.lines.size() - edited.lines.size();
            QVERIFY2(removed == 1 + descendantCount(list, todo), qPrintable(where));
            QStringList kept = document.lines;
            const topdo::Block block = topdo::todoBlock(document, todo);
            for (const topdo::RemovedLine &line : block | std::views::reverse) {
                QVERIFY2(kept.at(line.line) == line.text, qPrintable(where));
                kept.remove(line.line);
            }
            QVERIFY2(edited.lines == kept, qPrintable(where));
        });
    }

    // Removing a todo and restoring its block gives back the file as it was.
    void restoreUndoesRemove() {
        forRandomTodos([](const Document &document,
                          const TodoList &,
                          qsizetype todo,
                          QRandomGenerator &,
                          const QString &where) {
            const topdo::Block block = topdo::todoBlock(document, todo);
            const Document removed = topdo::removeTodo(document, todo);
            QVERIFY2(topdo::restoreBlock(removed, block) == document, qPrintable(where));
        });
    }

    // Adding inserts one line, which reads back as an open top-level todo of the project.
    void addInsertsOneTodo() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype,
                          QRandomGenerator &,
                          const QString &where) {
            const Document edited = topdo::addTodo(document, "new text", QString("New"));
            const TodoList after = topdo::findTodos(edited);
            QVERIFY2(after.todos.size() == list.todos.size() + 1, qPrintable(where));
            const auto added =
                std::ranges::find(after.todos, QString("new text +New"), &Todo::text);
            QVERIFY2(added != after.todos.end(), qPrintable(where));
            QVERIFY2(added->parent == -1 && !added->done, qPrintable(where));
            QVERIFY2(after.sections.at(added->section).title == "New", qPrintable(where));
            QStringList withoutIt = edited.lines;
            withoutIt.remove(added->line);
            QVERIFY2(withoutIt == document.lines, qPrintable(where));
        });
    }

    // Adding a subtask inserts one line, which reads back as an open subtask of the todo (or of
    // the first todo with the same id), and changes at most the todo's own line besides.
    void addSubtaskInsertsOneSubtask() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &,
                          const QString &where) {
            const Document edited = topdo::addSubtask(document, todo, "new text");
            if (edited == document) {
                // Only an open todo written "x" refuses: "x id:1" would read as done.
                QVERIFY2(document.lines.at(list.todos.at(todo).line) == "x", qPrintable(where));
                return;
            }
            const TodoList after = topdo::findTodos(edited);
            QVERIFY2(after.todos.size() == list.todos.size() + 1, qPrintable(where));
            const auto added = std::ranges::find(after.todos, QString("new text"), &Todo::title);
            QVERIFY2(added != after.todos.end() && !added->done, qPrintable(where));
            QVERIFY2(added->parent >= 0, qPrintable(where));
            const Todo &parent = after.todos.at(added->parent);
            const qsizetype parentLine = list.todos.at(todo).line;
            QVERIFY2(parent.line == parentLine || parent.id == list.todos.at(todo).id,
                     qPrintable(where));
            QStringList withoutIt = edited.lines;
            withoutIt.remove(added->line);
            withoutIt[parentLine] = document.lines.at(parentLine);
            QVERIFY2(withoutIt == document.lines, qPrintable(where));
        });
    }

    // A move puts the todo's block, in its order, in one run of lines at the place; the other
    // lines keep their order, and only the moved todo's line and the new parent's change.
    void moveKeepsEveryLine() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &random,
                          const QString &where) {
            const topdo::Place place = randomPlace(list, todo, random);
            const Document edited = topdo::moveTodo(document, todo, place);
            if (edited == document) {
                return; // a move that would blank the line
            }
            QVERIFY2(edited.lines.size() == document.lines.size(), qPrintable(where));
            QList<qsizetype> blockLines;
            for (const qsizetype member : subtreeOf(list, todo)) {
                blockLines.append(list.todos.at(member).line);
            }
            std::ranges::sort(blockLines);
            const qsizetype movedAt = blockLines.indexOf(list.todos.at(todo).line);
            const qsizetype parentLine = place.parent >= 0 ? list.todos.at(place.parent).line : -1;
            QStringList rest;
            for (qsizetype i = 0; i < document.lines.size(); ++i) {
                if (!blockLines.contains(i)) {
                    rest.append(i == parentLine ? QString() : document.lines.at(i));
                }
            }
            // Find the run of the block in the edited file.
            std::optional<qsizetype> start;
            for (qsizetype at = 0; at + blockLines.size() <= edited.lines.size() && !start; ++at) {
                bool run = true;
                for (qsizetype k = 0; k < blockLines.size() && run; ++k) {
                    run = k == movedAt ||
                          edited.lines.at(at + k) == document.lines.at(blockLines.at(k));
                }
                QStringList others = edited.lines;
                others.remove(at, blockLines.size());
                const qsizetype newParentLine =
                    parentLine - std::ranges::count_if(blockLines, [parentLine](qsizetype l) {
                        return l < parentLine;
                    });
                if (run && newParentLine >= 0) {
                    const QString &before = document.lines.at(parentLine);
                    const QString &after = others.at(newParentLine);
                    run = after == before || (after.startsWith(before + " id:") &&
                                              list.todos.at(place.parent).id.isEmpty());
                    others[newParentLine] = QString();
                }
                // With repeated lines, the block may fit several places; the one before
                // `place.before` is the one.
                const bool beforeIt =
                    !place.before || edited.lines.value(at + blockLines.size()) ==
                                         document.lines.at(list.todos.at(*place.before).line);
                if (run && others == rest && beforeIt) {
                    start = at;
                }
            }
            QVERIFY2(start.has_value(), qPrintable(where));
            if (hasRepeatedIds(list) || hasCircles(list)) {
                return; // a parent that the order or a circle decides
            }
            QVERIFY2(topdo::movedLine(document, todo, place) == *start + movedAt ||
                         hasRepeatedLines(document),
                     qPrintable(where));
            const TodoList after = topdo::findTodos(edited);
            const auto moved = std::ranges::find(after.todos, *start + movedAt, &Todo::line);
            QVERIFY2(moved != after.todos.end(), qPrintable(where));
            if (place.parent < 0) {
                QVERIFY2(moved->parent == -1, qPrintable(where));
                const QString group = list.sections.at(place.section).title;
                QVERIFY2(after.sections.at(moved->section).title == group, qPrintable(where));
            } else {
                QVERIFY2(moved->parent >= 0, qPrintable(where));
                // By line: a new id: can change the parent's title ("2026-11-20" alone is text,
                // "2026-11-20 id:1" a date and a tag).
                const qsizetype above = std::ranges::count_if(
                    blockLines, [parentLine](qsizetype line) { return line < parentLine; });
                const qsizetype inOthers = parentLine - above;
                const qsizetype newLine =
                    inOthers < *start ? inOthers : inOthers + blockLines.size();
                QVERIFY2(after.todos.at(moved->parent).line == newLine, qPrintable(where));
            }
        });
    }
    void reordersPlannedTodosWithoutMovingLines() {
        const Document document{.lines = {
                                    "other",
                                    "a today:2026-11-20",
                                    "b today:2026-11-20",
                                    "x 2026-11-20 done today:2026-11-20",
                                    "c today:2026-11-20",
                                }};
        const QDate day(2026, 11, 20);

        const Document first = topdo::reorderPlanned(document, day, 4, 0);
        QCOMPARE(first.lines,
                 (QStringList{
                     "other",
                     "a today:2026-11-20.2",
                     "b today:2026-11-20.3",
                     "x 2026-11-20 done today:2026-11-20.4",
                     "c today:2026-11-20.1",
                 }));

        // Swapping adjacent items touches only those two lines.
        const Document second = topdo::reorderPlanned(first, day, 1, 0);
        QCOMPARE(changedLines(first, second), (QList<qsizetype>{1, 4}));
        QCOMPARE(second.lines.at(1), QString("a today:2026-11-20.1"));
        QCOMPARE(second.lines.at(4), QString("c today:2026-11-20.2"));
    }

    void unplansOrderedTodo() {
        const Document document{.lines = {"Call today:2026-11-20.2"}};

        const Document edited = topdo::setPlanned(document, 0, std::nullopt);

        QCOMPARE(edited.lines, QStringList{"Call"});
    }

    // Property: reorderPlanned never changes line count, never touches lines outside the day's
    // plan, and places the moved todo at the requested position among open planned todos.
    void reorderPlannedProperty() {
        forRandomTodos([](const Document &document,
                          const TodoList &list,
                          qsizetype todo,
                          QRandomGenerator &random,
                          const QString &where) {
            const QDate day = today();
            Document withPlan = document;
            for (qsizetype i = 0; i < list.todos.size(); ++i) {
                if (i == todo || random.bounded(3) == 0) {
                    withPlan = topdo::setPlanned(withPlan, i, day);
                }
            }
            const TodoList before = topdo::findTodos(withPlan);
            QList<qsizetype> open;
            for (qsizetype i = 0; i < before.todos.size(); ++i) {
                if (before.todos.at(i).planned == day && !before.todos.at(i).done) {
                    open.append(i);
                }
            }
            if (open.size() < 2) {
                return;
            }
            const qsizetype picked = open.at(random.bounded(open.size()));
            const qsizetype target = random.bounded(open.size());
            const Document edited = topdo::reorderPlanned(withPlan, day, picked, target);
            QVERIFY2(edited.lines.size() == withPlan.lines.size(), qPrintable(where));
            for (const qsizetype line : changedLines(withPlan, edited)) {
                const auto it = std::ranges::find(before.todos, line, &Todo::line);
                QVERIFY2(it != before.todos.end() && it->planned == day, qPrintable(where));
            }
            const TodoList after = topdo::findTodos(edited);
            QList<qsizetype> openAfter;
            for (qsizetype i = 0; i < after.todos.size(); ++i) {
                if (after.todos.at(i).planned == day && !after.todos.at(i).done) {
                    openAfter.append(i);
                }
            }
            std::ranges::stable_sort(openAfter, [&after](qsizetype a, qsizetype b) {
                const auto &l = after.todos.at(a).planOrder;
                const auto &r = after.todos.at(b).planOrder;
                if (l.has_value() != r.has_value()) {
                    return l.has_value();
                }
                return l && r ? *l < *r : false;
            });
            QVERIFY2(openAfter.size() == open.size(), qPrintable(where));
            if (edited != withPlan) {
                QVERIFY2(openAfter.at(target) == picked, qPrintable(where));
            }
        });
    }
};

QTEST_GUILESS_MAIN(TestEdits)
#include "tst_edits.moc"
