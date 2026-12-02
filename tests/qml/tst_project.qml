import "../../plasmoid/package/contents/ui"
import QtQuick
import QtTest
import io.github.wangji20.topdo
import topdo.test

// The project column, driven with keys through the whole panel, on a real todo file.
// See docs/design/gtd.md and docs/design/project-today.md.
Item {
    id: root

    // Milestones of AidWalk: 1 Paper (steps 2 done, 3), 4 Data (done), 5 Supplement.
    readonly property string file: "Paper +AidWalk id:1\nx 2026-11-20 Run baselines p:1\nWrite discussion p:1\nx 2026-11-18 Data +AidWalk\nSupplement +AidWalk\nReport +Work\n"
    property string path

    width: 1400
    height: 900

    DeadlineModel {
        id: deadlineModel

        path: "/nonexistent/topdo-test/ddl.txt"
    }

    TimerModel {
        id: timerModel

        path: "/nonexistent/topdo-test/time.txt"
    }

    TodoModel {
        id: todoModel

        path: "/nonexistent/topdo-test/todo.txt"
    }

    ProjectModel {
        id: projectModel

        todos: todoModel
        deadlines: deadlineModel
        outcomesPath: "/nonexistent/topdo-test/projects.txt"
    }

    FakeDay {
        id: fakeDay
    }

    Panel {
        id: panel

        width: implicitWidth
        height: implicitHeight
        todos: todoModel
        project: projectModel
        deadlines: deadlineModel
        timer: timerModel
        day: fakeDay
        fullHeight: 800
    }

    Component {
        id: signalSpy

        SignalSpy {}
    }

    TestCase {
        function init() {
            root.path = Fixture.write(root.file);
            todoModel.path = root.path;
            deadlineModel.path = Fixture.write("");
            projectModel.reviewPath = Fixture.write("");
            projectModel.outcomesPath = Fixture.write("+AidWalk Paper accepted at CVPR\n");
            timerModel.path = Fixture.write("");
            panel.open(-1);
            panel.forceActiveFocus();
        }

        function column(): Item {
            return findChild(panel, "projectColumn");
        }

        function test_atRestShowsProjectTimeSquares() {
            const squares = findChild(column(), "projectSquares");
            verify(squares.visible);
            compare(column().weekSquares.map(square => {
                return square.name;
            }), ["AidWalk", "Work"]);
            const today = Qt.formatDate(new Date(), "yyyy-MM-dd");
            timerModel.path = Fixture.write(`${today} 09:00-11:00 +Work\n${today} 13:00-13:30 +AidWalk\n`);
            compare(column().weekSquares.map(square => {
                return square.name;
            }), ["Work", "AidWalk"], "most weekly time first");
            const workSquare = findChild(column(), "projectSquare-Work");
            verify(workSquare !== null);
            compare(findChild(workSquare, "squareTime").text, "2h");
            const aidSquare = findChild(column(), "projectSquare-AidWalk");
            compare(findChild(aidSquare, "squareTime").text, "30m");
            verify(workSquare.width * workSquare.height > aidSquare.width * aidSquare.height, "more weekly time gets more area");
            verify(aidSquare.width > 0 && aidSquare.height > 0, "floor size keeps smaller projects visible");
            const listSizes = findChild(column(), "listSizes");
            verify(listSizes.mapToItem(column(), 0, 0).y > squares.mapToItem(column(), 0, squares.height).y, "GTD counts sit below the squares");
            mouseClick(aidSquare);
            compare(panel.openColumn, 1);
            compare(column().opened, "AidWalk", "clicking a tile opens straight into that project");
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        function shownList(): Item {
            return findChild(panel, "todoOpen");
        }

        function test_opensOnTheProjectCards() {
            keyClick(Qt.Key_2);
            const cards = findChild(panel, "projectCards");
            verify(cards !== null);
            compare(projectModel.cards.map(card => {
                return card.name;
            }), ["AidWalk", "Work"]);
            keyClick(Qt.Key_Return); // opens AidWalk
            compare(column().opened, "AidWalk");
            compare(shownList().todos.view, "+AidWalk");
            compare(shownList().todos.rowCount(), 3, "Paper, Write discussion, Supplement");
            keyClick(Qt.Key_Escape);
            compare(column().opened, "", "back to the cards");
            verify(findChild(panel, "projectCards") !== null);
            keyClick(Qt.Key_Escape);
            compare(panel.openColumn, -1);
        }

        function test_ctrlSTimesTheHighlightedProject() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_S, Qt.ControlModifier);
            verify(timerModel.runs("AidWalk"));
            verify(/^\d{4}-\d{2}-\d{2} \d{2}:\d{2}- \+AidWalk\n$/.test(Fixture.read(timerModel.path)), Fixture.read(timerModel.path));
            const card = findChild(panel, "card-AidWalk");
            verify(findChild(card, "timing").visible);
            compare(findChild(card, "timeSpent").text, "0 min today · 0 min this week · 0 min in all");
            keyClick(Qt.Key_S, Qt.ControlModifier);
            verify(!timerModel.running, "the same key stops it");
        }

        function test_ctrlSOnATodoTimesItsProjectWithItsTitle() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Return); // opens AidWalk
            keyClick(Qt.Key_Down); // Write discussion, a step of Paper
            keyClick(Qt.Key_S, Qt.ControlModifier);
            verify(timerModel.runs("AidWalk", "Write discussion"));
            keyClick(Qt.Key_S, Qt.ShiftModifier | Qt.ControlModifier);
            verify(!timerModel.running, "Ctrl+Shift+S stops it");
        }

        function test_aTodoWithoutAProjectHasNoTimer() {
            todoModel.path = Fixture.write("Buy milk\n");
            keyClick(Qt.Key_1);
            keyClick(Qt.Key_S, Qt.ControlModifier);
            verify(!timerModel.running);
            compare(panel.notice, "no timer for a todo without a +project");
        }

        function test_pageDownStepsThroughTheViews() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_PageDown);
            compare(column().listView, "next");
            const next = shownList().todos;
            compare(next.data(next.index(0, 0), TodoModel.TitleRole), "Write discussion");
            compare(next.data(next.index(1, 0), TodoModel.TitleRole), "Report");
            keyClick(Qt.Key_Return); // ticks Write discussion
            verify(/\nx \d{4}-\d{2}-\d{2} Write discussion p:1\n/.test(Fixture.read(root.path)), Fixture.read(root.path));
            keyClick(Qt.Key_PageUp);
            keyClick(Qt.Key_PageUp);
            compare(column().view, 5, "wraps around to the review");
        }

        function test_addsInAView() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_PageDown);
            keyClick(Qt.Key_PageDown); // waiting
            type("Reply from Li");
            keyClick(Qt.Key_Return);
            verify(Fixture.read(root.path).endsWith("Reply from Li @waiting\n"), Fixture.read(root.path));
        }

        function test_aNewProjectStartsWithItsFirstTodo() {
            keyClick(Qt.Key_2);
            type("Thesis");
            keyClick(Qt.Key_Return);
            compare(column().opened, "Thesis");
            type("Outline");
            keyClick(Qt.Key_Return);
            verify(Fixture.read(root.path).endsWith("Outline +Thesis\n"), Fixture.read(root.path));
        }

        function test_ctrlERenamesAProject() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_E, Qt.ControlModifier);
            const input = findChild(panel, "cardsInput");
            compare(input.text, "AidWalk");
            input.text = "Walk";
            keyClick(Qt.Key_Return);
            verify(Fixture.read(root.path).startsWith("Paper +Walk id:1\n"), Fixture.read(root.path));
        }

        function test_ctrlIWritesTheHighlightedProjectsOutcome() {
            keyClick(Qt.Key_2);
            compare(findChild(findChild(panel, "card-AidWalk"), "outcome").text, "Paper accepted at CVPR");
            keyClick(Qt.Key_Down); // Work
            keyClick(Qt.Key_I, Qt.ControlModifier);
            compare(findChild(panel, "cardsInput").text, "", "Work has no outcome yet");
            type("Report sent");
            keyClick(Qt.Key_Return);
            compare(Fixture.read(projectModel.outcomesPath), "+AidWalk Paper accepted at CVPR\n+Work Report sent\n");
        }

        function test_anOpenedProjectKeepsItsSummaryAbove() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Return); // opens AidWalk
            const head = findChild(panel, "projectHead");
            verify(head !== null);
            compare(findChild(head, "outcome").text, "Paper accepted at CVPR");
            verify(head.parent.height <= column().height / 3, "a third of the column at most");
            keyClick(Qt.Key_I, Qt.ControlModifier);
            const input = findChild(panel, "outcomeInput");
            verify(input.activeFocus);
            compare(input.text, "Paper accepted at CVPR");
            input.text = "Paper accepted, code public";
            keyClick(Qt.Key_Return);
            compare(Fixture.read(projectModel.outcomesPath), "+AidWalk Paper accepted, code public\n");
            verify(shownList().activeFocus || shownList().focus, "back to the list");
            keyClick(Qt.Key_Down);
            compare(shownList().todos.rowCount(), 3, "the list keeps its keys");
        }

        // A project without an outcome says how to write one, and keeps no empty line for the
        // name the head already shows. See docs/design/project-page.md.
        function test_anOpenedProjectWithoutOutcomeSaysHowToWriteOne() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Down); // Work
            keyClick(Qt.Key_Return);
            const head = findChild(panel, "projectHead");
            const outcome = findChild(head, "outcome");
            verify(outcome.visible);
            verify(outcome.text.startsWith("no outcome yet"), outcome.text);
            verify(outcome.y < head.height / 2, "the outcome sits at the top of the head");
        }

        function test_theHeadShowsTheWeeksAndTheLastThreeSessions() {
            timerModel.path = Fixture.write("2026-11-24 09:00-10:00 +AidWalk one\n2026-11-25 09:00-10:00 +AidWalk two\n2026-11-26 09:00-10:00 +AidWalk three\n2026-11-27 09:00-10:00 +AidWalk four\n");
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Return); // opens AidWalk
            const time = findChild(panel, "projectTime");
            verify(time !== null && time.visible);
            const sessions = time.children.filter(child => {
                return child.objectName === "recentSession";
            });
            compare(sessions.length, 3);
            const head = time.parent;
            verify(head.implicitHeight <= column().height / 3, `${head.implicitHeight} fits in ${column().height / 3}, unclipped`);
        }

        function test_renameTakesTheOutcomeAlong() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_E, Qt.ControlModifier);
            findChild(panel, "cardsInput").text = "Walk";
            keyClick(Qt.Key_Return);
            compare(Fixture.read(projectModel.outcomesPath), "+Walk Paper accepted at CVPR\n");
        }

        function test_ctrlDGivesAProjectADeadline() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_D, Qt.ControlModifier);
            type("12-08 CVPR");
            keyClick(Qt.Key_Return);
            verify(/-12-08 CVPR \+AidWalk\n$/.test(Fixture.read(deadlineModel.path)), Fixture.read(deadlineModel.path));
            compare(projectModel.cards[0].deadline.title, "CVPR");
        }

        function test_weeklyReview() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_PageUp); // the review, last
            const review = findChild(panel, "reviewView");
            verify(review !== null);
            compare(findChild(review, "lastReview").text, "no review yet");
            verify(review.steps[0].done, "no inbox: every todo has a project");
            verify(!review.steps[3].done);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return); // Someday/Maybe
            compare(column().view, 3);
            keyClick(Qt.Key_Escape);
            compare(column().view, 5, "Esc comes back to the review");
            verify(findChild(panel, "reviewView").steps[3].done);
            keyClick(Qt.Key_Return, Qt.ControlModifier);
            compare(projectModel.reviewDays, 0);
            compare(Fixture.read(projectModel.reviewPath), Qt.formatDate(new Date(), "yyyy-MM-dd") + "\n");
        }

        // The phone's Back key steps back as Esc does. See docs/design/phone.md, "Touch".
        function test_backClosesAProject() {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_Return); // opens AidWalk
            keyClick(Qt.Key_Back);
            compare(column().opened, "");
        }

        function test_touchReachesAProjectsList() {
            keyClick(Qt.Key_2);
            column().touch = true;
            column().openProject("AidWalk"); // as a tap on its card
            verify(shownList().touch);
            const spy = signalSpy.createObject(root, {
                "target": column(),
                "signalName": "held"
            });
            shownList().held();
            compare(spy.count, 1);
            compare(spy.signalArguments[0][0], shownList());
            column().touch = false;
        }

        // On the phone the column is a tab, open from the start: the keyboard stays closed.
        function test_touchLeavesTheKeyboardClosed() {
            keyClick(Qt.Key_2);
            column().touch = true;
            panel.open(-1);
            panel.open(1);
            verify(!findChild(panel, "cardsInput").activeFocus);
            column().touch = false;
        }

        function test_escapeGoesBack() {
            keyClick(Qt.Key_2);
            compare(panel.openColumn, 1);
            keyClick(Qt.Key_Escape);
            compare(panel.openColumn, -1);
        }

        name: "Project"
        when: windowShown
    }
}
