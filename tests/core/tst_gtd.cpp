#include "document.h"
#include "gtd.h"
#include "randomfile.h"

#include <QRandomGenerator>
#include <QTest>

using topdo::Document;
using topdo::Todo;
using topdo::TodoList;

namespace {

TodoList todosIn(const QStringList &lines) { return topdo::findTodos(Document{.lines = lines}); }

QDate today() { return {2026, 11, 26}; }

// Seed for the property tests: TOPDO_SEED replays a failure, otherwise each run picks a new one.
quint32 propertySeed() {
    bool ok = false;
    const quint32 fromEnvironment = qEnvironmentVariable("TOPDO_SEED").toUInt(&ok);
    return ok ? fromEnvironment : QRandomGenerator::global()->generate();
}

// The titles of todos, for readable comparisons.
QStringList titles(const TodoList &list, const QList<qsizetype> &todos) {
    QStringList titles;
    for (const qsizetype todo : todos) {
        titles.append(list.todos.at(todo).title);
    }
    return titles;
}

// The section of a project, by name.
qsizetype sectionNamed(const TodoList &list, const QString &name) {
    for (qsizetype i = 0; i < list.sections.size(); ++i) {
        if (list.sections.at(i).title == name) {
            return i;
        }
    }
    return -1;
}

// The example of docs/design/gtd.md, with a project to stall and one for some day.
QStringList example() {
    return {
        "Reply from Prof. Li +AidWalk @waiting wait:2026-12-01",
        "Learn Rust @someday",
        "Paper +AidWalk id:1",
        "x 2026-11-20 Run baselines +AidWalk p:1",
        "Run ablation +AidWalk @computer p:1",
        "Buy a lamp",
        "Call the bank @phone",
        "Visa +Travel @waiting wait:2026-11-25",
        "Sail +Boat @someday",
        "Fix lamp @home id:2",
        "Buy bulb p:2",
    };
}

} // namespace

class TestGtd : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void sortsTheExampleIntoLists() {
        const TodoList list = todosIn(example());

