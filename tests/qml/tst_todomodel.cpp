#include "projectmodel.h"
#include "todomodel.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QSaveFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using topdo::DeadlineModel;
using topdo::ProjectModel;
using topdo::TodoModel;

namespace {

// A date `days` before today. The list shows only recently done todos (RecentDoneDays), so a fixed
// completion date would drop out of it as time passes.
QByteArray daysAgo(int days) {
    return QDate::currentDate().addDays(-days).toString(Qt::ISODate).toUtf8();
}

// The example in docs/design/format.md, its done todos done yesterday and the day before.
QByteArray exampleFile() {
    return "(A) Call the bank @phone due:2026-11-21\n"
           "Buy milk\n"
           "Plan trip +Holiday id:1\n"
           "x " +
           daysAgo(1) +
           " Book flight +Holiday p:1\n"
           "Book hotel +Holiday p:1\n"
           "2026-11-18 Write report +Work\n"
           "x " +
           daysAgo(2) + " Renew passport pri:B\n";
}

// Writes the way an editor does: a new file replaces the old one.
void writeFile(const QString &path, const QByteArray &bytes) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qFatal("cannot write %s", qPrintable(path));
    }
    file.write(bytes);
    file.commit();
}

QByteArray readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

QVariant role(const TodoModel &model, int row, TodoModel::Role role) {
    return model.data(model.index(row), role);
}

QStringList titles(const TodoModel &model) {
    QStringList shown;
    for (int row = 0; row < model.rowCount(); ++row) {
        shown.append(role(model, row, TodoModel::TitleRole).toString());
    }
    return shown;
}

// A todo model on a todo file in a temporary folder, checked by QAbstractItemModelTester.
struct Fixture {
    explicit Fixture(const QByteArray &file) {
        path = dir.filePath("todo.txt");
        if (!file.isEmpty()) {
            writeFile(path, file);
        }
        model.setPath(path);
    }

    QTemporaryDir dir;
    QString path;
    TodoModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};
};

} // namespace

