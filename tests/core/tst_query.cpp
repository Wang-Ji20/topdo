#include "query.h"

#include <QTest>

using topdo::Document;
using topdo::TodoList;

namespace {

TodoList todosIn(const QStringList &lines) {
    const Document document{.lines = lines};
    return topdo::findTodos(document);
}

QDate today() { return {2026, 11, 19}; }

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

    void findsTodosDueOnADay() {
        const TodoList list = todosIn({
            "a due:2026-11-19",
            "x b due:2026-11-19",
            "c due:2026-11-18",
            "d",
            "e due:2026-11-19",
        });

        QCOMPARE(topdo::dueOn(list, today()), (QList<qsizetype>{0, 4}));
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
