#include "folds.h"
#include "query.h"
#include "randomfile.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Folds;
using topdo::Row;
using topdo::TodoList;

namespace {

TodoList todosIn(const QStringList &lines) {
    const topdo::Document document{.lines = lines};
    return topdo::findTodos(document);
}

// 0 a, 1 b id:1, 2 └ c id:2, 3 └ └ d, 4 └ e, then +Work: 5 f, 6 g
TodoList example() {
    return todosIn({"a", "b id:1", "c p:1 id:2", "d p:2", "e p:1", "f +Work", "g +Work"});
}

QList<qsizetype> todoRows(const QList<Row> &rows) { return topdo::todosOf(rows); }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

} // namespace

class TestFolds : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void readsAndWritesTheFile() {
        const Folds folds = topdo::parseFolds("id:2\n+Work\n\nnonsense\n+\nid:\n");

        QCOMPARE(folds.groups, (QSet<QString>{"Work", ""}));
        QCOMPARE(folds.todos, (QSet<QString>{"2"}));
        QCOMPARE(topdo::renderFolds(folds), QString("+\n+Work\nid:2\n"));
        QCOMPARE(topdo::parseFolds(topdo::renderFolds(folds)), folds);
        QCOMPARE(topdo::renderFolds({}), QString());
    }

    void foldsNothingWithoutFolds() {
        const TodoList list = example();
        const QList<qsizetype> shown = topdo::filterTodos(list, {}, false);

        QCOMPARE(todoRows(topdo::foldedRows(list, shown, {})), shown);
    }

    void foldsATodosSubtasks() {
        const TodoList list = example();
        const QList<qsizetype> shown = topdo::filterTodos(list, {}, false);

        const QList<Row> rows = topdo::foldedRows(list, shown, {.groups = {}, .todos = {"1"}});

        QCOMPARE(todoRows(rows), (QList<qsizetype>{0, 1, 5, 6}));
        QCOMPARE(rows.at(1).hidden, 3);
    }

    void foldsANestedTodo() {
        const TodoList list = example();
        const QList<qsizetype> shown = topdo::filterTodos(list, {}, false);

        const QList<Row> rows = topdo::foldedRows(list, shown, {.groups = {}, .todos = {"2"}});

        QCOMPARE(todoRows(rows), (QList<qsizetype>{0, 1, 2, 4, 5, 6}));
        QCOMPARE(rows.at(2).hidden, 1);
    }

    void foldsAGroupIntoOneLine() {
        const TodoList list = example();
        const QList<qsizetype> shown = topdo::filterTodos(list, {}, false);

        const QList<Row> rows = topdo::foldedRows(list, shown, {.groups = {"Work"}, .todos = {}});

        QCOMPARE(rows.size(), 6);
        QCOMPARE(rows.last(), (Row{.todo = -1, .section = 1, .hidden = 2}));
    }

    // On random files and folds, the rows keep the shown order, and every shown todo is a row or
    // counted once as hidden.
    void foldsHideWithoutLosing() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const topdo::Document document = topdo::parse(topdo::test::randomTodoFile(random));
            const TodoList list = topdo::findTodos(document);
            const QList<qsizetype> shown = topdo::filterTodos(list, {}, random.bounded(2) == 1);
            Folds folds;
            for (const topdo::Todo &todo : list.todos) {
                if (!todo.id.isEmpty() && random.bounded(3) == 0) {
                    folds.todos.insert(todo.id);
                }
            }
            for (const topdo::Section &section : list.sections) {
                if (random.bounded(4) == 0) {
                    folds.groups.insert(section.title);
                }
            }
            const QList<Row> rows = topdo::foldedRows(list, shown, folds);
            const QByteArray where = QStringLiteral("seed %1, file %2").arg(seed).arg(i).toUtf8();
            qsizetype counted = 0;
            qsizetype from = 0;
            for (const Row &row : rows) {
                counted += row.hidden + (row.todo >= 0 ? 1 : 0);
                if (row.todo >= 0) {
                    const qsizetype at = shown.indexOf(row.todo, from);
                    QVERIFY2(at >= 0, where);
                    from = at + 1;
                }
            }
            QVERIFY2(counted == shown.size(), where);
        }
    }
};

QTEST_GUILESS_MAIN(TestFolds)
#include "tst_folds.moc"
