#include "query.h"
#include "randomfile.h"

#include <QRandomGenerator>
#include <QSet>
#include <QTest>

#include <algorithm>

using topdo::Document;
using topdo::TodoList;

namespace {

TodoList todosIn(const QStringList &lines) {
    const Document document{.lines = lines};
    return topdo::findTodos(document);
}

QDate today() { return {2026, 11, 19}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// Files where the order of lines decides parents: two todos with one id (the first is the
// parent), or a p: circle (a todo naming an existing id without a parent). A move changes the
// order, so there it may change a parent.
bool hasOrderedParents(const TodoList &list) {
    QSet<QString> ids;
    for (const topdo::Todo &todo : list.todos) {
        if (!todo.id.isEmpty() && ids.contains(todo.id)) {
            return true;
        }
        ids.insert(todo.id);
    }
    return std::ranges::any_of(list.todos, [&ids](const topdo::Todo &todo) {
        const QStringList words = todo.text.split(u' ', Qt::SkipEmptyParts);
        const auto tag = std::ranges::find_if(
            words, [](const QString &word) { return word.size() > 2 && word.startsWith(u"p:"); });
        return todo.parent < 0 && tag != words.end() && ids.contains(tag->sliced(2));
    });
}

// Whether a shown subtask's parent is hidden (done, with done todos hidden): the panel then
// shows the subtask deeper than the row above it allows.
bool hasHiddenParents(const TodoList &list, const QList<qsizetype> &rows) {
    return std::ranges::any_of(rows, [&list, &rows](qsizetype row) {
        const qsizetype parent = list.todos.at(row).parent;
        return parent >= 0 && !rows.contains(parent);
    });
}

QStringList sectionTitles(const TodoList &list) {
    QStringList titles;
    for (const topdo::Section &section : list.sections) {
        titles.append(section.title);
    }
    return titles;
}

// Whether the groups both lists have come in the same order: a move can swap two (rule 15).
bool keepsGroupOrder(const TodoList &before, const TodoList &after) {
    const QStringList was = sectionTitles(before);
    const QStringList is = sectionTitles(after);
    QStringList wasShared;
    QStringList isShared;
    std::ranges::copy_if(
        was, std::back_inserter(wasShared), [&is](const QString &t) { return is.contains(t); });
    std::ranges::copy_if(
        is, std::back_inserter(isShared), [&was](const QString &t) { return was.contains(t); });
    return wasShared == isShared;
}

// The shown rows without the todo's subtree.
QList<qsizetype> rowsWithout(const TodoList &list, const QList<qsizetype> &rows, qsizetype todo) {
    QList<qsizetype> rest;
    for (const qsizetype row : rows) {
        bool inside = false;
        for (qsizetype at = row; at >= 0 && !inside; at = list.todos.at(at).parent) {
            inside = at == todo;
        }
        if (!inside) {
            rest.append(row);
        }
    }
    return rest;
}

} // namespace

class TestQuery : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void filtersTodos_data() {
        QTest::addColumn<QString>("filter");
        QTest::addColumn<bool>("showDone");
        QTest::addColumn<QList<qsizetype>>("shown");

        QTest::newRow("open only") << QString() << false << QList<qsizetype>{0, 2};
        QTest::newRow("with done") << QString() << true << QList<qsizetype>{0, 1, 2};
        QTest::newRow("filter ignores case") << QString("BANK") << false << QList<qsizetype>{0};
        QTest::newRow("filter finds done todos") << QString("pass") << false << QList<qsizetype>{1};
        QTest::newRow("filter skips due dates") << QString("due") << false << QList<qsizetype>{};
    }

    void filtersTodos() {
        QFETCH(QString, filter);
        QFETCH(bool, showDone);
        QFETCH(QList<qsizetype>, shown);
        const TodoList list = todosIn({
            "Call the bank due:2026-11-21",
            "x Renew passport",
            "Buy milk",
        });

        QCOMPARE(topdo::filterTodos(list, filter, showDone), shown);
    }