class TestTodoModel : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    // TodoModel falls back on the user's files, such as ~/.local/state/topdo/folds; in tests
    // those go to a folder of Qt's for tests instead.
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    // By project, then in file order.
    void listsOpenTodos() {
        const Fixture fixture(exampleFile());
        const TodoModel &model = fixture.model;

        QCOMPARE(
            titles(model),
            (QStringList{"Call the bank", "Buy milk", "Plan trip", "Book hotel", "Write report"}));
        QCOMPARE(role(model, 3, TodoModel::NumberRole), 5);
        QCOMPARE(role(model, 3, TodoModel::DepthRole), 1);
        QCOMPARE(role(model, 3, TodoModel::SectionRole), "Holiday");
        QCOMPARE(role(model, 0, TodoModel::SectionRole), "");
        QCOMPARE(role(model, 0, TodoModel::TextRole), "Call the bank @phone due:2026-11-21");
        QCOMPARE(role(model, 0, TodoModel::DueRole), QDate(2026, 11, 21));
        QVERIFY(!role(model, 1, TodoModel::DueRole).isValid());
        QCOMPARE(role(model, 0, TodoModel::TagsRole), QStringList{"@phone"});
        QCOMPARE(role(model, 2, TodoModel::TagsRole), QStringList{});
        QCOMPARE(model.openCount(), 4);
        QCOMPARE(model.doneCount(), 2);
        QCOMPARE(model.totalCount(), 7);
        QCOMPARE(model.error(), QString());
    }

    void showsAView() {
        Fixture fixture("Reply +AidWalk @waiting\nPaper +AidWalk id:1\nRun +AidWalk p:1\n"
                        "Buy a lamp\nCall @phone\n");
        TodoModel &model = fixture.model;

        model.setView("next");
        QCOMPARE(titles(model), (QStringList{"Run", "Call"}));
        QCOMPARE(model.doneCount(), 0);
        QCOMPARE(role(model, 0, TodoModel::DepthRole), 0); // a flat list
        QCOMPARE(role(model, 1, TodoModel::SectionRole), "@phone");
        QCOMPARE(model.move(3, TodoModel::Direction::Up), -1);

        model.setView("+AidWalk");
        QCOMPARE(titles(model), (QStringList{"Reply", "Paper", "Run"}));
        model.add("Write");
        QVERIFY(readFile(fixture.path).endsWith("Write +AidWalk\n"));

        model.setView("waiting");
        model.add("Visa");
        QVERIFY(readFile(fixture.path).endsWith("Visa @waiting\n"));
        QCOMPARE(titles(model), (QStringList{"Reply", "Visa"}));

        model.setView("inbox");
        QCOMPARE(titles(model), QStringList{"Buy a lamp"});
        model.toggleWaiting(4); // Buy a lamp
        QCOMPARE(titles(model), QStringList{});
        QVERIFY(readFile(fixture.path).contains("Buy a lamp @waiting\n"));
        model.toggleSomeday(4);
        QVERIFY(readFile(fixture.path).contains("Buy a lamp @waiting @someday\n"));
        QCOMPARE(model.openCount(),
                 3); // Paper, Write, Call: the waiting and someday ones don't count
    }

    void filtersAndShowsDone() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;

        model.setShowDone(true);
        QCOMPARE(model.rowCount(), 7);
        model.setFilter("BOOK");
        QCOMPARE(titles(model), (QStringList{"Book flight", "Book hotel"}));
    }

    // Later todos (format.md, rule 21) fold away and leave the badge; ticking a repeating one
    // writes its copy, later again.
    void foldsAwayLaterTodos() {
        const QDate today = QDate::currentDate();
        const QByteArray tomorrow = today.addDays(1).toString(Qt::ISODate).toUtf8();
        const QByteArray now = today.toString(Qt::ISODate).toUtf8();
        Fixture fixture("Mop t:" + tomorrow + " rec:+1w\nPay rent t:" + now + " rec:+1m\n");
        TodoModel &model = fixture.model;

        QCOMPARE(titles(model), QStringList{"Pay rent"});
        QCOMPARE(model.laterCount(), 1);
        QCOMPARE(model.openCount(), 1);
        QCOMPARE(role(model, 0, TodoModel::RepeatRole).toString(), "1m");
        QVERIFY(!role(model, 0, TodoModel::StartRole).isValid()); // its day has come
        model.setShowLater(true);
        QCOMPARE(titles(model), (QStringList{"Mop", "Pay rent"}));
        QCOMPARE(role(model, 0, TodoModel::StartRole).toDate(), today.addDays(1));

        model.setShowLater(false);
        model.setDone(2, true);
        QCOMPARE(titles(model), QStringList{});
        QCOMPARE(model.laterCount(), 2);
        QCOMPARE(readFile(fixture.path).count('\n'), 3);
    }

    void picksTheNextTodo() {
        const QDate today = QDate::currentDate();
        const QByteArray yesterday = today.addDays(-1).toString(Qt::ISODate).toUtf8();
        const Fixture fixture("first\nlate due:" + yesterday + "\n");

        QCOMPARE(fixture.model.nextTitle(), "late");
        QCOMPARE(fixture.model.nextDue(), today.addDays(-1));
        QCOMPARE(fixture.model.lateCount(), 1);
        QCOMPARE(fixture.model.todayTodos(), QVariantList{});
    }

    // Rows (done hidden): 0 Call the bank, 1 Buy milk, 2 Plan trip, 3 └ Book hotel, 4 Write report.
    void foldsAndRemembers() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;
        const QString foldsPath = fixture.dir.filePath("folds");
        model.setFoldsPath(foldsPath);
        const auto role = [&model](int row, TodoModel::Role role) {
            return model.data(model.index(row), role);
        };
        QCOMPARE(model.rowCount(), 5);
        QVERIFY(role(2, TodoModel::FoldableRole).toBool());

        model.fold(2); // Plan trip's subtasks
        QCOMPARE(model.rowCount(), 4);
        QVERIFY(role(2, TodoModel::FoldedRole).toBool());
        QCOMPARE(role(2, TodoModel::HiddenRole).toInt(), 1);

        model.fold(2); // folded already: the Holiday group
        QCOMPARE(model.rowCount(), 4);
        QVERIFY(role(2, TodoModel::GroupLineRole).toBool());
        QCOMPARE(model.foldedGroups(), QStringList{"Holiday"});

        TodoModel again; // as after a restart
        again.setPath(fixture.path);
        again.setFoldsPath(foldsPath);
        QCOMPARE(again.rowCount(), 4);

        model.unfold(2); // the group line
        QCOMPARE(model.rowCount(), 4);
        QVERIFY(role(2, TodoModel::FoldedRole).toBool()); // Plan trip, still folded
        model.unfold(2);
        QCOMPARE(model.rowCount(), 5);
    }

    void typingIgnoresFolds() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;
        model.setFoldsPath(fixture.dir.filePath("folds"));
        model.setGroupFolded("Holiday", true);

        model.setFilter("hotel");

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0), TodoModel::TitleRole).toString(),
                 QString("Book hotel"));
    }

    // docs/design/input-line.md: Enter writes date shorthands as dates.
    void writesShorthandsAsDates() {
        Fixture fixture("Buy milk\n");
        TodoModel &model = fixture.model;
        const QDate today = QDate::currentDate();
        const QByteArray tomorrow = today.addDays(1).toString(Qt::ISODate).toUtf8();

        model.setText(1, "Buy oat milk due:tom");
        model.addSubtask(1, "Pack t:tom");
        model.add("Pay rent due:+1d");

        QCOMPARE(readFile(fixture.path),
                 "Buy oat milk due:" + tomorrow + " id:1\nPack t:" + tomorrow + " p:1\n" +
                     "Pay rent due:" + tomorrow + "\n");
    }

    void editsTheFile() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;
        const QByteArray today = QDate::currentDate().toString(Qt::ISODate).toUtf8();

        model.add("Pay\nrent");
        model.setDone(2, true);
        model.setText(8, "Pay the rent");
        model.remove(3); // Plan trip, with its subtasks
        model.addSubtask(1, "Find the branch");

        QCOMPARE(readFile(fixture.path),
                 QByteArray("(A) Call the bank @phone due:2026-11-21 id:1\n"
                            "Find the branch p:1\n"
                            "x " +
                            today +
                            " Buy milk\n"
                            "2026-11-18 Write report +Work\n"
                            "x " +
                            daysAgo(2) +
                            " Renew passport pri:B\n"
                            "Pay the rent\n"));
        QCOMPARE(titles(model),
                 (QStringList{"Call the bank", "Find the branch", "Pay the rent", "Write report"}));
    }

    // Undo puts removed todos back, the latest first, and a stale number leaves nothing to undo.
    void undoesRemovals() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;

        model.remove(99);
        QVERIFY(!model.canUndoRemove());
        model.remove(3); // Plan trip, with its subtasks
        model.remove(1); // Call the bank
        QVERIFY(model.canUndoRemove());

        model.undoRemove();
        QVERIFY(readFile(fixture.path).startsWith("(A) Call the bank"));
        model.undoRemove();
        QCOMPARE(readFile(fixture.path), exampleFile());
        QVERIFY(!model.canUndoRemove());
    }

    void ignoresStaleNumbers() {
        Fixture fixture(exampleFile());
        const QSignalSpy changed(&fixture.model, &TodoModel::todosChanged);

        fixture.model.setDone(99, true);
        fixture.model.remove(0);
        fixture.model.setText(1, "  ");

        QCOMPARE(readFile(fixture.path), exampleFile());
        QCOMPARE(changed.count(), 0);
    }

    void createsTheFileOnTheFirstAdd() {
        Fixture fixture({});

        QCOMPARE(fixture.model.rowCount(), 0);
        fixture.model.add("first");

        QCOMPARE(readFile(fixture.path), QByteArray("first\n"));
        QCOMPARE(fixture.model.rowCount(), 1);
    }

    // An edit made elsewhere (the CLI, a text editor) shows without any call to the model.
    void followsTheFileOnDisk() {
        Fixture fixture(exampleFile());

        writeFile(fixture.path, "from an editor\n");
        QTRY_COMPARE(titles(fixture.model), QStringList{"from an editor"});

        writeFile(fixture.path, "and again\n");
        QTRY_COMPARE(titles(fixture.model), QStringList{"and again"});
    }

    // On a phone's first start, sync writes the todo file into a folder that didn't exist when the
    // model started; the list still shows it.
    void followsAFileInAFolderMadeLater() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo/todo.txt");
        TodoModel model;
        model.setPath(path);

        QDir().mkpath(dir.filePath("todo"));
        writeFile(path, "from the server\n");
        QTRY_COMPARE(titles(model), QStringList{"from the server"});
    }

    void makesProjectCards() {
        const QString today = QDate::currentDate().toString(Qt::ISODate);
        const QString in10 = QDate::currentDate().addDays(10).toString(Qt::ISODate);
        Fixture fixture(("Paper +AidWalk id:1\nx " + today +
                         " Run baselines p:1\nWrite p:1 @computer\nAsk +Visa @waiting\n"
                         "Sail +Boat @someday\nBuy a lamp\nTax +Home t:" +
                         in10 + "\n")
                            .toUtf8());
        DeadlineModel deadlines;
        const QString ddl = fixture.dir.filePath("ddl.txt");
        writeFile(ddl, (in10 + " CVPR +AidWalk\n").toUtf8());
        deadlines.setPath(ddl);
        ProjectModel project;
        project.setTodos(&fixture.model);
        project.setDeadlines(&deadlines);

        const QVariantList cards = project.cards();
        QCOMPARE(cards.size(), 3);                         // Boat is for some day
        const QVariantMap aidWalk = cards.first().toMap(); // the deadline first
        QCOMPARE(aidWalk.value("name"), "AidWalk");
        QCOMPARE(aidWalk.value("done"), 1);
        QCOMPARE(aidWalk.value("total"), 3);
        QCOMPARE(aidWalk.value("lastDone"), 0);
        QCOMPARE(aidWalk.value("next"), "Write");
        QCOMPARE(aidWalk.value("nextTags"), QStringList{"@computer"});
        QCOMPARE(aidWalk.value("deadline").toMap().value("days"), 10);
        QCOMPARE(aidWalk.value("pace").toDouble(), 0.2);
        QCOMPARE(cards.at(1).toMap().value("name"), "Visa"); // no progress: file order
        QVERIFY(cards.at(1).toMap().value("stalled").toBool());
        // Home's only todo is later: its card names it and the day it starts.
        const QVariantMap home = cards.at(2).toMap();
        QCOMPARE(home.value("next"), QString());
        QCOMPARE(home.value("later"), "Tax");
        QCOMPARE(home.value("laterStart"), QDate::currentDate().addDays(10));
        QCOMPARE(aidWalk.value("later"), QString());
        QCOMPARE(project.inboxCount(), 1);
        QCOMPARE(project.waitingCount(), 1);
        QCOMPARE(project.somedayCount(), 1);

        QCOMPARE(project.stalled(), QStringList{"Visa"});
        project.setReviewPath(fixture.dir.filePath("review"));
        QCOMPARE(project.reviewDays(), -1);
        project.markReviewed();
        QCOMPARE(project.reviewDays(), 0);
        QCOMPARE(readFile(fixture.dir.filePath("review")),
                 QDate::currentDate().toString(Qt::ISODate).toUtf8() + "\n");

        QVERIFY(!project.rename("AidWalk", "Aid Walk"));
        QVERIFY(project.rename("AidWalk", "Walk"));
        QVERIFY(readFile(fixture.path).startsWith("Paper +Walk id:1\n"));
        QCOMPARE(readFile(ddl), (in10 + " CVPR +Walk\n").toUtf8());
    }

    void reportsErrors() {
        const QTemporaryDir dir;
        TodoModel model;

        model.setPath(dir.path()); // a folder can't be read as a todo file

        QVERIFY(model.error().contains(dir.path()));
    }

    // docs/design/completion.md.
    void completesWords() {
        Fixture fixture(exampleFile());
        QCOMPARE(fixture.model.completions("+"), (QStringList{"+Holiday", "+Work"}));
        QCOMPARE(fixture.model.completions("@p"), QStringList{"@phone"});
        QCOMPARE(fixture.model.completions("@p", {"2026-12-08 CVPR @paper"}),
                 (QStringList{"@phone", "@paper"}));
    }

    void previewsWhatIsTyped() {
        Fixture fixture(exampleFile());
        TodoModel &model = fixture.model;
        QCOMPARE(model.preview("Buy bread", -1, -1), QVariantMap());

        const QVariantMap added = model.preview("Pack +Holiday @home rec:+1w", -1, -1);
        QCOMPARE(added.value("title"), "Pack");
        QCOMPARE(added.value("group"), "Holiday");
        QCOMPARE(added.value("tags"), QStringList{"@home"});
        QCOMPARE(added.value("repeat"), "every week");
        QCOMPARE(added.value("due"), QVariant());
        QCOMPARE(added.value("parts"), (QStringList{"HOLIDAY", "@home", "every week"}));

        // The preview line's parts, in the order the line shows them.
        const QDate today = QDate::currentDate();
        const auto day = [](QDate date) {
            return QLocale().toString(date, QStringLiteral("ddd MM-dd"));
        };
        const QVariantMap dated =
            model.preview(QStringLiteral("(A) Call +Work due:%1 t:%2 today:%3")
                              .arg(today.addDays(2).toString(Qt::ISODate),
                                   today.addDays(1).toString(Qt::ISODate),
                                   today.toString(Qt::ISODate)),
                          -1,
                          -1);
        QCOMPARE(dated.value("parts"),
                 (QStringList{"WORK",
                              "A",
                              "due " + day(today.addDays(2)),
                              "starts " + day(today.addDays(1)),
                              "for today"}));

        // A subtask of "Plan trip", new or edited, is in its group, whatever it names.
        QCOMPARE(model.preview("Visa +Work", 3, -1).value("group"), "Holiday");
        QCOMPARE(model.preview("Book hotel +Work", -1, 5).value("group"), "Holiday");
        QCOMPARE(model.preview("Write report +Home", -1, 6).value("group"), "Home");

        // In a project's view a new todo gets the project.
        model.setView("+Work");
        QCOMPARE(model.preview("Slides @office", -1, -1).value("group"), "Work");
    }

    // docs/design/todo-detail.md.
    void describesTodoDetail() {
        const QString today = QDate::currentDate().toString(Qt::ISODate);
        const QByteArray file = "(A) 2026-11-18 Plan trip +Holiday @home due:2026-12-05 "
                                "t:2026-12-01 rec:+1w id:1 today:" +
                                today.toUtf8() +
                                "\n"
                                "x 2026-11-20 Book flight +Holiday p:1 pri:B\n"
                                "Book hotel +Holiday @waiting wait:2026-12-02 p:1 id:2\n"
                                "Check reviews +Holiday p:2\n";
        const Fixture fixture(file);
        const TodoModel &model = fixture.model;

        QCOMPARE(model.detail(0), QVariantMap());
        QCOMPARE(model.detail(99), QVariantMap());

        const QVariantMap parent = model.detail(1);
        QCOMPARE(parent.value("number"), 1);
        QCOMPARE(parent.value("title"), "Plan trip");
        QCOMPARE(parent.value("done"), false);
        QCOMPARE(parent.value("priority"), "A");
        QCOMPARE(parent.value("created"), "2026-11-18");
        QVERIFY(!parent.value("completed").isValid());
        QCOMPARE(parent.value("group"), "Holiday");
        QCOMPARE(parent.value("projects"), QStringList{"+Holiday"});
        QCOMPARE(parent.value("contexts"), QStringList{"@home"});
        QCOMPARE(parent.value("due"), QDate(2026, 12, 5));
        QCOMPARE(parent.value("planned"), QDate::currentDate());
        QCOMPARE(parent.value("plannedToday"), true);
        QCOMPARE(parent.value("start"), QDate(2026, 12, 1));
        QCOMPARE(parent.value("repeat"), "1w");
        QCOMPARE(parent.value("waiting"), false);
        QCOMPARE(parent.value("someday"), false);
        QCOMPARE(parent.value("parentNumber"), 0);
        QCOMPARE(parent.value("parentTitle"), "");

        const QVariantList subtasks = parent.value("subtasks").toList();
        QCOMPARE(subtasks.size(), 3);
        QCOMPARE(subtasks.at(0).toMap().value("title"), "Book flight");
        QCOMPARE(subtasks.at(0).toMap().value("done"), true);
        QCOMPARE(subtasks.at(0).toMap().value("depth"), 0);
        QCOMPARE(subtasks.at(1).toMap().value("title"), "Book hotel");
        QCOMPARE(subtasks.at(1).toMap().value("depth"), 0);
        QCOMPARE(subtasks.at(2).toMap().value("title"), "Check reviews");
        QCOMPARE(subtasks.at(2).toMap().value("depth"), 1);

        const QVariantMap doneChild = model.detail(2);
        QCOMPARE(doneChild.value("done"), true);
        QCOMPARE(doneChild.value("priority"), "B");
        QCOMPARE(doneChild.value("completed"), QDate(2026, 11, 20));
        QCOMPARE(doneChild.value("parentNumber"), 1);
        QCOMPARE(doneChild.value("parentTitle"), "Plan trip");

        const QVariantMap waitingChild = model.detail(3);
        QCOMPARE(waitingChild.value("waiting"), true);
        QCOMPARE(waitingChild.value("followUp"), QDate(2026, 12, 2));
    }

    // docs/design/today-plan.md.
    void todayViewAndReordering() {
        const QByteArray today = QDate::currentDate().toString(Qt::ISODate).toUtf8();
        Fixture fixture("Other +Home\n"
                        "Second +Work today:" +
                        today +
                        ".2\n"
                        "x " +
                        today + " Done +Home today:" + today +
                        ".1\n"
                        "First +AidWalk @deep today:" +
                        today +
                        ".1\n"
                        "Third today:" +
                        today + "\n");
        TodoModel &model = fixture.model;

        QCOMPARE(model.plannedCount(), 3);
        QCOMPARE(model.nextTitle(), QString("First"));

        model.setView("today");
        QCOMPARE(titles(model), (QStringList{"First", "Second", "Third", "Done"}));
        QCOMPARE(model.doneCount(), 0);
        // Primary project tag is included because the TODAY view has no group headings.
        QCOMPARE(model.data(model.index(0), TodoModel::TagsRole).toStringList(),
                 (QStringList{"@deep", "+AidWalk"}));

        // Move "Third" (number 5) up above "Second".
        QCOMPARE(model.move(5, TodoModel::Direction::Up), 1);
        QCOMPARE(titles(model), (QStringList{"First", "Third", "Second", "Done"}));
        QCOMPARE(model.move(5, TodoModel::Direction::In), -1); // flat list

        // Drag "Third" (number 5) to the top, above "First" (row 0).
        QCOMPARE(model.dropDepth(5, 0, false, 1), 0);
        QCOMPARE(model.dropDepth(5, 3, false, 0), -1); // cannot drop onto done todo
        QCOMPARE(model.drop(5, 0, false, 0), 0);
        QCOMPARE(titles(model), (QStringList{"Third", "First", "Second", "Done"}));
        QCOMPARE(model.nextTitle(), QString("Third"));

        // Adding in the TODAY view tags the new todo for today.
        model.add("Fourth +Home");
        QCOMPARE(titles(model), (QStringList{"Third", "First", "Second", "Fourth", "Done"}));
        QCOMPARE(model.plannedCount(), 4);
    }
};

QTEST_GUILESS_MAIN(TestTodoModel)
#include "tst_todomodel.moc"