        QCOMPARE(titles(list, topdo::inboxTodos(list)), QStringList{"Buy a lamp"});
        QCOMPARE(titles(list, topdo::waitingTodos(list, today())),
                 (QStringList{"Visa", "Reply from Prof. Li"})); // past its follow-up first
        QCOMPARE(titles(list, topdo::somedayTodos(list)), (QStringList{"Learn Rust", "Sail"}));
        QCOMPARE(titles(list, topdo::nextActions(list)),
                 (QStringList{"Run ablation", "Call the bank", "Buy bulb"}));
    }

    void tellsStalledAndSomedayProjects() {
        const TodoList list = todosIn(example());

        QVERIFY(!topdo::isStalled(list, sectionNamed(list, "AidWalk")));
        QVERIFY(topdo::isStalled(list, sectionNamed(list, "Travel")));
        QVERIFY(topdo::isSomedayProject(list, sectionNamed(list, "Boat")));
        QVERIFY(!topdo::isStalled(list, sectionNamed(list, "Boat")));
    }

    void findsTheNextAction_data() {
        QTest::addColumn<QStringList>("lines");
        QTest::addColumn<QString>("action"); // empty: none

        QTest::newRow("a milestone without steps") << QStringList{"a +P", "b +P"} << "a";
        QTest::newRow("the first open step")
            << QStringList{"a +P id:1", "x b +P p:1", "c +P p:1"} << "c";
        QTest::newRow("down to a step's step")
            << QStringList{"a +P id:1", "b +P p:1 id:2", "c +P p:2"} << "c";
        QTest::newRow("skips a waiting step")
            << QStringList{"a +P id:1", "b +P p:1 @waiting", "c +P p:1"} << "c";
        QTest::newRow("every step waits")
            << QStringList{"a +P id:1", "b +P p:1 @waiting", "c +P"} << "";
        QTest::newRow("skips a waiting milestone") << QStringList{"a +P @waiting", "b +P"} << "b";
        QTest::newRow("all done") << QStringList{"x a +P"} << "";
    }

    void findsTheNextAction() {
        QFETCH(QStringList, lines);
        QFETCH(QString, action);
        const TodoList list = todosIn(lines);

        const std::optional<qsizetype> found = topdo::nextActionOf(list, sectionNamed(list, "P"));

        QCOMPARE(found ? list.todos.at(*found).title : QString(), action);
    }

    void listsTheTodosOfAView() {
        using Kind = topdo::View::Kind;
        const TodoList list = todosIn(example());
        const auto listed = [&list](const topdo::View &view, const QString &filter) {
            return titles(list, topdo::viewTodos(list, view, filter, false, today()));
        };

        QCOMPARE(listed({.kind = Kind::Project, .project = "AidWalk"}, ""),
                 (QStringList{"Reply from Prof. Li", "Paper", "Run ablation"}));
        QCOMPARE(listed({.kind = Kind::Next, .project = {}}, "bulb"), QStringList{"Buy bulb"});
        QCOMPARE(listed({.kind = Kind::Waiting, .project = {}}, "visa"), QStringList{"Visa"});
        QCOMPARE(listed({.kind = Kind::Inbox, .project = {}}, ""), QStringList{"Buy a lamp"});
    }

    void groupsByView() {
        using Kind = topdo::View::Kind;
        const TodoList list = todosIn({"Call @phone @home", "Run +AidWalk @computer"});

        QCOMPARE(topdo::viewGroup(list, 0, {.kind = Kind::Next, .project = {}}), "@phone");
        QCOMPARE(topdo::viewGroup(list, 1, {.kind = Kind::Waiting, .project = {}}), "AidWalk");
        QCOMPARE(topdo::viewGroup(list, 1, {.kind = Kind::Inbox, .project = {}}), "");
    }

    void measuresProgress() {
        const TodoList list = todosIn({
            "a +P id:1",
            "x 2026-11-20 b +P p:1",
            "x 2026-11-24 c +P",
            "x d +P",
            "e +Q",
        });

        const topdo::Progress progress = topdo::progressOf(list, sectionNamed(list, "P"));
        QCOMPARE(progress.done, 3);
        QCOMPARE(progress.total, 4);
        QCOMPARE(progress.lastDone.value_or(QDate()), QDate(2026, 11, 24));
    }

    void countsDoneWeeks() {
        const TodoList list = todosIn({
            "x 2026-11-16 a +P",
            "x 2026-11-22 b +P",
            "x 2026-11-23 c +P",
            "x 2026-11-25 d +P",
            "x 2026-11-25 e +Q",
            "x 2026-10-01 f +P",
        });

        // Today, Thursday 26 November: this week from Monday 23, the week before from 16.
        QCOMPARE(topdo::doneWeeksOf(list, sectionNamed(list, "P"), today(), 3),
                 (QList<int>{0, 2, 2}));
    }

    // On random files: every next action is actionable and belongs to its project; the inbox
    // holds open top-level todos without projects or contexts; a stalled project has open todos
    // and no next action.
    void listsKeepTheirRules() {
        const quint32 seed = propertySeed();
        qInfo("seed %u (replay with TOPDO_SEED=%u)", seed, seed);
        QRandomGenerator random(seed);
        for (int i = 0; i < 2000; ++i) {
            const TodoList list =
                topdo::findTodos(topdo::parse(topdo::test::randomTodoFile(random)));
            const QByteArray where = QStringLiteral("seed %1, file %2").arg(seed).arg(i).toUtf8();
            for (qsizetype section = 1; section < list.sections.size(); ++section) {
                const std::optional<qsizetype> action = topdo::nextActionOf(list, section);
                if (action) {
                    const Todo &todo = list.todos.at(*action);
                    QVERIFY2(topdo::isActionable(todo) && todo.section == section, where);
                }
                QVERIFY2(!topdo::isStalled(list, section) || !action, where);
            }
            for (const qsizetype todo : topdo::inboxTodos(list)) {
                const Todo &each = list.todos.at(todo);
                const bool bare = each.projects.isEmpty() && each.contexts.isEmpty();
                QVERIFY2(!each.done && each.parent < 0 && bare, where);
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestGtd)
#include "tst_gtd.moc"