    // Each word of the filter must match; +word and @word match a project or a context only.
    // See docs/design/widget.md, "Todo".
    void filtersByEveryWord_data() {
        QTest::addColumn<QString>("filter");
        QTest::addColumn<QList<qsizetype>>("shown");

        QTest::newRow("two words, apart") << QString("cvpr rebuttal") << QList<qsizetype>{0};
        QTest::newRow("a word and a project") << QString("cvpr +Aid") << QList<qsizetype>{0};
        QTest::newRow("a project alone") << QString("+aidwalk") << QList<qsizetype>{0, 1};
        QTest::newRow("a context") << QString("@mail") << QList<qsizetype>{2};
        QTest::newRow("+ is not in a title") << QString("+cvpr") << QList<qsizetype>{};
        QTest::newRow("one word misses") << QString("cvpr milk") << QList<qsizetype>{};
        QTest::newRow("extra spaces") << QString("  ablation   ") << QList<qsizetype>{1};
    }

    void filtersByEveryWord() {
        QFETCH(QString, filter);
        QFETCH(QList<qsizetype>, shown);
        const TodoList list = todosIn({
            "Draft the CVPR rebuttal +AidWalk",
            "Run ablation +AidWalk",
            "Reply about cvpr @mail",
        });

        QCOMPARE(topdo::filterTodos(list, filter, false), shown);
    }

    void nudgesTodos_data() {
        QTest::addColumn<int>("todo");
        QTest::addColumn<topdo::Nudge>("nudge");
        QTest::addColumn<bool>("moves");
        QTest::addColumn<qsizetype>("parent");
        QTest::addColumn<qsizetype>("before"); // -1: none
        QTest::addColumn<qsizetype>("after");  // -1: none

        using enum topdo::Nudge;
        const qsizetype none = -1;
        // 0 a, 1 b id:1, 2 └ c, 3 └ x d (hidden), 4 └ e, 5 f, then +Work: 6 g
        QTest::newRow("up") << 5 << Up << true << none << qsizetype{1} << none;
        QTest::newRow("up, first") << 0 << Up << false << none << none << none;
        QTest::newRow("up, first of its group") << 6 << Up << false << none << none << none;
        QTest::newRow("up past a hidden done todo")
            << 4 << Up << true << qsizetype{1} << qsizetype{2} << none;
        QTest::newRow("down") << 0 << Down << true << none << none << qsizetype{1};
        QTest::newRow("down, last") << 5 << Down << false << none << none << none;
        QTest::newRow("in") << 5 << In << true << qsizetype{1} << none << none;
        QTest::newRow("in, first") << 2 << In << false << none << none << none;
        QTest::newRow("out") << 2 << Out << true << none << none << qsizetype{1};
        QTest::newRow("out, top level") << 0 << Out << false << none << none << none;
    }

    void nudgesTodos() {
        QFETCH(int, todo);
        QFETCH(topdo::Nudge, nudge);
        QFETCH(bool, moves);
        QFETCH(qsizetype, parent);
        QFETCH(qsizetype, before);
        QFETCH(qsizetype, after);
        const TodoList list = todosIn({"a", "b id:1", "c p:1", "x d p:1", "e p:1", "f", "g +Work"});
        const QList<qsizetype> rows = topdo::filterTodos(list, {}, false);

        const std::optional<topdo::Place> place = topdo::nudgedPlace(list, rows, todo, nudge);

        QCOMPARE(place.has_value(), moves);
        if (!place) {
            return;
        }
        QCOMPARE(place->parent, parent);
        QCOMPARE(place->section, list.todos.at(todo).section);
        QCOMPARE(place->before.value_or(-1), before);
        QCOMPARE(place->after.value_or(-1), after);
    }

    void dropsTodos_data() {
        QTest::addColumn<int>("todo");
        QTest::addColumn<int>("row");
        QTest::addColumn<bool>("below");
        QTest::addColumn<int>("depth");
        QTest::addColumn<bool>("lands");
        QTest::addColumn<int>("level");
        QTest::addColumn<qsizetype>("parent");
        QTest::addColumn<qsizetype>("section");
        QTest::addColumn<qsizetype>("before"); // -1: none
        QTest::addColumn<qsizetype>("after");  // -1: none

        const qsizetype none = -1;
        // Rows: 0 a, 1 b id:1, 2 └ c, 3 └ e, 4 f, then +Work: 5 g. Todos: 3 is x d, hidden.
        QTest::newRow("first") << 5 << 0 << false << 0 << true << 0 << none << qsizetype{0}
                               << qsizetype{0} << none;
        QTest::newRow("as deep as it may")
            << 5 << 0 << true << 3 << true << 1 << qsizetype{0} << qsizetype{0} << none << none;
        QTest::newRow("after a subtask") << 5 << 3 << true << 1 << true << 1 << qsizetype{1}
                                         << qsizetype{0} << none << qsizetype{4};
        QTest::newRow("after its parent")
            << 5 << 3 << true << 0 << true << 0 << none << qsizetype{0} << none << qsizetype{1};
        QTest::newRow("into another group")
            << 5 << 5 << false << 0 << true << 0 << none << qsizetype{1} << qsizetype{6} << none;
        QTest::newRow("onto its own subtask")
            << 1 << 2 << false << 0 << false << 0 << none << qsizetype{0} << none << none;
        QTest::newRow("kept under its parent") << 2 << 3 << false << 0 << true << 1 << qsizetype{1}
                                               << qsizetype{0} << qsizetype{4} << none;
    }

    void dropsTodos() {
        QFETCH(int, todo);
        QFETCH(int, row);
        QFETCH(bool, below);
        QFETCH(int, depth);
        QFETCH(bool, lands);
        QFETCH(int, level);
        QFETCH(qsizetype, parent);
        QFETCH(qsizetype, section);
        QFETCH(qsizetype, before);
        QFETCH(qsizetype, after);
        const TodoList list = todosIn({"a", "b id:1", "c p:1", "x d p:1", "e p:1", "f", "g +Work"});
        const QList<qsizetype> rows = topdo::filterTodos(list, {}, false);

        const std::optional<topdo::Drop> drop =
            topdo::dropPlace(list, rows, todo, row, below, depth);

        QCOMPARE(drop.has_value(), lands);
        if (!drop) {
            return;
        }
        QCOMPARE(drop->depth, level);
        QCOMPARE(drop->place.parent, parent);
        QCOMPARE(drop->place.section, section);
        QCOMPARE(drop->place.before.value_or(-1), before);
        QCOMPARE(drop->place.after.value_or(-1), after);
    }

    // A dropped todo shows in the gap the drop line marked, at its level.
    void dropLandsAtTheDropLine() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const Document document = topdo::parse(topdo::test::randomTodoFile(random));
            const TodoList list = topdo::findTodos(document);
            const QList<qsizetype> rows = topdo::filterTodos(list, {}, false);
            if (rows.isEmpty() || hasOrderedParents(list) || hasHiddenParents(list, rows)) {
                continue;
            }
            const auto size = static_cast<int>(rows.size());
            const qsizetype todo = rows.at(random.bounded(size));
            const qsizetype row = random.bounded(size);
            const bool below = random.bounded(2) == 1;
            const int depth = random.bounded(4);
            const QString where = QStringLiteral("seed %1, file %2").arg(seed).arg(i);
            const std::optional<topdo::Drop> drop =
                topdo::dropPlace(list, rows, todo, row, below, depth);
            if (!drop) {
                continue; // over its own subtree
            }
            const Document edited = topdo::moveTodo(document, todo, drop->place);
            if (edited == document) {
                continue; // a move that changes nothing, or would blank or tick a line
            }
            const TodoList after = topdo::findTodos(edited);
            if (!keepsGroupOrder(list, after)) {
                continue;
            }
            const qsizetype line = topdo::movedLine(document, todo, drop->place);
            const auto moved = std::ranges::find(after.todos, line, &topdo::Todo::line);
            QVERIFY2(moved != after.todos.end(), qPrintable(where));
            const qsizetype movedTodo = std::distance(after.todos.begin(), moved);
            QVERIFY2(topdo::depthOf(after, movedTodo) == drop->depth, qPrintable(where));
            const QList<qsizetype> rest = rowsWithout(list, rows, todo);
            const qsizetype gap = rest.indexOf(rows.at(row)) + (below ? 1 : 0);
            const QList<qsizetype> afterRows = topdo::filterTodos(after, {}, false);
            QVERIFY2(afterRows.indexOf(movedTodo) == gap, qPrintable(where));
        }
    }

    void picksTheNextTodo_data() {
        QTest::addColumn<QStringList>("lines");
        QTest::addColumn<int>("next"); // -1: none

        QTest::newRow("first open") << QStringList{"x a", "b", "c"} << 1;
        QTest::newRow("due today beats first") << QStringList{"a", "b due:2026-11-19"} << 1;
        QTest::newRow("late beats due today")
            << QStringList{"a due:2026-11-19", "b due:2026-11-18"} << 1;
        QTest::newRow("due later doesn't count") << QStringList{"a", "b due:2026-11-20"} << 0;
        QTest::newRow("done doesn't count") << QStringList{"a", "x b due:2026-11-01"} << 0;
        QTest::newRow("subtasks count") << QStringList{"a id:1", "b due:2026-11-18 p:1"} << 1;
        QTest::newRow("nothing open") << QStringList{"x a"} << -1;
        QTest::newRow("waiting and someday don't count")
            << QStringList{"a @waiting due:2026-11-01", "b @someday", "c"} << 2;
    }

    void picksTheNextTodo() {
        QFETCH(QStringList, lines);
        QFETCH(int, next);

        const std::optional<qsizetype> picked = topdo::nextTodo(todosIn(lines), today());

        QCOMPARE(picked.value_or(-1), static_cast<qsizetype>(next));
    }

    void sortsBySection() {
        const TodoList list = todosIn({"a +Work", "b", "c +Home", "d +Work", "e"});

        QCOMPARE(topdo::filterTodos(list, {}, false), (QList<qsizetype>{1, 4, 0, 3, 2}));
    }

    // A subtask comes right after its parent, wherever its line is.
    void listsSubtasksUnderTheirParent() {
        const TodoList list = todosIn({"c p:1", "a +Work id:1", "x", "b id:2 p:1", "d p:2", "e"});

        QCOMPARE(topdo::filterTodos(list, {}, false), (QList<qsizetype>{2, 5, 1, 0, 3, 4}));
    }

    void filtersByProjectAndContext() {
        const TodoList list = todosIn({"a +Work", "b @phone", "c"});

        QCOMPARE(topdo::filterTodos(list, "work", false), QList<qsizetype>{0});
        QCOMPARE(topdo::filterTodos(list, "PHO", false), QList<qsizetype>{1});
    }

    void showsTagsOtherThanTheGroup() {
        const TodoList list = todosIn({"a +Work @phone +Home id:1", "b +Home p:1"});

        QCOMPARE(topdo::shownTags(list, 0), (QStringList{"@phone", "+Home"}));
        QCOMPARE(topdo::shownTags(list, 1), QStringList{"+Home"});
    }

    void findsTheTodosOfADay() {
        const TodoList list = todosIn({
            "a due:2026-11-19",                  // due
            "x b due:2026-11-19",                // done: not due any more
            "c due:2026-11-18",                  // another day
            "d today:2026-11-19",                // planned
            "x 2026-11-19 e today:2026-11-19",   // planned and done: shows its progress
            "f today:2026-11-18",                // yesterday's plan doesn't carry over
            "g due:2026-11-19 today:2026-11-19", // planned and due: once, as planned
        });

        QCOMPARE(topdo::dayTodos(list, today()), (QList<qsizetype>{3, 6, 4, 0}));
    }

    void ordersPlannedTodos() {
        const TodoList list = todosIn({
            "unnumbered1 today:2026-11-19",
            "second today:2026-11-19.2",
            "x 2026-11-19 doneFirst today:2026-11-19.1",
            "first today:2026-11-19.1",
            "tieSecond today:2026-11-19.2",
            "unnumbered2 today:2026-11-19",
            "otherDay today:2026-11-20.1",
        });

        QCOMPARE(topdo::plannedTodos(list, today()), (QList<qsizetype>{3, 1, 4, 0, 5, 2}));
    }

    void nextTodoPrefersFirstOpenPlanned() {
        const TodoList list = todosIn({
            "late due:2026-11-18",
            "second today:2026-11-19.2",
            "x 2026-11-19 done today:2026-11-19.1",
            "waiting @waiting today:2026-11-19.1",
            "first today:2026-11-19.1",
        });

        QCOMPARE(topdo::nextTodo(list, today()), std::optional<qsizetype>(4));
    }

    void printsTodayListLines() {
        const Document document{.lines = {
                                    "other",
                                    "second today:2026-11-19.2",
                                    "x 2026-11-19 done today:2026-11-19.1",
                                    "first today:2026-11-19.1",
                                }};

        QCOMPARE(topdo::listTodayLines(document, today(), false),
                 (QStringList{"4  first today:2026-11-19.1", "2  second today:2026-11-19.2"}));
        QCOMPARE(topdo::listTodayLines(document, today(), true),
                 (QStringList{"4  first today:2026-11-19.1",
                              "2  second today:2026-11-19.2",
                              "3  x 2026-11-19 done today:2026-11-19.1"}));
    }

    void countsDoneTodosPerDay() {
        const TodoList list = todosIn({
            "x 2026-11-19 a",            // Thursday, today
            "x 2026-11-19 2026-11-01 b", // with a creation date too
            "x 2026-11-16 c id:1",       // Monday
            "x 2026-11-16 d p:1",        // a subtask counts
            "x 2026-11-15 e",            // Sunday of the week before
            "x f",                       // no date: doesn't count
            "x 2026-11-40 g",            // not a date: doesn't count
            "2026-11-19 h",              // open, with a creation date
        });

        const QList<int> counts = topdo::doneCounts(list, today(), 2);

        QCOMPARE(counts, (QList<int>{0, 0, 0, 0, 0, 0, 1, 2, 0, 0, 2, -1, -1, -1}));
    }

    void findsMilestonesAndSteps() {
        const TodoList list = todosIn({
            "Paper +AidWalk id:1",          // 0: milestone
            "x Run baselines +AidWalk p:1", // 1: step
            "Write discussion p:1",         // 2: step without the project
            "Lunch",                        // 3: other section
            "x Data +AidWalk",              // 4: milestone without steps
            "Figure +AidWalk p:9",          // 5: unknown parent: top-level, a milestone
        });

        QCOMPARE(topdo::milestonesOf(list, 1), (QList<qsizetype>{0, 4, 5}));
        QCOMPARE(topdo::subtasksOf(list, 0), (QList<qsizetype>{1, 2}));
        QCOMPARE(topdo::subtasksOf(list, 4), QList<qsizetype>{});
    }

    void printsTheListLines() {
        QStringList lines;
        for (int i = 1; i <= 10; ++i) {
            lines.append(i == 2 ? "x done" : "t" + QString::number(i));
        }
        const Document document{.lines = lines};

        QCOMPARE(topdo::listLines(document, false).first(), QString(" 1  t1"));
        QCOMPARE(topdo::listLines(document, false).size(), 9);
        QCOMPARE(topdo::listLines(document, true).at(1), QString(" 2  x done"));
        QCOMPARE(topdo::listLines(document, true).last(), QString("10  t10"));
    }

    void countsDepth() {
        const TodoList list = todosIn({"a id:1", "b id:2 p:1", "c p:2", "d"});

        QCOMPARE(topdo::depthOf(list, 0), 0);
        QCOMPARE(topdo::depthOf(list, 1), 1);
        QCOMPARE(topdo::depthOf(list, 2), 2);
        QCOMPARE(topdo::depthOf(list, 3), 0);
    }
};

QTEST_GUILESS_MAIN(TestQuery)
#include "tst_query.moc"
